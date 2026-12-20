#pragma once

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "Panel.h"
#include "OpenWeather.h"

#ifdef TTGO_BUILD_CHECK
static const char *WIFI_SSID = "";
static const char *WIFI_PASS = "";
static const char *NIGHTSCOUT_URL = "https://example.invalid/api/v1/entries.json?count=1";
#else
#include "secrets.h"
#endif

struct Result {
    uint32_t generation;
    Reading reading;
};

enum class Source { Nightscout, Exchange, Weather };

struct FetchRequest {
    uint32_t generation;
    Source source;
    Postcode code;
};

struct ExchangeResult {
    uint32_t generation;
    Exchange rates;
};

extern const uint8_t caBundle[] asm("_binary_x509_crt_bundle_start");

inline bool getLatest(Reading &reading) {
    if (strncmp(NIGHTSCOUT_URL, "https://", 8) != 0) return false;
    WiFiClientSecure tls;
    tls.setCACertBundle(caBundle);
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(6000);
    http.setTimeout(8000);
    http.useHTTP10(true);
    String url = NIGHTSCOUT_URL;
    if (url.indexOf("count=") < 0) url += url.indexOf('?') < 0 ? "?count=1" : "&count=1";
    if (!http.begin(tls, url) || http.GET() != HTTP_CODE_OK) return false;

    StaticJsonDocument<256> filter;
    filter[0]["sgv"] = true;
    filter[0]["direction"] = true;
    filter[0]["mills"] = true;
    filter[0]["date"] = true;
    StaticJsonDocument<1536> document;
    auto err = deserializeJson(document, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) return false;
    JsonObjectConst item = document[0].as<JsonObjectConst>();
    const int value = item["sgv"] | 0;
    uint64_t stamp = item["date"].as<uint64_t>();
    if (!stamp) stamp = item["mills"].as<uint64_t>();
    stamp /= 1000;
    if (value <= 0 || value > 999 || stamp < 1577836800ULL || stamp > uint64_t(time(nullptr))) return false;

    static const char *names[] = {"DoubleUp", "SingleUp", "FortyFiveUp", "Flat",
                                  "FortyFiveDown", "SingleDown", "DoubleDown"};
    static const char *symbols[] = {"^^", "^", "/", "->", "\\", "v", "vv"};
    const char *direction = item["direction"] | "";
    const char *arrow = "?";
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        if (!strcmp(direction, names[i])) arrow = symbols[i];
    }
    reading.value = value;
    reading.timestamp = uint32_t(stamp);
    strcpy(reading.arrow, arrow);
    return true;
}

// Public reference rates only. Use a separate HTTPS client with no Nightscout settings.
inline bool getExchange(Exchange &rates) {
    WiFiClientSecure tls;
    tls.setCACertBundle(caBundle);
    tls.setHandshakeTimeout(5);
    HTTPClient http;
    http.setConnectTimeout(4000);
    http.setTimeout(5000);
    http.useHTTP10(true);
    if (!http.begin(tls, "https://currency-converter.live/api/v1/cross?base=PLN&symbols=USD,EUR"))
        return false;
    http.addHeader("Accept", "application/json");
    if (http.GET() != HTTP_CODE_OK) return false;
    StaticJsonDocument<512> filter;
    filter["success"] = true;
    filter["data"]["base"] = true;
    for (const char *code : {"USD", "EUR"}) {
        filter["data"]["rates"][code] = true;
        filter["data"]["quotes"][code]["ts"] = true;
        filter["data"]["quotes"][code]["status"] = true;
    }
    StaticJsonDocument<1024> doc;
    auto error = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    return !error && parseExchange(doc.as<JsonObjectConst>(), uint32_t(time(nullptr)), rates);
}

// The screen and button stay responsive even when DNS, TLS or HTTP time out.
// Only the main loop mutates UI state. Discard results from previous connections.
class Reader {
    QueueHandle_t requests = nullptr;
    QueueHandle_t results = nullptr;
    QueueHandle_t exchangeResults = nullptr;
    QueueHandle_t weatherResults = nullptr;
    static void worker(void *context) {
        Reader &self = *static_cast<Reader *>(context);
        for (;;) {
            FetchRequest request = {};
            xQueueReceive(self.requests, &request, portMAX_DELAY);
            if (request.source == Source::Weather) {
                WeatherResult reply = {};
                reply.generation = request.generation;
                getWeather(request.code, reply);
                if (reply.weather.measured) getForecast(reply.area, reply.upcoming);
                xQueueOverwrite(self.weatherResults, &reply);
            } else if (request.source == Source::Exchange) {
                ExchangeResult reply = {request.generation, {}};
                getExchange(reply.rates);
                xQueueOverwrite(self.exchangeResults, &reply);
            } else {
                Result reply = {request.generation, {}};
                if (!getLatest(reply.reading)) reply.reading = {};
                xQueueOverwrite(self.results, &reply);
            }
        }
    }

public:
    bool start() {
        requests = xQueueCreate(1, sizeof(FetchRequest));
        results = xQueueCreate(1, sizeof(Result));
        exchangeResults = xQueueCreate(1, sizeof(ExchangeResult));
        weatherResults = xQueueCreate(1, sizeof(WeatherResult));
        return requests && results && exchangeResults && weatherResults &&
            xTaskCreate(worker, "nightscout", 12288, this, 1, nullptr) == pdPASS;
    }
    void request(uint32_t generation) {
        FetchRequest request = {generation, Source::Nightscout, {}};
        xQueueOverwrite(requests, &request);
    }
    // A background fetch never displaces a pending Nightscout request.
    bool enqueue(uint32_t generation, Source source, Postcode code = {}) {
        FetchRequest request = {generation, source, code};
        return xQueueSend(requests, &request, 0) == pdTRUE;
    }
    bool poll(Result &reply) { return xQueueReceive(results, &reply, 0) == pdTRUE; }
    bool poll(ExchangeResult &reply) { return xQueueReceive(exchangeResults, &reply, 0) == pdTRUE; }
    bool poll(WeatherResult &reply) { return xQueueReceive(weatherResults, &reply, 0) == pdTRUE; }
};
