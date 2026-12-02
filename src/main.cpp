#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <PN5180ISO14443.h>
#include <PN5180ISO15693.h>
#include <Preferences.h>
#include <Ticker.h>
#include <WebServer.h>
#include <WiFi.h>
#include "ui.h"
#include "status_led.h"

// Standard Freenove ESP32-WROOM wiring used by the SpoolSense scanner.
constexpr int NSS_PIN = 14, BUSY_PIN = 33, RESET_PIN = 13, CLOCK_PIN = 25, MISO_PIN = 26, MOSI_PIN = 27;
constexpr int LED = 2;  // Optional active-high onboard LED.
PN5180ISO15693 vicinity(NSS_PIN, BUSY_PIN, RESET_PIN, CLOCK_PIN, MISO_PIN, MOSI_PIN);
PN5180ISO14443 typeA(NSS_PIN, BUSY_PIN, RESET_PIN, CLOCK_PIN, MISO_PIN, MOSI_PIN);
Preferences prefs;
WebServer web(80);
String ssid, wifiPass, spoolUrl, moonUrl, apiKey, device;
String readerState, held, lastUid, protocol, outcome = "Waiting for a scan";
String logs[30];
unsigned logIndex = 0, logCount = 0, misses = 0;
uint32_t lastPoll, lostSince, rebootSince;
bool ap = false, online = false, readerOK = false, enroll = false, verbose = false, reboot = false;
int lastSpool = 0;
StatusLed led;
Ticker ledTimer;
portMUX_TYPE ledLock = portMUX_INITIALIZER_UNLOCKED;

// The timer keeps blinking while SPI and HTTP calls block the scanner loop.
void tickLed() {
  portENTER_CRITICAL(&ledLock);
  const bool on = led.level(millis());
  portEXIT_CRITICAL(&ledLock);
  digitalWrite(LED, on ? HIGH : LOW);
}

void note(const String &message) {
  String line = String(millis() / 1000) + " s  " + message;
  Serial.println(line);
  logs[logIndex] = line;
  logIndex = (logIndex + 1) % 30;
  if (logCount < 30) ++logCount;
}

void initReader() {
  uint8_t version[2] = {};
  readerOK = vicinity.reset() && vicinity.readEEprom(PN5180_PRODUCT_VERSION, version, 2)
             && version[1] != 0 && version[1] != 255;
  readerState = readerOK ? "PN5180 " + String(version[1]) + "." + String(version[0])
                         : "PN5180 is not responding. Check power and SPI wiring.";
  note(readerState);
}

String readUid() {
  uint8_t bytes[10] = {};
  int length = 0;
  bool reverse = false;
  // Reset the RF field before each protocol attempt.
  if (!vicinity.reset() || !vicinity.setupRF()) {
    readerOK = false;
    readerState = "RF initialization failed. Check wiring and test the reader again.";
    note(readerState);
    return "";
  }
  if (vicinity.getInventory(bytes) == ISO15693_EC_OK && bytes[7] == 0xE0) {
    protocol = "ISO 15693";
    reverse = true;
    length = 8;
  } else {
    uint8_t response[13] = {};
    if (!typeA.reset() || !typeA.setupRF()) return "";
    length = typeA.activateTypeA(response, 1);
    if ((length != 4 && length != 7) || (response[2] & 4)
        || (response[0] == 255 && response[1] == 255)) return "";
    memcpy(bytes, response + 3, length);
    bool allZero = true, allFF = true;
    for (int i = 0; i < length; ++i) {
      allZero &= bytes[i] == 0;
      allFF &= bytes[i] == 255;
    }
    if (allZero || allFF) return "";
    protocol = "ISO 14443A";
  }
  char hex[21] = {};
  for (int i = 0; i < length; ++i)
    snprintf(hex + i * 2, 3, "%02X", bytes[reverse ? length - 1 - i : i]);
  return String(hex);
}

// Send each request once. Never replay a stale scan after reconnecting.
bool request(const String &base, const char *path, bool moon, const String &body, JsonDocument &answer) {
  if (WiFi.status() != WL_CONNECTED || base.isEmpty()) {
    note("Wi-Fi is offline or the server address is missing.");
    return false;
  }
  WiFiClient client;
  HTTPClient http;
  http.setConnectTimeout(2000);
  http.setTimeout(3000);
  http.useHTTP10(true);
  if (!http.begin(client, base + path)) return false;
  if (moon && apiKey.length()) http.addHeader("X-Api-Key", apiKey);
  int code;
  if (body.length()) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST(body);
  } else code = http.GET();
  bool ok = code == 200;
  if (ok) ok = !deserializeJson(answer, http.getStream()) && answer.is<JsonObject>();
  if (verbose || !ok)
    note(String(moon ? "Moonraker " : "Spoolman ") + path + " HTTP " + code + (ok ? "" : " • failed"));
  http.end();
  return ok;
}

