# Stationsseite Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eine Seite `/stations` im Web-Interface, auf der die 8 Internetradio-Tasten (Name, Adresse) und die 8 Speicherplätze jedes Tunerbands (Frequenz) bearbeitet werden.

**Architecture:** Zweite eingebettete HTML-Datei `web/stations.html`. Die Hauptschleife veröffentlicht einen JSON-Schnappschuss aller Listen an `WebUi`; der Webserver-Task liefert ihn aus und reicht Speicher- und Probehör-Aufträge über `UiQueue` an die Hauptschleife. Prüfregeln liegen als reine Funktionen in `lib/RadioLogic` und sind nativ getestet.

**Tech Stack:** PlatformIO, Arduino-ESP32 3.3, ESPAsyncWebServer (über pmCommonLib), ArduinoJson 7, Preferences (NVS), Unity (native Tests), HTML/CSS/JS ohne Framework.

**Spec:** `docs/superpowers/specs/2026-12-18-stationsseite-design.md`

## Global Constraints

- 8 Plätze pro Liste (`Config::PRESET_COUNT`). Listen: `inet`, `LW`, `MW`, `SW1`, `SW2`, `SW3`, `UKW`. Band `ALL` erscheint nirgends.
- Internet: Name 1–40 Zeichen (Zeichen, nicht Bytes), Adresse beginnt mit `http://` oder `https://`, höchstens 250 Zeichen.
- Tuner: Frequenz in Geräteeinheiten (UKW 10 kHz, sonst kHz), innerhalb der Bandgrenzen oder 0 = nicht belegt.
- Eine Liste wird ganz oder gar nicht gespeichert.
- Stationsdaten werden nur in der Hauptschleife angefasst; Webserver-Handler arbeiten mit Schnappschuss und `UiQueue`.
- In die Preferences wird nur geschrieben, was sich geändert hat.
- Schreibende Endpunkte prüfen `sameOrigin()` wie `/api/cmd`.
- Code-Kommentare englisch, Oberflächentexte deutsch, Stil wie `web/index.html`.
- `lib_deps` in `platformio.ini` nicht anfassen. Befehle über PowerShell; `pio` liegt unter `$HOME\.platformio\penv\Scripts\pio.exe`.

## Review Focus

1. Adresse mit Leerzeichen, Steuerzeichen oder ohne Host (`http://`) → abgelehnt. (Test in Task 1)
2. Name mit Umlauten: 40 Umlaute sind gültig, obwohl 80 Bytes. (Test in Task 1)
3. Speichern des aktiven Bands: der Stand im Speicher muss mitgeändert werden, sonst überschreibt `SavePresets()` beim nächsten Bandwechsel die neuen Werte mit den alten. (Task 2, Step 4; Prüfung durch Codelesen, da ohne Hardware nicht testbar)
4. Kaputtes JSON, falsche Anzahl Einträge oder ein ungültiger Eintrag im `POST` → 400 bzw. nichts gespeichert, bestehende Plätze unverändert. (Task 2/3; Formprüfung im Handler, Inhaltsprüfung in der Hauptschleife)
5. Die Seite fragt regelmäßig den Zustand ab: ungespeicherte Eingaben dürfen dabei nie überschrieben werden. (Task 4, Step 3)
6. Frequenzeingabe `89,3`, `89.3`, ` 89,30 ` → 8930; `abc`, `89,3,1`, negative Werte → Fehler an der Zeile. (Task 4, Step 3)

---

### Task 1: Prüfregeln in RadioLogic

**Files:**
- Modify: `lib/RadioLogic/src/radio_logic.h` (vor `} // namespace RadioLogic`)
- Test: `test/test_logic/test_main.cpp`

**Interfaces:**
- Produces:
  - `bool RadioLogic::ValidStationName(const char *name)` – 1 bis 40 UTF-8-Zeichen, kein Steuerzeichen (< 0x20), nicht nur Leerzeichen; `NULL` → false.
  - `bool RadioLogic::ValidStreamUrl(const char *url)` – beginnt mit `http://` oder `https://`, danach mindestens ein Zeichen, Gesamtlänge ≤ 250 Bytes, kein Zeichen ≤ 0x20 und kein 0x7F; `NULL` → false.
  - `bool RadioLogic::ValidPresetFrequency(uint32_t freq, uint16_t minimum, uint16_t maximum)` – `freq == 0` oder `minimum <= freq <= maximum`.

- [ ] **Step 1: Tests schreiben** (und unten in `main` mit `RUN_TEST` eintragen)

