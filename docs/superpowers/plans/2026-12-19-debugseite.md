# Debug-Seite Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ein Reiter „Debug“ in der pmCommonLib, der I2C-Geräte, angemeldete SPI-Geräte und alle GPIO-Pins mit Live-Daten zeigt, plus ein Debug-Modus, in dem die Anwendung abgeschaltet ist und Ausgänge schaltbar sind; das Radio meldet seine Hardware an.

**Architecture:** Neues Modul `src/debug/` in der pmCommonLib (`pmCommonLib.Debug`, nur ESP32). Die Anwendung meldet Busse, Geräte und Pins an und ruft `Debug.Loop()` aus dem Task auf, dem die Hardware gehört; nur dort wird auf Busse und Pins zugegriffen. Web-Anfragen (Netzwerk-Task) legen Aufträge ab und lesen einen Schnappschuss, beides unter einem `pmMutex`. Alles Rechnen ohne Hardware (Umrechnungen, Regeln) liegt in einem Header ohne Arduino-Abhängigkeit und wird auf dem PC getestet.

**Tech Stack:** PlatformIO, Arduino-ESP32 3.3 (Peripheral Manager `esp32-hal-periman.h`, `esp_gpio_reserve.h`), ESPAsyncWebServer 3.12, ArduinoJson 7, LittleFS, Unity (native Tests), HTML/JS ohne Framework.

**Spec:** `docs/superpowers/specs/2026-12-19-debugseite-design.md` (in ESP32Radio)

## Global Constraints

- Zwei Repositories: Bibliothek `D:\PMortara\Dokumente\VSCodeProjects\pmCommonLib` (Tasks 1–4), Radio `D:\PMortara\Dokumente\VSCodeProjects\ESP32Radio` (Task 5). In der Bibliothek auf neuem Branch `debug-page`, abgezweigt von `fix/logging-dropped-lines`. **Nichts pushen.**
- Befehle mit dem PowerShell-Tool. PlatformIO: `& "$HOME\.platformio\penv\Scripts\pio.exe"`. Native Tests brauchen den zig-Shim-Ordner (`g++.cmd`, `gcc.cmd`, `ar.cmd`, `ranlib.cmd`) vorn im PATH.
- Das Modul wird nur für ESP32 übersetzt (`#if defined(ESP32)` um alle `.cpp`-Inhalte und um das Mitglied in `pmCommonLibClass`); `pio run -e esp8266` der Bibliothek muss weiter durchlaufen.
- Bibliothek wird Version 1.2.0 (`library.json`, `PMCOMMONLIB_VERSION_MINOR 2`), neues Makro `PMCOMMONLIB_HAS_DEBUG 1`.
- Im Normalbetrieb schreibt das Modul nie auf einen Bus oder Pin und liest nur Typen mit `readableWhileRunning`. Schreiben nur, wenn `Active()`.
- Gelesen wird nur, solange der letzte Abruf von `/api/debug/state` jünger als 5 s ist; je `Loop()`-Aufruf höchstens ein Gerät; jedes Gerät höchstens alle 500 ms; ein Scan prüft höchstens 4 Adressen je Aufruf (0x08–0x77) und ändert die Busfrequenz nicht.
- Der Debug-Modus gilt für genau einen Start: der Merker wird beim Lesen sofort gelöscht.
- Texte der Seite auf Englisch wie die übrigen Seiten der Bibliothek; Gerätenamen aus dem Radio auf Deutsch.
- Kein neuer Eintrag in `lib_deps` des Radios (doppelte Bibliotheken brechen den Link).

## Review Focus

