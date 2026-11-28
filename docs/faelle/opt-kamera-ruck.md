# opt-kamera-ruck: Gemeinsame Kamera zieht kurz weg oder ruckt, sobald sich eine Figur bewegt

## Reproduktion

Meldung des Menschen vom 28.11.2026, Build `26786272`, Seite (Host oder Client) nicht genannt:

- Stehen beide Figuren still, ist die Kamera ruhig.
- Bewegt sich eine Figur, zieht die Kamera manchmal kurz in eine Richtung und kehrt dann in die richtige Lage zurück.
- Dasht der Client, wird die Kameralage manchmal ruckartig angepasst statt weich.
- Nachfrage 28.11.2026: nur in echter Sitzung auf zwei PCs übers Internet gesehen; auch beim reinen Laufen, aber seltener als
  beim Dash; Nähe zum Bildrand spielt keine Rolle; welche Seite, weiß der Mensch nicht sicher.

Nachstellen auf einem PC: `Start-Session.ps1 -Mod -Tunnel Lobby -Map /Game/Maps/DDDynamic_Map -Godmode` (mit und ohne
`-NetProfile Internet`), Figuren per `Game-Input.ps1` (Laufen, `Space` = Dodge), parallel
`py tools/spike/camera_jitter.py <host-pid> <client-pid> --seconds N --csv <datei>`. Die Probe liest den Blickort des lokalen
`PlayerCameraManager` und die Orte aller Figuren, rund 170 Bilder/s je Instanz, und meldet Rücksprünge und große Einzelschritte
je Figur. Welche Figur sich bewegt, an der Rolle prüfen (beim Client: 2 eigene, 1 fremde).
`POV.Location` steht mitten in der Kamera-Berechnung kurz auf Zwischenwerten (0, 0, 0 oder ein wiederkehrender fester Wert); eine
Umkehr des Blickorts aus einer einzelnen Probe ist darum kein Beleg.

## Belege

### Live-Sitzung 28.11.2026, zwei PCs, Dev-Build mit Flugschreiber, nur Host-Seite

Rund 63 Minuten, 9 Missionen, Ping bis 69 ms. Ausgewertet die Host-Aufzeichnung (`ddcoop-<pid>.rec.csv`, 148421 Takte); Client-Log,
Client-Aufzeichnung und F9-Marken liegen nicht vor, die Screenshots des Menschen nur im Chat. Auswertung mit
`py tools/spike/rec_excursions.py <aufzeichnung>`: Ausflug = Figur springt um mehr als 2000 Einheiten und kehrt binnen 300 ms zurück.
Der Flugschreiber liest Orte aus `RelativeLocation`, alle Orte unten sind also aufgezeichnete Werte (siehe Hypothesen).

- [Belegt] **Kurze Ausflüge der Client-Figur beim Host:** 279 Ausflüge, alle bei der Kopie der Client-Figur (Platz 1), keiner bei
  der Host-Figur. Dauer 9 bis 67 ms (Median 33 ms), 3 bis 6 Bilder.
- [Belegt] Der falsche Ort liegt fast immer nahe dem Weltursprung: 274 von 279 mit |x|, |y| unter 3000 (x 0 bis 2441,
  y 0 bis −2441), egal wo die Figur wirklich steht. Beispiele: echt (7728, 15578), falsch (1709, −2058); echt (15695, 18150),
  falsch (2239, −2058); echt (3790, 1878), falsch (711, −3).
- [Belegt] 277 von 279 Ausflügen fallen mit einem Wechsel der Unterlage der Client-Figur zusammen (Ereignis `base`, −80 bis
  +120 ms). In 71 von 279 Fällen ist der falsche y-Wert genau −2058, verteilt über rund 40 Kacheltypen (Straßen, Parzellen),
  sonst meist nahe 0. Ein Ort nahe dem Ursprung passt zu einem Ort relativ zur Kachel statt zur Welt. Ob der Versatz je Kachel
  gleich bleibt, ist nicht prüfbar: Der Flugschreiber schreibt die Unterlage nur als Klassenname.
- [Belegt] Der Blickort des Hosts zieht dabei mit: Auslenkung im Median 729, höchstens 2139 Einheiten, 276 Ausflüge über 100.
  Dazu 367 Umkehrungen (`view_back`) und 114 große Schritte (`view_large`) des Blickorts in der Sitzung.
