#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <soc/rtc_cntl_reg.h>

#include "oled_ui.h"
#include "profiles.h"
#include <driver/uart_wakeup.h>
#include <esp_sleep.h>

#ifndef UART_FLIPPER_RX
#define UART_FLIPPER_RX 20
#endif
#ifndef UART_FLIPPER_TX
#define UART_FLIPPER_TX 21
#endif
#ifndef UART_FLIPPER_BAUD
#define UART_FLIPPER_BAUD 115200
#endif
#ifndef OLED_SDA
#define OLED_SDA 5
#endif
#ifndef OLED_SCL
#define OLED_SCL 6
#endif
#ifndef LED_PIN
#define LED_PIN 8
#endif
#ifndef LED_ACTIVE_LOW
#define LED_ACTIVE_LOW 1
#endif

namespace {

constexpr const char* kFwVersion = "1.2.0";
constexpr const char* kNvsNamespace = "fz_wifi";
constexpr int kDefaultTxPowerDbm = 8; // ESP32-C3 SuperMini/0.42" OLED ceramic antenna works best at 8.5 dBm
constexpr size_t kMaxLineLen = 4096;
constexpr size_t kDefaultMaxBody = 1536;
constexpr size_t kHardMaxBody = 3072;
constexpr uint32_t kDefaultHttpTimeoutMs = 8000;
constexpr uint32_t kReconnectIntervalMs = 15000;
constexpr uint32_t kOledRefreshMs = 2000;

HardwareSerial FlipperUart(0);
Preferences g_prefs;
OledUi g_oled;
OledStatus g_status;

Profiles g_profiles;
uint32_t g_idleSeconds = 300;
uint32_t g_activityMs = 0;
bool g_sleeping = false;
bool g_usbSeen = false;
uint32_t g_usbSeenMs = 0;
bool g_paused = false;
bool g_wakeReady = false;
String g_ssid;
String g_pass;
int g_txPowerDbm = kDefaultTxPowerDbm;
bool g_wifiConnecting = false;
bool g_otaStarted = false;
uint8_t g_lastDiscReason = 0;
uint32_t g_lastReconnectMs = 0;
uint32_t g_lastOledRefreshMs = 0;
wl_status_t g_lastWlStatus = WL_IDLE_STATUS;

String g_uartLine;
String g_usbLine;

void setLed(bool on) {
#if LED_ACTIVE_LOW
    digitalWrite(LED_PIN, on ? LOW : HIGH);
#else
    digitalWrite(LED_PIN, on ? HIGH : LOW);
#endif
}

wifi_power_t dbmToWifiPower(int dbm) {
    if (dbm <= 8) return WIFI_POWER_8_5dBm;
    if (dbm <= 11) return WIFI_POWER_11dBm;
    if (dbm <= 15) return WIFI_POWER_15dBm;
    return WIFI_POWER_19_5dBm;
}

const char* wifiStateStr() {
    if (WiFi.status() == WL_CONNECTED) return "up";
    if (g_wifiConnecting && !g_ssid.isEmpty()) return "connecting";
    return "down";
}

void syncOledStatus(bool wake) {
    g_status.wifiState = wifiStateStr();
    g_status.ssid = g_ssid;
    if (WiFi.status() == WL_CONNECTED) {
        g_status.ip = WiFi.localIP().toString();
        g_status.rssi = WiFi.RSSI();
    } else {
        g_status.ip = "";
        g_status.rssi = 0;
    }
    g_oled.update(g_status, wake);
}

String shortPathFromUrl(const String& url) {
    int scheme = url.indexOf("://");
    int pathStart = (scheme >= 0) ? url.indexOf('/', scheme + 3) : url.indexOf('/');
    if (pathStart < 0) return "/";
    String path = url.substring(pathStart);
    int q = path.indexOf('?');
    if (q >= 0) path = path.substring(0, q);
    // Keep the tail segment if long, e.g. /api/v1/inventory/spools -> /spools
    if (path.length() > 10) {
        int lastSlash = path.lastIndexOf('/');
        if (lastSlash > 0) {
            path = path.substring(lastSlash);
        }
    }
    return path;
}

// Replace the entire list in one NVS commit. Never fall back to a deleted legacy
// network after clearing the list, even if a reset interrupts legacy cleanup.
bool storeProfiles(const Profiles& next) {
    if (!g_prefs.begin(kNvsNamespace, false)) return false;
    bool ok = g_prefs.putBytes("profiles_v1", &next, sizeof(next)) == sizeof(next);
    if (ok) {
        g_profiles = next;
        if (g_prefs.isKey("ssid")) g_prefs.remove("ssid");
        if (g_prefs.isKey("pass")) g_prefs.remove("pass");
    }
    g_prefs.end();
    return ok;
}

void loadNvs() {
    if (!g_prefs.begin(kNvsNamespace, true)) return;
    g_txPowerDbm = g_prefs.getInt("txpwr", kDefaultTxPowerDbm);
    g_idleSeconds = g_prefs.getUInt("idle_s", 300);
    if (g_prefs.isKey("profiles_v1")) {
        if (g_prefs.getBytesLength("profiles_v1") != sizeof(g_profiles) ||
            g_prefs.getBytes("profiles_v1", &g_profiles, sizeof(g_profiles)) != sizeof(g_profiles) ||
            !g_profiles.valid()) {
            g_profiles = {};
            Serial.println("Invalid profile storage");
        }
        g_prefs.end();
        return;
    }
    String ssid = g_prefs.getString("ssid", "");
    String pass = g_prefs.getString("pass", "");
    g_prefs.end();
    if (!ssid.isEmpty() && !g_profiles.put(ssid.c_str(), pass.c_str())) storeProfiles(g_profiles);
}

void saveNvsTxPower(int dbm) {
    g_prefs.begin(kNvsNamespace, false);
    g_prefs.putInt("txpwr", dbm);
    g_prefs.end();
}

void enterDownloadBootloader() {
    delay(80);
    REG_WRITE(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT);
    esp_restart();
}

void startOtaOnce() {
    if (g_otaStarted) return;
    ArduinoOTA.setHostname("fz-wifi");
    ArduinoOTA.onStart([]() {
        g_status.lastReq = "OTA UPDATE";
        g_status.lastRes = "FLASHING";
        g_status.busy = true;
        syncOledStatus(true);
    });
    ArduinoOTA.onEnd([]() {
        g_activityMs = millis();
        g_status.lastRes = "OTA DONE";
        g_status.busy = false;
        syncOledStatus(true);
    });
    ArduinoOTA.onError([](ota_error_t err) {
        g_activityMs = millis();
        g_status.lastRes = "OTA ERR " + String((int)err);
        g_status.busy = false;
        syncOledStatus(true);
    });
    ArduinoOTA.begin();
    g_otaStarted = true;
}

void stopOta() {
    if (g_otaStarted) ArduinoOTA.end();
    g_otaStarted = false;
}

void connectTo(const String& ssid, const String& pass) {
    stopOta();
    if (WiFi.getMode() != WIFI_OFF) WiFi.disconnect(false, false, 500);
    g_ssid = ssid;
    g_pass = pass;
    g_paused = false;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);
    WiFi.setAutoReconnect(false);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    WiFi.begin(g_ssid.c_str(), g_pass.c_str());
    WiFi.setTxPower(dbmToWifiPower(g_txPowerDbm));
    g_wifiConnecting = true;
    g_lastReconnectMs = millis();
    syncOledStatus(true);
}

