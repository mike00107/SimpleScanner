# SimpleScanner

Scan a filament spool, wait for the ESP32 to confirm and insert the filament into a free BoxTurtle lane. SimpleScanner reads the tag UID with a PN5180, asks Spoolman for the physical spool ID and sends `SET_NEXT_SPOOL_ID` to AFC through Moonraker. AFC assigns the spool to the next lane you load. Your existing Moonraker–Spoolman integration tracks usage when that spool feeds the toolhead.

The scanner runs on the ESP32 over Wi-Fi. USB supplies power and provides a serial console. Spoolman owns the inventory and tag associations. The web interface starts in English and offers **Nederlands** in the language selector. The browser remembers the choice, including the language used to display past log entries.

## Hardware and software

- Classic Freenove ESP32-WROOM-32 development board with at least 4 MB flash, a PN5180 SPI reader and a USB data cable.
- ISO 15693 tags with an 8-byte UID or ISO 14443A tags with a 4- or 7-byte UID.
- Spoolman 0.27.0 or later with native tag scanning, Moonraker with the `[spoolman]` integration and AFC with the `SET_NEXT_SPOOL_ID` command. [Spoolman tag scanners](https://github.com/Donkie/Spoolman/wiki/Tag-scanners) · [AFC spool commands](https://dev.afcproject.dev/klipper/internal/spool.html)

| PN5180 | ESP32 GPIO |
| --- | ---: |
| NSS / SS | 14 |
| BUSY | 33 |
| RST | 13 |
| SCK | 25 |
| MISO | 26 |
| MOSI | 27 |

These are the standard WROOM SpoolSense signal pins. Check your module's power requirements, common ground and existing wiring. For other wiring, edit the pin constants in `src/main.cpp` before building. GPIO 2 drives an optional active-high status LED.

## Build and flash

Download the [combined ESP32-WROOM firmware](https://github.com/mike00107/SimpleScanner/raw/refs/heads/main/firmware/SimpleScanner-ESP32-WROOM.bin). In Chrome or Edge, connect your board to the [Espressif Web Flasher](https://espressif.github.io/esptool-js/), select the binary, set **Flash Address** to **0x0**, then select **Program**. This full-image installation also overwrites saved ESP32 settings. Continue with **First connection** below.

To build from source instead, use PlatformIO. The **Build ESP32 firmware** workflow also packages a combined image as a downloadable artifact on successful runs.

1. Connect the ESP32 over USB and close any application using its serial port. Uploading replaces the scanner firmware.
2. Open the repository in PlatformIO and choose **Upload**, or run the commands below from the repository root.
3. Optionally open the serial monitor at 115200 baud and press **EN/RESET** to see the device name and connection diagnostics.

```sh
pio run -e freenove
pio run -e freenove -t upload
pio device monitor -b 115200
```

## First connection

1. Join the open **spoelscanner-xxxxxx** Wi-Fi network and open **http://192.168.4.1**. The setup network and the web interface do not require a password.
2. Under **Wi-Fi and server settings**, enter your 2.4 GHz network and the LAN base URLs for Spoolman and Moonraker, for example `http://printer.local:7912` and `http://printer.local:7125`. Supply a Moonraker API key if your server requires one. Use the server's LAN IP if its hostname does not resolve.
3. Select **Save and restart** and reconnect to your normal network. Open the scanner's `.local` hostname or the IP from your router or the serial console. The scanner switches off its setup network as soon as it connects to your Wi-Fi. After about 20 seconds offline it opens the setup network again. On a fresh installation it opens immediately.
4. Choose **Test reader** and **Test servers**. The first reads the PN5180 product version. The second reports Spoolman and Moonraker connectivity and Klipper's state.

Use the scanner on a trusted LAN. Its web UI and server connections use HTTP. The ESP32 stores Wi-Fi credentials and the optional Moonraker API key in its preferences. An empty password or API-key field preserves the stored value. Anyone who can reach the interface can change its settings and queue spools.

## Pair and load

1. Disable any previous SpoolSense lane automation before the first loading test. In the scanner UI, select **Switch to pairing mode**.
2. In Spoolman open the **physical spool**, choose **Add tag**, scan the tag and confirm. If multiple readers are present, use **Settings → Tag Scanning → Pair by tapping** in Spoolman first. Pairing mode forwards scans to Spoolman without changing AFC's pending spool.
3. Remove the tag for at least two seconds and return to **loading mode**. Scan again. Wait for **Spool … queued** or a steady LED for 1.6 seconds, then insert the filament into the desired empty lane. Scan and load one spool at a time. A second confirmed scan replaces the pending ID.
4. Verify the spool ID in the AFC lane display. Load that lane to the toolhead and check the active spool. After a short print, check that usage was recorded against that spool in Spoolman.

## Troubleshooting

The active-high LED on GPIO 2 reports the following signals. The same legend is available in the web interface under **LED signals**.

| Signal | Meaning |
| --- | --- |
| Brief pulse every 1.6 seconds | The reader is online and searching for a tag. |
| Fast blinking | Tag detected. The scanner is processing the scan. |
| Steady light for 1.6 seconds | AFC accepted the spool ID. Load the lane now. |
| Two long flashes | Spoolman received a scan in pairing mode. Confirm the association in Spoolman. |
| Two groups of three short flashes | Scan failed or the tag has no physical spool in loading mode. Check the log before loading. |
| Slow blinking, half a second on and off | The scanner is offline or waiting for Wi-Fi setup. |
| Three short flashes repeating every 1.8 seconds | PN5180 initialization failed. Check wiring and run **Test reader**. |

| Observation | Action |
| --- | --- |
| Reader test fails | Check power, common ground and all six signal pins, then run **Test reader** again. |
| A UID appears without a spool ID | Pair the tag with the physical spool. A filament-only association or an old custom UID field may require pairing again. |
| Server request fails | Enable verbose logging and repeat the scan. The log shows the endpoint and HTTP status. Check the addresses, Moonraker key and server versions. |
| AFC confirmation is missing | Wait before loading. Restore connectivity, choose **Clear pending spool**, remove the tag and scan again. |
| A spool is queued but the lane is empty | Check the AFC console, remaining spool weight and the order in which you scanned and inserted the filament. |

The web log holds the latest 30 events in RAM. The serial console includes driver diagnostics in English. Loading mode and normal logging resume after reboot. The UI confirms the command accepted by Moonraker. AFC reports the actual lane assignment.

## Licensing

See the repository's [GPL-3.0 license](LICENSE). The bundled PN5180 driver carries its [LGPL license](lib/PN5180/LICENSE), and the SPI helper headers carry an [Apache-2.0 license](include/LICENSE). The driver includes changes from [SpoolSense](https://github.com/SpoolSense/spoolsense_scanner/tree/9af5e76c50ce5f3bcaf3c67c810764896734c343/lib/PN5180) and additional UID response validation.
