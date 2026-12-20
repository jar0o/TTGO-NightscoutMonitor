# TTGO Nightscout Monitor

A small hallway display for the **classic LilyGO TTGO T-Display ESP32**. It shows the latest Nightscout reading, trend arrow and age in minutes. Tap the upper button to keep Nightscout on screen. Tap again to cycle through exchange rates, daylight and a two-column weather forecast.

[Instrukcja po polsku](docs/obsluga.md) · [Build and install](docs/build.md) · [Optional Bluetooth diagnostics](docs/bluetooth.md)

![Five TTGO screens with both day and night views of the fourth screen](docs/screens.png)

*Illustrative screens with synthetic data. The two views of screen 4 switch automatically at sunrise and sunset.*

> This hobby display is for a quick glance. Use your regular glucose monitor for alerts and treatment decisions. All glucose readings here come from Nightscout.

## What appears on the display

| Screen | Time on screen | Data source and refresh |
| --- | ---: | --- |
| 1 · Nightscout | 5 s | Latest entry from your [Nightscout](https://nightscout.github.io/) instance, checked every minute |
| 2 · USD/PLN | 5 s | [Currency Converter Live](https://currency-converter.live/pl/api), both rates in one request every 5 minutes |
| 3 · EUR/PLN | 5 s | Same response, shown in PLN per euro |
| 4 · Temperature and daylight | 8 s | [OpenWeather current weather](https://openweathermap.org/api/current) every 15 minutes, with a local countdown |
| 5 · Forecast | 5 s | [OpenWeather forecast](https://openweathermap.org/api/forecast5) every 15 minutes after the current weather request succeeds |

A full rotation takes **28 seconds**. Screen changes make no network requests. Nightscout takes priority. The board skips unavailable extras and stays on Nightscout when its reading is missing, outside the display window or affected by a connection error.

Screen 4 counts down to **sunset** (`ZACHÓD ZA`) during the day and **sunrise** (`WSCHÓD ZA`) at night. The yellow arc tracks the progress of the day and the blue arc tracks the night. The top row shows outdoor temperature in °C and total daylight for the local date. The arrows mark sunrise and sunset. Adjacent dates use estimates based on [NOAA solar equations](https://gml.noaa.gov/grad/solcalc/solareqns.PDF).

The forecast selects the available three-hour slots closest to **3 and 6 hours from now**. Read the actual times above the icons. `+1` means tomorrow, and the water drop shows the probability of precipitation. Times follow Polish daylight saving rules.

The board draws all [18 OpenWeather icon codes](https://openweathermap.org/api/weather-conditions) locally. Clear skies, a few clouds and rain use a sun or moon to distinguish day from night. The other six conditions use the same symbol at both times.

## Buttons and Wi-Fi

Hold the board horizontally with USB-C on the left. The interface and setup page use Polish labels.

| Button | Tap | Hold |
| --- | --- | --- |
| Upper · GPIO 0 | Pin Nightscout or resume rotation | Leave released during reset to boot normally |
| Lower · GPIO 35 | Cycle through five brightness levels | Hold for 5 seconds to open or cancel Wi-Fi setup |

1. [Build and install the firmware](docs/build.md) with your own read-only Nightscout settings. Leave the Wi-Fi fields blank to configure the first network from a phone.
2. Hold the lower button for 5 seconds. Scan the Wi-Fi QR code on the display. Stay connected to the temporary network even if your phone reports no internet.
3. If the page does not open, visit [192.168.4.1](http://192.168.4.1/). Select a 2.4 GHz WPA2-Personal network, enter the password and optionally add its Polish postal code. Press **Zapisz**.
4. Watch the display for **Zapisano!**. For new credentials, the board checks Wi-Fi, time synchronization and Nightscout before saving. The phone can disconnect.

The board remembers up to ten networks and the brightness setting. New profiles go first. Adding an eleventh replaces the oldest. Setup closes after three minutes or seven seconds after success. Networks requiring browser sign-in are unsupported.

**Change the location without entering the password again.** Choose a saved network, leave its password blank and enter five digits with or without a hyphen. To disable weather, tick **Usuń kod**. A blank postal code keeps the previous setting. Editing an existing location works offline. The board looks up the code when online. Networks sharing the same SSID share a location.

## Reading the status indicators

| Indicator | Meaning |
| --- | --- |
| `NS` | Nightscout is pinned. Tap the upper button to resume. |
| `!` | The last Nightscout value remains visible during a connection problem. Check its age. |
| `--` / `20+` | The displayed age has exceeded 20 whole minutes. The value and arrow are hidden. |
| `OPOZN.` | The quote is delayed or more than six minutes old. The timestamp is the observation time in Poland. |
| `BLAD` on a currency screen | The refresh failed. The last valid rates remain in memory. |
| `Sprawdz kod` | OpenWeather could not find the postal code. Correct it in Wi-Fi setup. |

Exchange rates are indicative and may stay unchanged over weekends. Weather requires an OpenWeather key and a postal code. Weather and forecast data expire after an hour.

## Privacy and project files

Keep private headers, firmware images and flash backups out of Git. Anyone with physical access to unencrypted flash could recover stored credentials. The setup page and serial status logs omit API keys and glucose values. The phone joins a temporary password-protected network. Its QR code contains the setup credentials only.

- [Firmware entry point](src/main.ino) manages Wi-Fi, setup and the display cycle.
- [Headers](include/) contain the display, data clients, controls and configuration examples.
- [Build instructions](docs/build.md) cover hardware, credentials, offline tests and troubleshooting.
- [Bluetooth diagnostics](docs/bluetooth.md) describe an optional passive signal test. The normal firmware leaves Bluetooth off.

## License

MIT