void connectIndex(unsigned index) {
    const auto& p = g_profiles.entries[index % g_profiles.count];
    connectTo(p.ssid, p.pass);
}

void resumeWifi() {
    if (!g_paused) return;
    g_paused = false;
    if (g_profiles.count) connectIndex(0);
}

void stopWifi() {
    stopOta();
    g_wifiConnecting = false;
    WiFi.mode(WIFI_OFF);
    g_ssid = "";
    g_pass = "";
    syncOledStatus(true);
}

const char* setNetwork(const String& ssid, const String& pass, bool save, bool select) {
    if (ssid.isEmpty() || ssid.length() > 32 || pass.length() > 64 ||
        ssid.length() != strlen(ssid.c_str()) || pass.length() != strlen(pass.c_str()))
        return "invalid_credentials";
    if (save) {
        Profiles next = g_profiles;
        if (auto err = next.put(ssid.c_str(), pass.c_str())) return err;
        if (memcmp(&next, &g_profiles, sizeof(next)) && !storeProfiles(next)) return "nvs_write";
    }
    bool changed = ssid != g_ssid || pass != g_pass;
    if ((select && (changed || WiFi.status() != WL_CONNECTED)) ||
        (!g_paused && g_ssid.isEmpty()) || (ssid == g_ssid && changed)) connectTo(ssid, pass);
    return nullptr;
}

