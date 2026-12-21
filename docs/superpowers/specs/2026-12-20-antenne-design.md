# Antenne für LW, MW und KW am Si4735

## Ziel

Das Radio empfängt bisher nur UKW, weil nur am FM-Eingang (FMI) des Si4735 eine
Antenne hängt. Die Firmware kennt LW, MW und KW 1–3 schon. Es fehlt die Antenne
am AM-Eingang (AMI) des Tunermoduls.

- **Ziel:** brauchbarer Empfang auf LW, MW und KW, ohne den UKW-Empfang zu ändern.
- **Kein Ziel:** eine gemeinsame Antenne für alle Bänder; eine aktive Antenne.
- **Darf nicht passieren:** dass der Draht nach draußen den Tunereingang
  ungeschützt statischer Aufladung aussetzt.

## Wege

| Weg | LW/MW | KW | Aufwand |
|---|---|---|---|
| **A: Ferritstab außen an der Rückwand, Draht nach draußen, Relais** (gewählt) | gut | gut | Ferritstab, freies Kanalrelais, wenig Firmware |
| B: nur Draht an AMI | schwach, viel Störnebel | gut | minimal |
| C: aktive Antenne draußen | sehr gut | sehr gut | hoch |

A wurde gewählt: Der Chip stimmt auf LW/MW eine Spule ab, das geht nur mit dem
Ferritstab, und der Stab ist unempfindlicher gegen Störungen aus dem Haus als
ein Draht.

## Schaltung

Nach AN383 (Skyworks/Silicon Labs), Abschnitt 8 (Ferritantenne) und Abschnitt 10
(KW-Antenne an AMI, Bild 29).

```
Draht ──┬──┬── K1 (Schließer) ── L1 4,7 µH ── C3 33 pF ──┬── C8 0,47 µF ── AMI
        │  │                                             │
       U2  R1 1 MΩ                              Ferritstab ca. 300 µH
        │  │                                             │
       GND GND                                          GND (am Tuner)
```

- **K1** ist das freie Relais an Ausgang P6 der Kanalrelais-Karte (PCF8574
  0x24). Die Karte nutzt P0–P5 für die drei Tonkanäle, P6 und P7 sind frei.
  K1 sitzt im Drahtzweig vor L1, nicht am AMI-Knoten: Die Leitung zur
  Relaiskarte und zurück ist so nur ein Stück Antenne und belastet den
  abgestimmten Eingang nicht.

- **Ferritstab** bleibt immer an AMI. Auf LW/MW ist er die Antenne, der Chip
  stimmt ihn mit seinem internen Kondensator ab. Auf KW ist er nur noch eine
  Spule nach Masse.
- **LW ist schwächer als MW** (Rechnung von Claude, nicht aus AN383): Der
  Abstimmkondensator reicht bis etwa 590 pF (6143 × 95 fF + 7 pF). Damit
  kommt ein Stab mit 300 µH nur bis etwa 380 kHz herunter, mit 450 µH bis
  etwa 310 kHz. Auf LW (153–279 kHz) arbeitet er unabgestimmt. Mehr Windungen
  helfen LW, kosten aber das obere Ende von MW. Das Datenblatt des B20 nennt
  für LW eine eigene Antenne mit typisch 2800 µH (siehe unten).
- **Messhilfe:** Die Webseite zeigt auf den AM-Bändern den gewählten
  Abstimmkondensator und auf LW/MW die daraus berechnete Induktivität des
  Stabs. Am unteren Ende von MW ablesen, dort ist der Fehler durch
  Streukapazität am kleinsten.
- **K1 offen** (LW, MW, auch UKW und Internetradio): Der Draht ist abgetrennt.
- **K1 geschlossen** (KW 1–3): Der Draht liegt über L1 und C3 an AMI.
- **L1** bildet mit den Kapazitäten am Eingang einen Tiefpass mit Überhöhung im
  KW-Bereich. AN383 rechnet mit einer 56-cm-Stabantenne (12 pF).
