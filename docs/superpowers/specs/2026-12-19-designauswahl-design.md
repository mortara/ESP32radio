# Wählbares Design der Weboberfläche

## Ziel

Die Radioseite und die Stationsseite gibt es in drei Designs, zwischen denen
man umschalten kann: das bisherige („Klassisch“), ein modernes und eines, das
der Front des Siemens RS 555 nachempfunden ist, in dem die Technik steckt.

## Nicht-Ziele

- Die Seiten der pmCommonLib (Einstellungen, Protokoll, Konsole) bleiben, wie
  sie sind.
- Keine neue Bedienfunktion: alle drei Designs bedienen dieselben Befehle.
- Kein Siemens-Schriftzug (fremde Marke), nur „RS 555“.

## Verhalten

- Unten auf der Radioseite gibt es ein Auswahlfeld „Design“ mit Klassisch,
  Modern und RS 555. Die Umschaltung wirkt sofort, ohne Neuladen.
- Die Auswahl wird im Radio gespeichert und gilt für alle Browser. Ein anderes
  offenes Fenster übernimmt sie mit dem nächsten Zustandsabruf.
- Voreinstellung ist Klassisch; es sieht aus wie bisher.
- **Modern:** flach, Karten, eine Akzentfarbe, hell oder dunkel nach der
  Einstellung des Browsers. Frequenz oder Sendername groß in normaler Schrift,
  Signal und Leistung als Balken, Lautstärke als Leiste mit − und +.
- **RS 555:** gebürstete Silberfront. Oben die Reihe grüner Band-Lämpchen,
  links die grüne Punktmatrix (5×7) mit Frequenz oder Sendername, darunter die
  acht Stationstasten mit roten Lämpchen, in der Mitte die schwarzen
  Suchlauf-Wippen, rechts das grün leuchtende Fenster mit Instrumenten und
  Skala und das gelbgrüne LCD mit den zwei Textzeilen. Schwarzer
  Lautstärkeknopf, flache schwarze Tasten, Beschriftung in Kleinbuchstaben.
- Die Stationsseite bekommt je Design passende Farben und Schriften, der Aufbau
  bleibt gleich.

## Ansätze

1. **Ein HTML, ein Skript, Design über `data-theme` am `<html>` (gewählt):**
   Das bisherige CSS bleibt die Grundlage, die zwei neuen Designs sind
   Überschreibungen. Was ein Design zusätzlich braucht (Punktmatrix,
   Lämpchenreihe), steht im HTML und ist in den anderen ausgeblendet. Die Logik
   gibt es nur einmal.
2. Drei getrennte Seiten: jedes Design frei, aber die Bedienlogik dreifach im
   Flash und dreifach zu pflegen.
3. Auswahl nur im Browser (localStorage): keine Firmware-Änderung, aber jedes
   Gerät müsste einzeln umgestellt werden – verworfen, gewünscht ist die
   Speicherung im Radio.

## Technik

- Firmware: das Design liegt als Zahl im NVS (`webui` / `THEME`).
  `POST /api/cmd` mit `a=theme&v=<classic|modern|rs555>` setzt es, `/api/state`
  nennt es als `theme`. Unbekannte Namen werden abgelehnt
  (`RadioLogic::ThemeIndex`, mit Host-Test).
- Damit die Seite nicht erst im alten Design aufblitzt, schickt das Radio mit
  beiden Seiten ein Cookie `theme=…`; ein Skript im Kopf der Seite setzt daraus
  `data-theme`, bevor gezeichnet wird.
- Ohne Radio (Datei direkt geöffnet, Demo) merkt sich der Browser die Auswahl
  selbst.