const char* forgetNetwork(const String& ssid, bool all) {
    Profiles next = g_profiles;
    int index = next.find(ssid.c_str());
    if (all) next = {};
    else if (!next.remove(ssid.c_str())) return "not_found";
    if (!storeProfiles(next)) return "nvs_write";
    if (all || ssid == g_ssid) {
        if (!next.count) stopWifi();
        else connectIndex(index);
    }
    return nullptr;
}

bool setIdle(uint32_t seconds) {
    if (seconds > 86400 || !g_prefs.begin(kNvsNamespace, false)) return false;
    bool ok = g_prefs.putUInt("idle_s", seconds) == sizeof(seconds);
    g_prefs.end();
    if (ok) g_idleSeconds = seconds;
    return ok;
}

void enterSleep() {
    stopOta();
    g_wifiConnecting = false;
    WiFi.mode(WIFI_OFF);
    setLed(false);
    g_oled.powerSave(true);
    g_uartLine = "";
    g_usbLine = "";
    g_usbSeen = false;
    g_sleeping = true;
}

void wakeUp() {
    g_activityMs = millis();
    if (!g_sleeping) return;
    g_sleeping = false;
    g_oled.powerSave(false);
    if (!g_paused && !g_ssid.isEmpty()) connectTo(g_ssid, g_pass);
    else syncOledStatus(true);
}

// Bus resets temporarily suppress USB start-of-frame packets during enumeration.
bool usbHostPresent() {
    if (Serial.isPlugged()) {
        g_usbSeenMs = millis();
        g_usbSeen = true;
    } else if (millis() - g_usbSeenMs >= 250) {
        g_usbSeen = false;
    }
    return g_usbSeen;
}

void sleepTick() {
    if (FlipperUart.available() || Serial.available()) {
        wakeUp();
        return;
    }
    // A USB host needs CDC to stay enumerated. The radio and screen stay off.
    if (!g_wakeReady || usbHostPresent()) {
        delay(20);
        return;
    }
    // Timer only checks USB attachment. It must not restart Wi-Fi.
    if (esp_light_sleep_start() != ESP_OK) {
        delay(20);
        return;
    }
    if (esp_sleep_get_wakeup_causes() & (1U << ESP_SLEEP_WAKEUP_UART)) {
        wakeUp();
        return;
    }
    // Allow USB attach, reset and the first start-of-frame after the PHY restarts.
    for (unsigned i = 0; i < 30; ++i) {
        if (FlipperUart.available() || Serial.available()) {
            wakeUp();
            return;
        }
        if (usbHostPresent()) return;
        delay(10);
    }
}

void sendJsonReply(const JsonDocument& doc) {
    String out;
    serializeJson(doc, out);
    FlipperUart.print(out);
    FlipperUart.print('\n');
    FlipperUart.flush();
}

void fillWifiFields(JsonDocument& doc) {
    doc["idle_s"] = g_idleSeconds;
    doc["saved"] = g_profiles.count;
    doc["fw"] = kFwVersion;
    doc["wifi"] = wifiStateStr();
    doc["ssid"] = g_ssid;
    if (WiFi.status() == WL_CONNECTED) {
        doc["ip"] = WiFi.localIP().toString();
        doc["rssi"] = WiFi.RSSI();
    } else {
        doc["ip"] = "";
        doc["rssi"] = 0;
    }
    doc["wl"] = (int)WiFi.status();
    doc["disc"] = (int)g_lastDiscReason;
    doc["tx_dbm"] = g_txPowerDbm;
    doc["uptime_s"] = millis() / 1000UL;
}