bool nextSpool(int id) {
  String cmd = "SET_NEXT_SPOOL_ID";
  if (id > 0) cmd += " SPOOL_ID=" + String(id);
  JsonDocument reply;
  return request(moonUrl, "/printer/gcode/script", true, "{\"script\":\"" + cmd + "\"}", reply)
         && reply["result"] == "ok";
}

void scan(const String &uid) {
  lastUid = uid;
  lastSpool = 0;
  portENTER_CRITICAL(&ledLock);
  led.beginScan(millis());
  portEXIT_CRITICAL(&ledLock);
  ScanStatus result = ScanStatus::Failed;
  JsonDocument reply;
  bool ok = request(spoolUrl, "/api/v1/tag/scan", false,
                    "{\"uid\":\"" + uid + "\",\"reader_id\":\"" + device + "\"}", reply);
  if (ok && reply["matched_spool_id"].is<int>()) lastSpool = reply["matched_spool_id"].as<int>();
  if (verbose) note(protocol + " • UID " + uid);
  if (enroll) {
    if (ok) result = ScanStatus::Paired;
    outcome = ok ? "Scan sent to Spoolman in pairing mode." : "Spoolman scan failed.";
  } else if (lastSpool <= 0) {
    outcome = ok ? "No physical spool linked." : "Spoolman scan failed.";
    outcome += nextSpool(0) ? " Pending spool cleared." : " Pending spool unknown. Wait before loading.";
  } else if (nextSpool(lastSpool)) {
    outcome = "Spool " + String(lastSpool) + " queued. Load the lane now.";
    result = ScanStatus::Queued;
  } else {
    outcome = "AFC did not confirm. Wait before loading. Remove the tag and scan again.";
  }
  portENTER_CRITICAL(&ledLock);
  led.finishScan(result, millis());
  portEXIT_CRITICAL(&ledLock);
  note(outcome);
}

void sendJson(JsonDocument &doc) {
  String data;
  serializeJson(doc, data);
  web.send(200, "application/json", data);
}

bool access(bool change = false) {
  web.sendHeader("Cache-Control", "no-store");
  if (change && web.header("X-Scanner") != "1") {
    web.send(403, "text/plain", "Reopen the scanner interface.");
    return false;
  }
  return true;
}

bool validBase(String &s) {
  s.trim();
  while (s.endsWith("/")) s.remove(s.length() - 1);
  if (!s.startsWith("http://") || s.length() < 8 || s.length() > 160) return false;
  for (unsigned i = 7; i < s.length(); ++i)
    if (!(isalnum((unsigned char)s[i]) || strchr("-.:", s[i]))) return false;
  return true;
}

