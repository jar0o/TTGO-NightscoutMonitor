#include "Exchange.h"
#include <assert.h>
#include <stdio.h>

static void cycle(uint32_t t) {
    Carousel c;
    assert(c.update(t, true) == Slide::Nightscout);
    assert(c.update(t + 4999, true) == Slide::Nightscout);
    assert(c.update(t + 5000, true) == Slide::USD);
    assert(c.update(t + 9999, true) == Slide::USD);
    assert(c.update(t + 10000, true) == Slide::EUR);
    assert(c.update(t + 15000, true) == Slide::Nightscout);
    assert(c.update(t + 20000, true) == Slide::USD);
    assert(c.update(t + 20001, false) == Slide::Nightscout);
    assert(c.update(t + 44000, true) == Slide::Nightscout);
    assert(c.update(t + 49000, true) == Slide::USD);
    c.toggle();
    assert(c.pinned() && c.update(t + 49001, true) == Slide::Nightscout);
    assert(c.update(t + 55000, true) == Slide::Nightscout);
    c.toggle();
    assert(!c.pinned() && c.update(t + 61000, true) == Slide::Nightscout);
    assert(c.update(t + 66000, true) == Slide::USD);
}

int main() {
    cycle(0);
    cycle(UINT32_MAX-11500);
    assert(!elapsed(299999, 0, EXCHANGE_POLL_MS));
    assert(elapsed(300000, 0, EXCHANGE_POLL_MS));
    puts("PASS 5 s carousel, immediate return on failure, pin, rollover and 5 min interval");
    StaticJsonDocument<2048> doc;
    const char *input = R"({"success":true,"data":{"base":"PLN","rates":{"USD":0.2407793546150179,"EUR":0.22558617733881026},"quotes":{"USD":{"ts":1797631213806,"status":"live"},"EUR":{"ts":1797631213806,"status":"delayed"}}}})";
    assert(!deserializeJson(doc, input));
    Exchange q = {};
    constexpr uint32_t now = 1797631213;
    auto read = [&]() {return parseExchange(doc.as<JsonObjectConst>(), now, q);};
    assert(read());
    assert(q.usd.price == 41532 && q.eur.price == 44329);
    assert(!q.usd.old(now) && q.eur.old(now));
    assert(q.usd.old(now + QUOTE_MAX_AGE + 1));
    doc["data"]["rates"]["EUR"] = 0;
    assert(!read() && q.eur.price == 44329);
    doc["data"]["rates"]["EUR"] = 0.25;
    doc["data"]["quotes"]["USD"]["ts"] = 1797631200000ULL;
    assert(!read() && q.eur.price == 44329);
    doc["data"]["quotes"]["USD"]["ts"] = 1797639999000ULL;
    assert(!read());
    doc["data"]["quotes"]["USD"]["ts"] = 1797631214000ULL;
    assert(read() && q.eur.price == 40000);
    doc["data"]["base"] = "CHF";
    assert(!read());
    doc["data"]["base"] = "PLN";
    doc["data"]["rates"].remove("USD");
    assert(!read());
    puts("PASS both rates, PLN direction, rounding, stale and invalid responses, atomic updates");
}