void handleHttpCommand(long reqId, const JsonDocument& req) {
    JsonDocument resp;
    resp["id"] = reqId;

    if (WiFi.status() != WL_CONNECTED) {
        resp["ok"] = false;
        resp["error"] = "no_wifi";
        g_status.lastRes = "ERR:NO_WIFI";
        syncOledStatus(true);
        sendJsonReply(resp);
        return;
    }

    String method = req["method"] | "GET";
    method.toUpperCase();
    String url = req["url"] | "";
    uint32_t timeoutMs = req["timeout_ms"] | kDefaultHttpTimeoutMs;
    if (timeoutMs < 1000) timeoutMs = 1000;
    if (timeoutMs > 30000) timeoutMs = 30000;

    size_t maxBody = req["max_body"] | kDefaultMaxBody;
    if (maxBody > kHardMaxBody) maxBody = kHardMaxBody;

    bool insecureTls = req["insecure_tls"] | true;

    if (!url.startsWith("http://") && !url.startsWith("https://")) {
        resp["ok"] = false;
        resp["error"] = "bad_url";
        g_status.lastRes = "ERR:URL";
        syncOledStatus(true);
        sendJsonReply(resp);
        return;
    }

    g_status.lastReq = method + " " + shortPathFromUrl(url);
    g_status.busy = true;
    syncOledStatus(true);
    setLed(true);

    Serial.printf("[http] #%ld %s\n", reqId, method.c_str());

    const uint32_t t0 = millis();
    HTTPClient http;
    http.setTimeout(timeoutMs);
    http.setConnectTimeout(timeoutMs);
    http.setReuse(false);

    WiFiClient plainClient;
    WiFiClientSecure tlsClient;
    bool begun = false;
    if (url.startsWith("https://")) {
        if (insecureTls) {
            tlsClient.setInsecure();
        }
        begun = http.begin(tlsClient, url);
    } else {
        begun = http.begin(plainClient, url);
    }

    if (!begun) {
        setLed(false);
        g_status.busy = false;
        g_status.lastRes = "ERR:BEGIN";
        syncOledStatus(true);
        resp["ok"] = false;
        resp["error"] = "connect";
        sendJsonReply(resp);
        return;
    }

    if (req["headers"].is<JsonObjectConst>()) {
        JsonObjectConst hdrs = req["headers"].as<JsonObjectConst>();
        for (JsonPairConst kv : hdrs) {
            const char* k = kv.key().c_str();
            const char* v = kv.value().as<const char*>();
            if (k && v) {
                http.addHeader(k, v);
            }
        }
    }

    String reqBody;
    if (req["body"].is<const char*>()) {
        reqBody = req["body"].as<const char*>();
    } else if (req["body"].is<JsonObjectConst>() || req["body"].is<JsonArrayConst>()) {
        serializeJson(req["body"], reqBody);
    }

    int code = 0;
    if (method == "GET") {
        code = http.GET();
    } else if (method == "POST") {
        code = http.POST(reqBody);
    } else if (method == "PUT") {
        code = http.PUT(reqBody);
    } else if (method == "PATCH") {
        code = http.PATCH(reqBody);
    } else if (method == "DELETE") {
        code = http.sendRequest("DELETE", reqBody);
    } else {
        code = http.sendRequest(method.c_str(), reqBody);
    }

    if (code <= 0) {
        uint32_t elapsed = millis() - t0;
        String errStr = HTTPClient::errorToString(code);
        http.end();
        setLed(false);
        g_status.busy = false;
        g_status.lastRes = "ERR:" + String(code);
        syncOledStatus(true);

        resp["ok"] = false;
        if (code == HTTPC_ERROR_READ_TIMEOUT) {
            resp["error"] = "timeout";
        } else if (code == HTTPC_ERROR_CONNECTION_REFUSED || code == HTTPC_ERROR_NOT_CONNECTED) {
            resp["error"] = "connect";
        } else {
            resp["error"] = "http_err";
        }
        resp["code"] = code;
        resp["detail"] = errStr;
        resp["ms"] = elapsed;
        Serial.printf("[http] #%ld FAIL %d (%s) %lums\n", reqId, code, errStr.c_str(), (unsigned long)elapsed);
        sendJsonReply(resp);
        return;
    }

    // Read response body safely up to maxBody while counting total length.
    int contentLen = http.getSize();
    WiFiClient* stream = http.getStreamPtr();
    String body;
    if (maxBody > 0) {
        size_t reserveSz = (contentLen > 0 && (size_t)contentLen < maxBody) ? (size_t)contentLen : maxBody;
        body.reserve(reserveSz + 1);
    }

    size_t totalRead = 0;
    bool truncated = false;
    uint8_t buf[256];
    uint32_t lastDataMs = millis();

    while (http.connected() && (contentLen > 0 || contentLen == -1)) {
        size_t avail = stream ? stream->available() : 0;
        if (avail > 0) {
            size_t toRead = avail < sizeof(buf) ? avail : sizeof(buf);
            if (contentLen > 0 && (int)toRead > contentLen) {
                toRead = (size_t)contentLen;
            }
            int n = stream->readBytes(buf, toRead);
            if (n > 0) {
                lastDataMs = millis();
                totalRead += (size_t)n;
                if (contentLen > 0) contentLen -= n;

                if (body.length() < maxBody) {
                    size_t room = maxBody - body.length();
                    size_t take = ((size_t)n <= room) ? (size_t)n : room;
                    body.concat(reinterpret_cast<const char*>(buf), take);
                    if ((size_t)n > room) truncated = true;
                } else {
                    truncated = true;
                }
            }
        } else {
            if (millis() - lastDataMs > timeoutMs) break;
            if (contentLen == -1 && !http.connected()) break;
            delay(2);
        }
    }

    uint32_t elapsed = millis() - t0;
    http.end();
    setLed(false);

    g_status.busy = false;
    g_status.lastRes = String(code) + " " + String(elapsed) + "ms";
    syncOledStatus(true);

    resp["ok"] = true;
    resp["status"] = code;
    resp["len"] = totalRead;
    resp["truncated"] = truncated;
    resp["ms"] = elapsed;
    resp["body"] = body;

    Serial.printf("[http] #%ld -> %d (%u B%s) %lums\n",
                  reqId, code, (unsigned)totalRead, truncated ? " trunc" : "", (unsigned long)elapsed);
    sendJsonReply(resp);
}

