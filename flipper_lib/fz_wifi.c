#include "fz_wifi.h"

#include <expansion/expansion.h>
#include <furi_hal_power.h>
#include <furi_hal_serial.h>
#include <furi_hal_serial_control.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FZ_WIFI_TX_BUF_SIZE 2048
#define FZ_WIFI_RX_LINE_SIZE 3584
#define FZ_WIFI_MAX_BODY_CAP 1536
#define FZ_WIFI_DEFAULT_HTTP_TIMEOUT_MS 8000
#define FZ_WIFI_DEFAULT_CMD_TIMEOUT_MS 1500
#define FZ_WIFI_BRIDGE_OVERHEAD_MS 1500

struct FzWifi {
    Expansion* expansion;
    FuriHalSerialHandle* serial;
    FuriStreamBuffer* rx_stream;
    FuriMutex* mutex;
    bool otg_enabled_by_us;
    uint32_t next_id;
    char tx_buf[FZ_WIFI_TX_BUF_SIZE];
    char rx_line[FZ_WIFI_RX_LINE_SIZE];
};

/* ---- Low-level JSON writing helpers ---- */

static bool buf_append_raw(char* dst, size_t cap, size_t* pos, const char* s) {
    size_t len = strlen(s);
    if(*pos + len >= cap) return false;
    memcpy(dst + *pos, s, len);
    *pos += len;
    dst[*pos] = '\0';
    return true;
}

static bool buf_append_char(char* dst, size_t cap, size_t* pos, char c) {
    if(*pos + 1 >= cap) return false;
    dst[(*pos)++] = c;
    dst[*pos] = '\0';
    return true;
}

static bool buf_append_json_str(char* dst, size_t cap, size_t* pos, const char* s) {
    if(!buf_append_char(dst, cap, pos, '"')) return false;
    if(s) {
        for(const unsigned char* p = (const unsigned char*)s; *p; p++) {
            unsigned char c = *p;
            if(c == '"') {
                if(!buf_append_raw(dst, cap, pos, "\\\"")) return false;
            } else if(c == '\\') {
                if(!buf_append_raw(dst, cap, pos, "\\\\")) return false;
            } else if(c == '\n') {
                if(!buf_append_raw(dst, cap, pos, "\\n")) return false;
            } else if(c == '\r') {
                if(!buf_append_raw(dst, cap, pos, "\\r")) return false;
            } else if(c == '\t') {
                if(!buf_append_raw(dst, cap, pos, "\\t")) return false;
            } else if(c < 0x20) {
                char esc[8];
                snprintf(esc, sizeof(esc), "\\u%04x", (unsigned)c);
                if(!buf_append_raw(dst, cap, pos, esc)) return false;
            } else {
                if(!buf_append_char(dst, cap, pos, (char)c)) return false;
            }
        }
    }
    return buf_append_char(dst, cap, pos, '"');
}

/* ---- Top-level depth-aware JSON extraction ---- */

static const char* skip_ws(const char* p) {
    while(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
        p++;
    }
    return p;
}

static const char* skip_json_string(const char* p) {
    if(*p != '"') return p;
    p++;
    while(*p) {
        if(*p == '\\' && p[1]) {
            p += 2;
        } else if(*p == '"') {
            return p + 1;
        } else {
            p++;
        }
    }
    return p;
}

static const char* skip_json_value(const char* p) {
    p = skip_ws(p);
    if(*p == '"') return skip_json_string(p);
    if(*p == '{' || *p == '[') {
        int depth = 0;
        while(*p) {
            if(*p == '"') {
                p = skip_json_string(p);
                continue;
            }
            if(*p == '{' || *p == '[') {
                depth++;
            } else if(*p == '}' || *p == ']') {
                depth--;
                p++;
                if(depth == 0) return p;
                continue;
            }
            p++;
        }
        return p;
    }
    while(*p && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) {
        p++;
    }
    return p;
}

