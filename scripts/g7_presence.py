"""Passive G7 visibility check for Windows. Never connects, pairs or reads glucose."""
import argparse
import re
import threading
import time
from uuid import UUID

DEXCOM = UUID("0000febc-0000-1000-8000-00805f9b34fb")


def classify(advertisement, target):
    name = (advertisement.local_name or "").rstrip("\0")
    exact = name == target
    service = DEXCOM in advertisement.service_uuids
    company = bool(len(advertisement.get_manufacturer_data_by_company_id(0x00D0)))
    # Require the combination in one event. Never infer identity from a nearby radio.
    return exact, service, company


def listen(target, duration):
    from winrt.windows.devices.bluetooth.advertisement import (
        BluetoothLEAdvertisementWatcher, BluetoothLEScanningMode,
    )

    watcher = BluetoothLEAdvertisementWatcher()
    watcher.scanning_mode = BluetoothLEScanningMode.PASSIVE
    done = threading.Event()
    started = time.monotonic()
    events = set()

    def received(sender, args):
        if done.is_set():
            return
        try:
            exact, service, company = classify(args.advertisement, target)
            events.add("radio")
            if exact and service:
                events.add("match")
                print("Target name and Dexcom service together.",
                      "RSSI", args.raw_signal_strength_in_dbm, "dBm.")
                done.set()
            elif exact:
                events.add("name only")
            elif service or company:
                events.add("Dexcom marker without target name")
        except Exception as exc:
            print("BLE event processing failed.", type(exc).__name__)
            events.add("error")
            done.set()

    def stopped(sender, args):
        if not done.is_set():
            print("Windows stopped the watcher.", args.error.name)
            events.add("error")
            done.set()

    rx = watcher.add_received(received)
    end = watcher.add_stopped(stopped)
    try:
        watcher.start()
        print("Passive listening for up to", duration, "seconds.", flush=True)
        while not done.is_set():
            left = duration - (time.monotonic() - started)
            if left <= 0 or done.wait(min(60, left)):
                break
            print("Elapsed", round(time.monotonic() - started), "s.",
                  "Events:", ", ".join(sorted(events)) or "none", flush=True)
    finally:
        done.set()
        watcher.stop()
        watcher.remove_received(rx)
        watcher.remove_stopped(end)
    if "error" in events or "radio" not in events:
        print("Inconclusive. Check Bluetooth and Windows permissions.")
        return 2
    if "match" not in events:
        print("No joint match. This does not rule out a nearby sensor.")
        return 1
    print("Radio signal only. No pairing or glucose reading.")
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=int, default=630)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 1800:
        parser.error("Use a duration between 1 and 1800 seconds.")
    target = input("Advertised name (DXCM plus two characters): ").strip()
    if not re.fullmatch("DXCM[A-Za-z0-9]{2}", target):
        parser.error("Expected a Bluetooth name such as DXCM00.")
    raise SystemExit(listen(target, args.seconds))
