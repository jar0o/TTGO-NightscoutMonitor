#pragma once

#include <ArduinoJson.h>
#include "Controls.h"

constexpr uint32_t WEATHER_POLL_MS = 15UL * 60 * 1000;
constexpr uint32_t WEATHER_MAX_AGE = 60UL * 60;

struct Weather {
    int16_t tenths;
    int32_t offset;
    uint32_t measured, rise, set;

    bool current(uint32_t now) const {
        return measured && (measured <= now || measured - now <= 60) &&
               (measured >= now || now - measured <= WEATHER_MAX_AGE);
    }

    bool sameDay(uint32_t now) const {
        return rise && set && (int64_t(rise) + offset) / 86400 == (int64_t(now) + offset) / 86400;
    }

    uint32_t daylightMinutes() const { return (set - rise + 30) / 60; }

    uint32_t localMinutes(uint32_t utc) const {
        return uint32_t(((int64_t(utc) + offset) % 86400) / 60);
    }
};

inline bool parseWeather(JsonObjectConst root, uint32_t now, Weather &out) {
    JsonVariantConst temp = root["main"]["temp"];
    if (!temp.is<double>() || !root["dt"].is<uint32_t>() || !root["timezone"].is<int32_t>())
        return false;
    const double c = temp.as<double>();
    const int32_t offset = root["timezone"].as<int32_t>();
    if (!(c >= -100 && c <= 70) || offset < -12 * 3600 || offset > 14 * 3600) return false;
    Weather fresh = {int16_t(c * 10 + (c < 0 ? -0.5 : 0.5)), offset, root["dt"].as<uint32_t>(), 0, 0};
    if (!fresh.current(now)) return false;
    const uint32_t rise = root["sys"]["sunrise"] | 0U;
    const uint32_t set = root["sys"]["sunset"] | 0U;
    // At high latitudes there may be no sunrise/sunset pair for a local date.
    if (rise && set > rise && set - rise <= 86400) {
        fresh.rise = rise;
        fresh.set = set;
    }
    out = fresh;
    return true;
}
