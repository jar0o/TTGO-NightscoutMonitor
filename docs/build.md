# Build and install

[Project overview](../README.md) · [Polish controls and setup](obsluga.md) · [Bluetooth diagnostics](bluetooth.md)

## Board and tools

Use the classic [LilyGO TTGO T-Display](https://github.com/Xinyuan-LilyGO/TTGO-T-Display) with an ESP32, 4 MB flash, a 1.14-inch ST7789 display and a USB-C data cable. The S3 and AMOLED versions have different hardware.

| Function | Wiring |
| --- | --- |
| Display | MOSI 19, SCLK 18, CS 5, DC 16, RST 23 |
| Backlight | GPIO 4, active high, 5 kHz PWM |
| Upper button | GPIO 0, active low, also BOOT |
| Lower button | GPIO 35, active low, external pull-up |

[platformio.ini](../platformio.ini) supplies the display flags for [TFT_eSPI Setup25](https://github.com/Bodmer/TFT_eSPI/blob/master/User_Setups/Setup25_TTGO_T_Display.h). Leave the library's global configuration alone. The project pins espressif32 6.10.0, TFT_eSPI 2.5.43 and [ArduinoJson](https://arduinojson.org/) 6.21.5.

## 1. Check a fresh clone

Run the commands from the repository root in an activated Python virtual environment. For example, on Windows use PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install platformio==6.2.0
.\.venv\Scripts\python.exe scripts\build.py
```

On Linux or macOS, use `.venv/bin/python` in place of `.\.venv\Scripts\python.exe`. The first run downloads the compiler and libraries. The default helper builds the `check` target with a dummy endpoint and no private headers. It never opens a serial port. A bare PlatformIO command selects the configured `ttgo` target instead.

Run the four offline C++ test programs after this build. The runner uses a C++11 compiler from `CXX`, `c++` or `g++`. On Windows without a compiler, install the optional Zig package first.

```powershell
.\.venv\Scripts\python.exe -m pip install ziglang==0.13.0
.\.venv\Scripts\python.exe scripts\test.py
```

The tests cover button timing, saved networks, postal codes, the five-screen sequence, currency conversion, sunrise and sunset countdowns, missing weather fields, all 18 OpenWeather icon codes and selection of forecast slots. They use synthetic inputs and make no network requests.

## 2. Configure a standalone checkout

For a new checkout, copy the examples before editing. Skip any header you already have.

```powershell
if (-not (Test-Path -LiteralPath include\secrets.h)) {
    Copy-Item -LiteralPath include\secrets.example.h -Destination include\secrets.h
}
if (-not (Test-Path -LiteralPath include\ttgo_weather_private.h)) {
    Copy-Item -LiteralPath include\ttgo_weather.example.h -Destination include\ttgo_weather_private.h
}
```

- **Nightscout** — edit `include/secrets.h`. Set `NIGHTSCOUT_URL` to an HTTPS entries endpoint with a read-only token. Request `count=1`. The first array entry needs a numeric `sgv` and a Unix timestamp in milliseconds in `date` or `mills`. The display uses the raw value without unit conversion. A missing or unfamiliar `direction` appears as `?`.
- **Wi-Fi** — leave `WIFI_SSID` and `WIFI_PASS` empty to use the on-device setup page. An existing station profile can be reused on first upgrade. Network names are limited to 32 bytes and passphrases to 8–63 bytes.
- **Weather** — the second header is optional. Set `OPENWEATHER_KEY` to an OpenWeather key with access to [geocoding](https://openweathermap.org/api/geocoding-api), [current weather](https://openweathermap.org/api/current) and the [five-day forecast](https://openweathermap.org/api/forecast5). Leave `FIRST_POSTCODE` empty for normal use. On a board with existing Wi-Fi profiles and no postcode record, a seed applies once to the first saved network that passes the Nightscout check. You can later edit the location per network.
- **Currency quotes** — no key is required. The firmware inverts the two quotes returned per PLN to show PLN per USD and EUR. These are reference prices.

The private headers are ignored by Git. Never publish a configured firmware image, flash backup, token, QR password or real sensor name.

## 3. Build and install your configured image

```powershell
.\.venv\Scripts\python.exe scripts\build.py --configured
.\.venv\Scripts\python.exe -m platformio device list
```

Confirm the port belongs to the intended board. The following **optional upload** replaces the program and restarts the board. Replace `COM7` with the port you identified. This command assumes the standalone header layout above.

```powershell
.\.venv\Scripts\python.exe -m platformio run -e ttgo -t upload --upload-port COM7
```

Keep GPIO 0 released during normal boot. After startup, follow the [Wi-Fi setup steps](../README.md#buttons-and-wi-fi). A quick tap of the lower button should advance brightness by one level. A five-second hold should open setup without changing brightness.

### Shared workspace layout

When the checkout is under `Health/` in a workspace with `AGENTS.md` and `.tools/platformio/`, the build helper uses the shared SDK and cache. Put private headers in `.local/ttgo/private/` at the workspace root and keep them out of `include/`. The helper rejects duplicate locations. Configured output is in `.local/ttgo/build/ttgo/`. Other targets have separate `build-<target>/` directories.

## Troubleshooting

Open a serial monitor at 115200 baud. The firmware reports Wi-Fi, Nightscout, exchange and weather status without printing credentials or glucose values.

| Symptom | Check |
| --- | --- |
| Display stays blank | Confirm the classic T-Display pin map and the USB cable. A TFT_eSPI warning about missing `TOUCH_CS` is expected on this board. |
| Setup page disappears | The ESP32 may change Wi-Fi channels when joining a router. Check the result on its screen. |
| Clock or TLS fails | The board needs network time and HTTPS access. Check for a captive portal or a blocked network. |
| Nightscout is unavailable | Check that the token is read-only and valid, the server certificate is trusted and the first JSON entry has the required fields. |
| Weather or forecast is missing | Check the key, enabled services and the postal code associated with the connected SSID. Current weather must succeed before the forecast request is made. |
