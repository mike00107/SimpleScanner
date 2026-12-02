#pragma once
const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>SimpleScanner</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#f2f4ef;color:#1c302c;font:16px/1.5 "Segoe UI",sans-serif}main{max-width:760px;margin:auto;padding:28px 18px 56px}
header{display:flex;align-items:baseline;justify-content:space-between;gap:12px;flex-wrap:wrap}h1{font-size:clamp(2rem,7vw,3rem);letter-spacing:-.055em;margin:0}header span,dt,small{color:#4b625b}header span{font-family:monospace}
section,details{margin-top:16px;padding:20px;background:white;border-radius:12px;border:1px solid #d4dfd7}section:first-of-type{background:#e2f1e7;border-color:#c3d9ca}
h2,summary{font-size:1.12rem;font-weight:650;margin:0}summary{cursor:pointer}#message{font-size:1.4rem;font-weight:600;margin:.55em 0}
dl{display:grid;grid-template-columns:6em 1fr;gap:4px 12px;margin:12px 0 0}dd{margin:0;overflow-wrap:anywhere}label{display:block;margin:11px 0 0}input:not([type=checkbox]){width:100%;border:1px solid #8da49a;border-radius:6px;padding:10px;font:inherit}
button{font:inherit;border:1px solid #748e80;border-radius:7px;background:white;color:#1c302c;padding:8px 13px;cursor:pointer}button:hover{background:#ecf4ed}button.primary{background:#174d3c;color:white}button:disabled{opacity:.55}
.actions{display:flex;flex-wrap:wrap;gap:8px;margin:14px 0}pre{font:13px/1.6 monospace;white-space:pre-wrap;overflow-wrap:anywhere;max-height:300px;overflow:auto;background:#182e28;color:#e3f3e7;padding:12px;border-radius:6px}#feedback:not(:empty){padding:10px;background:#fff2ca}.pair{display:grid;grid-template-columns:1fr 1fr;gap:12px}@media(max-width:550px){.pair{display:block}}
</style>
<main><header><h1>SimpleScanner</h1><span id="device"></span><label><span data-i18n>Language</span> <select id="language"><option value="en">English</option><option value="nl">Nederlands</option></select></label></header>
<p id="feedback" role="status"></p>
<section><h2><span data-i18n>Last scan</span></h2><p id="message" aria-live="polite">Connecting…</p>
<dl><dt>Tag</dt><dd id="tag">—</dd><dt><span data-i18n>Spool ID</span></dt><dd id="spool">—</dd><dt><span data-i18n>Mode</span></dt><dd id="mode"></dd></dl>
<div class="actions"><button id="modeBtn" data-action="mode">Switch to pairing mode</button></div></section>
<section><h2><span data-i18n>Diagnostics</span></h2><dl><dt><span data-i18n>Wi-Fi</span></dt><dd id="wifi"></dd><dt><span data-i18n>Reader</span></dt><dd id="reader"></dd></dl>
<div class="actions"><button data-action="test"><span data-i18n>Test servers</span></button><button data-action="reader"><span data-i18n>Test reader</span></button><button id="debugBtn" data-action="debug">Enable verbose logging</button><button data-action="clear"><span data-i18n>Clear pending spool</span></button></div>
<pre id="logs" aria-label="Event log"></pre></section>

<details id="settings"><summary><span data-i18n>Wi-Fi and server settings</span></summary><form id="form">
<div class="pair"><label><span data-i18n>Wi-Fi network (SSID)</span><input id="ssid" name="ssid" required maxlength="32"></label><label><span data-i18n>Wi-Fi password</span><input type="password" name="wifiPass" maxlength="63" data-keep placeholder="Leave blank to keep"></label></div>
<label><input type="checkbox" name="openWifi"> <span data-i18n>Connect to an open Wi-Fi network</span></label>
<div class="pair"><label><span data-i18n>Spoolman URL</span><input id="spoolUrl" name="spoolUrl" type="url" required placeholder="http://printer.local:7912"></label>
<label><span data-i18n>Moonraker URL</span><input id="moonUrl" name="moonUrl" type="url" required placeholder="http://printer.local:7125"></label></div>
<label><span data-i18n>Moonraker API key (optional)</span><input type="password" name="apiKey" data-keep placeholder="Leave blank to keep"></label>
<label><input type="checkbox" name="clearKey"> <span data-i18n>Remove stored API key</span></label>
<div class="actions"><button class="primary"><span data-i18n>Save and restart</span></button></div></form></details>
<details><summary><span data-i18n>LED signals</span></summary>
<ul><li data-i18n>Short pulse every 1.6 seconds — searching for a tag.</li>
<li data-i18n>Fast blinking — processing a tag.</li>
<li data-i18n>Steady for 1.6 seconds — spool queued; load the lane.</li>
<li data-i18n>Two long flashes — pairing scan sent to Spoolman.</li>
<li data-i18n>Two groups of three short flashes — scan failed; check the log.</li>
<li data-i18n>Slow, even blinking — Wi-Fi offline.</li>
<li data-i18n>Three short flashes repeating — check the PN5180.</li></ul></details>
</main><script>
const dutch = {
  "LED signals": "Ledpatronen",
  "Short pulse every 1.6 seconds — searching for a tag.": "Korte flits elke 1,6 seconde — zoekt een tag.",
  "Fast blinking — processing a tag.": "Snel knipperen — verwerkt een tag.",
  "Steady for 1.6 seconds — spool queued; load the lane.": "1,6 seconde continu aan — spoel klaar, laad de lane.",
  "Two long flashes — pairing scan sent to Spoolman.": "Twee lange flitsen — koppelscan naar Spoolman gestuurd.",
  "Two groups of three short flashes — scan failed; check the log.": "Twee keer drie korte flitsen — scan mislukt, bekijk het logboek.",
  "Slow, even blinking — Wi-Fi offline.": "Langzaam, gelijkmatig knipperen — wifi offline.",
  "Three short flashes repeating — check the PN5180.": "Steeds drie korte flitsen — controleer de PN5180.",
  "Last scan": "Laatste scan",
  "Connecting…": "Verbinden…",
  "Spool ID": "Spoel-ID",
  "Mode": "Modus",
  "Switch to pairing mode": "Koppelmodus aanzetten",
  "Diagnostics": "Diagnose",
  "Wi-Fi": "Wifi",
  "Reader": "Lezer",
  "Test servers": "Test servers",
  "Test reader": "Test lezer",
  "Enable verbose logging": "Extra logging aan",
  "Clear pending spool": "Wis volgende spoel",
  "Wi-Fi and server settings": "Wifi en servers instellen",
  "Wi-Fi network (SSID)": "Wifi-netwerk (SSID)",
  "Wi-Fi password": "Wifi-wachtwoord",
  "Connect to an open Wi-Fi network": "Verbind met een open wifi-netwerk",
  "Spoolman URL": "Spoolman-adres",
  "Moonraker URL": "Moonraker-adres",
  "Moonraker API key (optional)": "Moonraker API-key (optioneel)",
  "Remove stored API key": "Verwijder opgeslagen API-key",
  "Save and restart": "Opslaan en herstarten",
  "Language": "Taal",
  "Event log": "Logboek",
  "Leave blank to keep": "Leeg = behouden",
  "Pair tags in Spoolman": "Tags koppelen in Spoolman",
  "Queue spools for AFC": "Spoel klaarzetten voor AFC",
  "Return to loading mode": "Terug naar laadmodus",
  "Disable verbose logging": "Extra logging uit",
  "Connection or action failed.": "Verbinding of actie mislukt.",
  "Waiting for a scan": "Wacht op een scan",
  "PN5180 is not responding. Check power and SPI wiring.": "PN5180 reageert niet. Controleer voeding en SPI-pinnen.",
  "RF initialization failed. Check wiring and test the reader again.": "RF-initialisatie mislukt. Controleer bedrading en test de lezer opnieuw.",
  "Wi-Fi is offline or the server address is missing.": "Verbinding ontbreekt of serveradres is leeg.",
  "Scan sent to Spoolman in pairing mode.": "Scan naar Spoolman gestuurd (koppelmodus).",
  "Spoolman scan failed.": "Spoolman-scan mislukt.",
  "No physical spool linked.": "Geen fysieke spoel gekoppeld.",
  "Pending spool cleared.": "Wachtrij gewist.",
  "Pending spool unknown. Wait before loading.": "Wachtrij onzeker. Nog niet laden.",
  "AFC did not confirm. Wait before loading. Remove the tag and scan again.": "AFC-bevestiging ontbreekt. Nog niet laden. Verwijder de tag en scan opnieuw.",
  "Reopen the scanner interface.": "Open de scannerinterface opnieuw.",
  "Check the SSID, password and both HTTP server addresses.": "Controleer SSID, wachtwoord en beide HTTP-serveradressen.",
  "Could not save settings.": "Opslaan mislukt.",
  "Settings saved. Restarting the scanner.": "Opgeslagen. De scanner start opnieuw.",
  "Pairing mode enabled.": "Koppelmodus aan.",
  "Loading mode enabled.": "Laadmodus aan.",
  "Could not clear the pending spool. Check AFC.": "Wissen mislukt. Controleer AFC.",
  "Unknown action.": "Onbekende actie.",
  "Wi-Fi disconnected.": "Wifi verbroken.",
  "Setup network": "Instelnetwerk",
  "reachable": "bereikbaar",
  "failed": "mislukt",
  "Setup network active": "Instelnetwerk actief",
  "Wi-Fi connected": "Wifi verbonden"
};

const el=id=>document.getElementById(id);
let busy=false, state, feedbackText='';
let language='en';
try { language=localStorage.getItem('language')==='nl'?'nl':'en'; } catch {}
const staticLabels=[...document.querySelectorAll('[data-i18n]')].map(node=>[node,node.textContent]);
const t=text=>language==='nl' ? (dutch[text] ?? text) : text;

function message(text) {
  if(language==='en' || !text) return text;
  if(dutch[text]) return dutch[text];
  const queued=text.match(/^Spool (\d+) queued\. Load the lane now\.$/);
  if(queued) return 'Spoel '+queued[1]+' klaargezet. Laad nu de lane.';
  for(const suffix of ['Pending spool cleared.','Pending spool unknown. Wait before loading.']){
    if(text.endsWith(' '+suffix)) return t(text.slice(0,-suffix.length-1))+' '+t(suffix);
  }
  return text.split(' • ').map(part=>{
    for(const prefix of ['Spoolman ','Moonraker ']){
      if(part.startsWith(prefix))return prefix+t(part.slice(prefix.length));
    }
    return t(part);
  }).join(' • ');
}
function setFeedback(text){
  feedbackText=text;
  el('feedback').textContent=message(text);
}
function renderLanguage(){
  document.documentElement.lang=language;
  el('language').value=language;
  for(const [node,original] of staticLabels)node.textContent=t(original);
  for(const node of document.querySelectorAll('[data-keep]'))node.placeholder=t('Leave blank to keep');
  el('logs').setAttribute('aria-label',t('Event log'));
  if(state)renderState(state);
  else {
    el('message').textContent=t('Connecting…');
    el('modeBtn').textContent=t('Switch to pairing mode');
    el('debugBtn').textContent=t('Enable verbose logging');
  }
  setFeedback(feedbackText);
}
el('language').onchange=e=>{
  language=e.target.value==='nl'?'nl':'en';
  try {localStorage.setItem('language',language);} catch {}
  renderLanguage();
};
renderLanguage();
async function call(path,body){
  const opt=body?{method:'POST',headers:{'X-Scanner':'1'},body:new URLSearchParams(body)}:{};
  const r=await fetch(path,{...opt,cache:'no-store'});
  if(!r.ok)throw Error(await r.text());
  return r;
}
async function refresh(){
  state=await (await call('/status')).json();
  renderState(state);
}
function renderState(d){
  el('device').textContent=d.device;
  el('wifi').textContent=d.wifi==='Setup network'?t(d.wifi):d.wifi;
  el('message').textContent=message(d.message);
  el('reader').textContent=message(d.reader);
  el('tag').textContent=d.uid?d.uid+' · '+d.protocol:'—';
  el('spool').textContent=d.spool||'—';
  el('mode').textContent=d.enroll?t("Pair tags in Spoolman"):t("Queue spools for AFC");
  el('modeBtn').textContent=d.enroll?t("Return to loading mode"):t("Switch to pairing mode");
  el('debugBtn').textContent=d.verbose?t("Disable verbose logging"):t("Enable verbose logging");
  el('logs').textContent=d.logs.map(line=>line.replace(/^(\d+ s  )(.*)$/,(_,stamp,entry)=>stamp+message(entry))).join('\n');
}
function error(e){setFeedback('Connection or action failed. • '+e.message);}
async function task(fn){
  if(busy)return; busy=true;
  document.querySelectorAll('button').forEach(b=>b.disabled=true);
  try{setFeedback('');await fn();}catch(e){error(e);}
  finally{busy=false;document.querySelectorAll('button').forEach(b=>b.disabled=false);}
}
document.querySelectorAll('[data-action]').forEach(b=>b.onclick=()=>task(async()=>{
  await call('/action',{do:b.dataset.action});await refresh();
}));
el('form').onsubmit=e=>{e.preventDefault();task(async()=>{
  setFeedback(await (await call('/config',new FormData(e.target))).text());
  el('form').reset(); setTimeout(()=>location.reload(),8500);
});};
task(async()=>{const d=await (await call('/config')).json();
  for(const id of ['ssid','spoolUrl','moonUrl'])el(id).value=d[id];
  if(!d.ssid)el('settings').open=true;await refresh();
});
async function poll(){if(!busy){try{await refresh();}catch(e){error(e);}}setTimeout(poll,2500);}
setTimeout(poll,2500);
</script></html>)HTML";