1. Ein Gerät antwortet während der Anzeige nicht mehr (abgezogen): Die Seite zeigt „no answer“ statt alter Werte, der Loop blockiert nicht. → Test in Task 1 (`DeviceState`), Verhalten in Task 3 Step 3.
2. Schreibbefehl im Normalbetrieb, auf einen gesperrten oder belegten Pin, oder mit unsinnigen Werten (Pin 999, Ausgang 9, Wert 70000): wird abgelehnt, nichts schaltet. → Tests in Task 1 (`PinSwitchable`, `OutputWriteAllowed`).
3. Absturz oder Watchdog im Debug-Modus: der nächste Start ist normal. → Task 3 Step 2 (Merker vor allem anderen löschen), Prüfung in Task 6.
4. Seite geschlossen oder zwei Fenster offen, Scan während Scan: kein Lesen nach 5 s ohne Abruf, kein doppelter Scan. → Test in Task 1 (`ReadDue`), Task 3 Step 3.
5. Anwendung meldet Unsinn an (unbekannter Typname, Adresse außerhalb 0x08–0x77, Bus-Index ohne Bus, Pin −1 wie `VS1053_RESET`): Eintrag wird als „unknown type“ gezeigt bzw. ignoriert, kein Absturz. → Task 3 Step 1.

---

### Task 1: Rechenlogik ohne Hardware (Bibliothek)

**Files:**
- Create: `src/debug/debug_logic.hpp`
- Create: `test/test_debug_logic/test_main.cpp`
- Modify: `platformio.ini` (neues `[env:native]`: `platform = native`, `test_framework = unity`, `test_build_src = no`, `build_flags = -std=gnu++17 -I src`; in `[env:esp32]` und `[env:esp8266]` `test_ignore = *`)

**Interfaces:**
- Produces (alles `inline` im Namespace `pmDebugLogic`, nur `<stdint.h>`/`<stdio.h>`, kein Arduino):

```cpp
int32_t  Ina219BusMilliVolts(uint16_t reg);          // (reg >> 3) * 4
int32_t  Ina219ShuntMicroVolts(uint16_t reg);        // signed * 10
int32_t  Ina219MilliAmps(int32_t shuntMicroVolts);   // 0.1-Ohm-Shunt: uV / 100

struct Bmp180Calibration { int16_t ac1, ac2, ac3; uint16_t ac4, ac5, ac6; int16_t b1, b2, mb, mc, md; };
struct Bmp180Result { int32_t temperatureTenths; int32_t pressurePa; };
Bmp180Result Bmp180Compensate(const Bmp180Calibration &c, int32_t ut, int32_t up, uint8_t oss);

struct Ds3231Time { int year, month, day, hour, minute, second; };
Ds3231Time Ds3231Decode(const uint8_t reg[7]);       // Register 0x00..0x06, 12-h-Modus beachten
float      Ds3231Temperature(uint8_t msb, uint8_t lsb);

uint16_t Mcp4728ChannelValue(const uint8_t data[24], uint8_t channel); // ((d[c*6+1] & 0x0F) << 8) | d[c*6+2]

// Antwort auf POWER_UP mit FUNC=15 (Query Library ID), 8 Bytes. out z.B. "Si4735-B20"
bool Si47xxPartName(const uint8_t response[8], char *out, size_t outSize); // PN = response[1] hex, FW = [2][3] ASCII, Rev = [6] ASCII

enum class DeviceState { Found, Missing, Unknown, NoAnswer };
// expected: angemeldet; inScan: beim letzten Scan gefunden; lastReadOk: letzter Leseversuch gelang (true, wenn nie gelesen)
DeviceState GetDeviceState(bool expected, bool inScan, bool lastReadOk);

bool ReadDue(uint32_t now, uint32_t lastRead, uint32_t lastPoll);   // now-lastPoll < 5000 && now-lastRead >= 500, überlaufsicher
bool PinSwitchable(bool debugMode, bool validOutputPin, bool reserved, bool ownedByPeripheral, bool lockedByApp, bool ownedByDevice);
bool OutputWriteAllowed(bool debugMode, bool typeHasWrite, uint8_t output, uint8_t outputCount, uint32_t value, uint16_t maxValue);
```

- [ ] **Step 1:** Branch `debug-page` von `fix/logging-dropped-lines` anlegen.
- [ ] **Step 2: Tests schreiben** (`test/test_debug_logic/test_main.cpp`), mit diesen Werten:

```cpp
TEST_ASSERT_EQUAL(4000, Ina219BusMilliVolts(0x1F40));
TEST_ASSERT_EQUAL(-10,  Ina219ShuntMicroVolts(0xFFFF));
TEST_ASSERT_EQUAL(100,  Ina219MilliAmps(10000));

// Beispiel aus dem BMP180-Datenblatt
Bmp180Calibration c{408, -72, -14383, 32741, 32757, 23153, 6190, 4, -32768, -8711, 2868};
auto r = Bmp180Compensate(c, 27898, 23843, 0);
TEST_ASSERT_EQUAL(150, r.temperatureTenths);
TEST_ASSERT_EQUAL(69964, r.pressurePa);

uint8_t t[7] = {0x56, 0x34, 0x12, 0x03, 0x19, 0x12, 0x26};
auto d = Ds3231Decode(t);   // 2026-12-19 12:34:56
uint8_t pm[7] = {0x00, 0x00, 0x65, 0x01, 0x01, 0x01, 0x00};
TEST_ASSERT_EQUAL(17, Ds3231Decode(pm).hour);
TEST_ASSERT_EQUAL_FLOAT(25.25f, Ds3231Temperature(0x19, 0x40));
TEST_ASSERT_EQUAL_FLOAT(-0.25f, Ds3231Temperature(0xFF, 0xC0));

uint8_t m[24] = {0}; m[6+1] = 0x8A; m[6+2] = 0xBC;      // Kanal 1, obere Bits sind Konfiguration
TEST_ASSERT_EQUAL(0x0ABC, Mcp4728ChannelValue(m, 1));

uint8_t rev[8] = {0x80, 0x23, '2', '0', 0, 0, 'B', 0};
char name[16]; TEST_ASSERT_TRUE(Si47xxPartName(rev, name, sizeof(name)));
TEST_ASSERT_EQUAL_STRING("Si4735-B20", name);
TEST_ASSERT_FALSE(Si47xxPartName(rev, name, 4));          // Puffer zu klein

TEST_ASSERT_TRUE(DeviceState::Found    == GetDeviceState(true,  true,  true));
TEST_ASSERT_TRUE(DeviceState::Missing  == GetDeviceState(true,  false, true));
TEST_ASSERT_TRUE(DeviceState::Unknown  == GetDeviceState(false, true,  true));
TEST_ASSERT_TRUE(DeviceState::NoAnswer == GetDeviceState(true,  true,  false));

TEST_ASSERT_TRUE (ReadDue(10000, 9400, 9000));
TEST_ASSERT_FALSE(ReadDue(10000, 9600, 9000));   // zu früh
TEST_ASSERT_FALSE(ReadDue(10000, 0,    4000));   // Seite zu
TEST_ASSERT_TRUE (ReadDue(100, 0xFFFFFF00u, 0xFFFFFFF0u)); // millis-Überlauf

TEST_ASSERT_TRUE (PinSwitchable(true,  true,  false, false, false, false));
TEST_ASSERT_FALSE(PinSwitchable(false, true,  false, false, false, false)); // Normalbetrieb
// je ein Test: !validOutputPin, reserved, ownedByPeripheral, lockedByApp, ownedByDevice -> false

TEST_ASSERT_TRUE (OutputWriteAllowed(true,  true, 3, 4, 4095, 4095));
TEST_ASSERT_FALSE(OutputWriteAllowed(false, true, 3, 4, 100,  4095));
TEST_ASSERT_FALSE(OutputWriteAllowed(true,  true, 9, 8, 1,    1));
TEST_ASSERT_FALSE(OutputWriteAllowed(true,  true, 0, 4, 70000, 4095));
TEST_ASSERT_FALSE(OutputWriteAllowed(true,  false, 0, 0, 0, 0));
```

