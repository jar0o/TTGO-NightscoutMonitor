#pragma once

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

struct ForecastPoint {
    uint32_t timestamp;
    int16_t tenths;
    uint8_t icon, probability;
    bool night;
};

struct Forecast {
    static constexpr unsigned CAPACITY = 4;
    ForecastPoint points[CAPACITY];
    unsigned count;
    uint32_t received;

    // Pick consecutive 3-hour slots nearest to now+3h and now+6h.
    // Always label them with the source times, including across midnight and DST.
    const ForecastPoint *select(uint32_t now) const {
        if (!received || now < received || now - received > 3600 || count > CAPACITY) return nullptr;
        const ForecastPoint *best = nullptr;
        uint32_t distance = 5401;
        for (unsigned i = 0; i + 1 < count; ++i) {
            uint32_t t = points[i].timestamp;
            if (t <= now || points[i+1].timestamp - t != 10800) continue;
            uint32_t delta = t - now;
            uint32_t diff = delta > 10800 ? delta - 10800 : 10800 - delta;
            if (diff < distance) {
                best = &points[i];
                distance = diff;
            }
        }
        return best;
    }
};

inline bool parseForecast(JsonObjectConst root, uint32_t now, Forecast &result) {
    Forecast next = {};
    for (JsonObjectConst row : root["list"].as<JsonArrayConst>()) {
        if (next.count == Forecast::CAPACITY) break;
        const char *id = row["weather"][0]["icon"] | "";
        if (!row["dt"].is<uint32_t>() || !row["main"]["temp"].is<double>() ||
            !row["pop"].is<double>() || strlen(id) != 3 || id[0] < '0' || id[0] > '9' ||
            id[1] < '0' || id[1] > '9' || (id[2] != 'n' && id[2] != 'd')) continue;
        const double t = row["main"]["temp"].as<double>();
        const double p = row["pop"].as<double>();
        if (!(t >= -100 && t <= 70 && p >= 0 && p <= 1)) continue;
        const uint8_t icon = (id[0]-'0')*10 + id[1]-'0';
        if (icon != 1 && icon != 2 && icon != 3 && icon != 4 && icon != 9 &&
            icon != 10 && icon != 11 && icon != 13 && icon != 50) continue;
        next.points[next.count++] = {row["dt"].as<uint32_t>(),
            int16_t(t * 10 + (t < 0 ? -0.5 : 0.5)), icon, uint8_t(p * 100 + 0.5), id[2] == 'n'};
    }
    next.received = now;
    if (!next.select(now)) return false;
    result = next;
    return true;
}

template<class Canvas>
void drawForecast(Canvas &c, const ForecastPoint *pair, const char times[2][6], const bool nextDay[2]) {
    const uint16_t white = 0xffff, snow = 0xc71f, cloud = 0xa61e, grey = 0x638f;
    const uint16_t gold = 0xfe82, blue = 0x567f, cyan = 0x36fc;
    c.fillScreen(0);
    c.drawLine(119, 5, 119, 129, 0x21a8);
    auto printAt = [&](int x, int y, const char *s, int size, uint16_t color) {
        while (*s) {
            c.drawChar(x, y, uint8_t(*s++), color, color, size);
            x += size * 6;
        }
    };
    auto puff = [&](int x, int y, uint16_t color) {
        c.fillCircle(x-15, y, 9, color);
        c.fillCircle(x+13, y-1, 10, color);
        c.fillCircle(x-2, y-6, 14, color);
        c.fillRect(x-15, y, 29, 10, color);
    };
    for (int i=0; i<2; ++i) {
        const ForecastPoint &q = pair[i];
        const int x = 60 + 120*i;
        printAt(x-29, 5, times[i], 2, q.night ? blue : gold);
        if (nextDay[i]) printAt(x+34, 7, "+1", 1, white);
        const bool clear = q.icon == 1;
        if (clear || q.icon == 2 || q.icon == 10) {
            int u = x + (clear ? 0 : 13), v = clear ? 48 : 38;
            if (q.night) {
                c.fillCircle(u,v,clear ? 16 : 12, snow);
                c.fillCircle(u+6,v-5,clear ? 14 : 10, 0);
                c.fillCircle(u+13,v-12,1,white);
                c.fillCircle(u+10,v,1,white);
            } else {
                c.fillCircle(u,v,clear ? 12 : 9,gold);
                for (int dx=-1; dx<=1; ++dx)
                    for (int dy=-1; dy<=1; ++dy)
                        if (dx || dy) {
                            int d = (dx && dy) ? (clear ? 13 : 10) : (clear ? 18 : 14);
                            c.fillCircle(u+dx*d,v+dy*d,2,gold);
                        }
            }
        }
        if (q.icon == 50) {
            for (int j=0; j<4; ++j) c.fillRect(x-23+(j%2)*7,34+j*9,40,4,j%2 ? grey : snow);
        } else if (!clear) {
            if (q.icon == 4) puff(x+7,45,grey);
            puff(x-(q.icon==4 ? 6 : 0),q.icon <= 4 ? 54 : 46,q.icon == 11 ? grey : cloud);
            if (q.icon == 9 || q.icon == 10) {
                for (int dx=-12; dx<=12; dx+=12) {
                    c.drawLine(x+dx+2,59,x+dx-2,67,blue);
                    c.drawLine(x+dx+3,59,x+dx-1,67,blue);
                }
            } else if (q.icon == 11) {
                for (int j=-1; j<=1; ++j) {
                    c.drawLine(x+j+3,49,x+j-5,59,gold);
                    c.drawLine(x+j-5,59,x+j+4,59,gold);
                    c.drawLine(x+j+4,59,x+j-4,69,gold);
                }
            } else if (q.icon == 13) {
                for (int dx=-13; dx<=13; dx+=13) {
                    c.drawLine(x+dx-3,60,x+dx+3,66,snow);
                    c.drawLine(x+dx-3,66,x+dx+3,60,snow);
                    c.drawLine(x+dx,59,x+dx,67,snow);
                }
            }
        }
        char text[16];
        const int value = q.tenths < 0 ? -q.tenths : q.tenths;
        snprintf(text,sizeof(text),"%s%d,%d",q.tenths < 0 ? "-" : "",value/10,value%10);
        int size = strlen(text) > 5 ? 2 : 3;
        int left = x - int(strlen(text))*3*size - 4;
        printAt(left,77,text,size,white);
        int deg = left + int(strlen(text))*6*size + 1;
        c.fillCircle(deg,79,3,white);
        c.fillCircle(deg,79,1,0);
        snprintf(text,sizeof(text),"%u%%",unsigned(q.probability));
        int start = x - int(strlen(text))*6 + 8;
        c.fillCircle(start-13,119,5,cyan);
        for (int j=0; j<9; ++j) c.fillRect(start-13-j/2,110+j,1+2*(j/2),1,cyan);
        printAt(start,111,text,2,cyan);
    }
}
