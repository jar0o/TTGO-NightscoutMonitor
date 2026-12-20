#pragma once

#include "Controls.h"

struct Postcode {
    char text[7];

    bool set(const char *raw) {
        const size_t n = strlen(raw);
        if (n != 5 && !(n == 6 && raw[2] == '-')) return false;
        Postcode next = {};
        next.text[2] = '-';
        for (size_t i = 0; i < 5; ++i) {
            char c = raw[i + (i >= 2 && n == 6)];
            if (c < '0' || c > '9') return false;
            next.text[i + (i >= 2)] = c;
        }
        *this = next;
        return true;
    }

    bool valid() const {
        Postcode normalized = {};
        return !text[6] && normalized.set(text) && !strcmp(normalized.text, text);
    }
    bool operator==(const Postcode &other) const {
        return !memcmp(text, other.text, sizeof(text));
    }
};

// Kept separately from the original Wi-Fi credentials. Index by SSID, never by scan order.
struct Postcodes {
    struct Entry {
        char ssid[33];
        Postcode code;
    };
    uint8_t count;
    Entry list[MAX_NETWORKS];

    bool valid() const {
        if (count > MAX_NETWORKS) return false;
        for (uint8_t i = 0; i < count; ++i) {
            if (!list[i].ssid[0] || !memchr(list[i].ssid, 0, sizeof(list[i].ssid)) ||
                    !list[i].code.valid()) return false;
        }
        return true;
    }

    Postcode lookup(const char *ssid) const {
        for (uint8_t i = 0; i < count; ++i)
            if (!strcmp(ssid, list[i].ssid)) return list[i].code;
        return {};
    }

    template<class Writer>
    bool save(const SavedNetworks &known, const char *ssid, const Postcode &value, Writer write) {
        if (value.text[0] && !value.valid()) return false;
        Postcodes next = {};
        bool matched = false;
        for (uint8_t i = 0; i < known.count; ++i) {
            const char *name = known.list[i].ssid;
            const bool target = !strcmp(ssid, name);
            matched |= target;
            Postcode code = target ? value : lookup(name);
            if (!code.text[0]) continue;
            Entry &entry = next.list[next.count++];
            strcpy(entry.ssid, name);
            entry.code = code;
        }
        if (!matched || !write(next)) return false;
        *this = next;
        return true;
    }
};
