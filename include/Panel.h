#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <qrcode.h>
#include <time.h>
#include "Controls.h"
#include "Exchange.h"
#include "Sky.h"
#include "Forecast.h"

static_assert(TFT_BL == BACKLIGHT_PIN && TFT_BACKLIGHT_ON == HIGH,
              "Select TFT_eSPI Setup25 for the classic LilyGO T-Display");

struct Reading {
    int value;
    char arrow[3];
    uint32_t timestamp;
};

class Panel {
    TFT_eSPI screen;
    String lastTitle;
    String lastDetail;
    bool qrVisible = false;
    bool levelVisible = false;
    uint32_t levelAt = 0;
    time_t skyRefreshAt = 0;
    uint8_t level = DEFAULT_LEVEL;

    void text(const String &line, int x, int y, int size, uint16_t color) {
        screen.setTextColor(color, TFT_BLACK);
        screen.setTextSize(size);
        screen.setCursor(x, y);
        screen.print(line);
    }

    void drawQr(esp_qrcode_handle_t code) {
        int n = esp_qrcode_get_size(code);
        int scale = 123 / (n + 8);
        int side = (n + 8) * scale;
        int left = (124 - side) / 2;
        int top = (135 - side) / 2;
        screen.fillRect(left, top, side, side, TFT_WHITE);
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                if (esp_qrcode_get_module(code, x, y))
                    screen.fillRect(left + (x + 4) * scale, top + (y + 4) * scale,
                                    scale, scale, TFT_BLACK);
            }
        }
    }

    void clear() {
        screen.fillScreen(TFT_BLACK);
        qrVisible = false;
        lastTitle = "";
        lastDetail = "";
    }