void handleUartLine(const String& line) {
    if (line.isEmpty()) return;

    JsonDocument req;
    DeserializationError err = deserializeJson(req, line);
    if (err) {
        JsonDocument resp;
        resp["id"] = 0;
        resp["ok"] = false;
        resp["error"] = "bad_json";
        sendJsonReply(resp);
        return;
    }

    long reqId = req["id"] | 0L;
    String cmd = req["cmd"] | "";

    if (cmd == "ping" || cmd == "wifi_status") {
        JsonDocument resp;
        resp["id"] = reqId;
        resp["ok"] = true;
        fillWifiFields(resp);
        sendJsonReply(resp);
        return;
    }

    if (cmd == "wifi_set" || cmd == "wifi_add" || cmd == "wifi_list" ||
        cmd == "wifi_remove" || cmd == "wifi_clear" || cmd == "wifi_disconnect" ||
        cmd == "sleep" || cmd == "wake" || cmd == "autosleep" || cmd == "ota_start") {
        JsonDocument resp;
        resp["id"] = reqId;
        const char* error = nullptr;
        if (cmd == "wifi_set" || cmd == "wifi_add") {
            bool select = cmd == "wifi_set";
            if (!req["ssid"].is<const char*>() || (!req["pass"].isNull() && !req["pass"].is<const char*>()))
                error = "invalid_credentials";
            else error = setNetwork(req["ssid"].as<String>(), req["pass"] | "",
                                    !select || (req["save"] | true), select);
            if (!error && select) {
                uint32_t waitMs = req["wait_ms"] | 8000U;
                if (waitMs > 15000) waitMs = 15000;
                uint32_t start = millis();
                while (WiFi.status() != WL_CONNECTED && millis() - start < waitMs) delay(50);
                if (WiFi.status() != WL_CONNECTED) error = "connect_timeout";
            }
        } else if (cmd == "wifi_list") {
            JsonArray names = resp["networks"].to<JsonArray>();
            for (int i = 0; i < g_profiles.count; ++i) names.add(g_profiles.entries[i].ssid);
        } else if (cmd == "wifi_clear" || cmd == "wifi_remove") {
            error = forgetNetwork(req["ssid"] | "", cmd == "wifi_clear");
        } else if (cmd == "wifi_disconnect") {
            g_paused = true;
            stopWifi();
        } else if (cmd == "wake") {
            resumeWifi();
        } else if (cmd == "autosleep") {
            if (!req["seconds"].is<uint32_t>() || req["seconds"].as<uint32_t>() > 86400)
                error = "invalid_seconds";
            else if (!setIdle(req["seconds"].as<uint32_t>())) error = "nvs_write";
        } else if (cmd == "ota_start") {
            if (WiFi.status() != WL_CONNECTED) error = "no_wifi";
            else startOtaOnce();
        }
        resp["ok"] = !error;
        if (error) resp["error"] = error;
        fillWifiFields(resp);
        sendJsonReply(resp);
        if (cmd == "sleep") enterSleep();
        return;
    }

    if (cmd == "wifi_txpower") {
        int p = req["dbm"] | kDefaultTxPowerDbm;
        if (p < 8) p = 8;
        if (p > 19) p = 19;
        g_txPowerDbm = p;
        saveNvsTxPower(p);
        WiFi.setTxPower(dbmToWifiPower(p));
        JsonDocument resp;
        resp["id"] = reqId;
        resp["ok"] = true;
        fillWifiFields(resp);
        sendJsonReply(resp);
        return;
    }

    if (cmd == "wifi_scan") {
        WiFi.mode(WIFI_STA);
        WiFi.setTxPower(dbmToWifiPower(g_txPowerDbm));
        int n = WiFi.scanNetworks(false, false);
        JsonDocument resp;
        resp["id"] = reqId;
        resp["ok"] = (n >= 0);
        resp["count"] = n;
        JsonArray nets = resp["nets"].to<JsonArray>();
        int limit = n > 10 ? 10 : n;
        for (int i = 0; i < limit; i++) {
            JsonObject o = nets.add<JsonObject>();
            o["ssid"] = WiFi.SSID(i);
            o["rssi"] = WiFi.RSSI(i);
            o["ch"] = WiFi.channel(i);
            o["enc"] = (int)WiFi.encryptionType(i);
        }
        WiFi.scanDelete();
        sendJsonReply(resp);
        return;
    }

    if (cmd == "reboot") {
        JsonDocument resp;
        resp["id"] = reqId;
        resp["ok"] = true;
        sendJsonReply(resp);
        delay(80);
        ESP.restart();
        return;
    }

    if (cmd == "bootloader") {
        JsonDocument resp;
        resp["id"] = reqId;
        resp["ok"] = true;
        sendJsonReply(resp);
        enterDownloadBootloader();
        return;
    }

    if (cmd == "http") {
        handleHttpCommand(reqId, req);
        return;
    }

    JsonDocument resp;
    resp["id"] = reqId;
    resp["ok"] = false;
    resp["error"] = "unknown_cmd";
    sendJsonReply(resp);
}

