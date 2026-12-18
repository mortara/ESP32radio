# Sendersuche auf der Stationsseite

## Ziel

Webradio-Sender finden, statt Stream-Adressen von Hand einzutippen: suchen,
am Radio probehören, auf eine der 8 Internet-Tasten legen.

## Nicht-Ziele

- Die Sendersuche der Frontplatte (Land/Genre am Gerät) bleibt unverändert.
- Keine Firmware-Änderung, kein neuer Endpunkt.
- Kein eigener Katalog, keine Favoritenliste über die 8 Tasten hinaus.

## Verhalten

Im Reiter „Internet“ gibt es unter der Liste den Bereich „Sender suchen“:
Suchfeld (Sendername), Land, Genre, „Suchen“.

- Ohne Suchwort: die beliebtesten Sender für Land und Genre (Katalog).
  Mit Suchwort: Suche im Namen. Vorgabe Land: Deutschland.
- Es wird erst gesucht, wenn der Nutzer „Suchen“ drückt (kein Abruf beim Laden).
- Treffer zeigen Name, Land, Codec, Bitrate und bis zu drei Schlagworte.
- Nur spielbare Treffer: Codec MP3, AAC oder AAC+ (unter „OGG“ führt
  der Katalog auch Opus, das der VS1053 nicht spielt), kein HLS, keine
  Wiedergabelisten (.m3u, .m3u8, .pls, .asx), Adresse nach den Regeln der Seite
  gültig (http/https, höchstens 250 Bytes, keine Leerzeichen). Gleiche Adressen
  erscheinen nur einmal.
- ▶ spielt den Treffer am Radio zur Probe (`/api/stations-play`), ohne zu speichern.
- „auf Taste n“ trägt Name und Adresse in die Arbeitskopie ein; gespeichert wird
  wie bisher mit „Speichern“. Namen werden auf 40 Zeichen gekürzt.
- „Mehr laden“ holt die nächste Seite.
- Während eines Speichervorgangs sind die Übernahme-Knöpfe gesperrt.

## Ansätze

1. **Suche im Browser (gewählt):** Die Seite fragt radio-browser.info direkt ab
   (CORS `*`, geprüft). Kein Speicher im Radio, nur `web/stations.html` ändert
   sich. Der Browser braucht Internetzugang.
2. Suche über das Radio: neuer Endpunkt, Abruf im Netz-Task. Geht auch ohne
   Internet im Browser, kostet aber Firmware und RAM und ist langsamer.
3. Frontplatten-Suche um ein Namensfeld erweitern: vermischt Gerätebedienung
   und Bearbeiten, Treffer wären nur seitenweise am Gerät sichtbar.

## Umsetzung

Katalog-Server `de1`, `de2`, `fi1` (`https://<host>.api.radio-browser.info`),
bei Fehler der nächste. Abfrage `json/stations/search` mit `limit=40`,
`offset`, `hidebroken=true`, `order=clickcount`, `reverse=true`, dazu `name`,
`countrycode`, `tag`. Veraltete Antworten werden verworfen. Ausgabe nur über
`textContent`.

Prüfung: im Browser (`stations.html?demo`, Suche gegen den echten Katalog),
danach Firmware-Build, da die Seite eingebettet wird.