public:
    void begin(uint8_t stored) {
        level = stored < LEVEL_COUNT ? stored : DEFAULT_LEVEL;
        screen.init();
        screen.setRotation(3);
        screen.setTextWrap(false);
        screen.fillScreen(TFT_BLACK);
        ledcSetup(0, 5000, 8);
        ledcAttachPin(BACKLIGHT_PIN, 0);
        ledcWrite(0, LEVELS[level]);
        notice("TTGO", "Szukam sieci...");
    }

    uint8_t brighten() {
        level = nextLevel(level);
        ledcWrite(0, LEVELS[level]);
        levelAt = millis();
        levelVisible = true;
        lastDetail = "";
        return level;
    }

    void notice(const String &title, const String &detail) {
        if (levelVisible && elapsed(millis(), levelAt, 1500)) levelVisible = false;
        String line = levelVisible ? String("Jasnosc ") + (level + 1) + "/5" : detail;
        if (lastTitle == title && lastDetail == line) return;
        clear();
        text(title, 8, 24, title.length() > 12 ? 2 : 3, TFT_WHITE);
        text(line, 8, 86, 2, TFT_CYAN);
        lastTitle = title;
        lastDetail = line;
    }

    void show(const Reading &reading, const char *status, bool pinned = false) {
        const time_t now = time(nullptr);
        const bool valid = reading.timestamp && now >= (time_t)reading.timestamp;
        const uint32_t age = valid ? (now - reading.timestamp) / 60 : 0;
        if (!valid) {
            notice(status, "Wi-Fi: trzymaj 5 s");
            return;
        }
        char clock[6];
        struct tm local;
        localtime_r(&now, &local);
        strftime(clock, sizeof(clock), "%H:%M", &local);
        String title = age > 20 ? "--" : String(reading.value);
        String arrow = age > 20 ? "" : reading.arrow;
        String line = String(clock) + "  " + (age > 20 ? String("20+") : String(age)) + " min";
        if (*status) line += "  !";
        if (pinned) line += " NS";
        if (levelVisible && elapsed(millis(), levelAt, 1500)) levelVisible = false;
        if (levelVisible) line = String("Jasnosc ") + (level + 1) + "/5";
        if (lastTitle == title + arrow && lastDetail == line) return;
        clear();
        text(title, 5, 12, 8, TFT_WHITE);
        text(arrow, 238 - arrow.length() * 36, 20, 6, TFT_WHITE);
        text(line, 8, 101, 2, *status || age > 20 ? TFT_ORANGE : TFT_CYAN);
        lastTitle = title + arrow;
        lastDetail = line;
    }

    void weather(const Weather &w, float lat, float lon, bool invalidCode) {
        if (invalidCode) return notice("Sprawdz kod", "Ustawienia Wi-Fi");
        if (levelVisible && !elapsed(millis(), levelAt, 1500)) return notice("Pogoda", "");
        levelVisible = false;
        const time_t now = time(nullptr);
        const String key = String(w.measured);
        if (lastTitle == "sky" && lastDetail == key &&
            now < skyRefreshAt && skyRefreshAt - now <= 60) return;
        struct tm local;
        localtime_r(&now, &local);
        Sky sky = {};
        if (!skyAt(w, uint32_t(now), local.tm_yday, local.tm_isdst > 0 ? 7200 : 3600, lat, lon, sky))
            return notice("Pogoda", "Brak danych");
        char beginLabel[6], endLabel[6];
        time_t start = sky.start, finish = sky.finish;
        localtime_r(&start, &local);
        strftime(beginLabel, sizeof(beginLabel), "%H:%M", &local);
        localtime_r(&finish, &local);
        strftime(endLabel, sizeof(endLabel), "%H:%M", &local);
        qrVisible = false;
        drawSky(screen, sky, beginLabel, endLabel);
        skyRefreshAt = sky.nextTick();
        lastTitle = "sky";
        lastDetail = key;
    }

    void forecast(const ForecastPoint *pair, uint32_t received) {
        if (levelVisible && !elapsed(millis(), levelAt, 1500)) return notice("Prognoza", "");
        levelVisible = false;
        const time_t now = time(nullptr);
        const String key = String(pair[0].timestamp) + "/" + String(received) + "/" + String(uint32_t(now)/60);
        if (lastTitle == "forecast" && lastDetail == key) return;
        struct tm today, local;
        localtime_r(&now, &today);
        char times[2][6];
        bool nextDay[2];
        for (int i = 0; i < 2; ++i) {
            time_t stamp = pair[i].timestamp;
            localtime_r(&stamp, &local);
            nextDay[i] = today.tm_yday != local.tm_yday || today.tm_year != local.tm_year;
            strftime(times[i], sizeof(times[i]), "%H:%M", &local);
        }
        qrVisible = false;
        drawForecast(screen, pair, times, nextDay);
        lastTitle = "forecast";
        lastDetail = key;
    }

    void currency(Slide slide, const Quote &q, bool fetchFailed, int pages) {
        const bool usd = slide == Slide::USD;
        const bool old = q.old(uint32_t(time(nullptr)));
        const char *pair = usd ? "USD/PLN" : "EUR/PLN";
        char number[16], date[16];
        snprintf(number, sizeof(number), "%lu,%04lu", (unsigned long)(q.price / 10000),
                 (unsigned long)(q.price % 10000));
        time_t stamp = q.timestamp;
        struct tm local;
        localtime_r(&stamp, &local);
        strftime(date, sizeof(date), "%d.%m %H:%M", &local);
        String title = String(pair) + number + String(pages);
        String line = String(date) + (fetchFailed ? "  BLAD" : old ? "  OPOZN." : "");
        if (levelVisible && elapsed(millis(), levelAt, 1500)) levelVisible = false;
        if (levelVisible) line = String("Jasnosc ") + (level + 1) + "/5";
        if (lastTitle == title && lastDetail == line) return;
        clear();
        text(pair, 9, 6, 3, usd ? TFT_CYAN : TFT_YELLOW);
        text(String(usd ? "2/" : "3/") + pages, 194, 9, 2, TFT_LIGHTGREY);
        text(number, 9, 43, strlen(number) > 6 ? 5 : 6, TFT_WHITE);
        text(line, 8, 109, 2, old || fetchFailed ? TFT_ORANGE : TFT_CYAN);
        lastTitle = title;
        lastDetail = line;
    }

    void setupCode(const char *ssid, const char *password, const char *status) {
        if (!qrVisible) {
            clear();
            // The QR encodes only the one-use setup AP. No router or API credentials.
            char data[80];
            snprintf(data, sizeof(data), "WIFI:T:WPA;S:%s;P:%s;;", ssid, password);
            static Panel *target;
            target = this;
            esp_qrcode_config_t config = {[](esp_qrcode_handle_t code) {
                target->drawQr(code);
            }, 4, ESP_QRCODE_ECC_MED};
            if (esp_qrcode_generate(&config, data) != ESP_OK)
                text("Wi-Fi", 14, 53, 2, TFT_WHITE);
            qrVisible = true;
            text("Wi-Fi", 130, 9, 2, TFT_WHITE);
            text(ssid, 130, 34, 1, TFT_WHITE);
            text(password, 130, 47, 1, TFT_WHITE);
            text("192.168.4.1", 130, 68, 1, TFT_CYAN);
            text("Wyjscie: 5 s", 130, 114, 1, TFT_LIGHTGREY);
        }
        if (levelVisible && elapsed(millis(), levelAt, 1500)) levelVisible = false;
        String line = levelVisible ? String("Jasnosc ") + (level + 1) + "/5" : String(status);
        if (lastDetail != line) {
            screen.fillRect(128, 84, 112, 22, TFT_BLACK);
            text(line, 130, 89, 1, TFT_YELLOW);
            lastDetail = line;
        }
    }
};
