#pragma once

// No external assets. Captive browsers need to work while the phone is offline.
static const char FORM_START[] PROGMEM = R"HTML(<!doctype html>
<html lang="pl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Wi-Fi · TTGO</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#f1f5f7;color:#132c36;font:16px/1.45 system-ui,sans-serif}
main{max-width:440px;margin:auto;padding:28px 22px}
header{display:flex;align-items:center;gap:12px;font-weight:700;letter-spacing:1px}
svg{background:#005e58;border-radius:12px;width:42px;padding:8px}
h1{font-size:27px;line-height:1.2;letter-spacing:-.6px;margin:26px 0 10px}
p{margin:8px 0 20px}label{display:block;font-weight:600;margin:16px 0 6px}
select,input,button{display:block;font:inherit;width:100%;padding:13px;border:1px solid #91a6af;border-radius:10px;background:white;color:inherit}
button{margin-top:22px;background:#00675e;border:0;color:white;font-weight:650;cursor:pointer}
a{color:#00675e}small{display:block;margin:20px 0;color:#425a63}#error{color:#992e17;font-weight:600}
input:focus,select:focus,button:focus{outline:3px solid #74c8bc}
</style></head>
<body><main><header><svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.2" stroke-linecap="round">
<path d="M2 8q10-9 20 0M5 12q7-6 14 0M9 16q3-3 6 0M12 20v.1"/></svg>TTGO</header>
<h1>Wi-Fi i pogoda</h1>
<p>Wybierz sieć 2,4 GHz. Dla zapisanej sieci możesz zmienić sam kod pocztowy bez podawania hasła.</p>
)HTML";

static const char FORM_END[] PROGMEM = R"HTML(</select>
<label for="manual">Inna nazwa sieci (opcjonalnie)</label>
<input id="manual" name="manual" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="32">
<label for="password">Hasło do Wi-Fi</label>
<input id="password" name="password" type="password" autocomplete="new-password" minlength="8" maxlength="63">
<label for="zip">Kod pocztowy w Polsce (opcjonalnie)</label>
<input id="zip" name="zip" autocomplete="postal-code" placeholder="00-000" maxlength="6" pattern="[0-9]{2}-?[0-9]{3}" inputmode="numeric">
<small>Możesz wpisać pięć cyfr. TTGO zapamięta kod dla tej sieci i pobierze pogodę z OpenWeather po połączeniu z internetem. Puste pole zachowuje dotychczasowy kod.</small>
<label><input type="checkbox" name="remove" value="1" style="display:inline;width:auto"> Usuń kod i wyłącz pogodę dla tej sieci</label>
<button type="submit">Zapisz</button></form>
<small>Zmiana samego kodu działa bez internetu. Przy dodawaniu sieci lub zmianie hasła TTGO sprawdzi połączenie z Nightscout. Wynik zobaczysz także na ekranie.</small>
<a href="/scan">Odśwież listę sieci</a>
</main></body></html>)HTML";

static const char WAIT_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="pl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="refresh" content="3;url=/"><title>TTGO</title></head>
<body style="padding:24px;font:18px system-ui;color:#132c36"><h2>Sprawdzam połączenie…</h2>
<p>To może potrwać około minuty. Wynik pojawi się też na ekranie TTGO.</p></body></html>)HTML";
