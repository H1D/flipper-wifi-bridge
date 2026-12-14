#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
json=firmware/.pio/libdeps/esp32c3_oled/ArduinoJson/src
test -f "$json/ArduinoJson.h" || { echo "Run pio run -d firmware first"; exit 1; }
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir -p "$d/driver" "$d/soc"
for h in Arduino ArduinoOTA Preferences WiFi HTTPClient WiFiClientSecure soc/rtc_cntl_reg driver/uart_wakeup esp_sleep; do
    touch "$d/$h.h"
done
c++ -std=c++17 -Wall -Wextra -Werror -I"$d" -I"$json" tests/bridge.cpp -o "$d/bridge"
"$d/bridge"
