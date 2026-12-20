#pragma once

#include <ArduinoJson.h>
#include "Controls.h"

constexpr uint32_t SLIDE_MS = 5000;
constexpr uint32_t WEATHER_SLIDE_MS = 8000;
constexpr uint32_t EXCHANGE_POLL_MS = 300000;
constexpr uint32_t QUOTE_MAX_AGE = 360; // Source age in seconds, including a minute of polling slack.

struct Quote {
    uint32_t price;     // PLN per one unit, in 1/10000 PLN
    uint32_t timestamp; // Source observation, in seconds since epoch
    bool delayed;

    bool old(uint32_t now) const {
        return !timestamp || delayed || now < timestamp || now - timestamp > QUOTE_MAX_AGE;
    }
};

struct Exchange {
    Quote usd, eur;

    bool accept(const Exchange &next) {
        if (!next.usd.timestamp || !next.eur.timestamp ||
            next.usd.timestamp < usd.timestamp || next.eur.timestamp < eur.timestamp) return false;
        *this = next;
        return true;
    }
};

// The endpoint returns foreign units per PLN. Invert once, then round for the display.
inline bool parseExchange(JsonObjectConst root, uint32_t now, Exchange &result) {
    JsonObjectConst data = root["data"];
    if (!root["success"].as<bool>() || data["base"] != "PLN") return false;
    auto read = [&](const char *symbol, Quote &q) {
        JsonVariantConst rate = data["rates"][symbol];
        JsonObjectConst meta = data["quotes"][symbol];
        const double perPln = rate.as<double>();
        const uint64_t ts = meta["ts"].as<uint64_t>() / 1000;
        if (!rate.is<double>() || !(perPln > 0.01 && perPln < 10.0) ||
            ts < 1577836800ULL || ts > uint64_t(now) + 60) return false;
        const char *status = meta["status"] | "";
        q = {uint32_t(10000.0 / perPln + 0.5), uint32_t(ts),
             strcmp(status, "live") != 0 && strcmp(status, "fresh") != 0};
        return true;
    };
    Exchange next = {};
    if (!read("USD", next.usd) || !read("EUR", next.eur)) return false;
    return result.accept(next);
}

enum class Slide { Nightscout, USD, EUR, Weather, Forecast };

class Carousel {
    Slide current = Slide::Nightscout;
    uint32_t changed = 0;
    bool paused = false;
    bool active = false;
public:
    bool pinned() const { return paused; }
    void toggle() { paused = !paused; active = false; }

    Slide update(uint32_t now, bool exchange, bool weather = false, bool forecast = false) {
        const bool available = exchange || weather;
        if (!available || paused || !active || (current == Slide::Weather && !weather) ||
            (current == Slide::Forecast && (!weather || !forecast)) ||
            ((current == Slide::USD || current == Slide::EUR) && !exchange)) {
            active = available && !paused;
            changed = now;
            current = Slide::Nightscout;
        } else if (elapsed(now, changed, current == Slide::Weather ? WEATHER_SLIDE_MS : SLIDE_MS)) {
            switch (current) {
                case Slide::Nightscout: current = exchange ? Slide::USD : Slide::Weather; break;
                case Slide::USD: current = Slide::EUR; break;
                case Slide::EUR: current = weather ? Slide::Weather : Slide::Nightscout; break;
                case Slide::Weather: current = forecast ? Slide::Forecast : Slide::Nightscout; break;
                default: current = Slide::Nightscout; break;
            }
            changed = now;
        }
        return current;
    }
};