- **C3** bildet mit dem Ferritstab eine Sperre für MW (bei 300 µH etwa 1,6 MHz),
  damit starke MW-Sender den KW-Empfang nicht stören.
- **C8** ist der Koppelkondensator vor AMI.
- **U2** schützt gegen statische Entladung, höchstens 1 pF, so nah wie möglich
  an der Antennenbuchse.

### Bauteile

| Teil | Wert | Hinweis |
|---|---|---|
| Ferritstab | 180–450 µH, Ziel ca. 300 µH | MW-Ferritantenne, möglichst lang (z. B. 8 × 50 mm oder größer) |
| L1 | 4,7 µH | Güte ≥ 20 bei 25 MHz, kleiner Gleichstromwiderstand |
| C3 | 33 pF, C0G/NP0 | |
| C8 | 0,47 µF, X7R | entfällt, wenn das Modul ihn schon vor AMI hat |
| C8, Alternative | 100 nF, Keramik oder Folie, kein Elko | zwei parallel (200 nF) sind besser; verringert die wirksame Abstimmkapazität (höchstens etwa 590 pF) um weniger als 1 % |
| U2 | ESD-Diode ≤ 1 pF, z. B. CM1213-01ST | AN383 nennt diesen Typ; ein anderer mit ≤ 1 pF geht auch |
| U2, Alternative | 2 × 1N4148, antiparallel vom Draht nach Masse | bedrahtet, passt auf Lochraster; begrenzt auf etwa ±0,6 V; mehr Kapazität als ≤ 1 pF, kostet auf KW etwas Signal |
| R1 | 1 MΩ | leitet Aufladung des Drahts ab |
| K1 | freies Relais der Kanalrelais-Karte (P6) | Schließerkontakt (COM/NO) |
| Draht | 3–10 m | möglichst ans Fenster oder nach draußen |

### Aufbau

- Ferritstab außen an der Rückwand, nicht im Gehäuse. Das Gehäuse ist aus
  Metall: Es schirmt das Magnetfeld der Sender bei LW und MW weitgehend ab,
  und innen überwiegen die Störfelder von Netztrafo, Schaltregler, Verstärker
  und ESP32.
- Halter aus Kunststoff, Stab waagerecht, zwei bis drei Zentimeter Abstand
  zum Blech. Schwenkbar ist ideal, der Stab hat eine Richtwirkung.
- Zuleitung verdrillt durch eine Öffnung in der Rückwand zum Tuner, ein Draht
  an C8, der andere an Masse bei Pin 3. Länge höchstens etwa 20–30 cm bei
  300 µH (Rechnung von Claude mit rund 20 pF Reserve); eine längere Leitung
  kostet das obere Ende von MW. Mit etwa 200 µH geht ungefähr die doppelte
  Länge.
- Die Kapazität am
  AMI-Eingang soll insgesamt unter etwa 29 pF bleiben (AN383, bei 300 µH),
  davon bringt der Chip selbst 8 pF mit.
- L1, C3 und C8 auf einer kleinen Platine direkt am Tunermodul.
- Die Leitung von der Antennenbuchse zum Relais und vom Relais zum Tuner
  abseits von ESP32, Displays und Schaltregler führen, nicht mit den
  Tonleitungen bündeln. Sie fängt Störungen aus dem Gerät ein und ihre
  Kapazität gegen Masse kostet etwas Signal, deshalb so kurz wie möglich.
- Vor dem Löten am Modul prüfen, ob an AMI schon ein Koppelkondensator oder
  eine Spule sitzt.

## Firmware

- `ChannelSwitch` bekommt `SetAntenna(bool)` und schaltet damit P6, ohne den
  Tonkanal zu ändern. Der bisher ungenutzte vierte Tonkanal (P6/P7,
  `OUTPUT_AUX2`) entfällt.
