#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <Preferences.h>
#include "Nightscout.h"
#include "PortalPage.h"
#ifdef TTGO_G7_PROBE
#include "G7Probe.h"
G7Probe probe;
#else
Button modeButton;
Carousel carousel;
Exchange exchange = {};
bool exchangeRequested = false;
bool exchangeFailed = false;
uint32_t requestedAt = 0;
#endif

enum class Phase { Idle, Scanning, Joining, Clock, Checking, Online, Saved };

Panel panel;
Button button;
Reader reader;
Preferences prefs;
SavedNetworks known = {};
Network candidate = {};
Postcodes postcodes = {};
Postcode candidateCode = {}, activeCode = {};
bool changeCode = false, codeOnly = false, codeSaveFailed = false, seedPending = false;
WeatherResult weather = {};
bool weatherRequested = false;
uint32_t weatherAt = 0;
Reading last = {};
const IPAddress setupIP(192, 168, 4, 1);
WebServer server(setupIP, 80);
DNSServer dns;

Phase phase = Phase::Idle;
uint32_t changedAt = 0, openedAt = 0, generation = 0;
uint8_t nextSlot = 0;
bool visible[MAX_NETWORKS] = {};
bool portal = false;
bool ready = false;
String apName, apKey, formToken;
const char *problem = "";
const char *message = "";

void enter(Phase newPhase) {
    phase = newPhase;
    changedAt = millis();
    // Fixed labels only. Never log the network name, API URL or the response.
    switch (phase) {
        case Phase::Clock: Serial.println("TTGO wifi connected"); break;
        case Phase::Checking: Serial.println("TTGO checking service"); break;
        case Phase::Saved: Serial.println("TTGO profile saved"); break;
        default: break;
    }
}

String randomText(unsigned length) {
    const char chars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    String result;
    result.reserve(length);
    while (length--) result += chars[esp_random() & 31];
    return result;
}

String htmlEscape(String s) {
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace(">", "&gt;");
    s.replace("\"", "&quot;");
    s.replace("'", "&#39;");
    return s;
}

bool hasProfile(const String &ssid) {
    for (uint8_t i = 0; i < known.count; ++i)
        if (ssid == known.list[i].ssid) return true;
    return false;
}

bool storePostcode(const char *ssid, const Postcode &code) {
    return postcodes.save(known, ssid, code, [](const Postcodes &next) {
        return prefs.putBytes("postcodes", &next, sizeof(next)) == sizeof(next);
    });
}

void selectPostcode(const String &ssid) {
    if (seedPending) {
        seedPending = false;
        Postcode first = {};
        if (first.set(FIRST_POSTCODE) && !storePostcode(ssid.c_str(), first))
            Serial.println("TTGO weather setting failed");
    }
    const Postcode selected = postcodes.lookup(ssid.c_str());
    if (!(activeCode == selected)) {
        activeCode = selected;
        weather = {};
        weatherRequested = false;
    }
}

void noCache() {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Content-Security-Policy",
                      "default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; frame-ancestors 'none'");
}

void redirectHome() {
    server.sendHeader("Location", "http://192.168.4.1/");
    noCache();
    server.send(303, "text/plain", "");
}

bool fromSetup() {
    return portal && server.client().localIP() == setupIP &&
        (server.hostHeader() == "192.168.4.1" || server.hostHeader() == "192.168.4.1:80");
}

