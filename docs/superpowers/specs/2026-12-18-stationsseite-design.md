# Stationsseite im Web-Interface

## Wozu

Die Stationstasten lassen sich heute nur am Gerät belegen: beim Internetradio
über Sendersuche und Speichertaste, beim Tuner durch Abstimmen und Speichern.
Eine eigene Stream-Adresse eintippen geht nirgends. Die neue Seite macht alle
Speicherplätze im Browser sichtbar und änderbar.

## Ziele

- Die 8 Internetradio-Tasten bearbeiten: Name und Stream-Adresse.
- Die 8 Speicherplätze jedes Tunerbands bearbeiten: LW, MW, KW 1, KW 2, KW 3, UKW
  (Frequenz).
- Reihenfolge ändern, Probehören, den gerade laufenden Sender auf eine Taste legen.

## Nicht-Ziele

- Mehr als 8 Plätze pro Liste (das Gerät hat 8 Tasten).
- Namen für Tuner-Speicherplätze. Sie bleiben reine Frequenzen (meine Entscheidung;
  UKW-Sender zeigen ihren Namen ohnehin per RDS).
- Das interne Band "ALL" erscheint nicht, es hat keine Taste.
- Import/Export der Listen.

## Was auf keinen Fall passieren darf

- Halb gespeicherte Listen oder Verlust bestehender Plätze durch eine ungültige Eingabe.
- Aussetzer im laufenden Ton, nur weil die Seite geöffnet oder gespeichert wird
  (außer die gerade spielende Taste wurde geändert).

## Die Seite

Erreichbar unter `/stations`, verlinkt in der Kopfzeile und im Fuß der Frontplatte
("Stationen"), im gleichen Stil wie das Blatt unter dem Receiver.

```
STATIONEN                                             ← zurück zum Radio
[ Internet ] [ UKW ] [ MW ] [ LW ] [ KW 1 ] [ KW 2 ] [ KW 3 ]

Internet:
 1  [HR-Info        ] [http://dispatcher.rndfnk.com/hr/...]  ▲ ▼  ▶
 …
 8  [NRW Rockradio  ] [http://rnrw.cast.addradio.de/...   ]  ▲ ▼  ▶
 Gerade läuft: Radio Bob   [auf Taste 3 legen ▾]

UKW:
 1  [ 89,30 ] MHz   ▲ ▼  ▶
 2  [103,90 ] MHz   ▲ ▼  ▶
 3  [       ] MHz   ▲ ▼        (leer = nicht belegt)
 Gerade eingestellt: 94,40 MHz   [auf Taste 3 legen ▾]

                                   [Verwerfen]  [Speichern]
```

Regeln:

- Jede Liste (Internet oder ein Band) wird für sich bearbeitet und gespeichert.
  Erst "Speichern" schreibt dauerhaft; ein Wechsel der Liste mit ungespeicherten
  Änderungen fragt nach.
- ▲▼ tauscht zwei Plätze. ▶ spielt die Zeile sofort, ohne zu speichern, und
  schaltet dazu nötigenfalls auf die passende Quelle bzw. das Band um.
- "Gerade läuft / eingestellt" erscheint nur, wenn die laufende Quelle zur
  gezeigten Liste gehört.
- Prüfung Internet: Name 1–40 Zeichen, Adresse beginnt mit `http://` oder
  `https://`, höchstens 250 Zeichen.
- Prüfung Tuner: UKW in MHz mit Komma oder Punkt, die anderen Bänder in kHz;
  der Wert muss in den Bandgrenzen liegen, die das Gerät liefert. Leer heißt
  nicht belegt (die Taste springt dann wie heute auf die Standardfrequenz des Bands).
- Fehler stehen an der Zeile; bei einem Fehler wird nichts gespeichert. Das Gerät
  prüft dieselben Regeln noch einmal.
- Nach dem Speichern: Spielt gerade die geänderte Taste, wechselt das Radio auf
  die neue Adresse bzw. Frequenz. Die Namen auf der Frontplatte sind sofort aktuell.
- Ohne Verbindung zum Radio (Datei lokal geöffnet oder `?demo`) arbeitet die Seite
  mit Beispieldaten, wie die Frontplatte.

## Wege, das zu bauen

1. **Eigene Seite mit eigenem Lese- und Speicherweg (gewählt).** Eine zweite
   eingebettete HTML-Datei `web/stations.html`, dazu `GET /api/stations` (alle
   Listen samt Bandgrenzen) und `POST /api/stations` (eine ganze Liste). Hält die
   Frontplatte schlank und die alle 600 ms abgefragten Zustandsdaten klein; lange
   Adressen sind kein Problem.
2. **Abschnitt in der Frontplatte über den vorhandenen Befehlsweg.** Weniger
   Dateien, aber die Adressen aller Listen müssten in jeder Zustandsabfrage
   mitreisen, und der Befehlsweg begrenzt Werte auf 128 Zeichen – zu kurz für
   manche Stream-Adresse.
3. **Über die Einstellungsseiten von pmCommonLib.** Würde dort gut hinpassen, aber
   die Bibliothek ist eine fremde Abhängigkeit; Probehören und "laufenden Sender
   übernehmen" brauchen ohnehin den Weg zum Radio.

## Festlegungen für den Bau

- Die Anfragen kommen im Webserver-Task an, die Stationsdaten gehören der
  Hauptschleife. Wie bei `/api/state`: Die Hauptschleife veröffentlicht einen
  fertigen JSON-Schnappschuss der Listen (beim Start und nach jeder Änderung),
  `GET` liefert ihn aus. `POST` prüft Herkunft (wie `/api/cmd`) und Form, reicht
  die Liste über `UiQueue` an die Hauptschleife und antwortet mit 204; die Seite
  liest danach neu.
- Tuner: Die Plätze des aktiven Bands liegen im Speicher, die der anderen Bänder
  nur in den Preferences (`radio_tuner_<Band>`, `PRESET_n`). Lesen und Schreiben
  fremder Bänder geht direkt über die Preferences; beim aktiven Band wird zusätzlich
  der Speicherstand aktualisiert. Geschrieben wird nur, was sich geändert hat.
- Internetradio: neue öffentliche Methoden zum Setzen aller 8 Plätze und zum
  Probehören einer Adresse; gespeichert wird über das vorhandene `SavePresets()`.
- Die reine Prüf- und Umrechnungslogik (Adresse gültig, Frequenz in den
  Bandgrenzen) kommt nach `lib/RadioLogic`, damit sie die nativen Tests abdecken.

## Dem Bau überlassen

- Genaues JSON-Format und die Aufteilung der Funktionen.
- Feinheiten der Gestaltung, solange sie zur Frontplatte passen und auf dem
  Telefon bedienbar bleiben.