// Parse whitespace-delimited tokens with optional "..." quoting for USB CLI.
int splitArgs(const String& line, String* out, int maxArgs) {
    int count = 0;
    size_t i = 0;
    size_t n = line.length();
    while (i < n && count < maxArgs) {
        while (i < n && isspace((unsigned char)line[i])) i++;
        if (i >= n) break;
        String tok;
        if (line[i] == '"' || line[i] == '\'') {
            char q = line[i++];
            while (i < n && line[i] != q) {
                if (line[i] == '\\' && i + 1 < n) {
                    i++;
                }
                tok += line[i++];
            }
            if (i < n && line[i] == q) i++;
        } else {
            while (i < n && !isspace((unsigned char)line[i])) {
                tok += line[i++];
            }
        }
        out[count++] = tok;
    }
    return count;
}

void printCliHelp() {
    Serial.println("Flipper Wi-Fi Bridge CLI (USB-C):");
    Serial.println("  wifi set <ssid> <pass>  - save credentials to NVS & connect (quotes ok)");
    Serial.println("  wifi add <ssid> <pass> | wifi list | wifi remove <ssid>");
    Serial.println("  sleep | wake | autosleep <0..86400 seconds> | ota start");
    Serial.println("  wifi clear              - erase saved Wi-Fi credentials");
    Serial.println("  wifi status             - print Wi-Fi / IP / RSSI / uptime");
    Serial.println("  wifi txpower <8|11|15|19> - set & save TX power in dBm");
    Serial.println("  http get <url>          - quick HTTP GET smoke test");
    Serial.println("  oled test               - draw 72x40 border test pattern");
    Serial.println("  reboot                  - restart ESP32-C3");
}