void formPage() {
    if (!fromSetup()) return redirectHome();
    noCache();
    if (phase == Phase::Saved) {
        if (codeOnly || codeSaveFailed) {
            String result = F("<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
                              "<body style='padding:24px;font:18px system-ui'>");
            result += codeSaveFailed ? "Sieć zapisana. Nie udało się zapisać ustawienia pogody." :
                candidateCode.valid() ? "Kod zapisany. TTGO pobierze pogodę po połączeniu." :
                                        "Kod usunięty. Pogoda wyłączona dla tej sieci.";
            server.send(200, "text/html; charset=utf-8", result + "</body>");
            return;
        }
        server.send(200, "text/html; charset=utf-8",
            F("<meta name=viewport content='width=device-width,initial-scale=1'>"
              "<body style='padding:24px;font:18px system-ui'><h2>Sieć zapisana</h2>"
              "TTGO połączył się z Nightscout. Możesz zamknąć tę stronę.</body>"));
        return;
    }
    if (phase != Phase::Idle) {
        server.send_P(200, "text/html; charset=utf-8", WAIT_PAGE);
        return;
    }
    String page;
    page.reserve(8500);
    page += FPSTR(FORM_START);
    if (*message) page += String("<p id='error'>") + message + "</p>";
    page += F("<form action='/save' method='post'><input type='hidden' name='session' value='");
    page += formToken;
    page += F("'><label for='wifi'>Nazwa sieci</label><select name='wifi' id='wifi'>"
              "<option value=''>Wybierz sieć</option>");
    int n = WiFi.scanComplete();
    unsigned shown = 0;
    for (int i = 0; i < n && shown < 20; ++i) {
        String name = WiFi.SSID(i);
        if (!name.length() || WiFi.encryptionType(i) == WIFI_AUTH_OPEN) continue;
        bool duplicate = false;
        for (int j = 0; j < i; ++j) if (WiFi.SSID(j) == name) duplicate = true;
        if (duplicate) continue;
        const String encoded = htmlEscape(name);
        page += "<option value=\"" + encoded + "\">" + encoded;
        if (hasProfile(name)) {
            page += " · zapisana";
            Postcode code = postcodes.lookup(name.c_str());
            if (code.valid()) page += String(" · ") + code.text;
        }
        page += "</option>";
        ++shown;
    }
    page += FPSTR(FORM_END);
    server.send(200, "text/html; charset=utf-8", page);
}

void connectTo(const Network &net) {
    ++generation;
    WiFi.disconnect(false, true);
    WiFi.begin(net.ssid, net.password);
    enter(Phase::Joining);
}

void savePage() {
    if (!fromSetup() || !formToken.length() || server.arg("session") != formToken) {
        server.send(403, "text/plain", "Invalid session");
        return;
    }
    if (phase != Phase::Idle) return redirectHome();
    String ssid = server.arg("manual");
    if (!ssid.length()) ssid = server.arg("wifi");
    String password = server.arg("password");
    String zip = server.arg("zip");
    zip.trim();
    const bool remove = server.arg("remove") == "1";
    changeCode = remove || zip.length();
    candidateCode = {};
    codeOnly = codeSaveFailed = false;
    if (ssid.length() != strlen(ssid.c_str()) || zip.length() != strlen(zip.c_str()) ||
            (zip.length() && (remove || !candidateCode.set(zip.c_str())))) {
        message = "Wpisz kod w formacie 00-000 albo zaznacz usunięcie kodu.";
        return redirectHome();
    }
    if (!password.length() && hasProfile(ssid) && changeCode) {
        if (!storePostcode(ssid.c_str(), candidateCode)) {
            message = "Nie udało się zapisać ustawień pogody.";
            return redirectHome();
        }
        codeOnly = true;
        seedPending = false;
        message = "";
        enter(Phase::Saved);
        return formPage();
    }
    if (ssid.length() != strlen(ssid.c_str()) || password.length() != strlen(password.c_str())
            || !candidate.set(ssid.c_str(), password.c_str())) {
        message = "Wybierz sieć (1–32 bajty) i wpisz hasło (8–63 bajty).";
        return redirectHome();
    }
    message = "";
    openedAt = millis();
    noCache();
    server.send_P(200, "text/html; charset=utf-8", WAIT_PAGE);
    connectTo(candidate);
}

void scan() {
    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
        enter(Phase::Scanning);
        return;
    }
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
    enter(Phase::Scanning);
}

void refreshNetworks() {
    if (fromSetup() && phase == Phase::Idle) scan();
    redirectHome();
}

void resumeMonitor() {
    bool connected = phase == Phase::Saved && !codeOnly && WiFi.status() == WL_CONNECTED;
    if (portal) {
        portal = false;
        server.stop();
        dns.stop();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        apName = apKey = formToken = "";
        candidate = {};
        message = "";
    }
    if (connected) {
        selectPostcode(WiFi.SSID());
        nextSlot = known.count;
        WiFi.scanDelete();
        problem = "";
        enter(Phase::Online);
    } else if (known.count) {
        WiFi.disconnect(false, true);
        problem = "Szukam sieci";
        scan();
    } else {
        WiFi.disconnect(false, true);
        problem = "Dodaj Wi-Fi";
        enter(Phase::Idle);
    }
}

