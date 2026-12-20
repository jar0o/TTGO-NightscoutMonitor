#include <assert.h>
#include <stdio.h>
#include "Postcodes.h"
#include "Exchange.h"
#include "Sky.h"

int main() {
    assert(!elapsed(899999, 0, WEATHER_POLL_MS));
    assert(elapsed(900000, 0, WEATHER_POLL_MS));
    assert(elapsed(899899, UINT32_MAX-100, WEATHER_POLL_MS));
    puts("PASS 15-minute weather and forecast interval, including timer rollover");
    Postcode a = {}, b = {};
    assert(a.set("00111") && !strcmp(a.text,"00-111") && a.valid());
    assert(b.set("11-222") && b.valid());
    const char *bad[] = {"1", "1a-111", "00+111", "01-00", "01-0000", "012-00", ""};
    for (const char *s : bad)
        assert(!a.set(s));
    SavedNetworks wifi = {};
    wifi.count = 2;
    wifi.list[0].set("home", "not-a-secret");
    wifi.list[1].set("holiday", "not-a-secret");
    Postcodes codes = {}, stored = {};
    auto ok = [&](const Postcodes &next) { stored=next; return true; };
    assert(!codes.save(wifi, "unknown", a, ok));
    assert(codes.save(wifi, "home", a, ok) && codes.save(wifi, "holiday", b, ok));
    assert(stored.valid() && stored.lookup("home")==a && stored.lookup("holiday")==b);
    assert(!codes.save(wifi, "home", b, [](const Postcodes &) {return false;}));
    assert(codes.lookup("home")==a && !codes.lookup("new").valid());
    assert(codes.save(wifi, "home", {}, ok) && !stored.lookup("home").valid());
    assert(stored.lookup("holiday")==b);
    stored.list[0].code.text[6] = 'x';
    assert(!stored.valid());
    puts("PASS postal codes, validation, separate networks, NVS failure, removal, corrupted record");

    StaticJsonDocument<768> doc;
    const char *input=R"({"main":{"temp":-1.24},"sys":{"sunrise":1797748920,"sunset":1797776640},"dt":1797760800,"timezone":3600})";
    assert(!deserializeJson(doc,input));
    Weather w = {};
    assert(parseWeather(doc.as<JsonObjectConst>(),1797760800,w));
    assert(w.tenths==-12 && w.daylightMinutes()==462);
    assert(w.localMinutes(w.rise)==462 && w.localMinutes(w.set)==924);
    assert(w.current(w.measured+3600) && !w.current(w.measured+3601));
    doc["main"].remove("temp");
    assert(!parseWeather(doc.as<JsonObjectConst>(),1797760800,w));
    Sky v = {};
    auto frame = [&](uint32_t t, int doy=353, int offset=3600) {
        assert(skyAt(w,t,doy,offset,52.22,20.98,v));
        assert(v.start<=t && t<v.finish && v.progress<1000);
        assert(v.nextTick()>t && v.nextTick()<=t+60 && v.nextTick()<=v.finish);
    };
    frame(w.rise-1); assert(!v.day && v.counter==1 && v.nextTick()==w.rise);
    frame(w.rise); assert(v.day && v.counter==462 && v.duration==462 && v.progress==0);
    frame(w.rise+208*60); assert(v.day && v.counter==254 && v.progress==450);
    frame(w.set-1); assert(v.day && v.counter==1 && v.nextTick()==w.set);
    // A real sunset rarely falls on a whole minute.
    w.set += 37;
    frame(w.set-61); assert(v.counter==2 && v.nextTick()==w.set-60);
    frame(w.set-60); assert(v.counter==1 && v.nextTick()==w.set);
    frame(w.set-1); assert(v.day && v.counter==1 && v.progress==999);
    frame(w.set); assert(!v.day && v.start==w.set && v.finish>w.rise+86000);
    uint32_t tomorrow=v.finish;
    frame(1797724800+23*3600+2,354); assert(!v.day && v.finish==tomorrow);
    assert(!skyAt(w,w.set,353,3600,0,0,v));
    // The change to summer time must not add another hour to the UTC countdown.
    frame(w.rise-1800,87,7200); assert(v.counter==30);
    puts("PASS temperature, freshness, daylight, boundaries, countdown, midnight and UTC offsets");

    Carousel c;
    assert(c.update(0,true,false)==Slide::Nightscout);
    assert(c.update(5000,true,true)==Slide::USD);
    assert(c.update(10000,true,true)==Slide::EUR);
    assert(c.update(15000,true,true)==Slide::Weather);
    assert(c.update(20000,true,true)==Slide::Weather);
    assert(c.update(22999,true,true)==Slide::Weather);
    assert(c.update(23000,true,true)==Slide::Nightscout);
    assert(c.update(27999,true,true)==Slide::Nightscout);
    assert(c.update(28000,false,true)==Slide::Weather);
    assert(c.update(28001,false,false)==Slide::Nightscout);
    c.toggle();
    assert(c.update(30001,true,true)==Slide::Nightscout && c.pinned());
    puts("PASS 5/5/5/8 s cycle, optional weather, FX unavailable, pinning and fallback");
}
