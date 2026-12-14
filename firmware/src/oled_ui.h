#pragma once

#include <Arduino.h>

struct OledStatus {
    String wifiState;   // "UP", "CONN", "DOWN"
    String ssid;
    String ip;
    int rssi = 0;
    String lastReq;     // e.g. "POST /spools"
    String lastRes;     // e.g. "201 OK 85ms"
    bool busy = false;
};

class OledUi {
public:
    void begin(uint8_t sdaPin, uint8_t sclPin);
    void update(const OledStatus& status, bool wake = true);
    void tick(); // handles auto-dim on idle
    void powerSave(bool off);
    void showSplash(const char* fwVersion);
    void showTestPattern();

private:
    void wakeDisplay();
    uint32_t lastActivityMs_ = 0;
    bool dimmed_ = false;
    bool initialized_ = false;
};