void routes() {
  static const char *headers[] = {"X-Scanner"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [] { if (access()) web.send_P(200, "text/html; charset=utf-8", PAGE); });
  web.on("/status", HTTP_GET, [] {
    if (!access()) return;
    JsonDocument d;
    d["wifi"] = online ? WiFi.SSID() + " • " + WiFi.localIP().toString() + " • " + WiFi.RSSI() + " dBm" : "Setup network";
    d["reader"] = readerState;
    d["device"] = device;
    d["uid"] = lastUid;
    d["protocol"] = protocol;
    d["spool"] = lastSpool;
    d["message"] = outcome;
    d["enroll"] = enroll;
    d["verbose"] = verbose;
    auto history = d["logs"].to<JsonArray>();
    for (unsigned i = 0; i < logCount; ++i) history.add(logs[(logIndex + 30 - 1 - i) % 30]);
    sendJson(d);
  });
  web.on("/config", HTTP_GET, [] {
    if (!access()) return;
    JsonDocument d;
    d["ssid"] = ssid;
    d["spoolUrl"] = spoolUrl;
    d["moonUrl"] = moonUrl;
    sendJson(d);
  });
  web.on("/config", HTTP_POST, [] {
    if (!access(true)) return;
    String network = web.arg("ssid"), wp = web.arg("wifiPass");
    String su = web.arg("spoolUrl"), mu = web.arg("moonUrl"), key = web.arg("apiKey");
    if (!wp.length() && web.arg("openWifi") != "on") wp = wifiPass;
    if (!key.length() && web.arg("clearKey") != "on") key = apiKey;
    if (!network.length() || network.length() > 32 || (wp.length() && (wp.length() < 8 || wp.length() > 63))
        || !validBase(su) || !validBase(mu) || key.length() > 160 || key.indexOf('\r') >= 0 || key.indexOf('\n') >= 0) {
      web.send(400, "text/plain", "Check the SSID, password and both HTTP server addresses.");
      return;
    }
    JsonDocument d;
    d["ssid"] = network; d["wifi"] = wp; d["spool"] = su; d["moon"] = mu; d["key"] = key;
    String data;
    serializeJson(d, data);
    if (prefs.putString("config", data) != data.length()) {
      web.send(500, "text/plain", "Could not save settings."); return;
    }
    web.send(200, "text/plain", "Settings saved. Restarting the scanner.");
    reboot = true; rebootSince = millis();
  });
  web.on("/action", HTTP_POST, [] {
    if (!access(true)) return;
    String action = web.arg("do");
    if (action == "debug") verbose = !verbose;
    else if (action == "mode") {
      enroll = !enroll;
      note(enroll ? "Pairing mode enabled." : "Loading mode enabled.");
    } else if (action == "reader") initReader();
    else if (action == "test") {
      JsonDocument a, b;
      bool s = request(spoolUrl, "/api/v1/info", false, "", a);
      bool m = request(moonUrl, "/server/info", true, "", b);
      note(String("Spoolman ") + (s ? "reachable" : "failed") + " • Moonraker "
           + (m ? "reachable • Klipper " + b["result"]["klippy_state"].as<String>() : "failed"));
    } else if (action == "clear") {
      outcome = nextSpool(0) ? "Pending spool cleared." : "Could not clear the pending spool. Check AFC.";
      note(outcome);
    } else { web.send(400, "text/plain", "Unknown action."); return; }
    web.send(200, "text/plain", "OK");
  });
  web.begin();
}

void networkTick() {
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != online) {
    online = connected;
    if (online) {
      MDNS.begin(device.c_str());
      note("Wi-Fi connected • " + WiFi.localIP().toString());
    } else { MDNS.end(); lostSince = millis(); note("Wi-Fi disconnected."); }
  }
  if (online) {
    // Keep the station connection and disable the access-point interface.
    if ((WiFi.getMode() & WIFI_AP) && WiFi.mode(WIFI_STA)) ap = false;
  } else if (!ap && (ssid.isEmpty() || millis() - lostSince >= 20000)) {
    ap = WiFi.softAP(device.c_str());
    if (ap) note("Setup network active • " + WiFi.softAPIP().toString());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT);
  ledTimer.attach_ms(25, tickLed);
  prefs.begin("spoelscanner", false);
  char name[24];
  snprintf(name, sizeof(name), "spoelscanner-%06x", (unsigned)(ESP.getEfuseMac() >> 24) & 0xFFFFFF);
  device = name;
  if (prefs.isKey("admin")) prefs.remove("admin");
  Serial.printf("\n%s • http://%s.local\n", name, name);
  JsonDocument d;
  deserializeJson(d, prefs.getString("config", "{}"));
  ssid = d["ssid"] | ""; wifiPass = d["wifi"] | "";
  spoolUrl = d["spool"] | ""; moonUrl = d["moon"] | ""; apiKey = d["key"] | "";
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(name);
  WiFi.setAutoReconnect(true);
  if (ssid.length()) WiFi.begin(ssid.c_str(), wifiPass.c_str());
  lostSince = millis();
  networkTick();
  routes();
  vicinity.begin();
  initReader();
}

void loop() {
  networkTick();
  web.handleClient();
  if (reboot && millis() - rebootSince > 400) ESP.restart();
  portENTER_CRITICAL(&ledLock);
  led.background = !readerOK ? ReaderStatus::ReaderFault :
                   online ? ReaderStatus::Searching : ReaderStatus::Offline;
  portEXIT_CRITICAL(&ledLock);
  if (!reboot && readerOK && millis() - lastPoll >= 330) {
    String uid = readUid();
    if (uid.length()) {
      misses = 0;
      if (uid != held) { held = uid; scan(uid); }
    } else if (misses < 3 && ++misses == 3) held = "";
    lastPoll = millis();
  }
  delay(2);
}