void openPortal() {
    changeCode = codeOnly = codeSaveFailed = false;
    ++generation;
    WiFi.disconnect(false, true);
    WiFi.mode(WIFI_AP_STA);
    apName = "TTGO-" + randomText(6);
    apKey = randomText(16);
    formToken = randomText(24);
    if (!WiFi.softAPConfig(setupIP, setupIP, IPAddress(255,255,255,0)) ||
        !WiFi.softAP(apName.c_str(), apKey.c_str(), 1, 0, 1)) {
        WiFi.mode(WIFI_STA);
        problem = "Blad AP";
        enter(Phase::Idle);
        return;
    }
    portal = true;
    Serial.println("TTGO setup opened");
    openedAt = millis();
    server.begin();
    dns.start(53, "*", setupIP);
    scan();
}

void trySaved() {
    while (nextSlot < known.count) {
        uint8_t slot = nextSlot++;
        if (visible[slot]) {
            problem = "Lacze Wi-Fi";
            connectTo(known.list[slot]);
            return;
        }
    }
    problem = "Brak sieci";
    enter(Phase::Idle);
}

void connectionFailed(const char *reason) {
    Serial.println("TTGO connection failed");
    ++generation;
    WiFi.disconnect(false, true);
    if (portal) {
        candidate = {};
        message = reason;
        enter(Phase::Idle);
    } else {
        trySaved();
    }
}

void checkServer() {
    reader.request(++generation);
    enter(Phase::Checking);
}

void afterScan(int count) {
    if (portal) {
        enter(Phase::Idle);
        return;
    }
    nextSlot = 0;
    for (uint8_t i = 0; i < known.count; ++i) {
        visible[i] = count < 0;
        for (int j = 0; j < count; ++j) {
            if (WiFi.SSID(j) == known.list[i].ssid && WiFi.encryptionType(j) != WIFI_AUTH_OPEN)
                visible[i] = true;
        }
    }
    WiFi.scanDelete();
    trySaved();
}

void updateNetwork() {
    uint32_t now = millis();
    if (portal) {
        if (elapsed(now, openedAt, PORTAL_MS)) return resumeMonitor();
        dns.processNextRequest();
        server.handleClient();
        now = millis();
    }
    if (phase == Phase::Idle) {
        if (!portal && known.count && elapsed(now, changedAt, 20000)) scan();
        return;
    }
    if (phase == Phase::Scanning) {
        int count = WiFi.scanComplete();
        if (count != WIFI_SCAN_RUNNING) afterScan(count);
        return;
    }
    if (phase == Phase::Joining) {
        const Network &target = portal ? candidate : known.list[nextSlot - 1];
        if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == target.ssid &&
            WiFi.localIP() != IPAddress(0,0,0,0)) {
            configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
            enter(Phase::Clock);
        } else if (elapsed(now, changedAt, 17000)) {
            connectionFailed("Brak połączenia. Sprawdź hasło i zasięg sieci 2,4 GHz.");
        }
        return;
    }
    if (phase == Phase::Saved) {
        if (elapsed(now, changedAt, 7000)) resumeMonitor();
        return;
    }
    if (WiFi.status() != WL_CONNECTED)
        return connectionFailed("Połączenie przerwane. Spróbuj ponownie.");
    if (phase == Phase::Clock) {
        if (time(nullptr) > 1577836800) checkServer();
        else if (elapsed(now, changedAt, 20000))
            connectionFailed("Brak synchronizacji czasu. Sprawdź dostęp do internetu.");
        return;
    }
    if (phase == Phase::Online) {
        if (elapsed(now, changedAt, POLL_MS)) checkServer();
        return;
    }
    Result result = {};
    if (reader.poll(result) && result.generation == generation) {
        if (result.reading.timestamp) {
            if (portal) {
                if (WiFi.SSID() != candidate.ssid ||
                        !known.remember(candidate, [](const SavedNetworks &updated) {
                            return prefs.putBytes("profiles", &updated, sizeof(updated)) == sizeof(updated);
                        })) {
                    return connectionFailed("Nie udało się zapisać ustawień. Poprzednia lista pozostała bez zmian.");
                }
                seedPending = false;
                Postcode code = changeCode ? candidateCode : postcodes.lookup(candidate.ssid);
                codeSaveFailed = !storePostcode(candidate.ssid, code);
            } else selectPostcode(WiFi.SSID());
            last = result.reading;
            problem = "";
            Serial.println("TTGO response validated");
            enter(portal ? Phase::Saved : Phase::Online);
            return;
        }
    } else if (!elapsed(now, changedAt, 32000)) return;

    if (portal)
        return connectionFailed("Wi-Fi działa, ale Nightscout nie odpowiedział prawidłowo. Sieci nie zapisano.");
    // A hotel or guest network can supply an IP address while still blocking HTTPS.
    for (uint8_t i = nextSlot; i < known.count; ++i) {
        if (visible[i]) return trySaved();
    }
    Serial.println("TTGO service unavailable");
    problem = "Blad NS";
    enter(Phase::Online);
}