- [ ] **Step 3:** `pio test -e native` → schlägt fehl (Header fehlt).
- [ ] **Step 4:** `debug_logic.hpp` implementieren. BMP180 nach der Formel im Datenblatt (Abschnitt 3.5).
- [ ] **Step 5:** `pio test -e native` → alle Tests grün.
- [ ] **Step 6:** Commit „Add hardware independent logic for the debug page“.

### Task 2: Typen und Geräte-Katalog (Bibliothek)

**Files:**
- Create: `src/debug/debug_types.hpp`, `src/debug/debug_catalog.hpp`, `src/debug/debug_catalog.cpp`

**Interfaces:**
- Consumes: `pmDebugLogic` aus Task 1.
- Produces:

```cpp
namespace pmDebug {
struct Value   { String label; String value; String unit; };
struct Reading {                       // genau eine der beiden Darstellungen
    bool ok = false;
    uint8_t bitCount = 0;              // > 0: Bitfeld in bits, Bit 0 = P0
    uint32_t bits = 0;
    std::vector<Value> values;         // sonst Liste
};
struct DeviceType {
    const char *name;                  // "PCF8574"
    uint8_t firstAddress, lastAddress; // mögliche Adressen, einschließlich
    bool readableWhileRunning;
    bool (*identify)(TwoWire &, uint8_t);          // nullptr: keine sichere Erkennung
    bool (*read)(TwoWire &, uint8_t, bool debugMode, Reading &);
    uint8_t outputCount;               // 0: nichts schaltbar
    uint16_t outputMax;                // PCF8574: 1, MCP4728: 4095
    bool (*write)(TwoWire &, uint8_t, uint8_t output, uint16_t value); // nullptr erlaubt
};
const std::vector<DeviceType> &BuiltinTypes();
}
```

Eingebaute Typen (Tabelle der Spec):

| name | Adressen | im Betrieb | identify | read | write |
|---|---|---|---|---|---|
| `PCF8574` | 0x20–0x27 | ja | – | 1 Byte lesen → 8 Bits | Bit setzen: Byte lesen, Bit ändern, schreiben |
| `PCF8574A` | 0x38–0x3F | ja | – | wie PCF8574 | wie PCF8574 |
| `INA219` | 0x40–0x4F | ja | – | Reg 0x02, 0x01 → Bus voltage (V), Shunt voltage (mV), Current (mA, „0.1 Ω shunt assumed“ im Label), Power (mW, aus V·I) | – |
| `BMP180` | 0x77 | nein | Reg 0xD0 == 0x55 | Kalibrierung 0xAA…, Temperatur (0xF4←0x2E, 5 ms), Druck oss 0 (0xF4←0x34, 5 ms) → Chip ID, Temperature (°C), Pressure (hPa) | – |
| `DS3231` | 0x68 | ja | – | Reg 0x00–0x06, 0x0F, 0x11–0x12 → Date, Time, Temperature, Oscillator stopped (OSF) | – |
| `MCP4728` | 0x60–0x67 | ja | – | 24 Bytes lesen → Channel A–D | Multi-Write für einen Kanal (0x40 \| Kanal<<1), Vref/Gain-Bits aus dem gelesenen Stand übernehmen |
| `Si47xx` | 0x11, 0x63 | nein | – | nur wenn `debugMode`: POWER_UP mit FUNC=15 (`0x01, 0x0F, 0x05`), 8 Bytes Antwort → Part; die Befehlsfolge vor dem Schreiben gegen AN332 prüfen | – |

Für andere Projekte (Wiederverwendung): zusätzlich `MCP23017` (0x20–0x27, im Betrieb lesbar, GPIOA/GPIOB als 16 Bits, kein Schreiben) und eine reine Namenstabelle `KnownAddress { uint8_t first, last; const char *name; }` für verbreitete Bausteine ohne Lesefunktion (z. B. ADS1115 0x48–0x4B, BME280/BMP280 0x76–0x77, SHT3x 0x44–0x45, AHT20 0x38, PCA9685 0x40–0x7F, SSD1306 0x3C–0x3D, AT24Cxx 0x50–0x57, LM75 0x48–0x4F, HT16K33 0x70–0x77, HD44780-LCD-Backpack 0x27/0x3F), damit unbekannte Geräte auch dort einen Namensvorschlag bekommen. Nichts im Katalog darf etwas über das Radio wissen.