```cpp
void test_station_name(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("HR-Info"));
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("1234567890123456789012345678901234567890"));   // 40
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("12345678901234567890123456789012345678901")); // 41
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(""));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("   "));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("a\nb"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(NULL));
}

void test_station_name_counts_characters_not_bytes(void)
{
    // 40 x "ä" = 80 bytes
    char name[81];
    for (int i = 0; i < 40; i++) { name[2 * i] = (char)0xC3; name[2 * i + 1] = (char)0xA4; }
    name[80] = '\0';
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName(name));
}

void test_stream_url(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl("http://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"));
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl("https://a"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("https://"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("ftp://example.org/a.mp3"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("example.org/a.mp3"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://exa mple.org/"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://example.org/\r\nX: y"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(""));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(NULL));
}

void test_stream_url_length_limit(void)
{
    char url[260];
    memset(url, 'a', sizeof(url));
    memcpy(url, "http://", 7);
    url[250] = '\0';
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl(url));      // 250
    url[250] = 'a';
    url[251] = '\0';
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(url));     // 251
}

void test_preset_frequency(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(0, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(8790, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(10800, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(8789, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(10801, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(70000, 150, 279));
}
```

- [ ] **Step 2: Tests laufen lassen, Fehlschlag sehen**

Run (zig-Shims vorn im PATH, siehe Memory „Build and test tooling“): `& "$HOME\.platformio\penv\Scripts\pio.exe" test -e native`
Expected: Übersetzungsfehler, `ValidStationName` nicht deklariert.

- [ ] **Step 3: Die drei Funktionen als `inline` in `radio_logic.h` schreiben** (Signaturen wie oben; UTF-8-Zeichen zählen = Bytes zählen, die nicht `10xxxxxx` sind).

- [ ] **Step 4: Tests laufen lassen**

Expected: alle Tests PASS.

- [ ] **Step 5: Commit** – `git add lib/RadioLogic/src/radio_logic.h test/test_logic/test_main.cpp`, Meldung „Add validation rules for station presets“.

---

### Task 2: Stationslisten im Gerät lesen, setzen, probehören

**Files:**
- Modify: `include/internetradio.hpp`, `src/components/internetradio.cpp`
- Modify: `include/fmtuner4735.hpp`, `src/components/ftmtuner4735.cpp`
- Modify: `include/radio.hpp`, `src/radio.cpp`
- Modify: `include/webui.hpp`, `src/webui.cpp` (nur `PublishStations`, Rest in Task 3)

**Interfaces:**
- Consumes: die drei `RadioLogic::Valid…`-Funktionen aus Task 1.
- Produces:
  - `void InternetRadio::StationsJson(JsonArray out)` – 8 Objekte `{"name":…,"url":…}`.
  - `bool InternetRadio::SetPresets(const Station list[Config::PRESET_COUNT])` – prüft alle 8 (Name getrimmt), bei einem Fehler `false` ohne Änderung; sonst übernehmen, `SavePresets()`, und wenn `_running && !_seekmode` und sich der Platz `_current_station_preset` geändert hat: `play()` damit.
  - `void InternetRadio::PlayUrl(const String &name, const String &url)` – nur wenn `_running` und beide gültig: `play({name, url})`; ändert keine Speicherplätze.
  - `uint32_t InternetRadio::PresetsVersion() const` – zählt bei jeder Änderung von `_presets` hoch (in `SetPresets` und an den beiden Stellen, die heute `_presets[...] = _playing` setzen).
  - `void FMTuner4735::StationsJson(JsonArray out)` – für die Bänder 0..5 je `{"id":bandName,"input":index+1,"fm":bool,"min":…,"max":…,"presets":[8 Zahlen]}`.
  - `bool FMTuner4735::SetBandPresets(const String &bandName, const uint16_t list[Config::PRESET_COUNT])` – unbekannter Name, `ALL` oder ungültige Frequenz → `false` ohne Änderung.
  - `uint32_t FMTuner4735::PresetsVersion() const` – zählt in `SaveCurrentChannel` und `SetBandPresets` hoch.
  - `void Radio::SaveStations(const String &list, const String &json)` und `void Radio::PlayStation(const String &list, const String &name, const String &value)`.
  - `void WebUi::PublishStations(String &&json)`.
  - JSON-Schnappschuss: `{"inet":[…8…],"bands":[…6…]}`.

- [ ] **Step 1: InternetRadio** – die vier Methoden oben ergänzen. `_presetsVersion` als `uint32_t`-Mitglied.

- [ ] **Step 2: Tuner, Lesen** – private Hilfsfunktion `void readBandPresets(uint8_t bandIdx, uint16_t out[Config::PRESET_COUNT])`, die genau das Laden aus `LoadPresets()` macht (Vorgabe: Platz 0 = `currentFreq` des Bands, Rest 0, dann Preferences `radio_tuner_<bandName>` / `PRESET_n`). `LoadPresets()` benutzt sie. `StationsJson` nimmt für das aktive Band `_station_presets`, für die anderen `readBandPresets`.

