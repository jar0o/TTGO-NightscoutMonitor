#pragma once

#include <math.h>
#include <stdio.h>
#include "Weather.h"

// Changes between nearby days, anchored to the observed day's UTC event times.
// NOAA solar equations, 90.833 degrees at the horizon. For Polish latitudes only.
// https://gml.noaa.gov/grad/solcalc/solareqns.PDF
inline int32_t solarSeconds(int dayIndex, double latitude, double longitude, bool sunrise) {
    constexpr double rad = 0.017453292519943295;
    const double g = 2 * 3.141592653589793 * dayIndex / 365.2425;
    const double eq = 229.18 * (0.000075 + 0.001868*cos(g) - 0.032077*sin(g)
                               - 0.014615*cos(2*g) - 0.040849*sin(2*g));
    const double decl = 0.006918 - 0.399912*cos(g) + 0.070257*sin(g)
        - 0.006758*cos(2*g) + 0.000907*sin(2*g) - 0.002697*cos(3*g) + 0.00148*sin(3*g);
    const double lat = latitude * rad;
    const double angle = acos((cos(90.833 * rad) - sin(lat)*sin(decl)) /
                              (cos(lat)*cos(decl))) / rad;
    return int32_t((720 - 4*(longitude + (sunrise ? angle : -angle)) - eq) * 60 + .5);
}

struct Sky {
    bool day;
    int16_t temperature;
    uint32_t start, finish;
    unsigned duration, counter, progress;
};

inline bool skyAt(const Weather &w, uint32_t now, int dayIndex, int32_t offset,
                  float latitude, float longitude, Sky &out) {
    if (!w.rise || w.set <= w.rise || !(latitude >= 48 && latitude <= 56) ||
        !(longitude >= 13 && longitude <= 25)) return false;
    const int shift = int((int64_t(now) + offset) / 86400 - (int64_t(w.rise) + w.offset) / 86400);
    if (shift < -1 || shift > 1) return false;
    auto event = [&](bool rise, int days) -> uint32_t {
        uint32_t base = rise ? w.rise : w.set;
        if (days == -shift) return base;
        int32_t delta = solarSeconds(dayIndex + days, latitude, longitude, rise)
                      - solarSeconds(dayIndex - shift, latitude, longitude, rise);
        return uint32_t(int64_t(base) + (days + shift) * 86400 + delta);
    };
    const uint32_t rise = event(true, 0), set = event(false, 0);
    const bool day = now >= rise && now < set;
    const uint32_t start = day ? rise : event(false, now < rise ? -1 : 0);
    const uint32_t finish = day ? set : event(true, now < rise ? 0 : 1);
    if (now < start || finish <= now || set <= rise) return false;
    out = {day, w.tenths, start, finish, unsigned((set - rise + 30) / 60),
           unsigned(day ? now/60 - rise/60 : (finish/60 > now/60 ? finish/60 - now/60 : 1)),
           unsigned((now - start) * 1000UL / (finish - start))};
    return true;
}

// Pixel layout shared by the device and the desktop preview. No framebuffer needed.
template<class Canvas>
void drawSky(Canvas &c, const Sky &v, const char *beginLabel, const char *endLabel) {
    constexpr uint16_t white = 0xffff, black = 0x0000;
    const uint16_t gold = 0xfe82, blue = 0x567f, coral = 0xfbaa;
    const uint16_t accent = v.day ? gold : blue;
    c.fillScreen(black);
    auto printAt = [&](int x, int y, const char *s, int size, uint16_t color) {
        while (*s) {
            c.drawChar(x, y, uint8_t(*s++), color, color, size);
            x += size * 6;
        }
    };
    char buf[18];
    unsigned temp = v.temperature < 0 ? -v.temperature : v.temperature;
    snprintf(buf, sizeof(buf), "%s%u,%u", v.temperature < 0 ? "-" : "", temp/10, temp%10);
    int size = strlen(buf) > 4 ? 2 : 3;
    printAt(6, size == 3 ? 5 : 9, buf, size, white);
    int x = 6 + strlen(buf)*size*6;
    c.fillCircle(x+2, 9, 3, white);
    c.fillCircle(x+2, 9, 1, black);
    printAt(x+8, 10, "C", 2, white);
    snprintf(buf, sizeof(buf), "DZIEN %uh%02u", v.duration/60, v.duration%60);
    int left = 236 - int(strlen(buf))*12;
    printAt(left, 10, buf, 2, gold);
    c.drawLine(left+52, 8, left+56, 5, gold); // acute accent
    c.drawLine(7, 31, 232, 31, 0x1926);

    if (!v.day) {
        const int stars[][2] = {{13,49},{33,67},{59,41},{193,48},{215,64},{228,40},{16,86},{220,90}};
        for (auto &s : stars) c.fillCircle(s[0], s[1], 1, 0x5352);
    }
    const int step = int(v.progress*300/1000);
    int mark = 0, markerY = 0;
    for (int i = 0; i <= 300; ++i) {
        const float a = i * (3.14159265f/300);
        const int x = int(120.5f - 92 * cosf(a));
        const int y = int(100.5f - 54 * sinf(a));
        if (i == step) { mark = x; markerY = y; }
        c.fillCircle(x, y, i <= step ? 2 : 1, i <= step ? accent : 0x3a0b);
    }
    c.fillCircle(28, 100, 4, v.day ? gold : coral);
    c.fillCircle(212, 100, 4, v.day ? coral : gold);
    c.fillCircle(mark, markerY, 10, black);
    c.fillCircle(mark, markerY, 7, v.day ? gold : white);
    if (v.day) {
        for (int i = -1; i <= 1; ++i)
            for (int j = -1; j <= 1; ++j)
                if (i || j) c.fillCircle(mark+i*(j?7:10), markerY+j*(i?7:10), 1, gold);
    } else c.fillCircle(mark+3, markerY-3, 6, black);

    if (v.day) {
        printAt(85, 65, "MINELO", 2, accent);
        c.drawLine(128, 79, 125, 81, accent);
        c.drawLine(125, 81, 129, 81, accent);
        c.drawLine(131, 74, 139, 69, accent);
    } else {
        printAt(67, 65, "WSCHOD ZA", 2, accent);
        c.drawLine(119, 63, 123, 60, accent);
    }
    snprintf(buf, sizeof(buf), "%uh%02u", v.counter/60, v.counter%60);
    printAt(121 - int(strlen(buf))*9, 86, buf, 3, white);
    auto eventLabel = [&](int x, bool up, const char *t) {
        const uint16_t color = up ? gold : coral;
        const int tip = up ? 115 : 128;
        c.drawLine(x, 115, x, 128, color);
        c.drawLine(x, tip, x - 4, tip + (up?4:-4), color);
        c.drawLine(x, tip, x + 4, tip + (up?4:-4), color);
        printAt(x + 10, 115, t, 2, color);
    };
    eventLabel(10, v.day, beginLabel);
    eventLabel(164, !v.day, endLabel);
}
