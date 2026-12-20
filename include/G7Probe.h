#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include "Controls.h"

#if !CONFIG_BT_NIMBLE_ROLE_OBSERVER || CONFIG_BT_NIMBLE_ROLE_CENTRAL || CONFIG_BT_NIMBLE_ROLE_PERIPHERAL || CONFIG_BT_NIMBLE_ROLE_BROADCASTER
#error This build must only enable the BLE observer role
#endif

#ifdef TTGO_BUILD_CHECK
constexpr char G7_TARGET[] = "DXCM00";
#else
#include "g7_target.h"
#endif

static_assert(sizeof(G7_TARGET) == 7 && G7_TARGET[0] == 'D' && G7_TARGET[1] == 'X' &&
              G7_TARGET[2] == 'C' && G7_TARGET[3] == 'M', "Expected a six-character G7 name");

class G7Probe : public NimBLEScanCallbacks {
    Button key;
    NimBLEScan *scan = nullptr;
    std::atomic<bool> found{false};
    enum class State { Off, Listening, Match, Timeout, Error };
    State state = State::Off;
    uint32_t started = 0;
    static constexpr int PIN = 0;
    static constexpr uint32_t SCAN_MS = 330000;

    void onResult(const NimBLEAdvertisedDevice *device) override {
        if (device->isAdvertisingService(NimBLEUUID(uint16_t(0xfebc))) &&
            device->getName() == G7_TARGET) found.store(true);
    }

    void open() {
        state = State::Error;
        found.store(false);
        started = millis();
        if (!scan) {
            if (!NimBLEDevice::init("")) return;
            scan = NimBLEDevice::getScan();
            if (!scan) return;
            scan->setScanCallbacks(this, true);
            scan->setMaxResults(0);
            scan->setActiveScan(false);
            scan->setInterval(100);
            scan->setWindow(60);
        }
        // Let the loop report the timeout first. The controller also has a finite limit.
        if (scan->start(SCAN_MS + 1000)) {
            state = State::Listening;
            started = millis();
            Serial.println("TTGO passive BLE started");
        }
    }

    void finish(State result) {
        if (state == State::Listening && scan->isScanning()) scan->stop();
        state = result;
        started = millis();
    }

public:
    void begin() { pinMode(PIN, INPUT_PULLUP); }

    bool update(bool portal) {
        const Gesture action = key.update(digitalRead(PIN) == LOW, millis());
        if (portal || (state != State::Off && action == Gesture::Tap)) {
            if (state != State::Off) finish(State::Off);
            return false;
        } else if (action == Gesture::Tap) {
            open();
        }
        if (state == State::Listening) {
            if (found.load()) {
                finish(State::Match);
                Serial.println("TTGO BLE name and service matched");
            } else if (elapsed(millis(), started, SCAN_MS)) {
                finish(State::Timeout);
                Serial.println("TTGO BLE timeout");
            } else if (!scan->isScanning()) {
                finish(State::Error);
            }
        } else if (state != State::Off && elapsed(millis(), started, 12000)) {
            finish(State::Off);
        }
        return state != State::Off;
    }

    const char *status() const {
        switch (state) {
            case State::Match: return "BLE: jest sygnal";
            case State::Listening: return "BLE: nasluch";
            case State::Timeout: return "BLE: nie wykryto";
            default: return "BLE: blad testu";
        }
    }
};
