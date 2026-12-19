# Bandkatalog: Sender im Band per Suchlauf

## Ziel

Auch in den Tuner-Bändern (LW, MW, KW 1–3, UKW) Sender aus einer Liste wählen,
statt Frequenzen einzutippen. Die Liste erstellt das Radio selbst mit einem
Suchlauf über das ganze Band. Gestartet wird nur von der Stationsseite.

## Nicht-Ziele

- Keine Taste am Gerät, kein MQTT-Schalter für den Bandsuchlauf.
- Keine Namen für AM-Sender, keine von Hand gepflegten Katalogeinträge.
- Der bisherige Suchlauf (nächster Sender, 6 s halten) bleibt unverändert.

## Verhalten

- In jedem Band-Reiter gibt es „Sender im Band“ mit „Band absuchen“.
- Der Suchlauf schaltet das Radio auf das Band, beginnt am unteren Bandende und
  lässt den Chip ohne Umlauf bis zum oberen Ende suchen. Jeder Fund wird mit
  Frequenz, Pegel (RSSI) und Rauschabstand (SNR) gemerkt.
- UKW: pro Fund wird auf den RDS-Namen gewartet. Weiter geht es, sobald alle vier Teile
  des Namens da sind und er 1 s unverändert ist, spätestens nach 12 s (ohne RDS
  nach 4 s). Ein unvollständiger Name wird nicht gespeichert. Suchschwelle des
  Chips auf UKW: 10 dBµV Pegel, 6 dB Rauschabstand (gemessen: leere Kanäle bis
  5 dBµV / 0 dB).
  AM-Bänder: 1,5 s je Fund, keine Namen.
- Der Ton bleibt an.
- Die Seite zeigt Fortschritt und die wachsende Liste; „Abbrechen“ beendet den Lauf.
- Bedienung am Gerät (Abstimmen, Stationstaste, Quelle, Suchlauf) bricht ab.
  Lautstärke bricht nicht ab.
- Ende des Laufs: Das Radio kehrt auf die Frequenz von vorher zurück. Lief
  vorher eine andere Quelle oder ein anderes Band, schaltet es dorthin zurück –
  außer der Lauf wurde durch Bedienung am Gerät abgebrochen.
- Nur ein vollständiger Lauf ersetzt den Katalog. Nach Abbruch oder Fehler
  bleibt der alte Katalog.
- Der Katalog liegt je Band im Flash und übersteht einen Neustart, mit
  Zeitpunkt des Laufs (wenn die Uhr gestellt ist).
- ▶ stellt einen Eintrag ein, „auf Taste n“ übernimmt die Frequenz in die
  Arbeitskopie; gespeichert wird wie bisher mit „Speichern“.
- Höchstens 60 Einträge je Band; ist die Liste voll, endet der Lauf.

## Ansätze

1. **Chip-Suchlauf ohne Umlauf, Katalog im Flash (gewählt).** Nutzt die
   Bewertung des Chips (Pegel, Rauschabstand, Ablage), wie der vorhandene
   Suchlauf. Katalog bleibt erhalten.
2. Jeden Kanal einzeln anfahren und selbst bewerten: volle Kontrolle über die
   Schwelle, aber langsam (UKW 200 Kanäle) und eigene Schwellen nötig.
3. Katalog nur im RAM oder im Browser: weniger Code, aber nach Neustart bzw.
   in einem anderen Browser weg.

**Nachtrag nach dem Test am Gerät:** Ansatz 1 hat sich nicht bewährt. Der
Suchlauf des Chips übersprang bei jedem Lauf andere Sender, auch starke.
Der Katalog-Suchlauf fährt deshalb jeden Kanal des Rasters selbst an (Ansatz 2),
stumm, und misst Pegel, Rauschabstand und auf UKW die Frequenzablage
(höchstens 25 kHz). Von zwei Nachbarkanälen zählt der mit dem besseren
Rauschabstand. UKW dauert so etwa 1:45 min. Die AM-Schwellen (25 dBµV, 5 dB)
sind die Vorgaben des Chips und nicht gemessen.

## Umsetzung

- `lib/RadioLogic`: `CatalogEntry {freq, rssi, snr, name[8]}`, Packen/Entpacken
  des Flash-Formats (Version 1, Kopf 6 Byte, 12 Byte je Eintrag, Little Endian),
  RDS-Name nach UTF-8 (deutsche Umlaute, sonst ASCII). Mit Unit-Tests.
- `FMTuner4735`: Zustände Aus / Suchen / Hören, `StartScan()`, `CancelScan()`,
  Ende über `stopSeek()` (damit jede Bedienung abbricht). Kataloge je Band im
  RAM, gespeichert als Blob `CATALOG` im Namensraum `radio_tuner_<Band>`.
- `/api/stations` liefert je Band `catalog {time, stations:[[f,rssi,snr,name]]}`
  und oben `scan {band, state, stations}` (`state`: `idle`, `running`, `done`,
  `cancelled`, `failed`, `nosave`). `/api/state` meldet `player.scan`.
- Neuer Endpunkt `POST /api/stations-scan` mit `list=<Band>` oder `stop=1`.
- Fortschritt errechnet die Seite aus `player.frequency`, `min`, `max`.
