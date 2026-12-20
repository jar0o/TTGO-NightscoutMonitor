#pragma once

#include <stdint.h>
#include <string.h>

// The classic T-Display uses GPIO35 (external pull-up) and GPIO0 (BOOT).
constexpr int BUTTON_PIN = 35;
constexpr int BACKLIGHT_PIN = 4;
constexpr uint8_t LEVELS[] = {10, 30, 60, 120, 220};
constexpr uint8_t LEVEL_COUNT = sizeof(LEVELS) / sizeof(LEVELS[0]);
constexpr uint8_t DEFAULT_LEVEL = 2;
constexpr uint32_t HOLD_MS = 5000;
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t PORTAL_MS = 180000;
constexpr uint32_t POLL_MS = 60000;

inline bool elapsed(uint32_t now, uint32_t since, uint32_t duration) {
    return uint32_t(now - since) >= duration;
}

enum class Gesture { None, Tap, Hold };

class Button {
    bool sampled = false;
    bool pressed = false;
    bool handled = false;
    uint32_t changedAt = 0;
    uint32_t pressedAt = 0;
public:
    Gesture update(bool down, uint32_t now) {
        if (down != sampled) {
            sampled = down;
            changedAt = now;
        }
        if (sampled != pressed && elapsed(now, changedAt, DEBOUNCE_MS)) {
            pressed = sampled;
            if (pressed) {
                pressedAt = changedAt;
                handled = false;
            } else if (!handled) {
                return elapsed(changedAt, pressedAt, HOLD_MS) ? Gesture::Hold : Gesture::Tap;
            }
        }
        if (pressed && down && !handled && elapsed(now, pressedAt, HOLD_MS)) {
            handled = true;
            return Gesture::Hold;
        }
        return Gesture::None;
    }
};

inline uint8_t nextLevel(uint8_t index) {
    return (index + 1) % LEVEL_COUNT;
}

struct Network {
    char ssid[33];
    char password[64];

    bool valid() const {
        return ssid[0] && memchr(ssid, 0, sizeof(ssid))
            && memchr(password, 0, sizeof(password)) && strlen(password) >= 8;
    }

    bool set(const char *name, const char *key) {
        if (!name || !key || !*name || strlen(name) >= sizeof(ssid)
                || strlen(key) < 8 || strlen(key) >= sizeof(password)) return false;
        *this = {};
        strcpy(ssid, name);
        strcpy(password, key);
        return true;
    }
};

constexpr uint8_t MAX_NETWORKS = 10;
struct SavedNetworks {
    uint8_t count;
    Network list[MAX_NETWORKS];

    bool valid() const {
        if (count > MAX_NETWORKS) return false;
        for (uint8_t i = 0; i < count; ++i) if (!list[i].valid()) return false;
        return true;
    }

    // One NVS blob. Keep the previous credentials intact until validation and commit.
    template<class Writer>
    bool remember(const Network &candidate, Writer write) {
        if (!candidate.valid()) return false;
        SavedNetworks next = {};
        next.list[next.count++] = candidate;
        for (uint8_t i = 0; i < count && next.count < MAX_NETWORKS; ++i) {
            if (strcmp(list[i].ssid, candidate.ssid)) next.list[next.count++] = list[i];
        }
        if (!write(next)) return false;
        *this = next;
        return true;
    }
};