const char *portalStatus() {
    switch (phase) {
        case Phase::Scanning: return "Szukam sieci...";
        case Phase::Joining: return "Lacze Wi-Fi...";
        case Phase::Clock: return "Sprawdzam czas";
        case Phase::Checking: return "Test Nightscout";
        case Phase::Saved: return codeSaveFailed ? "Blad kodu" : codeOnly ? "Zapisano kod" : "Zapisano!";
        default: return *message ? "Sprawdz telefon" : "Skanuj QR";
    }
}

#ifndef TTGO_G7_PROBE
void updateCarousel() {
    const uint32_t now = millis();
    if (modeButton.update(digitalRead(0) == LOW, now) == Gesture::Tap && !portal) {
        carousel.toggle();
    }
    ExchangeResult reply = {};
    if (reader.poll(reply) && reply.generation == generation) {
        exchangeFailed = !exchange.accept(reply.rates);
        Serial.println(exchangeFailed ? "TTGO exchange unavailable" : "TTGO exchange validated");
    }
    WeatherResult forecast = {};
    if (reader.poll(forecast) && forecast.generation == generation && forecast.area.code == activeCode) {
        if (forecast.weather.measured) {
            if (!forecast.upcoming.count) {
                Serial.println("TTGO forecast unavailable");
                forecast.upcoming = weather.upcoming;
            } else Serial.println("TTGO forecast validated");
        }
        if (forecast.unknownCode || forecast.weather.measured) weather = forecast;
        Serial.println(forecast.weather.measured ? "TTGO weather validated" :
                       forecast.unknownCode ? "TTGO postcode unknown" : "TTGO weather unavailable");
    }
    // Let Nightscout finish first. Keep the final 30 s before its next request free.
    bool window = !portal && phase == Phase::Online && !*problem && !elapsed(now, changedAt, POLL_MS / 2);
    if (window && (!exchangeRequested || elapsed(now, requestedAt, EXCHANGE_POLL_MS))
            && reader.enqueue(generation, Source::Exchange)) {
        requestedAt = now;
        exchangeRequested = true;
    }
    if (window && *OPENWEATHER_KEY && activeCode.valid() &&
            (!weatherRequested || elapsed(now, weatherAt, WEATHER_POLL_MS)) &&
            reader.enqueue(generation, Source::Weather, activeCode)) {
        weatherAt = now;
        weatherRequested = true;
    }
    const time_t clock = time(nullptr);
    const bool current = last.timestamp && clock >= time_t(last.timestamp) &&
                         (clock - last.timestamp) / 60 <= 20;
    const bool canRotate = !portal && !*problem && current;
    const bool hasWeather = canRotate && (weather.unknownCode || weather.weather.current(uint32_t(clock)));
    const ForecastPoint *pair = hasWeather ? weather.upcoming.select(uint32_t(clock)) : nullptr;
    const Slide page = carousel.update(now, canRotate && exchange.usd.timestamp, hasWeather, pair != nullptr);
    if (portal) panel.setupCode(apName.c_str(), apKey.c_str(), portalStatus());
    else if (page == Slide::Nightscout) panel.show(last, problem, carousel.pinned());
    else if (page == Slide::Weather)
        panel.weather(weather.weather, weather.area.latitude, weather.area.longitude, weather.unknownCode);
    else if (page == Slide::Forecast && pair) panel.forecast(pair, weather.upcoming.received);
    else panel.currency(page, page == Slide::USD ? exchange.usd : exchange.eur, exchangeFailed,
                        pair ? 5 : hasWeather ? 4 : 3);
}
#endif