- `Radio::SwitchInput` schaltet die Antenne: an bei den Eingängen KW 1–3,
  sonst aus, also auch bei Internetradio und AUX. Beim Start aus.
- Auf der Debugseite ist das Relais schon über die Kanalrelais (Pin 6) schaltbar.

## Offen

- Abgleich: AN383 legt L1 für eine kurze Stabantenne aus. Ein langer Draht hat
  mehr Kapazität. Mit 4,7 µH beginnen; sind die oberen KW-Bänder (über etwa
  15 MHz) schwach, L1 verkleinern (3,3 µH, 2,2 µH).

## Abgleich mit dem Datenblatt des Chips

Der verbaute Chip meldet sich als Si4735 mit Firmware 2.0, Revision B, also
Si4735-B20. Das Datenblatt dazu liegt in `docs/SI4734-B20-GM.pdf` (Si473x-B20,
Rev. 0.5, gilt für Si4734 und Si4735).

- **Pinbelegung:** 1 und 20 frei, 2 FMI, 3 RFGND, 4 AMI, 5 Reset. Stimmt mit
  dem Entwurf überein.
- **MW-Antenne:** 180–450 µH, Koppelkondensator 0,47 µF. Stimmt überein.
- **LW-Antenne:** typisch 2800 µH. Brauchbarer LW-Empfang verlangt also eine
  zweite, viel größere Wicklung und eine Umschaltung. Das ist nicht Teil
  dieses Entwurfs.
- **Empfangsbereiche:** LW 153–279 kHz, MW 520–1710 kHz, KW 2,3–21,85 MHz.
  KW 1–3 der Firmware (4–8 MHz) liegen darin. Die Firmware hält sich daran:
  LW 153–279 kHz, MW 522–1710 kHz (522 liegt auf dem 9-kHz-Raster), „ALL“
  153 kHz bis 21,85 MHz. Vorher reichte MW von 300 bis 3500 kHz und „ALL“ bis
  30 MHz.
- **HF-Masse:** RFGND (Pin 3) soll örtlich von der übrigen Masse getrennt
  geführt werden. Der Fußpunkt von Ferritstab oder Ersatzdrossel gehört
  deshalb direkt an Pin 3.
- **SSB:** Der Patch der Tuner-Bibliothek ist für den D60 gemacht. Mit dem
  B20 ist SSB nach Kenntnis von Claude nicht möglich (nicht ausprobiert).

## Entscheidungen von Claude, nicht aus AN383

- R1 als Ableitwiderstand.
- 100 nF statt der in AN383 vorgegebenen 0,47 µF für C8 (Rechnung von
  Claude, am Gerät nicht geprüft).
- Zwei antiparallele 1N4148 als Ersatz für die ESD-Diode. Sie liegen über der
  Vorgabe der AN383 von höchstens 1 pF.
- Weder U2 noch R1 schützen vor Blitz: Hängt der Draht im Freien, bei
  Gewitter abziehen.
- Ein Schließer statt des in AN383 gezeigten Umschalters genügt, weil der
  Ferritstab immer angeschlossen bleibt.
- Reihenfolge von K1, L1 und C3 im Antennenzweig: Das Bild 29 der AN383 ließ
  sich nicht auslesen. K1 sitzt hier bewusst vor L1 (siehe oben), vor dem
  Aufbau am Bild gegenprüfen.

## Entscheidung des Erbauers

- Das freie Kanalrelais statt eines zusätzlichen Reedrelais am Tuner. Risiko:
  Die Relais der Karte sind für Lasten gebaut, bei den sehr kleinen
  Antennenspannungen kann der Kontakt unzuverlässig sein. Setzt der KW-Empfang
  zeitweise aus oder schwankt er beim Klopfen ans Gerät, ist das Relais der
  erste Verdächtige; dann ein Reedrelais am Tuner nachrüsten.
