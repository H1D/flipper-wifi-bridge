# Flipper Wi-Fi Bridge

ESP32-C3 OLED 0.42″, UART client for Flipper Zero and the [v6 sliding enclosure](enclosure/README.md).

![The populated tray sliding into the sleeve](enclosure/view/slide.png)

The module uses the 1×6 header on pins 9–14. Connect Flipper 9 (3V3) to 3V3, 11 (GND) to GND, 13 (TX) to GPIO20 (RX), and 14 (RX) to GPIO21 (TX). The 72×40 SSD1306 uses SDA 5 and SCL 6. The firmware retains the v1.1.1 antenna setting of 8.5 dBm and selects the strongest access point for each SSID.

## Build and test

Use PlatformIO Core with Python 3.12. The firmware pins the pioarduino platform and libraries.

```sh
pio run -d firmware
tests/run.sh
```

The host test runs the command handlers and ArduinoJson with simulated time, radio, UART and storage. It needs a C++17 compiler and the ArduinoJson headers from the build. The application image is `firmware/.pio/build/esp32c3_oled/firmware.bin`. For USB installation on a detached module, use `pio run -d firmware -t upload --upload-port PORT` with its actual USB port. Open the serial monitor at 115200 baud. Upgrade without erasing NVS to import the saved v1.1.1 network.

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