- [ ] **Step 1:** `debug_types.hpp` und Katalog schreiben. Jede `read`-Funktion gibt bei einem Busfehler `false` zurück und wartet nie länger als 20 ms insgesamt. Umrechnungen ausschließlich über `pmDebugLogic`.
- [ ] **Step 2:** `pio run -e esp32` in der Bibliothek → übersetzt. `pio run -e esp8266` → übersetzt (Modul dort leer).
- [ ] **Step 3:** Commit „Add the device catalogue for the debug page“.

### Task 3: Kern des Moduls (Bibliothek)

**Files:**
- Create: `src/debug/debug.hpp`, `src/debug/debug.cpp`, `src/debug/debug_gpio.cpp`

**Interfaces:**
- Consumes: Task 1, Task 2.
- Produces:

```cpp
#define DebugModeFlagPath "/debug_mode.flag"

class pmDebugClass {
  public:
    struct SpiPin { const char *name; int pin; };

    // Anmeldung, vor pmCommonLib.Setup() oder danach, aber vor StartHardware()/Loop()
    int  AddI2CBus(const char *name, TwoWire &wire, int sda, int scl, uint32_t frequency); // Index des Busses
    void AddI2CDevice(int bus, uint8_t address, const char *type, const char *name,
                      std::initializer_list<const char *> labels = {},
                      std::function<void()> prepare = nullptr);
    void AddSpiDevice(const char *name, int clk, int miso, int mosi, int cs,
                      std::initializer_list<SpiPin> extraPins = {}, bool softwareSpi = false,
                      std::function<void()> prepare = nullptr,
                      std::function<bool(pmDebug::Reading &)> read = nullptr,
                      bool readableWhileRunning = false);
    void NamePin(int pin, const char *name, bool locked = false);
    void AddDeviceType(const pmDebug::DeviceType &type);
    void SetSafeState(std::function<void()> fn);

    void Setup();                 // von pmCommonLib.Setup(): Merker lesen und sofort löschen
    bool Active() const;          // true: Debug-Modus, Anwendung überspringt ihr Setup
    void StartHardware();         // nur wenn Active(): SafeState, Busse starten, prepare-Funktionen
    void Loop();                  // aus dem Task, dem die Hardware gehört

    // für die Web-Seite (Task 4), aus dem Netzwerk-Task
    void   FillState(JsonDocument &doc);     // markiert zugleich „Seite offen“
    String Command(const String &action, std::function<String(const char *)> param); // "" = ok, sonst Fehltext
    bool   RequestMode(bool debug);          // Merker setzen/löschen; Neustart macht der Aufrufer
};
```

Befehle für `Command` (Parameter als Text): `scan` (`bus`), `type` (`bus`, `addr`, `type`), `pin` (`pin`, `v` = `in|pullup|pulldown|low|high|blink`), `out` (`bus`, `addr`, `output`, `value`). `pin` und `out` werden über `PinSwitchable` / `OutputWriteAllowed` geprüft und als Auftrag abgelegt; ausgeführt werden sie in `Loop()`.

JSON von `FillState` (Form frei, aber mindestens): `mode`, je Bus `name`, `sda`, `scl`, `frequency`, `scanning`, `devices[]` mit `address`, `name`, `type`, `candidates[]`, `state` (`found|missing|unknown|noanswer`), `readable` (false → „debug mode only“), `labels[]`, `reading`, `outputs`; `spi[]`; `pins[]` mit `pin`, `name`, `use`, `direction`, `level`, `flags` (`reserved`, `strapping`, `locked`), `switchable`.