void setup() {
    Serial.begin(115200);
    Serial.println("TTGO wifi profiles boot");
    pinMode(BUTTON_PIN, INPUT);
#ifdef TTGO_G7_PROBE
    probe.begin();
#else
    pinMode(0, INPUT_PULLUP);
#endif
    bool storage = prefs.begin("ttgo", false);
    panel.begin(storage ? prefs.getUChar("level", DEFAULT_LEVEL) : DEFAULT_LEVEL);
    if (!storage || !reader.start()) {
        Serial.println("TTGO startup failed");
        panel.notice("Blad startu", "Pamiec TTGO");
        return;
    }
    if (prefs.getBytesLength("profiles") != sizeof(known) ||
        prefs.getBytes("profiles", &known, sizeof(known)) != sizeof(known) || !known.valid()) {
        known = {};
        if (known.list[0].set(WIFI_SSID, WIFI_PASS)) known.count = 1;
    }
    // Keep an existing Arduino station profile on the device across this upgrade.
    // Read it before switching to RAM so a failed pairing never replaces it.
    const bool migrate = !known.count;
    WiFi.persistent(migrate);
    if (!WiFi.mode(WIFI_STA)) {
        Serial.println("TTGO radio initialization failed");
        panel.notice("Blad Wi-Fi", "Restart TTGO");
        return;
    }
    if (migrate) {
        wifi_config_t prior = {};
        if (esp_wifi_get_config(WIFI_IF_STA, &prior) == ESP_OK) {
            char ssid[33] = {};
            char pass[65] = {};
            memcpy(ssid, prior.sta.ssid, sizeof(prior.sta.ssid));
            memcpy(pass, prior.sta.password, sizeof(prior.sta.password));
            if (known.list[0].set(ssid, pass)) known.count = 1;
        }
        WiFi.persistent(false);
        if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) {
            Serial.println("TTGO storage initialization failed");
            panel.notice("Blad Wi-Fi", "Restart TTGO");
            return;
        }
    }
    if (prefs.isKey("postcodes")) {
        if (prefs.getBytesLength("postcodes") != sizeof(postcodes) ||
            prefs.getBytes("postcodes", &postcodes, sizeof(postcodes)) != sizeof(postcodes) ||
            !postcodes.valid()) postcodes = {};
    } else seedPending = known.count && *FIRST_POSTCODE;
    Serial.println(known.count ? "TTGO profile available" : "TTGO setup required");
    WiFi.setAutoReconnect(false);
    server.on("/", HTTP_GET, formPage);
    server.on("/scan", HTTP_GET, refreshNetworks);
    server.on("/save", HTTP_POST, savePage);
    server.onNotFound(redirectHome);
    ready = true;
    resumeMonitor();
}

void loop() {
    if (!ready) {
        delay(50);
        return;
    }
    Gesture action = button.update(digitalRead(BUTTON_PIN) == LOW, millis());
    if (action == Gesture::Tap) {
        uint8_t level = panel.brighten();
        prefs.putUChar("level", level);
        Serial.printf("TTGO brightness %u/5\n", unsigned(level + 1));
    } else if (action == Gesture::Hold) {
        if (portal) resumeMonitor();
        else openPortal();
    }
    updateNetwork();
#ifdef TTGO_G7_PROBE
    if (probe.update(portal)) panel.notice(probe.status(), "Bez pomiaru z G7");
    else if (portal) panel.setupCode(apName.c_str(), apKey.c_str(), portalStatus());
    else panel.show(last, problem);
#else
    updateCarousel();
#endif
    delay(8);
}
