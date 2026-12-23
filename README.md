# Flipper Wi-Fi Bridge

A four-wire ESP32-C3 module for Flipper Zero. The OLED shows the connection state, IP address and last HTTP result. The bridge remembers up to 16 Wi-Fi networks and can wake on UART activity.

![Gold Wi-Fi module mounted on a Flipper Zero with the OLED visible](enclosure/view/hero.png)

[Illustrated BOM](#bill-of-materials) · [Wiring](#wiring-and-cut-list) · [Print orientation and 3MF](enclosure/step/) · [Assembly](enclosure/README.md#assembly) · [ESP32-C3 firmware](https://github.com/H1D/flipper-wifi-bridge/releases/latest) · [Flipper client library](flipper_lib/)

## Bill of materials

For one bridge on a bare Flipper Zero. [Printable BOM and wiring diagram · A4 PDF](enclosure/Flipper-WiFi-Bridge-BOM.pdf)

| Part | Qty | What to use |
|:---|:---:|:---|
| <img src="enclosure/view/bom/board.png" width="172" alt="Board with USB-C on the left and two buttons on the right"> | 1 | **ESP32-C3 with 0.42″ OLED** · 25 × 20.5 mm PCB, two rows of eight unpopulated holes on 2.54 mm pitch. Look for the ceramic antenna **between two buttons** opposite USB-C. The 72 × 40 SSD1306 uses SDA 5 and SCL 6. |
| <img src="enclosure/view/bom/header.png" width="172" alt="Six straight posts with two solder tails trimmed flush"> | 1 | **Straight 1×6 male header** · 2.54 mm pitch, 0.64 mm square pins, 6 mm mating length. Cut a longer strip to six positions. The picture shows the trimmed solder side. |
| <img src="enclosure/view/bom/wire.png" width="172" alt="Four insulated leads in the shape of the wire routes"> | 4 leads | **26 AWG stranded silicone wire** · Allow 21 cm total for the suggested blanks below. The model uses 2.0 mm outside diameter in a 2.16 mm space. Measure over the insulation. |
| <img src="enclosure/view/bom/sleeve.png" width="172" alt="Upper sleeve with OLED window"> | 1 | **[Sleeve](enclosure/print/sleeve.stl)** · Printed top with OLED opening, rails and header restraint. |
| <img src="enclosure/view/bom/tray.png" width="172" alt="Sliding tray with six pin holes and a transverse bore"> | 1 | **[Tray](enclosure/print/tray.stl)** · The [rear tab](enclosure/view/finger.png) engages the existing screw recess. Choose the [plain tray](enclosure/print/tray-plain.stl) for a pull-off fit. Print one tray only. |
| <img src="enclosure/view/bom/key.png" width="172" alt="Straight piece of filament"> | 1 | **Locking pin** · Cut **23.6 mm** of straight **Ø1.75 mm** filament. [Insert it from the back](enclosure/view/insert.png) once the tray is fully seated. |

The enclosure has [three parts](enclosure/view/parts.png). For matching layer lines across the joint, use the [aligned 3MF](enclosure/step/). The [original P2S project](enclosure/print/Flipper-WiFi-Bridge-P2S.3mf) prints the sleeve and tray together in one colour using **11.98 g of matte white PLA** including supports and brim. If you already have the sleeve with the 45° scarf joint, use the [tray-only project](enclosure/print/Flipper-Tray-P2S.3mf). Cut the pin directly from the spool. Have solder, a soldering iron, cutters and a USB-C data cable on hand.

## Wiring and cut list

![Top view of the four wire routes in the tray with the PCB removed](enclosure/view/wires.png)

| Lead | Flipper GPIO | ESP32-C3 | CAD route | Suggested blank |
|:---|:---|:---|---:|---:|
| Red | 9 · 3V3 | 3V3 | 29.2 mm | 40 mm |
| Black | 11 · GND | GND | 53.2 mm | 70 mm |
| Blue | 13 · TX | GPIO20 · RX | 37.5 mm | 50 mm |
| Green | 14 · RX | GPIO21 · TX | 37.5 mm | 50 mm |

The route lengths follow the wire centre lines in CAD. Start with the longer blanks, dry-fit them in one layer, then trim for stripping and soldering. Route the black lead around the rear of the board. Leave all six mating pins intact. On the solder side, trim pins 10 and 12 flush and leave 1.8 mm tails on the four wired pins.

![Loaded tray entering the sleeve from the left, header first](enclosure/view/slide.png)

Flash the board before closing the case. USB-C and the buttons are enclosed. The renders show a simplified board, sample OLED data and wire routes without solder joints. Check pad labels on the actual board. See the [assembly guide](enclosure/README.md#assembly) for the fit checks and release procedure.

## Build and test

Use PlatformIO Core with Python 3.12. The firmware pins the pioarduino platform and libraries.

```sh
pio run -d firmware
tests/run.sh
```

The host test runs the command handlers and ArduinoJson with simulated time, radio, UART and storage. It needs a C++17 compiler and the ArduinoJson headers from the build. The application image is `firmware/.pio/build/esp32c3_oled/firmware.bin`. For USB installation on a detached module, use `pio run -d firmware -t upload --upload-port PORT` with its actual USB port. Open the serial monitor at 115200 baud. Upgrade without erasing NVS to keep your saved network.

## Networks and sleep

Use the USB serial console or the same commands as JSON over Flipper UART. Substitute your own SSIDs and passphrases locally.

```text
wifi add "Home" "example-password"
wifi add "Travel" "another-example"
wifi list
wifi status
wifi set "Travel" "updated-example"
wifi remove "Home"
autosleep 300
sleep
wake
```

- Store up to 16 SSIDs in insertion order. Adding the same SSID updates its password. The first entry starts connecting immediately unless manually paused. Further additions leave the active connection alone unless its password changed. Use `wifi set` to select immediately. Boot starts with the first saved entry. Allow 15 seconds per attempt. A dropped connection moves to the next saved network. After the last entry the list starts again.
- `wifi clear` removes all stored profiles. Listing returns names only. NVS is local storage, with no encryption configured by this project.
- After 300 seconds without serial activity the bridge stops Wi-Fi and OTA, blanks the OLED, switches off the LED and uses ESP32-C3 Light-sleep. Pings count as activity. Automatic retries do not reset the timer. `autosleep` shows the current timeout. Set 1–86400 seconds, or 0 to disable the idle timer. Manual sleep still works. A short timeout can interrupt a network cycle.
- UART activity wakes the module. After each 5-second sleep the CPU allows up to 300 ms for USB attachment without starting Wi-Fi. With a USB host attached the CPU stays awake so the console can receive commands. The radio and display stay off until serial activity. If UART wake setup fails the bridge uses the same fallback.
- Sleep disconnects Wi-Fi. Wait for status `up` before sending HTTP. With older Flipper clients the first ping after sleep can be lost. Rebuild the app with [fz_wifi](flipper_lib/fz_wifi.h) for automatic wake signalling. A running app that polls frequently keeps the module awake.

## Flipper UART

Use 115200 8N1 with newline-delimited JSON. Each reply echoes the numeric ID. Before sending a command, send eight carriage returns, wait 80 ms, then send a newline. This lets the sleeping receiver miss initial bytes without losing request data. The [ESP32-C3 sleep guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/sleep_modes.html) describes UART wake. The included C client handles this sequence.

```jsonl
{"id":1,"cmd":"wifi_add","ssid":"Home","pass":"example-password"}
{"id":2,"cmd":"wifi_list"}
{"id":3,"cmd":"wifi_set","ssid":"Travel","pass":"another-example","save":true,"wait_ms":8000}
{"id":4,"cmd":"wifi_status"}
{"id":5,"cmd":"http","method":"GET","url":"http://example.local/health","timeout_ms":8000}
{"id":6,"cmd":"wifi_remove","ssid":"Travel"}
{"id":7,"cmd":"autosleep","seconds":300}
{"id":8,"cmd":"sleep"}
{"id":9,"cmd":"wake"}
```

`wifi_add` acknowledges storage. `wifi_set` reports association within the wait window, with `connect_timeout` on timeout. A saved profile remains available after timeout. With `save:false` the selection is temporary. `wifi_disconnect` pauses reconnection until wake, selection or reboot. `wifi_clear` removes every profile. `ping` and `wifi_status` include firmware version, network status, number of saved profiles and idle timeout.

Copy both files in `flipper_lib/` into the FAP sources. Use `fz_wifi_set_credentials` repeatedly with saving enabled to add networks from an app. Use `fz_wifi_sleep`, `fz_wifi_wake` and `fz_wifi_status` to manage power and wait for association. HTTP replies include a separate status code even for 4xx or 5xx.

Use trusted networks only. The inherited HTTP client defaults to unverified TLS. ArduinoOTA has no password and now requires an explicit `ota start` over USB or `{"id":10,"cmd":"ota_start"}` over UART on a connected network. Sleep or a network switch stops OTA. The OTA hostname is `fz-wifi.local`. The existing UART `bootloader` command remains available.
