# Debug-Seite für Geräte und Pins

## Ziel

Eine Seite in der pmCommonLib, auf der man sieht, was an einem Gerät
angeschlossen ist und was es gerade tut: alle I2C-Geräte, alle angemeldeten
SPI-Geräte und alle GPIO-Pins des ESP32, mit laufend aktualisierten Daten.

Der Anlass: Im Radio sitzen mindestens fünf gleiche Portbausteine (PCF8574) und
es ist mühsam herauszufinden, welcher welcher ist. Auf der Seite drückt man eine
Taste und sieht, bei welcher Adresse welches Bit kippt. Die Seite ist für
Inbetriebnahme und Fehlersuche gedacht und soll in anderen Projekten mit der
Bibliothek ohne Anpassung der Bibliothek benutzbar sein.

## Nicht-Ziele

- Keine automatische Erkennung von SPI-Geräten (der Bus hat keine Adressen).
  Angezeigt wird, was die Anwendung anmeldet.
- Kein Logikanalysator: Pegel werden mit der Abfragerate der Seite gezeigt,
  nicht mit Zeitauflösung.
- Kein ESP8266. Das Modul wird dort nicht übersetzt, der Rest der Bibliothek
  bleibt dort wie er ist.
- Die Typwahl auf der Seite wird nicht gespeichert; dauerhaft legt die
  Anwendung den Typ fest.

## Was auf keinen Fall passieren darf

- Die Seite stört das laufende Radio: Aussetzer im Ton, ein merklich
  langsamerer Hauptloop, ein Tuner, der aus dem Tritt kommt.
- Ein Ausgang schaltet, ohne dass man es ausdrücklich wollte (Lautsprecher-
  Relais, Kanalrelais, Flash-Pins).
- Das Gerät bleibt nach einem Absturz im Debug-Modus hängen.

## Verhalten

Die Seite ist ein weiterer Reiter „Debug“ neben „Status“ und liegt wie alle
Seiten hinter dem Gerätepasswort. Sie hat vier Abschnitte.

**Betriebsart.** Oben steht, ob das Gerät normal läuft oder im Debug-Modus ist,
mit einem Knopf zum Wechseln (Neustart mit Rückfrage).

**I2C.** Je Bus eine Liste mit Adresse, Name, Typ und Zustand:

- *gefunden*: antwortet und war angemeldet
- *fehlt*: angemeldet, antwortet aber nicht
- *unbekannt*: antwortet, war nicht angemeldet. Der Katalog schlägt die Typen
  vor, die auf dieser Adresse liegen können; man wählt einen aus.

Darunter stehen je Gerät die Daten, wie der Katalog sie für den Typ liefert.
Beispiel PCF8574:

```
0x23  Preselect-Tasten   PCF8574   gefunden
      P7 P6 P5 P4 P3 P2 P1 P0
       1  1  1  1  0  1  1  1      (P3 eben geändert, hervorgehoben)
      T8 T7 T6 T5 T4 T3 T2 T1      (Beschriftung aus der Anwendung)
```

Ein Knopf „Neu scannen“ sucht den Bus erneut ab.

**SPI.** Liste der angemeldeten Geräte mit Bus-Pins, CS und weiteren Pins
(Reset, DREQ ...). Hat die Anwendung eine Lesefunktion mitgegeben, stehen deren
Werte darunter.

**GPIO.** Alle Pins des Chips mit Nummer, Name aus der Anwendung, Belegung
(wie der ESP32-Kern sie kennt: I2C, SPI, UART, PWM, frei ...), Richtung und
Pegel. Geänderte Pegel werden kurz hervorgehoben.

### Zwei Betriebsarten

- **Normalbetrieb:** Die Anwendung läuft. Die Seite zeigt GPIO-Pegel und liest
  nur Geräte, deren Typ im Katalog als „im Betrieb lesbar“ markiert ist. Für die
  übrigen steht „nur im Debug-Modus“. Es wird nichts geschrieben oder
  geschaltet.
- **Debug-Modus:** Die Anwendung startet ihre eigenen Teile nicht, die
  Bibliothek besitzt Busse und Pins allein. Alle Geräte sind lesbar, Ausgänge
  der Geräte (z. B. die Bits eines PCF8574, die Kanäle des MCP4728) lassen sich
  setzen, und freie Pins lassen sich als Eingang, Eingang mit Pull-up/-down,
  Ausgang Low/High oder blinkend einstellen.

Der Wechsel in den Debug-Modus gilt für genau einen Start. Jeder weitere
Neustart, auch durch Watchdog oder Absturz, führt in den Normalbetrieb zurück.

### Schutz

- Gesperrt und nie schaltbar sind: Flash-/PSRAM-Pins, USB-Pins, Pins, die ein
  Bus oder eine Schnittstelle belegt, und Pins, die die Anwendung sperrt (im
  Radio: Lautsprecher-Relais).
- Boot-Pins (Strapping) sind als solche gekennzeichnet und schaltbar.
- Geschaltet wird nur im Debug-Modus und erst nach „Schreiben erlauben“ auf der
  Seite; das gilt, bis die Seite geschlossen oder neu geladen wird.

