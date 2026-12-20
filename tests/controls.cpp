#include "Controls.h"
#include <assert.h>
#include <stdio.h>

static void click(uint32_t start) {
    Button button;
    assert(button.update(true, start) == Gesture::None);
    assert(button.update(false, start + 3) == Gesture::None);
    assert(button.update(true, start + 7) == Gesture::None);
    assert(button.update(true, start + 48) == Gesture::None);
    assert(button.update(false, start + 100) == Gesture::None);
    assert(button.update(false, start + 132) == Gesture::Tap);
    assert(button.update(false, start + 400) == Gesture::None);
}

static void hold(uint32_t start) {
    Button button;
    assert(button.update(true, start) == Gesture::None);
    assert(button.update(true, start + 40) == Gesture::None);
    assert(button.update(true, start + 4999) == Gesture::None);
    assert(button.update(true, start + 5000) == Gesture::Hold);
    assert(button.update(true, start + 9000) == Gesture::None);
    assert(button.update(false, start + 9010) == Gesture::None);
    assert(button.update(false, start + 9050) == Gesture::None);
}

int main() {
    static_assert(BUTTON_PIN == 35 && BACKLIGHT_PIN == 4, "classic T-Display pins");
    click(0);
    click(UINT32_MAX-60);
    hold(0);
    hold(UINT32_MAX-1000);
    Button b;
    b.update(true, 100);
    b.update(false, 115);
    assert(b.update(false, 160) == Gesture::None);
    b.update(true, 200);
    b.update(true, 240);
    b.update(false, 5199);
    assert(b.update(false, 5232) == Gesture::Tap);
    for (int i = 1; i < LEVEL_COUNT; ++i) assert(LEVELS[i] > LEVELS[i-1]);
    assert(LEVEL_COUNT == 5 && nextLevel(4) == 0 && nextLevel(2) == 3);
    puts("PASS button bounce, tap, 5 s hold, no extra tap, timer wrap and five PWM levels");

    SavedNetworks profiles = {};
    Network trial = {};
    assert(!trial.set("", "password"));
    assert(!trial.set("Test", "short"));
    // Wi-Fi permits up to 32 bytes in an SSID.
    char boundary[34] = {};
    memset(boundary, 'x', 33);
    assert(!trial.set(boundary, "test-pass"));
    boundary[32] = '\0';
    assert(trial.set(boundary, "test-pass"));
    SavedNetworks disk = {};
    auto ok = [&disk](const SavedNetworks &updated) { disk = updated; return true; };
    for (unsigned i = 0; i < 10; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "Home %u", i);
        assert(trial.set(name, "example-password"));
        assert(profiles.remember(trial, ok));
    }
    assert(profiles.count == 10 && profiles.valid());
    const SavedNetworks before = profiles;
    assert(trial.set("Home 2", "updated-example"));
    assert(!profiles.remember(trial, [](const SavedNetworks &) { return false; }));
    assert(!memcmp(&before, &profiles, sizeof(before)));
    assert(profiles.remember(trial, ok));
    assert(profiles.count == 10 && !strcmp(profiles.list[0].ssid, "Home 2"));
    assert(!strcmp(profiles.list[0].password, "updated-example"));
    assert(trial.set("Guest", "example-password"));
    assert(profiles.remember(trial, ok));
    assert(profiles.count == 10 && !memcmp(&disk, &profiles, sizeof(profiles)));
    for (const Network &item : disk.list) assert(strcmp(item.ssid, "Home 0"));
    assert(disk.valid());
    memset(disk.list[0].ssid, 'x', sizeof(disk.list[0].ssid));
    assert(!disk.valid());
    puts("PASS profile validation, replacement, failed NVS write, reboot data, eviction and corrupt input");
}
