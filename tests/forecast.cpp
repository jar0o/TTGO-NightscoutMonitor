#include <assert.h>
#include <stdio.h>
#include "Forecast.h"
#include "Exchange.h"

int main() {
    // Relative offsets 2h, 5h, 8h and 11h. The second entry crosses midnight locally.
    const char *input=R"({"list":[{"dt":1800007200,"main":{"temp":-9.83},"pop":0,"weather":[{"icon":"03n"}]},{"dt":1800018000,"main":{"temp":9.55},"pop":0.27,"weather":[{"icon":"04n"}]},{"dt":1800028800,"main":{"temp":12},"pop":1,"weather":[{"icon":"11d"}]},{"dt":1800039600,"main":{"temp":4.04},"pop":0.01,"weather":[{"icon":"01d"}]}]})";
    const uint32_t t=1800000000U;
    StaticJsonDocument<2048> doc;
    assert(!deserializeJson(doc,input));
    Forecast f={};
    assert(parseForecast(doc.as<JsonObjectConst>(),t,f));
    const ForecastPoint *pair=f.select(t);
    assert(pair && pair[0].timestamp==t+7200 && pair[1].timestamp==t+18000);
    assert(pair[0].night && pair[0].icon==3 && pair[0].tenths==-98 && pair[0].probability==0);
    assert(pair[1].probability==27 && pair[1].tenths==96);
    pair=f.select(t+1900);
    assert(pair && pair[0].timestamp==t+18000 && pair[1].probability==100 && !pair[1].night);
    assert(!f.select(t+3601));
    const unsigned icons[] = {1, 2, 3, 4, 9, 10, 11, 13, 50};
    const char suffixes[] = {'d', 'n'};
    for (unsigned icon : icons) {
        for (char suffix : suffixes) {
            char code[4];
            snprintf(code, sizeof(code), "%02u%c", icon, suffix);
            doc["list"][0]["weather"][0]["icon"] = code;
            assert(parseForecast(doc.as<JsonObjectConst>(),t,f));
            pair=f.select(t);
            assert(pair && pair[0].icon==icon && pair[0].night==(suffix=='n'));
        }
    }
    puts("PASS all 18 OpenWeather forecast icon codes");
    doc["list"][1].remove("pop");
    assert(!parseForecast(doc.as<JsonObjectConst>(),t,f));
    assert(f.select(t) && f.select(t)[1].probability==27);
    puts("PASS nearest 3h/6h slots, temperatures, night, precipitation, missing values, expiration");
    Carousel c;
    assert(c.update(0,true,true,true)==Slide::Nightscout);
    assert(c.update(5000,true,true,true)==Slide::USD);
    assert(c.update(10000,true,true,true)==Slide::EUR);
    assert(c.update(15000,true,true,true)==Slide::Weather);
    assert(c.update(22999,true,true,true)==Slide::Weather);
    assert(c.update(23000,true,true,true)==Slide::Forecast);
    assert(c.update(27999,true,true,true)==Slide::Forecast);
    assert(c.update(28000,true,true,true)==Slide::Nightscout);
    assert(c.update(33000,false,true,true)==Slide::Weather);
    assert(c.update(41000,false,true,true)==Slide::Forecast);
    assert(c.update(41001,false,false,false)==Slide::Nightscout);
    puts("PASS 28-second cycle, 8-second sky, 5-second forecast, priority on failure");
}
