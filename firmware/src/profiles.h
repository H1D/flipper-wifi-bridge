#pragma once

#include <stdint.h>
#include <string.h>

// The v1 NVS blob contains no pointers, compiler padding or unused passwords.
struct Profile {
    char ssid[33];
    char pass[65];
};

struct Profiles {
    static constexpr uint8_t capacity = 16;
    uint8_t count = 0;
    Profile entries[capacity] = {};

    int find(const char* ssid) const {
        for (int i = 0; i < count; ++i)
            if (!strcmp(entries[i].ssid, ssid)) return i;
        return -1;
    }

    bool valid() const {
        if (count > capacity) return false;
        for (int i = 0; i < count; ++i) {
            const auto& p = entries[i];
            if (!p.ssid[0] || p.ssid[32] || p.pass[64] || find(p.ssid) != i) return false;
        }
        return true;
    }

    const char* put(const char* ssid, const char* pass) {
        if (!ssid[0] || strlen(ssid) > 32 || strlen(pass) > 64) return "invalid_credentials";
        int i = find(ssid);
        if (i < 0) {
            if (count == capacity) return "profiles_full";
            i = count++;
        }
        entries[i] = {};
        strcpy(entries[i].ssid, ssid);
        strcpy(entries[i].pass, pass);
        return nullptr;
    }

    bool remove(const char* ssid) {
        int i = find(ssid);
        if (i < 0) return false;
        for (; i + 1 < count; ++i) entries[i] = entries[i+1];
        entries[--count] = {};
        return true;
    }
};
static_assert(sizeof(Profiles) == 1 + 98 * Profiles::capacity, "unexpected profile layout");