## Ansätze

1. Nur neben der laufenden Anwendung mitlesen: zeigt das echte Verhalten, aber
   der Si4735 und alles, was Schreiben braucht, bleibt außen vor.
2. Nur im Debug-Modus: alles lesbar und schaltbar, nichts kann stören, aber
   man sieht den normalen Betrieb nie.
3. **Beides auf derselben Seite (gewählt, von Patrick bestätigt):** Der
   Katalog kennzeichnet je Typ, was im Betrieb erlaubt ist; der Debug-Modus
   schaltet den Rest frei. Der Mehraufwand ist klein, und es deckt beide
   Wünsche ab: zusehen, was die Geräte tun, und die Anwendung abschalten, wenn
   sie stört.

## Von Patrick festgelegt

- Die Seite liegt in der Bibliothek und ist wiederverwendbar.
- „Testen“ heißt in erster Linie: sehen, was die Geräte gerade tun und welche
  Daten sie liefern.
- Die Bibliothek bekommt einen Geräte-Katalog.
- Es gibt einen Debug-Modus, in dem die Anwendung abgeschaltet ist.
- Die Anwendung meldet der Bibliothek in ihrem Setup vorab, welche Geräte
  angeschlossen sind bzw. erwartet werden, besonders für SPI.

## Technik (meine Festlegungen)

### Modul

Neues Modul `src/debug/` in der pmCommonLib, erreichbar als
`pmCommonLib.Debug`, nur für ESP32. `PMCOMMONLIB_HAS_DEBUG` zeigt der
Anwendung, dass es da ist; die Bibliothek wird Version 1.2.0. Wer das Modul
nicht benutzt (nichts anmeldet, `Loop()` nicht aufruft), bekommt den Reiter
trotzdem, mit GPIO-Tabelle und dem Hinweis, dass keine Busse angemeldet sind.

### Anmeldung durch die Anwendung

Vor `pmCommonLib.Setup()` bzw. vor dem eigenen Hardware-Setup, in beiden
Betriebsarten gleich:

- I2C-Bus: Name, `TwoWire`, SDA, SCL, Frequenz. Im Debug-Modus startet die
  Bibliothek den Bus selbst mit diesen Werten.
- I2C-Gerät: Bus, Adresse, Typ aus dem Katalog, Name, optional Beschriftungen
  (z. B. für die acht Bits eines PCF8574).
- SPI-Gerät: Name, Bus-Pins (oder „Software-SPI“), CS, benannte Zusatzpins,
  optional eine Lesefunktion mit der Angabe, ob sie im Betrieb laufen darf.
- GPIO: Name je Pin, optional „gesperrt“.
- Je I2C- und SPI-Gerät optional eine Vorbereitung, die die Bibliothek im
  Debug-Modus einmal aufruft, bevor sie das Gerät liest (Reset-Leitung lösen,
  `SPI.begin`, CS-Leitungen auf Ruhepegel). Sie gehört der Anwendung, weil nur
  sie Pins und Treiber kennt.
- Ein „sicherer Zustand“: eine Funktion der Anwendung, die die Bibliothek beim
  Start in den Debug-Modus als Erstes aufruft.

Pins, die zu einem angemeldeten Gerät gehören (CS, Reset, DREQ, Software-SPI),
gelten als belegt und sind auch im Debug-Modus nicht von Hand schaltbar.

### Katalog

Ein Gerätetyp besteht aus: Name, mögliche Adressen, optional eine sichere
Erkennung (ID-Register), einer Lesefunktion, der Angabe „im Betrieb lesbar“
und optionalen Aktionen für den Debug-Modus. Die Lesefunktion liefert eine
von zwei Darstellungen: Bitfeld (mit Beschriftung) oder Liste aus Bezeichnung,
Wert und Einheit. Die Anwendung kann eigene Typen ergänzen.

Typen der ersten Version:

| Typ | im Betrieb lesbar | zeigt | Debug-Modus zusätzlich |
|---|---|---|---|
| PCF8574 | ja | 8 Bits | Bits setzen |
| INA219 | ja | Spannung, Shunt-Spannung, Strom, Leistung (Rohwerte und umgerechnet mit Standard-Kalibrierung) | – |
| BMP180 | nein | Chip-ID, Temperatur, Druck | – |
| DS3231 | ja | Datum, Uhrzeit, Temperatur, Statusbits | – |
| MCP4728 | ja | die vier Kanalwerte | Kanal setzen |
| Si4735 | nein | Baustein, Firmware-Stand | – |

Der Si4735 antwortet erst nach seinem Einschaltkommando. Im Debug-Modus sendet
der Katalog es, um Baustein und Firmware-Stand lesen zu können; das ist die
eine Stelle, an der „Lesen“ den Zustand eines Geräts ändert. Im Normalbetrieb
wird nur gezeigt, ob er antwortet.

