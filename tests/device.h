#pragma once
// Host I/O for running the firmware command handlers and ArduinoJson with a virtual clock.
#include <cstdint>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#define ARDUINOJSON_ENABLE_STD_STRING 0
#define ARDUINOJSON_ENABLE_STD_STREAM 0

struct String : std::string {
    using std::string::string;

  private:
    using std::string::const_iterator;

  public:
    String(std::string s) : std::string(s) {}
    template <class T, typename = std::enable_if_t<std::is_integral<T>::value>>
    explicit String(T n) : std::string(std::to_string(n)) {}
    String &operator=(const char *s) {
        assign(s ? s : "");
        return *this;
    }
    bool isEmpty() const { return empty(); }
    int indexOf(const String &s) const { return int(find(s)); }
    int indexOf(char c, int i = 0) const { return int(find(c, i)); }
    int lastIndexOf(char c) const { return int(rfind(c)); }
    String substring(int i, int j = -1) const { return substr(i, j - i); }
    bool startsWith(const char *s) const { return find(s) == 0; }
    void trim() {}
    void toUpperCase() {}
    int toInt() const { return atoi(c_str()); }
    bool concat(const char *s) {
        append(s);
        return true;
    }
    bool concat(const char *s, size_t n) {
        append(s, n);
        return true;
    }
};
uint32_t clockMs;
uint32_t millis() { return clockMs; }
void delay(uint32_t ms) { clockMs += ms; }
enum {
    LOW,
    HIGH,
    OUTPUT,
    SERIAL_8N1,
    UART_CLK_SRC_XTAL,
    UART_NUM_0,
    UART_WK_MODE_ACTIVE_THRESH,
    ESP_SLEEP_WAKEUP_TIMER,
    ESP_SLEEP_WAKEUP_UART,
    ARDUINO_EVENT_WIFI_STA_DISCONNECTED,
    WIFI_OFF,
    WIFI_STA,
    WIFI_ALL_CHANNEL_SCAN,
    WIFI_CONNECT_AP_BY_SIGNAL,
    WIFI_POWER_8_5dBm,
    WIFI_POWER_11dBm,
    WIFI_POWER_15dBm,
    WIFI_POWER_19_5dBm,
    HTTPC_ERROR_READ_TIMEOUT,
    HTTPC_ERROR_CONNECTION_REFUSED,
    HTTPC_ERROR_NOT_CONNECTED
};
constexpr int ESP_OK = 0;
void pinMode(int, int) {}
void digitalWrite(int, int) {}
#define REG_WRITE(a, b) ((void)0)
void esp_restart() {}
struct {
    void restart() {}
} ESP;
struct uart_wakeup_cfg_t {
    int wakeup_mode, rx_edge_threshold;
};
int uart_wakeup_setup(int, uart_wakeup_cfg_t *) { return 0; }
int esp_sleep_enable_uart_wakeup(int) { return 0; }
int esp_sleep_enable_timer_wakeup(uint64_t) { return 0; }
uint32_t wakeCauses = 1U << ESP_SLEEP_WAKEUP_TIMER;
uint32_t wokeAt;
int naps = 0;
int esp_light_sleep_start() {
    ++naps;
    delay(5000);
    wokeAt = millis();
    return 0;
}
uint32_t esp_sleep_get_wakeup_causes() { return wakeCauses; }
struct HardwareSerial {
    HardwareSerial(int = 0) {}
    String in, out;
    bool usb = false;
    bool attaching = false;
    void begin(int, int = 0, int = 0, int = 0) {}
    void setClockSource(int) {}
    void setRxBufferSize(int) {}
    bool isPlugged() {
        // Host starts sending frames, then resets the bus for another 50 ms.
        if (attaching) {
            uint32_t elapsed = millis() - wokeAt;
            usb = elapsed >= 180 && (elapsed < 195 || elapsed >= 245);
        }
        return usb;
    }
    void flush() {}
    int available() { return in.size(); }
    char read() {
        char c = in.front();
        in.erase(0, 1);
        return c;
    }
    void print(char c) { out += c; }
    void print(const String &s) { out += s; }
    void println(const String &s) {
        out += s;
        out += '\n';
    }
    void printf(const char *fmt, ...) {
        char buf[512];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof buf, fmt, ap);
        va_end(ap);
        out += buf;
    }
} Serial;
struct Preferences {
    std::map<std::string, std::string> db;
    bool writable = true;
    bool begin(const char *, bool) { return true; }
    void end() {}
    bool isKey(const char *k) { return db.count(k); }
    void remove(const char *k) { db.erase(k); }
    String getString(const char *k, const char *def) { return isKey(k) ? db[k] : std::string(def); }
    int getInt(const char *k, int d) { return isKey(k) ? stoi(db[k]) : d; }
    unsigned getUInt(const char *k, unsigned d) { return getInt(k, d); }
    size_t putInt(const char *k, int v) {
        db[k] = std::to_string(v);
        return 4;
    }
    size_t putUInt(const char *k, unsigned v) { return writable ? putInt(k, v) : 0; }
    size_t getBytesLength(const char *k) { return db[k].size(); }
    size_t putBytes(const char *k, const void *p, size_t n) {
        if (!writable)
            return 0;
        db[k].assign((const char *)p, n);
        return n;
    }
    size_t getBytes(const char *k, void *p, size_t n) {
        memcpy(p, db[k].data(), n);
        return n;
    }
};
using wl_status_t = int;
enum { WL_CONNECTION_LOST, WL_IDLE_STATUS, WL_DISCONNECTED, WL_CONNECTED };
using WiFiEvent_t = int;
using wifi_power_t = int;
struct WiFiEventInfo_t {
    struct {
        int reason;
    } wifi_sta_disconnected;
};
struct {
    std::vector<std::string> attempts;
    int link = WL_IDLE_STATUS, modeId = WIFI_OFF;
    int status() { return link; }
    void mode(int m) {
        modeId = m;
        if (m == WIFI_OFF)
            link = WL_DISCONNECTED;
    }
    int getMode() { return modeId; }
    void disconnect(bool, bool, int) { link = WL_DISCONNECTED; }
    void begin(const char *ssid, const char *) {
        attempts.emplace_back(ssid);
        link = WL_IDLE_STATUS;
    }
    void setSleep(bool) {}
    void persistent(bool) {}
    void setAutoReconnect(bool) {}
    void setScanMethod(int) {}
    void setSortMethod(int) {}
    void setTxPower(int) {}
    int scanNetworks(bool, bool) { return 0; }
    void scanDelete() {}
    String SSID(int) { return ""; }
    int RSSI(int = 0) { return -50; }
    int channel(int) { return 0; }
    int encryptionType(int) { return 0; }
    struct IP {
        String toString() { return "192.0.2.1"; }
    };
    IP localIP() { return {}; }
    String macAddress() { return ""; }
    template <class F> void onEvent(F, int) {}
} WiFi;
using ota_error_t = int;
struct {
    void setHostname(const char *) {}
    void begin() {}
    void end() {}
    void handle() {}
    template <class F> void onStart(F) {}
    template <class F> void onEnd(F) {}
    template <class F> void onError(F) {}
} ArduinoOTA;
struct WiFiClient {
    size_t available() { return 0; }
    int readBytes(uint8_t *, size_t) { return 0; }
};
struct WiFiClientSecure : WiFiClient {
    void setInsecure() {}
};
struct HTTPClient {
    void setTimeout(int) {}
    void setConnectTimeout(int) {}
    void setReuse(bool) {}
    bool begin(WiFiClient &, String) { return true; }
    void addHeader(const char *, const char *) {}
    int GET() { return 200; }
    int POST(String) { return 200; }
    int PUT(String) { return 200; }
    int PATCH(String) { return 200; }
    int sendRequest(String, String) { return 200; }
    static String errorToString(int) { return ""; }
    void end() {}
    int getSize() { return 0; }
    WiFiClient *getStreamPtr() { return nullptr; }
    bool connected() { return false; }
};
