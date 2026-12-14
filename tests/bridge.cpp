#include <cstdarg>
#include "device.h"
#include "../firmware/src/main.cpp"

bool screenOff = false;
void OledUi::begin(uint8_t, uint8_t) {}
void OledUi::update(const OledStatus &, bool) {}
void OledUi::tick() {}
void OledUi::showSplash(const char *) {}
void OledUi::showTestPattern() {}
void OledUi::powerSave(bool off) { screenOff = off; }

JsonDocument send(const char *line, bool ok = true) {
    FlipperUart.in = String("\r\r\r\r\n") + line + "\n";
    FlipperUart.out = "";
    loop();
    if (FlipperUart.out.empty())
        loop();
    JsonDocument result;
    assert(!deserializeJson(result, FlipperUart.out));
    assert(result["ok"].is<bool>() && result["ok"].as<bool>() == ok);
    assert(FlipperUart.out.find("private-") == String::npos);
    return result;
}

int main() {
    g_prefs.db = {{"ssid", "A"}, {"pass", "private-a"}};
    setup();
    assert(g_profiles.count == 1 && g_ssid == "A" && !g_prefs.isKey("pass"));
    send(R"({"cmd":"wifi_add","ssid":"B","pass":"private-b"})");
    send(R"({"cmd":"wifi_add","ssid":"C","pass":"private-c"})");
    send(R"({"cmd":"wifi_add","ssid":"B","pass":"private-new"})");
    assert(send(R"({"cmd":"wifi_list"})")["networks"].size() == 3);
    g_profiles = {};
    loadNvs();
    assert(g_profiles.count == 3 && !strcmp(g_profiles.entries[1].pass, "private-new"));
    for (int i = 0; i < 3; i++) {
        delay(15000);
        loop();
    }
    assert((WiFi.attempts == std::vector<std::string>{"A", "B", "C", "A"}));
    WiFi.link = WL_CONNECTED;
    loop();
    delay(31000);
    loop();
    assert(WiFi.attempts.size() == 4);
    WiFi.link = WL_CONNECTION_LOST;
    loop();
    assert(g_ssid == "B");
    send(R"({"cmd":"wifi_remove","ssid":"B"})");
    assert(g_ssid == "C" && g_profiles.count == 2);
    g_prefs.writable = false;
    send(R"({"cmd":"wifi_clear"})", false);
    assert(g_profiles.count == 2);
    g_prefs.writable = true;
    send(R"({"cmd":"wifi_set","ssid":"T","save":false,"wait_ms":0})", false);
    assert(g_ssid == "T" && g_profiles.find("T") == -1);
    delay(15000);
    loop();
    assert(g_ssid == "A");
    send(R"({"cmd":"wifi_disconnect"})");
    auto attempts = WiFi.attempts.size();
    send(R"({"cmd":"wifi_add","ssid":"D"})");
    assert(g_profiles.find("D") >= 0 && WiFi.attempts.size() == attempts);
    delay(60000);
    loop();
    assert(g_paused && WiFi.getMode() == WIFI_OFF);
    send(R"({"cmd":"wake"})");
    assert(!g_paused && g_ssid == "A");
    clockMs = UINT32_MAX - 400;
    send(R"({"cmd":"autosleep","seconds":2})");
    delay(1500);
    loop();
    assert(!g_sleeping);
    g_status.busy = true;
    delay(501);
    loop();
    assert(!g_sleeping);
    g_status.busy = false;
    loop();
    assert(screenOff && g_sleeping && WiFi.getMode() == WIFI_OFF);
    loop();
    assert(g_sleeping && naps == 1);
    assert(millis() - wokeAt >= 250);
    wakeCauses |= 1U << ESP_SLEEP_WAKEUP_UART;
    loop();
    assert(!g_sleeping && !screenOff && WiFi.getMode() == WIFI_STA);
    assert(send(R"({"id":29,"cmd":"ping"})")["id"] == 29);
    send(R"({"cmd":"sleep"})");
    assert(g_sleeping && screenOff);
    wakeCauses = 1U << ESP_SLEEP_WAKEUP_TIMER;
    Serial.attaching = true;
    loop();
    assert(Serial.usb && screenOff && WiFi.getMode() == WIFI_OFF);
    delay(20);
    assert(!Serial.isPlugged());
    while (millis() - wokeAt < 245) {
        loop();
        assert(naps == 3 && screenOff);
    }
    loop();
    assert(Serial.usb && naps == 3);
    Serial.attaching = Serial.usb = false;
    delay(200);
    loop();
    assert(naps == 3);
    delay(60);
    loop();
    assert(naps == 4 && screenOff && WiFi.getMode() == WIFI_OFF);
    Serial.usb = true;
    Serial.in = "wake\nautosleep 0\nwifi add \"Two Words\" \"private-secret\"\nwifi list\n";
    loop();
    loop();
    assert(Serial.out.find("Two Words") != String::npos && Serial.out.find("private-") == String::npos);
    delay(900000);
    loop();
    assert(!g_sleeping);
    send(R"({"cmd":"autosleep","seconds":-1})", false);
    send(R"({"cmd":"wifi_clear"})");
    loadNvs();
    assert(!g_profiles.count && !g_idleSeconds);
    for (int i = 0; i < 16; ++i)
        assert(!setNetwork(String(i), "private-test", true, false));
    assert(send(R"({"cmd":"wifi_add","ssid":"extra"})", false)["error"] == "profiles_full");
    assert(g_profiles.count == 16 && g_ssid == "0");
    puts("PASS migration, profile rotation, retention, serial protocol, idle, sleep and wake");
}