- [ ] **Step 3: Tuner, Schreiben** – private Hilfsfunktion `void writeBandPresets(uint8_t bandIdx, const uint16_t list[Config::PRESET_COUNT])` mit der Schreibschleife aus `SavePresets()` (nur geänderte Werte); `SavePresets()` benutzt sie.

- [ ] **Step 4: `SetBandPresets`** – Band über `bandName` in den Indizes 0..5 suchen, alle 8 mit `ValidPresetFrequency` gegen `minimumFreq`/`maximumFreq` prüfen, `writeBandPresets`. Ist es das aktive Band (`bandIdx == _currentBand`): zusätzlich `_station_presets` überschreiben, und wenn `_running` und sich der Platz `_current_station_preset` geändert hat, `SwitchPreset(_current_station_preset)`.

- [ ] **Step 5: `WebUi::PublishStations`** – eigener `String s_stations = "{}"` unter demselben `s_lock`, Muster wie `Publish`.

- [ ] **Step 6: `Radio::SaveStations`** – kehrt bei `OTAOnly || !setupdone` zurück. `json` mit ArduinoJson lesen; muss ein Array mit genau 8 Einträgen sein, sonst loggen und zurück. `list == "inet"`: Einträge `{name,url}` → `SetPresets`; sonst Zahlen (0..65535) → `SetBandPresets(list, …)`. Ergebnis loggen („Stations saved: <list>“ / „Stations rejected: <list>“).

- [ ] **Step 7: `Radio::PlayStation`** – `list == "inet"`: falls `_currentInput != INPUT_INET` erst `SwitchInput(INPUT_INET)`, dann `_inetRadio->PlayUrl(name, value)`. Sonst: Band-Eingang aus dem Bandnamen (LW=1 … UKW=6), falls nötig `SwitchInput(...)`, dann `_fmtuner->TuneTo((uint16_t)value.toInt())` wenn der Wert > 0 ist.

- [ ] **Step 8: Veröffentlichen** – private `void Radio::publishStations()` baut den Schnappschuss und ruft `WebUi::PublishStations`. Aufruf am Ende von `Setup()` (nicht bei `OTAOnly`) und in `Loop()` immer dann, wenn `_inetRadio->PresetsVersion() + _fmtuner->PresetsVersion()` sich gegenüber dem zuletzt veröffentlichten Wert geändert hat.

- [ ] **Step 9: Bauen**

Run: `& "$HOME\.platformio\penv\Scripts\pio.exe" run -e lolins3`
Expected: `SUCCESS`.

- [ ] **Step 10: Commit** – die acht geänderten Dateien, Meldung „Read and write station presets from the main loop“.

---

### Task 3: Webserver-Endpunkte und zweite eingebettete Seite

**Files:**
- Create: `web/stations.html` (zunächst nur ein Platzhalter-Dokument mit Titel „Stationen“)
- Modify: `platformio.ini` (`board_build.embed_txtfiles`: beide Dateien, eine pro Zeile)
- Modify: `src/webui.cpp`, `include/webui.hpp`

**Interfaces:**
- Consumes: `WebUi::PublishStations`, `Radio::SaveStations`, `Radio::PlayStation` aus Task 2.
- Produces (für Task 4):
  - `GET /stations` → die Seite (bei fehlendem WLAN Umleitung wie `/`).
  - `GET /api/stations` → Schnappschuss, `Cache-Control: no-store`.
  - `POST /api/stations-save`, Formularfelder `list` (≤ 8 Zeichen) und `data` (JSON-Array, ≤ 4096 Zeichen) → 204; 400 bei fehlendem/zu langem Feld; 403 fremde Herkunft; 503 Warteschlange voll.
  - `POST /api/stations-play`, Felder `list`, `name` (≤ 160), `value` (≤ 250; Adresse oder Frequenz) → 204, sonst wie oben.

- [ ] **Step 1: Einbetten** – `platformio.ini` anpassen; in `webui.cpp` die Symbole `_binary_web_stations_html_start/_end` deklarieren. `handlePage` so umbauen, dass eine gemeinsame Funktion `sendEmbedded(request, start, end)` beide Seiten ausliefert.

- [ ] **Step 2: Handler** – `handleStations` (GET, Muster `handleState`, aber ohne `s_lastRequest`), `handleStationsSave`, `handleStationsPlay` (Muster `handleCommand`: `sameOrigin`, Längen prüfen, `UiQueue.Post`). Registrierung in `Begin()`. Die Pfade sind bewusst keine Unterpfade voneinander, weil der Server `/api/stations` sonst auch für `/api/stations/…` zuständig machen würde. Vorher die Signatur von `pmCommonLib.WebServer.RegisterOn` in `.pio/libdeps/lolins3/pmCommonLib` nachlesen.