- [ ] **Step 1: Anmeldung.** Ungültiges wird nicht abgelegt bzw. entschärft: Bus-Index ohne Bus und Adressen außerhalb 0x08–0x77 ignorieren (eine Logzeile), unbekannter Typname → Typ `nullptr` („unknown type“, nur Zustand), Pins < 0 überspringen. Pins angemeldeter Geräte (CS, Extrapins, Software-SPI-Pins) als `ownedByDevice` merken.
- [ ] **Step 2: Betriebsart.** `Setup()` prüft `LittleFS.exists(DebugModeFlagPath)`, löscht die Datei **vor allem anderen** und setzt erst dann `_active`. `RequestMode(true)` legt die Datei an, `RequestMode(false)` löscht sie. `StartHardware()`: SafeState aufrufen, dann jeden Bus mit `wire.begin(sda, scl, frequency)` starten, dann alle `prepare`-Funktionen.
- [ ] **Step 3: `Loop()`.** Reihenfolge je Aufruf: (1) ein abgelegter Schreibauftrag, (2) laufender Scan: 4 Adressen mit `beginTransmission`/`endTransmission`, (3) wenn `ReadDue`: das nächste fällige Gerät lesen (I2C mit Typ und – im Normalbetrieb – `readableWhileRunning`; SPI mit Lesefunktion nach derselben Regel), (4) blinkende Pins mit 2 Hz umschalten. Die GPIO-Tabelle wird nicht hier, sondern direkt in `FillState` gelesen (Pegel lesen ist aus jedem Task ungefährlich); so zeigt die Seite die Pins auch in Projekten, die `Loop()` nie aufrufen. Beim ersten Aufruf und bei `scan` wird jeder Bus einmal gescannt; ein Scan-Wunsch während eines Scans wird ignoriert. Ergebnisse unter `pmLockGuard` in den Schnappschuss; gelingt ein Lesen nicht, wird die alte `Reading` verworfen (`ok = false`).
- [ ] **Step 4: GPIO-Tabelle (`debug_gpio.cpp`).** Für `0 .. SOC_GPIO_PIN_COUNT-1`, nur `GPIO_IS_VALID_GPIO`: `use` aus `perimanGetPinBusType` + `perimanGetTypeName`, `ownedByPeripheral` = Bus-Typ weder `ESP32_BUS_TYPE_INIT` noch `ESP32_BUS_TYPE_GPIO`; `reserved` aus `esp_gpio_is_pin_reserved`; Strapping-Pins als Tabelle je `CONFIG_IDF_TARGET_*` (ESP32: 0, 2, 5, 12, 15; S2: 0, 45, 46; S3: 0, 3, 45, 46; C3: 2, 8, 9); Pegel mit `gpio_get_level`, Richtung über `gpio_get_io_config` (bzw. was der installierte Kern bietet – im Kern nachsehen). Pegel lesen ändert die Pin-Konfiguration nicht (kein `pinMode`, kein `digitalRead` auf fremden Pins).
- [ ] **Step 5:** `pio run -e esp32` und `pio run -e esp8266` → übersetzen.
- [ ] **Step 6:** Commit „Add the debug module: registration, scan, live reading, debug mode“.

### Task 4: Seite, HTTP und Einbindung (Bibliothek)

**Files:**
- Create: `src/debug/debug_page.cpp`
- Modify: `src/pmCommonLib.hpp` (Mitglied `pmDebugClass Debug;`, Makros), `src/pmCommonLib.cpp` (`Debug.Setup()` direkt nach `ConfigHandler.Setup()`, `Debug.Begin()` in `Start()` nach `ConfigHandler.Begin()`), `src/debug/debug.hpp` (`void Begin();`), `src/config/config_handler.cpp` (CSS: Klasse für breite Karte, vom Rahmen gesetzt, wenn die Seite `debug` heißt, oder allgemeiner über ein Feld in `ConfigPageDefinition`), `library.json` (1.2.0), `README.md` (Abschnitt „Debug page“ mit Anmeldebeispiel)