static const char* json_find_top_level(const char* json, const char* key) {
    if(!json || !key || !key[0]) return NULL;
    size_t key_len = strlen(key);
    const char* p = skip_ws(json);
    if(*p != '{') return NULL;
    p++;

    while(*p) {
        p = skip_ws(p);
        if(*p == '}' || *p == '\0') return NULL;
        if(*p == ',') {
            p++;
            continue;
        }
        if(*p != '"') return NULL;

        const char* kstart = p + 1;
        const char* kend = skip_json_string(p);
        if(kend <= kstart || *(kend - 1) != '"') return NULL;
        size_t klen = (size_t)((kend - 1) - kstart);

        p = skip_ws(kend);
        if(*p != ':') return NULL;
        p = skip_ws(p + 1);

        if(klen == key_len && memcmp(kstart, key, key_len) == 0) {
            return p;
        }
        p = skip_json_value(p);
    }
    return NULL;
}

static int hex_val(char c) {
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'a' && c <= 'f') return c - 'a' + 10;
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool json_unescape_string(const char* val, char* out, size_t out_cap, size_t* out_len) {
    if(!val || *val != '"') return false;
    val++;
    size_t w = 0;
    while(*val && *val != '"') {
        char ch = *val++;
        if(ch == '\\') {
            char esc = *val;
            if(!esc) break;
            val++;
            switch(esc) {
            case '"': ch = '"'; break;
            case '\\': ch = '\\'; break;
            case '/': ch = '/'; break;
            case 'b': ch = '\b'; break;
            case 'f': ch = '\f'; break;
            case 'n': ch = '\n'; break;
            case 'r': ch = '\r'; break;
            case 't': ch = '\t'; break;
            case 'u': {
                int h0 = val[0] ? hex_val(val[0]) : -1;
                int h1 = (h0 >= 0 && val[1]) ? hex_val(val[1]) : -1;
                int h2 = (h1 >= 0 && val[2]) ? hex_val(val[2]) : -1;
                int h3 = (h2 >= 0 && val[3]) ? hex_val(val[3]) : -1;
                if(h3 >= 0) {
                    uint16_t cp = (uint16_t)((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
                    val += 4;
                    ch = (cp < 0x80) ? (char)cp : '?';
                } else {
                    ch = '?';
                }
                break;
            }
            default:
                ch = esc;
                break;
            }
        }
        if(out && out_cap > 0 && w + 1 < out_cap) {
            out[w] = ch;
        }
        w++;
    }
    if(out && out_cap > 0) {
        size_t nul_pos = (w < out_cap) ? w : (out_cap - 1);
        out[nul_pos] = '\0';
    }
    if(out_len) {
        *out_len = (out && out_cap > 0 && w >= out_cap) ? (out_cap - 1) : w;
    }
    return (*val == '"');
}

bool fz_json_get_string(const char* json, const char* key, char* out, size_t out_cap) {
    const char* val = json_find_top_level(json, key);
    if(!val) return false;
    return json_unescape_string(val, out, out_cap, NULL);
}

bool fz_json_get_int(const char* json, const char* key, int32_t* out) {
    const char* val = json_find_top_level(json, key);
    if(!val || !out) return false;
    if(*val != '-' && (*val < '0' || *val > '9')) return false;
    char* end = NULL;
    long v = strtol(val, &end, 10);
    if(end == val) return false;
    *out = (int32_t)v;
    return true;
}

bool fz_json_get_bool(const char* json, const char* key, bool* out) {
    const char* val = json_find_top_level(json, key);
    if(!val || !out) return false;
    if(strncmp(val, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if(strncmp(val, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

/* ---- UART ISR & Transport ---- */

static void on_uart_rx_irq(FuriHalSerialHandle* handle, FuriHalSerialRxEvent event, void* ctx) {
    FzWifi* w = (FzWifi*)ctx;
    if(event & FuriHalSerialRxEventData) {
        uint8_t chunk[32];
        size_t n = 0;
        while(furi_hal_serial_async_rx_available(handle)) {
            chunk[n++] = furi_hal_serial_async_rx(handle);
            if(n == sizeof(chunk)) {
                furi_stream_buffer_send(w->rx_stream, chunk, n, 0);
                n = 0;
            }
        }
        if(n > 0) {
            furi_stream_buffer_send(w->rx_stream, chunk, n, 0);
        }
    }
}

static void drain_rx_stream(FzWifi* w) {
    uint8_t dump[64];
    while(furi_stream_buffer_receive(w->rx_stream, dump, sizeof(dump), 0) > 0) {
    }
}

static bool read_line_until(FzWifi* w, uint32_t start_tick, uint32_t deadline_ticks) {
    size_t pos = 0;
    bool overflow = false;

    while(true) {
        uint32_t elapsed = furi_get_tick() - start_tick;
        if(elapsed >= deadline_ticks) return false;
        uint32_t rem = deadline_ticks - elapsed;

        uint8_t byte = 0;
        size_t got = furi_stream_buffer_receive(w->rx_stream, &byte, 1, rem);
        if(got == 0) return false;

        if(byte == '\r') continue;
        if(byte == '\n') {
            if(overflow) {
                pos = 0;
                overflow = false;
                continue;
            }
            w->rx_line[pos] = '\0';
            return true;
        }

        if(!overflow) {
            if(pos + 1 < sizeof(w->rx_line)) {
                w->rx_line[pos++] = (char)byte;
            } else {
                overflow = true;
            }
        }
    }
}

static FzWifiErr send_and_wait_locked(FzWifi* w, uint32_t req_id, uint32_t timeout_ms) {
    drain_rx_stream(w);

    // A sleeping UART can miss the first bytes. Empty lines are also safe on v1.1.
    static const uint8_t wake[] = {13, 13, 13, 13, 13, 13, 13, 13};
    furi_hal_serial_tx(w->serial, wake, sizeof(wake));
    furi_hal_serial_tx_wait_complete(w->serial);
    furi_delay_ms(80);
    const uint8_t sync = 10;
    furi_hal_serial_tx(w->serial, &sync, 1);
    size_t tx_len = strlen(w->tx_buf);
    furi_hal_serial_tx(w->serial, (const uint8_t*)w->tx_buf, tx_len);
    const uint8_t nl = '\n';
    furi_hal_serial_tx(w->serial, &nl, 1);
    furi_hal_serial_tx_wait_complete(w->serial);

    uint32_t start_tick = furi_get_tick();
    uint32_t deadline_ticks = furi_ms_to_ticks(timeout_ms);
    if(deadline_ticks == 0) deadline_ticks = 1;

    while(read_line_until(w, start_tick, deadline_ticks)) {
        if(w->rx_line[0] != '{') continue;
        int32_t got_id = -1;
        if(fz_json_get_int(w->rx_line, "id", &got_id) && got_id == (int32_t)req_id) {
            return FzWifiOk;
        }
    }
    return FzWifiErrTimeout;
}

static void parse_status_from_rx(const char* json, FzWifiStatus* st) {
    if(!st) return;
    memset(st, 0, sizeof(*st));

    char wifi_str[16] = {0};
    if(fz_json_get_string(json, "wifi", wifi_str, sizeof(wifi_str))) {
        if(strcmp(wifi_str, "up") == 0) {
            st->link = FzWifiLinkUp;
        } else if(strcmp(wifi_str, "connecting") == 0) {
            st->link = FzWifiLinkConnecting;
        } else {
            st->link = FzWifiLinkDown;
        }
    }
    fz_json_get_string(json, "fw", st->fw, sizeof(st->fw));
    fz_json_get_string(json, "ssid", st->ssid, sizeof(st->ssid));
    fz_json_get_string(json, "ip", st->ip, sizeof(st->ip));
    int32_t rssi = 0;
    if(fz_json_get_int(json, "rssi", &rssi)) {
        st->rssi = (int16_t)rssi;
    }
}

/* ---- Public API ---- */

void fz_wifi_config_default(FzWifiConfig* cfg) {
    if(!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->serial_id = FuriHalSerialIdUsart;
    cfg->baud = 115200;
    cfg->enable_5v_otg = false;
    cfg->rx_stream_size = 4096;
}

FzWifi* fz_wifi_alloc(const FzWifiConfig* cfg) {
    FzWifiConfig defaults;
    fz_wifi_config_default(&defaults);
    const FzWifiConfig* c = cfg ? cfg : &defaults;

    uint32_t baud = c->baud ? c->baud : 115200;
    size_t stream_sz = c->rx_stream_size >= 512 ? c->rx_stream_size : 4096;

    FzWifi* w = (FzWifi*)malloc(sizeof(FzWifi));
    if(!w) return NULL;
    memset(w, 0, sizeof(*w));

    w->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    w->rx_stream = furi_stream_buffer_alloc(stream_sz, 1);
    if(!w->mutex || !w->rx_stream) {
        if(w->rx_stream) furi_stream_buffer_free(w->rx_stream);
        if(w->mutex) furi_mutex_free(w->mutex);
        free(w);
        return NULL;
    }

    if(c->enable_5v_otg && !furi_hal_power_is_otg_enabled()) {
        if(furi_hal_power_enable_otg()) {
            w->otg_enabled_by_us = true;
        }
    }

    w->expansion = (Expansion*)furi_record_open(RECORD_EXPANSION);
    if(w->expansion) {
        expansion_disable(w->expansion);
    }

    w->serial = furi_hal_serial_control_acquire(c->serial_id);
    if(!w->serial) {
        if(w->expansion) {
            expansion_enable(w->expansion);
            furi_record_close(RECORD_EXPANSION);
        }
        if(w->otg_enabled_by_us) {
            furi_hal_power_disable_otg();
        }
        furi_stream_buffer_free(w->rx_stream);
        furi_mutex_free(w->mutex);
        free(w);
        return NULL;
    }

    furi_hal_serial_init(w->serial, baud);
    furi_hal_serial_async_rx_start(w->serial, on_uart_rx_irq, w, false);
    w->next_id = 1;
    return w;
}

void fz_wifi_free(FzWifi* w) {
    if(!w) return;
    furi_mutex_acquire(w->mutex, FuriWaitForever);
    if(w->serial) {
        furi_hal_serial_async_rx_stop(w->serial);
        furi_hal_serial_deinit(w->serial);
        furi_hal_serial_control_release(w->serial);
        w->serial = NULL;
    }
    if(w->expansion) {
        expansion_enable(w->expansion);
        furi_record_close(RECORD_EXPANSION);
        w->expansion = NULL;
    }
    if(w->otg_enabled_by_us) {
        furi_hal_power_disable_otg();
        w->otg_enabled_by_us = false;
    }
    furi_mutex_release(w->mutex);

    furi_stream_buffer_free(w->rx_stream);
    furi_mutex_free(w->mutex);
    free(w);
}

static FzWifiErr simple_status_cmd(
    FzWifi* w,
    const char* cmd,
    FzWifiStatus* status_out,
    uint32_t timeout_ms) {
    if(!w || !cmd) return FzWifiErrArgs;
    if(timeout_ms == 0) timeout_ms = FZ_WIFI_DEFAULT_CMD_TIMEOUT_MS;

    furi_mutex_acquire(w->mutex, FuriWaitForever);
    uint32_t id = w->next_id++;
    snprintf(w->tx_buf, sizeof(w->tx_buf), "{\"id\":%lu,\"cmd\":\"%s\"}", (unsigned long)id, cmd);

    FzWifiErr err = send_and_wait_locked(w, id, timeout_ms);
    if(err == FzWifiOk) {
        bool ok = false;
        if(!fz_json_get_bool(w->rx_line, "ok", &ok) || !ok) {
            err = FzWifiErrProtocol;
        } else {
            parse_status_from_rx(w->rx_line, status_out);
        }
    }
    furi_mutex_release(w->mutex);
    return err;
}

FzWifiErr fz_wifi_ping(FzWifi* w, FzWifiStatus* status_out, uint32_t timeout_ms) {
    return simple_status_cmd(w, "ping", status_out, timeout_ms);
}

FzWifiErr fz_wifi_status(FzWifi* w, FzWifiStatus* status_out, uint32_t timeout_ms) {
    return simple_status_cmd(w, "wifi_status", status_out, timeout_ms);
}

FzWifiErr fz_wifi_sleep(FzWifi* w, uint32_t timeout_ms) {
    return simple_status_cmd(w, "sleep", NULL, timeout_ms);
}

FzWifiErr fz_wifi_wake(FzWifi* w, FzWifiStatus* status_out, uint32_t timeout_ms) {
    return simple_status_cmd(w, "wake", status_out, timeout_ms);
}

FzWifiErr fz_wifi_disconnect(FzWifi* w, uint32_t timeout_ms) {
    return simple_status_cmd(w, "wifi_disconnect", NULL, timeout_ms);
}

FzWifiErr fz_wifi_set_credentials(
    FzWifi* w,
    const char* ssid,
    const char* pass,
    bool save_nvs,
    uint32_t timeout_ms,
    FzWifiStatus* status_out) {
    if(!w || !ssid || !ssid[0]) return FzWifiErrArgs;
    if(timeout_ms == 0) timeout_ms = 10000;
    uint32_t bridge_wait = timeout_ms > 2000 ? (timeout_ms - 1500) : timeout_ms;

    furi_mutex_acquire(w->mutex, FuriWaitForever);
    uint32_t id = w->next_id++;
    size_t pos = 0;
    char prefix[80];
    snprintf(
        prefix,
        sizeof(prefix),
        "{\"id\":%lu,\"cmd\":\"wifi_set\",\"save\":%s,\"wait_ms\":%lu,\"ssid\":",
        (unsigned long)id,
        save_nvs ? "true" : "false",
        (unsigned long)bridge_wait);

    bool built = buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, prefix) &&
                 buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, ssid) &&
                 buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, ",\"pass\":") &&
                 buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, pass ? pass : "") &&
                 buf_append_char(w->tx_buf, sizeof(w->tx_buf), &pos, '}');

    if(!built) {
        furi_mutex_release(w->mutex);
        return FzWifiErrOverflow;
    }

    FzWifiErr err = send_and_wait_locked(w, id, timeout_ms);
    if(err == FzWifiOk) {
        parse_status_from_rx(w->rx_line, status_out);
        bool ok = false;
        if(!fz_json_get_bool(w->rx_line, "ok", &ok) || !ok) {
            err = FzWifiErrNoWifi;
        }
    }
    furi_mutex_release(w->mutex);
    return err;
}

FzWifiErr fz_wifi_http(FzWifi* w, const FzHttpRequest* req, FzHttpResponse* resp) {
    if(!w || !req || !req->method || !req->url || !resp) return FzWifiErrArgs;

    resp->http_status = 0;
    resp->body_len = 0;
    resp->total_len = 0;
    resp->truncated = false;
    resp->elapsed_ms = 0;
    resp->error[0] = '\0';
    if(resp->body && resp->body_cap > 0) {
        resp->body[0] = '\0';
    }

    uint32_t http_timeout = req->timeout_ms ? req->timeout_ms : FZ_WIFI_DEFAULT_HTTP_TIMEOUT_MS;
    size_t max_body = (resp->body && resp->body_cap > 1) ? (resp->body_cap - 1) : 0;
    if(max_body > FZ_WIFI_MAX_BODY_CAP) max_body = FZ_WIFI_MAX_BODY_CAP;

    furi_mutex_acquire(w->mutex, FuriWaitForever);
    uint32_t id = w->next_id++;
    size_t pos = 0;
    char head[128];
    snprintf(
        head,
        sizeof(head),
        "{\"id\":%lu,\"cmd\":\"http\",\"timeout_ms\":%lu,\"max_body\":%u,\"insecure_tls\":%s,\"method\":",
        (unsigned long)id,
        (unsigned long)http_timeout,
        (unsigned)max_body,
        req->insecure_tls ? "true" : "false");

    bool built = buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, head) &&
                 buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, req->method) &&
                 buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, ",\"url\":") &&
                 buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, req->url);

    if(built && req->headers && req->header_count > 0) {
        built = buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, ",\"headers\":{");
        size_t written_hdrs = 0;
        for(size_t i = 0; i < req->header_count && built; i++) {
            if(!req->headers[i].name || !req->headers[i].value) continue;
            if(written_hdrs > 0) built = buf_append_char(w->tx_buf, sizeof(w->tx_buf), &pos, ',');
            built = built &&
                    buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, req->headers[i].name) &&
                    buf_append_char(w->tx_buf, sizeof(w->tx_buf), &pos, ':') &&
                    buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, req->headers[i].value);
            written_hdrs++;
        }
        built = built && buf_append_char(w->tx_buf, sizeof(w->tx_buf), &pos, '}');
    }

    if(built && req->body && req->body[0]) {
        built = buf_append_raw(w->tx_buf, sizeof(w->tx_buf), &pos, ",\"body\":") &&
                buf_append_json_str(w->tx_buf, sizeof(w->tx_buf), &pos, req->body);
    }

    built = built && buf_append_char(w->tx_buf, sizeof(w->tx_buf), &pos, '}');

    if(!built) {
        furi_mutex_release(w->mutex);
        return FzWifiErrOverflow;
    }

    FzWifiErr err = send_and_wait_locked(w, id, http_timeout + FZ_WIFI_BRIDGE_OVERHEAD_MS);
    if(err != FzWifiOk) {
        furi_mutex_release(w->mutex);
        return err;
    }

    bool ok = false;
    if(!fz_json_get_bool(w->rx_line, "ok", &ok)) {
        furi_mutex_release(w->mutex);
        return FzWifiErrProtocol;
    }

    int32_t ms_val = 0;
    if(fz_json_get_int(w->rx_line, "ms", &ms_val) && ms_val >= 0) {
        resp->elapsed_ms = (uint32_t)ms_val;
    }

    if(!ok) {
        fz_json_get_string(w->rx_line, "error", resp->error, sizeof(resp->error));
        furi_mutex_release(w->mutex);
        if(strcmp(resp->error, "no_wifi") == 0) return FzWifiErrNoWifi;
        if(strcmp(resp->error, "timeout") == 0) return FzWifiErrTimeout;
        return FzWifiErrNetwork;
    }

    int32_t status = 0;
    int32_t total_len = 0;
    bool trunc = false;
    if(fz_json_get_int(w->rx_line, "status", &status)) {
        resp->http_status = (int)status;
    }
    if(fz_json_get_int(w->rx_line, "len", &total_len) && total_len >= 0) {
        resp->total_len = (size_t)total_len;
    }
    if(fz_json_get_bool(w->rx_line, "truncated", &trunc)) {
        resp->truncated = trunc;
    }

    if(resp->body && resp->body_cap > 0) {
        const char* body_val = json_find_top_level(w->rx_line, "body");
        if(body_val && *body_val == '"') {
            json_unescape_string(body_val, resp->body, resp->body_cap, &resp->body_len);
            if(resp->total_len > resp->body_len) {
                resp->truncated = true;
            }
        }
    }

    furi_mutex_release(w->mutex);
    return FzWifiOk;
}

const char* fz_wifi_err_str(FzWifiErr err) {
    switch(err) {
    case FzWifiOk: return "OK";
    case FzWifiErrArgs: return "ARGS";
    case FzWifiErrSerial: return "UART";
    case FzWifiErrTimeout: return "TMO";
    case FzWifiErrProtocol: return "PROTO";
    case FzWifiErrNoWifi: return "NOWIFI";
    case FzWifiErrNetwork: return "NET";
    case FzWifiErrOverflow: return "OVF";
    default: return "ERR";
    }
}
