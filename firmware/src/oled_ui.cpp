#include "oled_ui.h"

#include <U8g2lib.h>
#include <Wire.h>

namespace {
constexpr uint32_t kDimTimeoutMs = 60000;
constexpr uint8_t kContrastBright = 220;
constexpr uint8_t kContrastDim = 8;

// ESP32-C3 0.42" OLED (72x40 physical glass inside 128x64 SSD1306 controller).
// U8G2_SSD1306_72X40_ER handles the hardware column/row offset automatically.
U8G2_SSD1306_72X40_ER_F_HW_I2C g_u8g2(U8G2_R0, U8X8_PIN_NONE);

void drawTruncated(int x, int y, const String& text, int maxPx) {
    if (text.isEmpty()) return;
    if (g_u8g2.getStrWidth(text.c_str()) <= maxPx) {
        g_u8g2.drawStr(x, y, text.c_str());
        return;
    }
    String s = text;
    while (s.length() > 1 && g_u8g2.getStrWidth(s.c_str()) > maxPx) {
        s.remove(s.length() - 1);
    }
    g_u8g2.drawStr(x, y, s.c_str());
}
} // namespace

void OledUi::begin(uint8_t sdaPin, uint8_t sclPin) {
    Wire.begin(sdaPin, sclPin);
    Wire.setClock(400000);
    g_u8g2.begin();
    g_u8g2.setContrast(kContrastBright);
    initialized_ = true;
    dimmed_ = false;
    lastActivityMs_ = millis();
}

void OledUi::wakeDisplay() {
    lastActivityMs_ = millis();
    if (dimmed_ && initialized_) {
        g_u8g2.setContrast(kContrastBright);
        dimmed_ = false;
    }
}

void OledUi::tick() {
    if (!initialized_ || dimmed_) return;
    if (millis() - lastActivityMs_ >= kDimTimeoutMs) {
        g_u8g2.setContrast(kContrastDim);
        dimmed_ = true;
    }
}

void OledUi::showSplash(const char* fwVersion) {
    if (!initialized_) return;
    wakeDisplay();
    g_u8g2.clearBuffer();
    g_u8g2.setFont(u8g2_font_6x10_tf);
    g_u8g2.drawStr(0, 12, "FZ-WiFi");
    g_u8g2.setFont(u8g2_font_5x7_tf);
    String ver = String("v") + fwVersion;
    g_u8g2.drawStr(0, 24, ver.c_str());
    g_u8g2.drawStr(0, 36, "UART 115200");
    g_u8g2.sendBuffer();
}

void OledUi::showTestPattern() {
    if (!initialized_) return;
    wakeDisplay();
    g_u8g2.clearBuffer();
    g_u8g2.drawFrame(0, 0, 72, 40);
    g_u8g2.setFont(u8g2_font_5x7_tf);
    g_u8g2.drawStr(6, 16, "72x40 OLED");
    g_u8g2.drawStr(6, 28, "Border OK");
    g_u8g2.sendBuffer();
}

void OledUi::update(const OledStatus& status, bool wake) {
    if (!initialized_) return;
    if (wake) wakeDisplay();

    g_u8g2.clearBuffer();

    // Line 1 (y=0..9): Inverted Wi-Fi status bar
    g_u8g2.setDrawColor(1);
    g_u8g2.drawBox(0, 0, 72, 9);
    g_u8g2.setDrawColor(0);
    g_u8g2.setFont(u8g2_font_5x7_tf);

    String header;
    if (status.wifiState == "up") {
        header = "WiFi " + String(status.rssi) + "dB";
    } else if (status.wifiState == "connecting") {
        header = "WiFi ...";
    } else if (status.ssid.isEmpty()) {
        header = "NO CRED";
    } else {
        header = "NO WIFI";
    }
    if (status.busy) {
        header = "* " + header;
    }
    drawTruncated(1, 7, header, 70);
    g_u8g2.setDrawColor(1);

    // Line 2 (y=18): IP address or SSID hint
    String line2;
    if (status.wifiState == "up" && !status.ip.isEmpty()) {
        line2 = status.ip;
    } else if (!status.ssid.isEmpty()) {
        line2 = status.ssid;
    } else {
        line2 = "USB: wifi set";
    }
    g_u8g2.setFont(u8g2_font_5x7_tf);
    if (g_u8g2.getStrWidth(line2.c_str()) > 72) {
        g_u8g2.setFont(u8g2_font_4x6_tf);
    }
    drawTruncated(0, 18, line2, 72);

    // Line 3 (y=28): Last HTTP request
    g_u8g2.setFont(u8g2_font_5x7_tf);
    String line3 = status.lastReq.isEmpty() ? "Ready UART0" : status.lastReq;
    if (g_u8g2.getStrWidth(line3.c_str()) > 72) {
        g_u8g2.setFont(u8g2_font_4x6_tf);
    }
    drawTruncated(0, 28, line3, 72);

    // Line 4 (y=38): Last HTTP result / latency
    g_u8g2.setFont(u8g2_font_5x7_tf);
    String line4 = status.busy ? "BUSY..." : (status.lastRes.isEmpty() ? "Idle" : status.lastRes);
    if (g_u8g2.getStrWidth(line4.c_str()) > 72) {
        g_u8g2.setFont(u8g2_font_4x6_tf);
    }
    drawTruncated(0, 38, line4, 72);

    g_u8g2.sendBuffer();
}

void OledUi::powerSave(bool off) {
    if (!initialized_) return;
    g_u8g2.setPowerSave(off ? 1 : 0);
    if (!off) wakeDisplay();
}