**Interfaces:**
- Consumes: `FillState`, `Command`, `RequestMode` aus Task 3; `RegisterConfigPage`, `RegisterOn`, `sameOrigin`-Muster aus `config_handler.cpp`.
- Produces: Reiter `/config/debug.html` (Titel „Debug“), `GET /api/debug/state` (JSON), `POST /api/debug/cmd` (Parameter `a` + die aus Task 3; `a=mode` mit `v=debug|normal` setzt den Merker und startet nach 1 s neu, wie der Reboot der Statusseite). Antworten: 200 `ok`, 400 mit Fehltext, 403 bei fremdem Origin.

- [ ] **Step 1:** Handler und Routen. Die Origin-Prüfung aus `config_handler.cpp` wiederverwenden (als gemeinsame Funktion herausziehen statt kopieren).
- [ ] **Step 2:** Seite (HTML + JS als `PROGMEM`-Text, vom Reiter-Rahmen umgeben): Abschnitte Mode, I2C, SPI, GPIO wie in der Spec. JS fragt jede Sekunde `/api/debug/state` ab und baut die Tabellen neu; Werte, die sich seit dem letzten Abruf geändert haben, 1 s hervorheben. Bitfelder als P7…P0 mit Beschriftungszeile. Unbekannte Geräte: Auswahlfeld mit `candidates`. Schaltflächen für Pins und Ausgänge nur im Debug-Modus und erst nach „Allow writing“ (nur im Browser gemerkt, weg nach Neuladen). Moduswechsel mit `confirm()`. Alle Texte aus dem JSON mit `textContent` einsetzen, nie als HTML.
- [ ] **Step 3:** `pio run -e esp32` und `-e esp8266` → übersetzen. Seite zusätzlich als Datei im Scratchpad mit einem festen Beispiel-JSON im Browser öffnen und alle vier Abschnitte ansehen (beide Betriebsarten).
- [ ] **Step 4:** Commit „Add the debug page and wire the module into the library“.

### Task 5: Radio anbinden (ESP32Radio)

**Files:**
- Create: `src/debughardware.cpp`, `include/debughardware.hpp`
- Modify: `src/main.cpp`, `src/radio.cpp`, `include/radio.hpp`, `README.md`

**Interfaces:**
- Consumes: `pmCommonLib.Debug` aus Task 3/4.
- Produces: `void RegisterDebugHardware();` und `void Radio::SetupDebugMode();`

- [ ] **Step 1: Bus 2 auf `Wire1` umstellen.** In `Radio::Setup()` `_i2cwire = &Wire1;` statt `new TwoWire(1)` (dieselbe Schnittstelle Nummer 1, aber vor dem Setup als Objekt vorhanden).
- [ ] **Step 2: `RegisterDebugHardware()`**, alles hinter `#ifdef PMCOMMONLIB_HAS_DEBUG`:
  - Busse: „Bus 1“ `Wire` 42/41 mit `Config::I2C1_FREQUENCY`; „Bus 2“ `Wire1` 39/40, 100000.
  - Geräte Bus 1: 0x20 `PCF8574` „Uhrentasten“, 0x27 `PCF8574` „Uhren-Display (LCD)“, 0x40 `INA219` „Leistungsmessung“, 0x77 `BMP180` „Temperatur“, 0x68 `DS3231` „Uhr (RTC)“, 0x11 `Si47xx` „Tuner“ mit `prepare`: `SI4735_RESET` als Ausgang auf HIGH.
  - Geräte Bus 2: 0x21 „Stationstasten-LEDs“, 0x22 „Tunertasten“, 0x23 „Stationstasten“, 0x24 „Kanalrelais“, 0x25 „Kanaltasten“, alle `PCF8574`.
  - `METER_DAC` 0x60 `MCP4728` „Zeigerinstrumente“ auf beiden Bussen anmelden ist falsch (einer würde als „fehlt“ gezeigt): nicht anmelden, er erscheint als „unknown“ mit Kandidat `MCP4728`; im README erwähnen.
  - Bit-Beschriftungen P0…P7 je Baustein aus den Komponenten ablesen (`buttonpanel.cpp`, `channelbuttons.cpp`, `channelswitch.cpp`, `preselect_leds.cpp`, `tunerbuttons.cpp`, `clockbuttons.cpp`); wo der Code keine Bedeutung hergibt, keine Beschriftung.
  - SPI: „VS1053“ CLK 6, MISO 7, MOSI 18, CS 16, Extrapins XDCS 4, SD-CS 5, DREQ 15; `prepare`: `SPI.begin(6, 7, 18)`, die drei CS-Pins als Ausgang HIGH, DREQ als Eingang; `read` (nur Debug-Modus): SCI-Register MODE (0x00), STATUS (0x01), VOL (0x0B) per `SPI.transfer` lesen (Lesebefehl 0x03, CS LOW, 200 kHz) → drei Werte hex, plus „Version“ aus STATUS Bits 4–7. „Frequenzanzeige (MAX7219)“ Software-SPI CLK 3, DATA 8 (als MOSI), CS 46, ohne Lesefunktion.
  - Pins benennen: alle aus `Pins` in `pins.h`; `SPEAKER_RELAIS` und `FAN` gesperrt.
  - Sicherer Zustand: `digitalWrite(SPEAKER_RELAIS, HIGH)` **vor** `pinMode(..., OUTPUT)`; Lüfter `pinMode(FAN, OUTPUT)` und HIGH.