- [ ] **Step 3: Bauen**

Run: `& "$HOME\.platformio\penv\Scripts\pio.exe" run -e lolins3`
Expected: `SUCCESS`.

- [ ] **Step 4: Commit** – Meldung „Serve the stations page and its API“.

---

### Task 4: Die Seite

**Files:**
- Modify: `web/stations.html`
- Modify: `web/index.html` (Link „Stationen“ in `.badge .link` und in `.foot`, jeweils vor „Einstellungen“, `href="/stations"`)

**Interfaces:**
- Consumes: die Endpunkte aus Task 3; aus `/api/state` für „Gerade läuft“: `player.type`, `player.station`, `player.url` (inet) bzw. `player.band`, `player.frequency` (tuner; `band` ist der Bandname wie in `bands[].id`).

- [ ] **Step 1: Gerüst und Stil** – Farben, Schriften und `.sheet`-Optik aus `index.html` übernehmen (dunkles Blatt, Lampenfarbe für Überschriften). Kopf „Stationen“ mit Link „← zurück zum Radio“ (`/`). Reiter als Knopfreihe: Internet, UKW, MW, LW, KW 1, KW 2, KW 3 (Listen-IDs `inet`, `UKW`, `MW`, `LW`, `SW1`, `SW2`, `SW3`). Auf schmalen Bildschirmen stehen Name und Adresse untereinander.

- [ ] **Step 2: Demo-Daten** – wie in `index.html`: ohne `http(s)` oder mit `?demo` arbeitet die Seite mit eingebauten Beispiel-Listen; Speichern ändert sie im Speicher.

- [ ] **Step 3: Bearbeiten** – pro Zeile Platznummer, Eingabefelder, ▲, ▼, ▶. Der Bearbeitungsstand ist eine Kopie der geladenen Liste; „geändert“ = Kopie ≠ geladen. Solange geändert, werden die Felder nie aus neu geladenen Daten überschrieben. Reiterwechsel und Verlassen der Seite (`beforeunload`) fragen bei ungespeicherten Änderungen nach. Frequenzfeld: UKW Anzeige in MHz mit Komma und zwei Nachkommastellen, sonst kHz ganzzahlig; Eingabe akzeptiert Komma oder Punkt, leer = 0. Fehlertexte an der Zeile: „Name fehlt“, „Name zu lang (höchstens 40 Zeichen)“, „Adresse muss mit http:// oder https:// beginnen“, „Adresse zu lang (höchstens 250 Zeichen)“, „Keine gültige Frequenz“, „Außerhalb des Bands (min–max Einheit)“.

- [ ] **Step 4: Speichern, Verwerfen, Probehören, Übernehmen** – „Speichern“ ist nur bei Änderungen ohne Fehler aktiv, sendet `list` + `data`, lädt danach `/api/stations` neu (bis zu 5 Versuche im Abstand von 400 ms, bis die Liste dem Gesendeten entspricht) und meldet „Gespeichert“ oder „Das Radio hat die Liste nicht übernommen“. „Verwerfen“ setzt auf den geladenen Stand zurück. ▶ sendet an `/api/stations-play` (bei leerem/ungültigem Feld deaktiviert). Zeile „Gerade läuft: … [auf Taste n legen]“ mit Auswahl 1–8 nur, wenn die laufende Quelle zur gezeigten Liste gehört (Abfrage von `/api/state` alle 2 s, nicht bei verdeckter Seite); sie schreibt in den Bearbeitungsstand, nicht direkt ins Gerät.

- [ ] **Step 5: Im Browser prüfen (Demo-Modus)** – `web/stations.html?demo` öffnen und durchgehen: jede Liste anzeigen; Name leeren → Fehler, Speichern gesperrt; `89,3` / `89.3` → 89,30; `120` auf UKW → außerhalb; ▲▼ tauscht; Reiterwechsel mit Änderung fragt nach; Verwerfen stellt wieder her; Breite 375 px bedienbar; Konsole ohne Fehler. Ebenso `web/index.html?demo`: Links „Stationen“ vorhanden.

- [ ] **Step 6: Firmware bauen und Tests**

Run: `& "$HOME\.platformio\penv\Scripts\pio.exe" run -e lolins3` und `… test -e native`
Expected: `SUCCESS`, alle Tests PASS.

- [ ] **Step 7: Commit** – Meldung „Add a web page to edit the station presets“.
