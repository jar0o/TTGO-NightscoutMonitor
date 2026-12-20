# Optional Bluetooth signal check

[Back to the monitor](../README.md) · [Build guide](build.md)

The normal monitor obtains readings from Nightscout and leaves Bluetooth off. These optional diagnostics only listen for an advertisement containing the specified Bluetooth name and Dexcom service UUID `FEBC` together.

A match indicates that an advertisement was received. It cannot confirm identity, read glucose, check the availability of a watch slot or pair with a sensor. Short advertisements can be missed. Leave existing phone apps and paired devices running normally. Neither test needs a pairing code.

## Windows laptop

Run these commands from the repository root after setting up the [Python environment](build.md). Install the Windows dependencies once.

```powershell
.\.venv\Scripts\python.exe -m pip install winrt-Windows.Devices.Bluetooth.Advertisement winrt-Windows.Foundation.Collections winrt-Windows.Devices.Bluetooth winrt-Windows.Foundation winrt-Windows.Storage.Streams
.\.venv\Scripts\python.exe scripts\g7_presence.py
```

Enter the advertised six-character name when prompted. The script uses a passive Windows watcher for up to 630 seconds. Use `--seconds` to change the duration. Its status messages omit names, device addresses and raw payloads.

| Exit code | Result |
| --- | --- |
| 0 | Name and service matched in the same event |
| 1 | Bluetooth events received without a joint match |
| 2 | Inconclusive scan or invalid input |

## Optional TTGO build

This experimental build replaces rotation with a passive radio test on the upper button. Nightscout polling continues. Currency and weather requests are disabled. The test uses [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) 2.6.0 with the observer role only. It has been compiled separately from the regular firmware. Wi-Fi and Bluetooth coexistence still needs on-device verification.

1. Run `python scripts/build.py --ble-probe` with the project interpreter for a credential-free compile check.
2. To configure it, put `g7_target.h` next to the private `secrets.h`. Define `constexpr char G7_TARGET[] = "DXCM00";` with the exact advertised name in place of the dummy name. Keep the header private.
3. Run `python scripts/build.py --configured --ble-probe`. The build helper never uploads firmware.
4. On a board running the diagnostic build, tap the upper button after startup. It listens for up to 330 seconds. Tap again to cancel. Opening Wi-Fi setup also cancels the test. The result remains visible for 12 seconds before Nightscout returns.