void handleUsbCommand(const String& rawLine) {
    String line = rawLine;
    line.trim();
    if (line.isEmpty()) return;

    String args[5];
    int argc = splitArgs(line, args, 5);
    if (argc == 0) return;

    if (args[0] == "help" || args[0] == "?") {
        printCliHelp();
        return;
    }

    if (line == "sleep") {
        Serial.println("Sleeping");
        Serial.flush();
        enterSleep();
        return;
    }
    if (line == "wake") {
        resumeWifi();
        Serial.println("Awake");
        return;
    }
    if (line == "ota start") {
        if (WiFi.status() == WL_CONNECTED) startOtaOnce();
        Serial.println(g_otaStarted ? "OTA ready" : "No Wi-Fi");
        return;
    }
    if (args[0] == "autosleep") {
        if (argc == 1) Serial.printf("%lu seconds\n", (unsigned long)g_idleSeconds);
        else if (argc == 2 && !args[1].isEmpty() && args[1].length() <= 5 &&
                 strspn(args[1].c_str(), "0123456789") == args[1].length() && setIdle(args[1].toInt()))
            Serial.println("OK");
        else Serial.println("Expected 0..86400 seconds or NVS write failed");
        return;
    }

    if (args[0] == "reboot") {
        Serial.println("Rebooting...");
        delay(100);
        ESP.restart();
        return;
    }

    if (args[0] == "oled" && argc >= 2 && args[1] == "test") {
        g_oled.showTestPattern();
        Serial.println("OLED border test drawn.");
        return;
    }

    if (args[0] == "wifi" && argc >= 2) {
        if (args[1] == "status") {
            Serial.printf("fw=%s wifi=%s ssid='%s' ip=%s rssi=%d tx=%ddBm mac=%s up=%lus\n",
                          kFwVersion,
                          wifiStateStr(),
                          g_ssid.c_str(),
                          WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "-",
                          WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0,
                          g_txPowerDbm,
                          WiFi.macAddress().c_str(),
                          (unsigned long)(millis() / 1000UL));
            return;
        }
        if (args[1] == "list") {
            for (int i = 0; i < g_profiles.count; ++i)
                Serial.printf("%d %s\n", i+1, g_profiles.entries[i].ssid);
            return;
        }
        if ((args[1] == "set" || args[1] == "add") && argc >= 3) {
            const char* err = setNetwork(args[2], argc >= 4 ? args[3] : "", true, args[1] == "set");
            Serial.println(err ? err : "Saved");
            return;
        }
        if (args[1] == "clear" || (args[1] == "remove" && argc == 3)) {
            const char* err = forgetNetwork(args[2], args[1] == "clear");
            Serial.println(err ? err : "OK");
            return;
        }
        if (args[1] == "txpower" && argc >= 3) {
            int p = args[2].toInt();
            if (p < 8) p = 8;
            if (p > 19) p = 19;
            g_txPowerDbm = p;
            saveNvsTxPower(p);
            WiFi.setTxPower(dbmToWifiPower(p));
            Serial.printf("TX power set to %d dBm.\n", g_txPowerDbm);
            return;
        }
    }

    if (args[0] == "http" && argc >= 3 && args[1] == "get") {
        JsonDocument fakeReq;
        fakeReq["id"] = 0;
        fakeReq["cmd"] = "http";
        fakeReq["method"] = "GET";
        fakeReq["url"] = args[2];
        fakeReq["max_body"] = 512;
        handleHttpCommand(0, fakeReq);
        return;
    }

    Serial.println("Unknown command. Type 'help'.");
}

