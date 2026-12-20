#pragma once

#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "Postcodes.h"
#include "Weather.h"
#include "Forecast.h"

#if !defined(TTGO_BUILD_CHECK) && !defined(TTGO_G7_PROBE) && __has_include("ttgo_weather_private.h")
#include "ttgo_weather_private.h"
#else
static constexpr char OPENWEATHER_KEY[] = "";
static constexpr char FIRST_POSTCODE[] = "";
#endif

extern const uint8_t caBundle[] asm("_binary_x509_crt_bundle_start");

struct Area {
    Postcode code;
    float latitude, longitude;
};

struct WeatherResult {
    uint32_t generation;
    Area area;
    Weather weather;
    bool unknownCode;
    Forecast upcoming;
};

template<size_t N, size_t M>
int openWeatherGet(String path, StaticJsonDocument<N> &doc, StaticJsonDocument<M> &filter) {
    if (!*OPENWEATHER_KEY) return -1;
    WiFiClientSecure tls;
    tls.setCACertBundle(caBundle);
    tls.setHandshakeTimeout(5);
    HTTPClient http;
    http.setConnectTimeout(4000);
    http.setTimeout(5000);
    http.useHTTP10(true);
    path += "&appid=";
    path += OPENWEATHER_KEY;
    if (!http.begin(tls, "https://api.openweathermap.org/" + path)) return -1;
    const int status = http.GET();
    if (status != HTTP_CODE_OK) return status;
    auto err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    return err ? -1 : HTTP_CODE_OK;
}

// Only the worker accesses this cache. Resolve a postcode once per change or reboot.
inline void getWeather(const Postcode &code, WeatherResult &out) {
    static Area cached = {};
    out.area.code = code;
    if (!code.valid()) return;
    if (!(cached.code == code)) {
        StaticJsonDocument<192> filter;
        filter["lat"] = true;
        filter["lon"] = true;
        filter["country"] = true;
        StaticJsonDocument<384> place;
        const int status = openWeatherGet(String("geo/1.0/zip?zip=") + code.text + ",PL", place, filter);
        out.unknownCode = status == HTTP_CODE_NOT_FOUND;
        if (status != HTTP_CODE_OK || place["country"] != "PL") return;
        const float lat = place["lat"] | 0.f;
        const float lon = place["lon"] | 0.f;
        if (!(lat >= 48 && lat <= 56 && lon >= 13 && lon <= 25)) return;
        cached = {code, lat, lon};
    }
    out.area = cached;
    StaticJsonDocument<384> filter;
    filter["main"]["temp"] = true;
    filter["sys"]["sunrise"] = true;
    filter["sys"]["sunset"] = true;
    filter["dt"] = true;
    filter["timezone"] = true;
    StaticJsonDocument<768> data;
    const String path = String("data/2.5/weather?lat=") + String(cached.latitude, 5) +
                        "&lon=" + String(cached.longitude, 5) + "&units=metric";
    if (openWeatherGet(path, data, filter) == HTTP_CODE_OK)
        parseWeather(data.as<JsonObjectConst>(), uint32_t(time(nullptr)), out.weather);
}

inline void getForecast(const Area &area, Forecast &upcoming) {
    StaticJsonDocument<512> filter;
    filter["list"][0]["dt"] = true;
    filter["list"][0]["main"]["temp"] = true;
    filter["list"][0]["weather"][0]["icon"] = true;
    filter["list"][0]["pop"] = true;
    StaticJsonDocument<2048> doc;
    const String path = String("data/2.5/forecast?lat=") + String(area.latitude, 5) +
                        "&lon=" + String(area.longitude, 5) + "&units=metric&cnt=4";
    if (openWeatherGet(path, doc, filter) == HTTP_CODE_OK)
        parseForecast(doc.as<JsonObjectConst>(), uint32_t(time(nullptr)), upcoming);
}