- [Belegt] Daneben Rücksprünge der Client-Figur beim Host um 30 bis 210 Einheiten etwa alle 30 ms während ihres Dash
  (Tempo 6500), 3120 Ereignisse `back` in der Sitzung. [Vermutung] Das ist der schon auf einem PC gemessene Rücksprung nach dem
  Dodge.
- [Belegt] Eigenzeit des Flugschreibers im Mittel 0,029 ms je Takt, einzelne Spitzen 6,7 bis 7,7 ms; 163 Lücken (`gap`).

### Frühere Messungen auf einem PC (zwei Instanzen)

- [Belegt, `-NetProfile Internet`] Dodge des Clients: Der Host lässt die Client-Figur den Dodge selbst ausführen (Tempo −6500) und
  setzt sie danach auf die verspäteten Orte vom Client zurück, Rücksprung um rund 240 Einheiten; beim Client läuft der Dodge glatt.
- [Belegt, Testkarte] Steht die Client-Figur in der Aufzugkabine (`BP_Elevator_Tower_C`), verliert ihre Kopie beim Host etwa alle
  7,5 s die Unterlage und steht ein bis drei Bilder lang 523 Einheiten daneben, jedes Mal am selben Ort. Damals als Artefakt der
  Testkarte gewertet; es ist dasselbe Muster wie die Ausflüge oben.
- [Belegt] Auf einem PC glättet der Blickort alle diese Sprünge, keine Umkehr; eine echte Runde mit `-NetProfile Schlecht` zeigte
  nichts. Der Zoom am Bildrand (`UseZoomOutAtEdge`) verschiebt den Blickort nativ um rund 90 Einheiten.
- `POV.Location` steht mitten in der Kamera-Berechnung kurz auf Zwischenwerten (0, 0, 0); eine Umkehr aus einer einzelnen Probe
  ist darum kein Beleg.

## Hypothesen

- [Vermutung] Beim Wechsel der Unterlage übernimmt der Host für einige Bilder den Ort, den der Client relativ zur neuen Kachel
  schickt, als Weltort (`bServerAcceptClientAuthoritativePosition` in `src/Game/PlayerPatches.cpp`, Unterlage noch nicht
  aufgelöst). Die gemeinsame Kamera rahmt beide Figuren und zieht mit. Prüfidee: im Dev-Build beim Host um den Wechsel herum
  `ReplicatedBasedMovement` (Unterlage, Flags, Ort) der Client-Figur und die Weltposition schreiben; der Fix gehört dorthin, wo
  der Host Client-Orte übernimmt.
- [Vermutung] Ein Teil ist Messartefakt: Der Flugschreiber liest Orte aus `RelativeLocation` (`0x148`), das bei angehängten
  Actors relativ ist ([OFFSETS.md](../OFFSETS.md)). Ist die Wurzel der Client-Figur kurz an die Kachel gehängt, zeigt die
  Aufzeichnung einen Ausflug, den es in der Welt nicht gibt. Dagegen spricht, dass der Blickort des Hosts zur selben Zeit
  auslenkt. Prüfidee: Weltposition (`ComponentToWorld`, `0x210`) daneben aufzeichnen (`dev-flugschreiber-korrekturen`).
- [Vermutung] Der Ruck beim Dash ist der Rücksprung nach dem Dodge (doppelter Schub: eigener `GA_Dash` beim Host plus
  übernommene Client-Orte).
- [Offen] Was der Client sieht: Seine Kopie der Host-Figur und sein Blickort sind in dieser Sitzung nicht aufgezeichnet.

## Nächster Schritt

Auf einem PC mit zwei Instanzen eine Route über Fog-Edge-Kacheln laufen, Client wechselt die Kachel; im Host-Log oder Flugschreiber
Unterlage, Flags und Ort aus `ReplicatedBasedMovement` sowie Weltposition der Client-Figur um den Wechsel prüfen. Bestätigt sich die
Vermutung, zuerst ein fehlschlagender Test der zuständigen Policy, dann der Fix. Nächste Live-Sitzung: beide Seiten mit
`tools/Install-Dev.cmd`, F9 beim gesehenen Ruck, danach `Collect-Logs.ps1` auf beiden PCs.

## Abnahme

Die Kamera folgt auf beiden Seiten beim Laufen und bei Dodge-Ketten beider Figuren ohne Sprung, in einer Live-Sitzung auf zwei PCs
gemessen und vom Menschen gesehen.
