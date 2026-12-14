#pragma once

#include <furi.h>
#include <furi_hal_serial_types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reusable Flipper Zero Wi-Fi HTTP bridge client (UART NDJSON protocol).
 *
 * Designed for ESP32-C3 OLED 0.42" running firmware/:
 *   Flipper Pin 13 (TX) -> ESP32-C3 RX (GPIO20)
 *   Flipper Pin 14 (RX) -> ESP32-C3 TX (GPIO21)
 *   Flipper Pin 11 (GND) -> ESP32-C3 GND
 *   Power: Pin 9 (3V3) or Pin 1 (5V OTG via cfg.enable_5v_otg = true)
 *
 * Zero GUI dependencies. Thread-safe across concurrent callers via internal mutex.
 */

typedef struct FzWifi FzWifi;

typedef enum {
    FzWifiOk = 0,
    FzWifiErrArgs,
    FzWifiErrSerial,
    FzWifiErrTimeout,
    FzWifiErrProtocol,
    FzWifiErrNoWifi,
    FzWifiErrNetwork,
    FzWifiErrOverflow,
} FzWifiErr;

typedef enum {
    FzWifiLinkDown = 0,
    FzWifiLinkConnecting,
    FzWifiLinkUp,
} FzWifiLinkState;

typedef struct {
    FuriHalSerialId serial_id; /* Default: FuriHalSerialIdUsart (Pins 13/14) */
    uint32_t baud; /* Default: 115200 */
    bool enable_5v_otg; /* Enable Flipper Pin 1 (5V OTG) while allocated */
    size_t rx_stream_size; /* Default: 4096 bytes */
} FzWifiConfig;

typedef struct {
    FzWifiLinkState link;
    char fw[16];
    char ssid[33];
    char ip[20];
    int16_t rssi;
} FzWifiStatus;

typedef struct {
    const char* name;
    const char* value;
} FzHttpHeader;

typedef struct {
    const char* method; /* "GET", "POST", "PATCH", "PUT", "DELETE" */
    const char* url;
    const FzHttpHeader* headers;
    size_t header_count;
    const char* body; /* Optional request payload (UTF-8 / JSON) */
    uint32_t timeout_ms; /* Default: 8000 ms */
    bool insecure_tls; /* Default: true (for LAN HTTPS / self-signed certs) */
} FzHttpRequest;

typedef struct {
    int http_status; /* HTTP code (200, 201, 404, ...), 0 on transport error */
    char* body; /* Caller-supplied buffer (may be NULL if body not needed) */
    size_t body_cap; /* Capacity of body buffer in bytes (including NUL) */
    size_t body_len; /* Bytes written to body (excluding NUL) */
    size_t total_len; /* Full response length reported by bridge */
    bool truncated; /* True if bridge or local buffer truncated the body */
    uint32_t elapsed_ms; /* Round-trip HTTP duration reported by bridge */
    char error[32]; /* Transport error code from bridge (empty on HTTP reply) */
} FzHttpResponse;

/** Populate FzWifiConfig with safe defaults (USART, 115200, OTG off, 4096B RX). */
void fz_wifi_config_default(FzWifiConfig* cfg);

/**
 * Allocate and open UART connection to the ESP32 Wi-Fi bridge.
 * Automatically disables Flipper Expansion service before acquiring serial
 * and restores it on fz_wifi_free().
 * Returns NULL if serial cannot be acquired or allocation fails.
 */
FzWifi* fz_wifi_alloc(const FzWifiConfig* cfg);

/** Release UART, restore Expansion service, disable 5V OTG (if enabled by us), and free. */
void fz_wifi_free(FzWifi* wifi);

/** Ping the ESP32 bridge and optionally retrieve firmware/Wi-Fi status. */
FzWifiErr fz_wifi_ping(FzWifi* wifi, FzWifiStatus* status_out, uint32_t timeout_ms);

/** Query Wi-Fi connection status (SSID, IP, RSSI). */
FzWifiErr fz_wifi_status(FzWifi* wifi, FzWifiStatus* status_out, uint32_t timeout_ms);

/**
 * Send Wi-Fi credentials to the bridge, optionally persisting them in ESP32 NVS.
 * Waits up to timeout_ms for association (pass 0 for default 10000 ms).
 */
FzWifiErr fz_wifi_set_credentials(
    FzWifi* wifi,
    const char* ssid,
    const char* pass,
    bool save_nvs,
    uint32_t timeout_ms,
    FzWifiStatus* status_out);

/** Stop Wi-Fi and the display until the next serial command. */
FzWifiErr fz_wifi_sleep(FzWifi* wifi, uint32_t timeout_ms);

/** Resume association. Poll fz_wifi_status until the link is up before HTTP. */
FzWifiErr fz_wifi_wake(FzWifi* wifi, FzWifiStatus* status_out, uint32_t timeout_ms);

/** Pause reconnection until wake, wifi_set or reset. */
FzWifiErr fz_wifi_disconnect(FzWifi* wifi, uint32_t timeout_ms);

/**
 * Execute an HTTP/HTTPS request through the bridge.
 *
 * Returns FzWifiOk whenever an HTTP response was received (including 4xx/5xx —
 * inspect resp->http_status). Returns FzWifiErrNoWifi / FzWifiErrNetwork /
 * FzWifiErrTimeout on transport failures.
 */
FzWifiErr fz_wifi_http(FzWifi* wifi, const FzHttpRequest* req, FzHttpResponse* resp);

/** Human-readable short error name. */
const char* fz_wifi_err_str(FzWifiErr err);

/* ---- Lightweight top-level JSON helpers (safe against nested keys) ---- */

bool fz_json_get_string(const char* json, const char* key, char* out, size_t out_cap);
bool fz_json_get_int(const char* json, const char* key, int32_t* out);
bool fz_json_get_bool(const char* json, const char* key, bool* out);

#ifdef __cplusplus
}
#endif
