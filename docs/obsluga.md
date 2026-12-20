# TTGO na co dzień

[Strona projektu](../README.md) · [Kompilacja i instalacja](build.md)

Połóż ekran poziomo, z portem USB-C po lewej. **Górny przycisk** zatrzymuje widok na Nightscout. Kolejne naciśnięcie wznawia karuzelę. **Dolny przycisk** zmienia jasność. Przytrzymaj go przez 5 sekund, aby wejść do ustawień Wi-Fi lub z nich wyjść.

![Podgląd pięciu ekranów z przykładowymi danymi](screens.png)

## Co pokazują ekrany

| Ekran | Jak go czytać | Czas |
| --- | --- | ---: |
| 1 · Nightscout | Ostatni pomiar, strzałka trendu, zegar i wiek pomiaru w minutach | 5 s |
| 2 · USD/PLN | Wartość dolara w złotych i czas notowania | 5 s |
| 3 · EUR/PLN | Wartość euro w złotych i czas notowania | 5 s |
| 4 · Temperatura i długość dnia | Licznik pokazuje czas do zachodu słońca (**ZACHÓD ZA**), a po zmroku do wschodu (**WSCHÓD ZA**). Żółty łuk pokazuje, ile dnia minęło, a niebieski, ile nocy. Strzałka w górę oznacza wschód, w dół zachód. | 8 s |
| 5 · Prognoza | Dwa terminy najbliższe 3 i 6 godzinom od teraz. Nad ikoną jest godzina, niżej temperatura w °C. Kropla z procentem oznacza szansę opadów. Symbol `+1` oznacza jutro. | 5 s |

Pełny cykl trwa 28 sekund. Nightscout jest sprawdzany co minutę, oba kursy razem co 5 minut, a pogoda i prognoza co 15 minut. Kolejne przełączenie ekranu nie pobiera danych. Godziny są podane według czasu polskiego. Wschód następnego dnia jest przybliżony.

To dodatkowy wyświetlacz. Przy podejmowaniu decyzji dotyczących leczenia i sprawdzaniu alarmów korzystaj z właściwego urządzenia medycznego.

## Dodawanie Wi-Fi

1. Przytrzymaj dolny przycisk przez 5 sekund. Zeskanuj telefonem kod QR z TTGO.
2. Pozostań w tymczasowej sieci nawet wtedy, gdy telefon zgłosi brak internetu. W razie potrzeby otwórz [192.168.4.1](http://192.168.4.1/).
3. Wybierz sieć 2,4 GHz z hasłem WPA2. Możesz też wpisać jej nazwę ręcznie. Wpisz hasło i opcjonalnie polski kod pocztowy. Naciśnij **Zapisz**.
4. Poczekaj na **Zapisano!** na ekranie. Połączenie telefonu może się w tym czasie przerwać. TTGO samodzielnie sprawdzi dostęp do sieci, czasu i Nightscout. Jeśli test się nie uda, zachowa dotychczasowe ustawienia Wi-Fi.

Po zapisaniu TTGO działa samodzielnie. Pamięta do dziesięciu sieci. Najpierw próbuje połączyć się z ostatnio zapisaną dostępną siecią. Dodanie jedenastej usuwa najstarszą. Sieci wymagające logowania w przeglądarce, na przykład w hotelu, nie są obsługiwane.

## Zmiana miejscowości

Wejdź ponownie w ustawienia, wybierz zapisaną sieć i zostaw hasło puste. Podaj kod pocztowy w formacie `00-000` albo jako pięć cyfr. Naciśnij **Zapisz**. Taka zmiana działa bez internetu. Po odzyskaniu połączenia TTGO pobierze dane z OpenWeather.

Puste pole zachowuje poprzedni kod. Aby wyłączyć pogodę dla danej sieci, zaznacz **Usuń kod**. TTGO rozpoznaje sieci po nazwie. Jeżeli zabierasz ze sobą ten sam hotspot, po zmianie miejscowości zmień też kod.

## Gdy czegoś brakuje

- **Tylko Nightscout** — jeśli widzisz `NS`, naciśnij górny przycisk. Karuzela zatrzymuje się także przy błędzie połączenia lub braku aktualnego pomiaru.
- **Wykrzyknik przy pomiarze** — sprawdź jego wiek. Po przekroczeniu 20 pełnych minut wartość zastępują kreski.
- **Brak pogody** — sprawdź kod pocztowy i konfigurację klucza OpenWeather w programie. Ekran pomija dane starsze niż godzinę.
- **`OPOZN.` przy kursie** — źródło oznaczyło notowanie jako opóźnione lub ma ono ponad 6 minut. W weekend możesz widzieć piątkowe notowania. `BLAD` oznacza nieudane pobranie nowych danych.
- **Brak obrazu po restarcie** — puść górny przycisk i ponownie podłącz zasilanie. Ten przycisk wybiera też tryb uruchamiania ESP32.