BMP180 gilt als nicht im Betrieb lesbar, weil eine Messung aus Starten, Warten
und Abholen besteht und sich mit der Messung der Anwendung überschneiden kann.

### Wo gelesen wird

Die Web-Anfragen laufen im Netzwerk-Task, die Busse gehören dem Hauptloop.
Deshalb ruft die Anwendung `pmCommonLib.Debug.Loop()` aus dem Task auf, dem die
Hardware gehört (im Radio aus `Radio::Loop()`, im Debug-Modus aus `loop()`).
Nur dort wird auf Busse und Pins zugegriffen. Web-Anfragen legen Aufträge ab
und lesen den letzten Stand, geschützt durch einen Mutex.

Damit der Hauptloop nicht leidet:

- gelesen wird nur, solange die Seite offen ist (letzter Abruf jünger als 5 s)
- je Aufruf höchstens ein Gerät, reihum, jedes Gerät höchstens zweimal pro
  Sekunde
- ein Bus-Scan wird über viele Aufrufe verteilt (wenige Adressen je Aufruf),
  und die Busfrequenz bleibt unverändert

### Schnittstelle zum Browser

- `/config/debug.html`: die Seite im vorhandenen Rahmen, breiter als die
  übrigen Karten.
- `GET /api/debug/state`: der ganze Stand als JSON; die Seite fragt etwa einmal
  pro Sekunde ab.
- `POST /api/debug/cmd`: Scan starten, Typ wählen, Betriebsart wechseln, im
  Debug-Modus Pin oder Geräteausgang setzen. Wie die anderen Formulare nur von
  der eigenen Seite aus (Origin-Prüfung); Schreibbefehle werden außerhalb des
  Debug-Modus abgelehnt.

### Debug-Modus

Der Wunsch wird als Merker im Dateisystem abgelegt und beim nächsten Start von
`pmCommonLib.Setup()` gelesen und sofort gelöscht. `pmCommonLib.Debug.Active()`
sagt der Anwendung, dass sie ihr eigenes Setup überspringen soll.

### Im Radio

- Eine Funktion meldet beide I2C-Busse, alle Geräte aus `pins.h` (mit
  Beschriftungen der Tasten, LEDs und Relais, soweit sie aus dem Code
  hervorgehen), VS1053 und Frequenzanzeige als SPI-Geräte und die Namen aller
  benutzten Pins an. Das Lautsprecher-Relais ist gesperrt.
- Sicherer Zustand im Debug-Modus: Lautsprecher-Relais aus (Pegel wie in
  `Speaker`, bevor der Pin Ausgang wird), Lüfter dauernd an, weil niemand die
  Temperatur überwacht. Bausteine, die einen Software-Neustart überdauern
  (Kanalrelais, Tuner, VS1053), bleiben wie sie waren; hörbar ist davon nichts,
  weil der Lautsprecher aus ist.
- Vorbereitungen: für den Si4735 die Reset-Leitung, für den VS1053 `SPI.begin`
  und die drei CS-Leitungen auf Ruhepegel.
- Für den VS1053 gibt das Radio eine Lesefunktion mit (Status, Modus,
  Lautstärke), die nur im Debug-Modus läuft. Sie liest nur Register und setzt
  den Baustein nicht zurück. Die Frequenzanzeige (MAX7219) kann
  man nicht lesen, sie wird nur mit ihren Pins gezeigt.
- Im Debug-Modus startet `setup()` nur Netzwerk und Bibliothek, `loop()` ruft
  nur `pmCommonLib.Debug.Loop()` auf; der Watchdog bleibt aktiv.

### Einstieg nur per Knopf (von Patrick entschieden)

Der Knopf auf der Seite ist der einzige Weg in den Debug-Modus. Er setzt
voraus, dass das Radio bis zum Webserver kommt, und der startet erst am Ende
von `Radio::Setup()`. Hängt das Setup an einem defekten Baustein, ist die Seite
nicht erreichbar; einen zweiten Einstieg (z. B. automatisch nach mehreren
gescheiterten Starts) gibt es bewusst nicht.

## Dem Umsetzer überlassen

- Namen und genaue Form der C++-Schnittstelle und des JSON.
- Aufbau und Gestaltung der Seite im Rahmen des vorhandenen Stils.
- Aufteilung in Dateien; wie die reinen Umrechnungen (INA219, BMP180, DS3231)
  auf dem PC getestet werden.

## Lieferung und Grenzen

- Die Bibliothek ist ein eigenes Repository. Gearbeitet wird dort auf einem
  neuen Branch, der vom jetzigen Stand `fix/logging-dropped-lines` abzweigt.
- Das Radio wird gegen die lokale Kopie der Bibliothek gebaut. Der Eintrag in
  `platformio.ini` zeigt auf GitHub und kann erst auf den neuen Stand gestellt
  werden, wenn der Branch gepusht ist; das Pushen geschieht nur nach Patricks
  Ok.
- Geprüft werden kann: Übersetzen der Firmware und Tests der Umrechnungen auf
  dem PC. Nicht geprüft werden kann das Verhalten am Gerät.