- [ ] **Step 3: `main.cpp`.** `RegisterDebugHardware()` vor `pmCommonLib.Setup()`. Danach: wenn `pmCommonLib.Debug.Active()` → `pmCommonLib.Debug.StartHardware(); _radio.SetupDebugMode();`, sonst wie bisher `_radio.Setup()`. In `loop()`: wenn `Active()` zuerst `pmCommonLib.Debug.Loop()`, dann wie bisher `_radio.Loop()` (das nur die Warteschlange leert, weil `setupdone` false bleibt).
- [ ] **Step 4: `Radio::SetupDebugMode()`**: `UiQueue.Begin(32); NetQueue.Begin(32); startNetTask();` und eine Logzeile. Kein `WebUi::Begin()`.
- [ ] **Step 5: Normalbetrieb.** In `Radio::Loop()` nach der `setupdone`/`OTAOnly`-Prüfung und nicht während eines OTA-Updates `pmCommonLib.Debug.Loop()` aufrufen.
- [ ] **Step 6: Bauen gegen die lokale Bibliothek.** `platformio.ini` ins Scratchpad kopieren, Env in `lolins3_devlib` umbenennen, die pmCommonLib-Zeile durch `symlink://D:/PMortara/Dokumente/VSCodeProjects/pmCommonLib` ersetzen, aus dem Projektordner `pio run -c <Kopie> -e lolins3_devlib` → übersetzt und linkt. `pio test -e native` im Radio → weiter grün.
- [ ] **Step 7:** README des Radios: kurzer Abschnitt zur Debug-Seite und zum Debug-Modus (was aus ist, sicherer Zustand, Einstieg nur per Knopf). Commit „Register the radio's hardware with the debug page“. `platformio.ini` bleibt auf dem alten Bibliotheksstand, bis der Bibliotheks-Branch gepusht ist.

### Task 6: Abschlussprüfung

- [ ] **Step 1:** Bibliothek: `pio test -e native`, `pio run -e esp32`, `pio run -e esp8266` → alle grün.
- [ ] **Step 2:** Radio: Build aus Task 5 Step 6 und `pio test -e native` → grün. Größe der Firmware vor/nach notieren.
- [ ] **Step 3:** Gegen die Spec lesen: „Was auf keinen Fall passieren darf“ Punkt für Punkt am Code belegen (kein Schreibpfad ohne `Active()`; Merker wird vor allem anderen gelöscht; Grenzen des Lesens im Loop).
- [ ] **Step 4:** Bericht an Patrick: was gebaut und übersetzt ist, dass nichts am Gerät geprüft wurde, und die Frage, ob der Bibliotheks-Branch gepusht und `platformio.ini` umgestellt werden soll.