void pollSerials() {
    while (FlipperUart.available() > 0) {
        wakeUp();
        char c = static_cast<char>(FlipperUart.read());
        if (c == '\r') continue;
        if (c == '\n') {
            String line = g_uartLine;
            g_uartLine = "";
            handleUartLine(line);
            g_activityMs = millis();
            if (g_sleeping) return;
        } else if (g_uartLine.length() < kMaxLineLen) {
            g_uartLine += c;
        } else {
            // Overflow: discard until next newline
            g_uartLine = "";
            while (FlipperUart.available() > 0 && FlipperUart.read() != '\n') {}
            JsonDocument resp;
            resp["id"] = 0;
            resp["ok"] = false;
            resp["error"] = "line_too_long";
            sendJsonReply(resp);
        }
    }

    while (Serial.available() > 0) {
        wakeUp();
        char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            String line = g_usbLine;
            g_usbLine = "";
            handleUsbCommand(line);
            g_activityMs = millis();
            if (g_sleeping) return;
        } else if (g_usbLine.length() < 256) {
            g_usbLine += c;
        }
    }
}

} // namespace

void setup() {
    pinMode(LED_PIN, OUTPUT);
    setLed(false);

    Serial.begin(115200);
    FlipperUart.setClockSource(UART_CLK_SRC_XTAL);
    FlipperUart.setRxBufferSize(4096);
    FlipperUart.begin(UART_FLIPPER_BAUD, SERIAL_8N1, UART_FLIPPER_RX, UART_FLIPPER_TX);

    g_oled.begin(OLED_SDA, OLED_SCL);
    g_oled.showSplash(kFwVersion);

    WiFi.onEvent([](WiFiEvent_t /*ev*/, WiFiEventInfo_t info) {
        g_lastDiscReason = info.wifi_sta_disconnected.reason;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    WiFi.persistent(false);
    uart_wakeup_cfg_t cfg = {};
    cfg.wakeup_mode = UART_WK_MODE_ACTIVE_THRESH;
    cfg.rx_edge_threshold = 3;
    g_wakeReady = uart_wakeup_setup(UART_NUM_0, &cfg) == ESP_OK &&
        esp_sleep_enable_uart_wakeup(UART_NUM_0) == ESP_OK &&
        esp_sleep_enable_timer_wakeup(5000000ULL) == ESP_OK;
    loadNvs();
    delay(400);
    if (g_profiles.count) connectIndex(0);
    else syncOledStatus(true);
    g_activityMs = millis();
}

void loop() {
    if (g_sleeping) {
        sleepTick();
        return;
    }
    pollSerials();
    if (g_sleeping) return;
    if (g_otaStarted && WiFi.status() == WL_CONNECTED) ArduinoOTA.handle();
    uint32_t now = millis();
    if (!g_status.busy && g_idleSeconds && now - g_activityMs >= g_idleSeconds * 1000UL) {
        enterSleep();
        return;
    }

    wl_status_t cur = WiFi.status();
    if (cur != g_lastWlStatus) {
        if (g_lastWlStatus == WL_CONNECTED && !g_paused && !g_wifiConnecting) {
            stopOta();
            // Start the next attempt immediately after losing an established link.
            g_lastReconnectMs = now - kReconnectIntervalMs;
        }
        g_lastWlStatus = cur;
        syncOledStatus(true);
    }
    if (cur == WL_CONNECTED) g_wifiConnecting = false;
    else if (!g_paused && !g_ssid.isEmpty() && now - g_lastReconnectMs >= kReconnectIntervalMs) {
        int current = g_profiles.find(g_ssid.c_str());
        if (g_profiles.count) connectIndex(current + 1);
        else connectTo(g_ssid, g_pass);
    }
    if (now - g_lastOledRefreshMs >= kOledRefreshMs) {
        g_lastOledRefreshMs = now;
        syncOledStatus(false);
    }
    g_oled.tick();
    delay(2);
}
