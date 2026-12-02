# busplatz-ohne-boden: Figur fällt am Bus durch die Karte, weil dort kein Boden ist

Stand 02.12.2026, Build `26786272`. Ursache für das Labyrinth belegt: Die Mod setzte beim Busplatz alle Spielerfiguren auf die
Schonliste der Freiräumung (`ClearSpawnArea`), auch eine, die noch am Startpunkt `(3467, -399, 952)` stand. Die Freiräumung räumt um
jeden geschonten Actor herum und zerstörte dabei den Actor `BP_Labyrinth_Entrance_C`, zu dem auch die Kachel unter dem Bus gehört.
Welche ihrer Abfragen den Eingang am Startpunkt trifft, ist nicht gemessen (Vermutung: die Kugel um die Figur, an einer Wand des
Eingangs). Beim Host steht die Client-Figur in der Ladepause immer noch am Startpunkt. Live traf es am 01.12. auch den Client, weil
dort die Host-Figur noch am Startpunkt stand (Flugschreiber); auf einem PC ist das beim Client nicht nachgestellt. Jetzt kommen nur
Figuren nahe am Bus auf die Schonliste. Das Schonen des Bodens aus #350 ist wieder entfernt: Es machte den Eingang selbst zum
Mittelpunkt der Freiräumung und nahm 7 `BP_Fog_Border_C` mit. Host und Client halten ihre eigene Figur am Busort, solange die Weltzeit
steht oder dort kein Boden ist, setzen sie dann über den Boden und fangen sie auf, falls sie trotzdem fällt. Lokal, ohne Nachricht.
Herkunft: [spawn-nach-kartenaufbau](spawn-nach-kartenaufbau.md). Dort wurde die Vermutung „Host setzt die Figuren zu früh an den Bus“ widerlegt.

## Reproduktion

Live, zwei PCs: Im Labyrinth-Event fällt der Client nach dem Zonenstart durch die Karte, sein Bild ist schwarz bis auf die eigene Figur.
Auf einem PC mit zwei Instanzen ist das ohne Testschalter nicht nachgestellt.

Nachstellen mit spätem Boden: Wie in [spawn-nach-kartenaufbau](spawn-nach-kartenaufbau.md#reproduktion), dazu
`DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS=1500` ([Testen](../TESTING.md#gezielt-in-eine-karte)). Mit `DDCOOP_TEST_CLIENT_BUS_HOLD_OFF=1`
hält die Mod die Figur nicht, dann fällt sie durch.

Nachstellen der Ursache: Labyrinth-Profil (`DDCOOP_TEST_MAP_PROFILE`, [Testen](../TESTING.md#gezielt-in-eine-karte)) über die echte
Route mit `DDCOOP_TEST_BUS_ALL_FIGURES=1`. Dann setzt die Mod wie früher auch die ferne Client-Figur auf die Schonliste, und der Host
verliert die Kachel unter dem Bus (`check_round.py`: `Tiles 49/50`).

## Belege

- [Belegt] Die Mod prüft den Boden am Busplatz des Clients mit `CharacterMovementComponent.K2_ComputeFloorDist`. Das ist der Sweep
  der Bewegung mit Kanal und Antworten der Kapsel, von 150 über dem Busort bis 3000 darunter. Die Zeilen `Busboden: …` stehen im
  Client-Log, beim Busplatz und nach der Freiräumung, dann je Frame bis die Figur 3 Frames auf Boden geht, höchstens 3 s. Nach den
  ersten 10 Frames wird nur bei Änderung von Modus oder Boden geloggt. Felder kommen über `Reflection::Property` und die Parameter der
  UFunction (`Reflection::Parameter`).
- [Belegt] Ohne Testschalter hatte der Boden in jeder gemessenen Zone schon beim Busplatz Kollision:

  | Lauf | Karte | Boden am Busplatz | Figur beim Busplatz | danach |
  |---|---|---|---|---|
  | Zone 1 | `MGP_LabyrinthEvent` | Z 0, `Road_tile_24x24_base27` von `BP_Labyrinth_Entrance_C` | Modus 3, Z 50, Tempo Z −254 | Frame 2 (+125 ms) Modus 1, Z 90 |
  | Zone 2 | `MGP_Gated_Toscana` | Z 10, `Road_tile_24x24_pedest` von `BP_Street_Narrow_2_Curve_C` | Modus 1, Z 50 | Frame 3 (+188 ms) Z 100 |
  | Zone 3 | `MGP_LabyrinthEvent` | Z 0, wie Zone 1 | Modus 3, Z 50 | Frame 2 (+109 ms) Modus 1, Z 90 |
  | Zweite Sitzung, Zone 1 | `MGP_LabyrinthEvent` | Z 0, wie Zone 1 | Modus 3, Z 50 | Frame 2 (+94 ms) Modus 1, Z 90 |
  | Zweite Sitzung, Zone 2 | `MGP_City_Chinatown` | Z 10, `Road_tile_24x24_pedest` von `BP_Street_Large_2_Straight_C` | Modus 3, Z 50 | Frame 3 (+79 ms) Modus 1, Z 100 |
  | Zweite Sitzung, Zone 3 | `MGP_LabyrinthEvent` | Z 0, wie Zone 1 | Modus 3, Z 50 | Frame 2 (+140 ms) Modus 1, Z 90 |
  | Wiederbeitritt kurz nach Zone 1 | `MGP_LabyrinthEvent` | Z 0, wie Zone 1 | Modus 0, Z 50 | Frame 4 (+156 ms) Modus 1, Z 90 |
  | Wiederbeitritt kurz nach Zone 3 | `MGP_LabyrinthEvent` | Z 0, wie Zone 1 | Modus 0, Z 50 | Frame 7 (+250 ms) Modus 1, Z 90 |

  Die Kapsel hat die halbe Höhe 88. Bei Z 50 steckt sie 38 im Boden, die Bewegung schiebt sie im nächsten Frame auf Z 90.
- [Belegt, Testschalter] Kommt der Boden 1,5 s spät (Kollision der Kachel unter dem Bus aus und wieder an) und hält die Mod nicht,
  fällt die Figur: nach 281 ms Z −3, nach 1,5 s Z −1137. Als die Kollision zurückkam, war sie schon darunter und fiel weiter, nach 3 s
  Z −4632. Schon wenige hundert Millisekunden ohne Boden reichen also.
- [Belegt, Testschalter] Mit Halten (Standard) stand die Figur in 4 von 4 Zonenstarts mit 1,5 s spätem Boden danach auf dem Boden:
  3-mal `MGP_LabyrinthEvent` (Z 90), einmal `MGP_Gated_Modern` (Z 100, dort lagen zwei Komponenten unter dem Bus). Im Log:
  `kein Boden am Bus …, eigene Figur wird gehalten`, Modus 0 bei Z 50, dann `Boden am Bus nach 1500 ms da, eigene Figur losgelassen`,
  im nächsten Frame Modus 1. Der Host sah die Client-Figur dabei in Modus 0 am Bus und danach in Modus 1 bei Z 90.
- [Belegt] Join, Travel und Rundenende liefen in allen Läufen. Reconnect (`Test-Rejoin.ps1`) lief ohne Testschalter zweimal
  (Tabelle oben) und mit spätem Boden zweimal im Labyrinth, jeweils Karte übernommen und Inventar gleich. Bei den zweien mit spätem
  Boden fiel die Figur aber am Startpunkt, siehe den nächsten Punkt. `Test-Rejoin.ps1` meldete einen der Läufe ohne Schalter als
  Fehler, weil es nach `übernimmt \d` sucht und den negativen Seed übersah.
- [Belegt, Randbefund für `busplatz-vor-figur`] Bei diesen beiden Wiederbeitritten war die Erzeugung des Clients fertig (Profil schon
  geladen, `übernimmt … nach 0 ms`), bevor seine eigene Figur da war. Ein Busplatz des Clients kam dann gar nicht, auch keine Zeile
  `Busplatz … (Client)`. Die Figur fiel am Startpunkt `(3467, -399)` endlos (nach 17 s Z −56408). Das Halten greift dort nicht, weil
  es erst am Busplatz beginnt. Auf main (`f0f317d`) genauso nachgestellt: Von zwei Wiederbeitritten 20 s und rund 2 min nach dem
  Zonenstart kam beim zweiten die Figur erst 650 ms nach dem Ende der Erzeugung, ein Busplatz des Clients fehlte, sie fiel endlos.
  Beim ersten war sie vor dem Busplatz da und stand.
- [Belegt, ungeklärt] Einmal blieb ein Wiederbeitritt hängen, nach 30 min in einer Labyrinth-Zone: Der Client stand in der
  Missionswelt mit 0 Spielern, ohne GameState und ohne Kartenerzeugung. Die Bodenprüfung lief dabei nicht, denn ohne Erzeugung gibt es
  keinen Busplatz. Ein Wiederbeitritt mit main nach zwei Rundenenden lief einmal durch; 30 min Wartezeit wurden auf main nicht
  nachgestellt. Ursache offen.

### Live-Test 01.12.2026, zwei PCs, Mod-Version 29 (Host-Log und Flugschreiber des Hosts)

- [Belegt] Im Labyrinth-Event fielen beide Figuren. Weltzeit angehalten 13:42:35.813 (Ladeablauf mit `PCG in der Pause 1`),
  `Busplatz: … (Host)` 36.281 in der Pause, Weltzeit läuft wieder 38.075. Die Client-Figur fiel ab etwa 38.22 aus der Ruhe bei Z ≈ 50
  (Z −6, −921, −2832 bei 38.61, 39.63, 40.64, passt zu g ≈ 980), die Host-Figur laut Kamera-Höhe im Flugschreiber ebenso, nach dem
  Abgang des Clients weiter bis Z −341620. Nichts fing sie auf; ein Kill-Z der Welt ist nicht gelesen.
- [Belegt] Vergleich: Labyrinth am 28.11. ohne Pause im Ladeablauf, Client-Figur nach 1235 ms in Modus 1 bei Z 90.

### Nachgestellt auf einem PC, 01.12.2026 (`Run-Route.ps1 -Start -Days 3`, Profil Labyrinth, echte Route mit nativem Ladeablauf)

- [Belegt] Ohne Schonen des Bodens, mit Halten: In 3 von 3 Zonen zählte `check_round.py` beim Host 49 Kacheln (`MapTile`), beim Client
  50. Host-Log: vor der Freiräumung `Boden bei Z 0 (Road_tile_24x24_base27 von BP_Labyrinth_Entrance_C)`, direkt danach `kein Boden`
  und so jeden Frame. Das Halten hielt die Host-Figur durch die Pause, gab nach 5 s laufender Weltzeit auf, dann fiel sie (nach 3 s
  Z −4405). Der Busplatz des Clients kam erst nach der Pause, sein Boden blieb, seine Figur stand bei Z 90.
- [Belegt, inzwischen ersetzt] Mit Schonen des Bodens (#350): 3 von 3 Zonen `sauber`, `Tiles 50/50`. Host: `Busplatz: 1 geschont, 2 ergänzt, davon Boden
  BP_Labyrinth_Entrance_C (Host)`, Boden auch nach der Freiräumung, Figur in der Pause gehalten und nach 15 bis 47 ms laufender
  Weltzeit bei Z 90 losgelassen. Client stand wie vorher.
- [Belegt, Client-Log des Live-Tests 01.12., Stand vor dem Schonen] Auch der Client verlor seine Kachel durch die eigene
  Freiräumung, bei laufender Weltzeit (läuft wieder 13:42:32.888). 33.110 `Nacht begonnen` (Host Phase 2, Start in der Nacht),
  33.121 Busplatz mit Schonliste nur der eigenen Figur: vorher `Boden bei Z 0 (Road_tile_24x24_base27 von BP_Labyrinth_Entrance_C)`,
  direkt danach `kein Boden`. Die Figur hing bei Z 50 mit Tempo Z −238 und fiel ab Frame 3 (Z 17, −83 nach 328 ms, −97802 nach 26 s).
  Die Kacheln waren 2,1 s vor dem Busplatz entstanden (`Client übernimmt … nach 562 ms` um 31.043, `50 Kacheln vorab statisch gemacht`
  um 31.210).
- [Belegt, Client-Logs] Gleicher Busort `(-250, 9350, 50)`, gleiche Kachel, Boden blieb: Labyrinth am 28.11. (Busplatz 0,6 s nach dem
  Profil, noch ohne Nacht im Coop) und der Wiederbeitritt am 01.12. um 13:44:06 (Busplatz 0,3 s nach der Übernahme, mit Freiräumung).
  Die Zeile `Seeds für 0 ISM-Komponenten` steht auch im Lauf vom 28.11., sie hängt nicht mit dem Fall zusammen.
- [Belegt, Flugschreiber des Clients] Direkt vor der Freiräumung des Clients (Aufzeichnung 2115010 ms) stand die Host-Figur (Platz 0)
  beim Client noch am Startpunkt `(3467.1, -398.7)`, die eigene am Bus `(-250, 9350)`. 140 ms danach sprang die Host-Figur an den Bus
  (`large`, 10433). Die alte Mod setzte sie trotzdem auf die Schonliste (`1 Spielerfiguren ergänzt (Client)`).

### Wie die Freiräumung auswählt (Disassembly `ClearSpawnArea`, `0x5998940`)

- [Belegt] Drei Wege füllen die Menge der zu zerstörenden Actors, jeweils für jeden Actor der Schonliste: (1) was er gerade überlappt
  (`GetOverlappingActors`), (2) eine Kugel auf dem Kanal Visibility mit Radius `|BoxExtent| × 0,5` seiner kollidierenden Bounds, Mitte
  um den Radius über seinem Ort, (3) Actors mit einem bestimmten Tag in einer Kugel mit Radius 1000. Die Abfragen ignorieren die
  Schonliste. Zerstört wird jeder Actor der Menge, außer er oder ein Actor seiner Anhängekette ist geschont, gehört dem Kontext-Actor
  oder trägt einen Schutz-Tag.
- [Belegt, Log] Die Figur am Bus überlappt vor der Freiräumung nur den Bus (`BP_SpawnAndLeaveBus_C`), ihre Kugel hat Radius 116 und
  reicht nur bis Z 50 hinab, also nicht in die Kachel bei Z 0. Weg (1) und die Kugel um die Figur am Bus scheiden damit aus.
- [Belegt, Log] Die kollidierenden Bounds von `BP_Labyrinth_Entrance_C` reichen über X −3719 bis 10801, Y −3600 bis 22800, Z −2400 bis
  2400, sein Ort ist `(0, 0, 0)`. Der Startpunkt `(3467, -399, 952)` liegt darin.

### Nachgestellt auf einem PC, 02.12.2026 (eigenes Skript mit `Run-Route.ps1 -StayLast -Godmode`, Profil Labyrinth, Start in der Nacht)

- [Belegt] Beim Busplatz des Hosts (in der Ladepause) steht die Client-Figur bei ihm noch am Startpunkt `(3467, -399, 952)`, beim
  Busplatz des Clients (2,2 s später) steht die Host-Figur schon am Bus. Darum traf es auf einem PC nur den Host.
- [Belegt] Alte Regel (alle Figuren, Boden nicht geschont): 3 von 3 Zonen `Tiles 49/50`, Host-Log `Boden nach der Freiräumung weg,
  Komponente lebt false, Kollision -1, Actor lebt false`, die Host-Figur fiel nach 5 s Halten. Der Client behielt seinen Boden.
  Mit `DDCOOP_TEST_BUS_ALL_FIGURES=1` auf dem fertigen Stand nachgestellt: Host-Log `Freiräumung zerstörte 12 von 453 Actors:
  1 BP_Labyrinth_Entrance_C, 11 BP_Fog_Border_C`, `Tiles 49/50`, beide Figuren fielen; Client `zerstörte 0 von 336 Actors`.
- [Belegt] Nur Figuren nahe am Bus, Boden nicht geschont: Labyrinth 6 von 6 Zonen `sauber`, `Tiles 50/50`, Host-Log `Spielerfigur bei
  (3467, -399, 952) fern vom Bus, nicht auf der Schonliste`, Boden nach der Freiräumung da. Mit Labyrinth und normalen Karten im
  Wechsel (`DDCOOP_TEST_MAP_PROFILE_EVERY=2`, 4 Zonen) zerstörte die Freiräumung auf beiden Seiten 0 Actors.
- [Belegt] Gleicher Lauf, aber mit Schonen des Bodens aus #350: In beiden Labyrinth-Zonen zerstörte die Freiräumung auf beiden Seiten
  `7 BP_Fog_Border_C`, auf den normalen Karten 0. Geschont mit Kugel Radius 7627 um `(0, 0, 0)` (Eingang) bzw. 849 (Straßenkacheln).
  Darum schont die Mod den Boden nicht mehr.

## Nächster Schritt

Bestätigungstest auf zwei PCs: im Labyrinth-Event (Ziel „Finde die Benzinkiste!“), am besten mit Start in der Nacht, beide Figuren am
Bus stehen sehen. In beiden Logs `Busboden: nach der Freiräumung … Boden bei Z 0 (… BP_Labyrinth_Entrance_C)` und `Freiräumung
zerstörte 0 von …`; steht die andere Figur beim Busplatz noch am Startpunkt, dazu `Busplatz: Spielerfigur bei (3467, -399, 952) fern
vom Bus, nicht auf der Schonliste`.

## Abnahme

Erfüllt auf einem PC (02.12.2026, Standard ohne Testschalter außer dem Kartenprofil, Labyrinth und normale Karten im Wechsel über die
echte Route, Start in der Nacht): 4 von 4 Zonen `sauber` (Labyrinth 2-mal `Tiles 50/50`, dazu 63/63 und 75/75). Host-Log je Zone
`Spielerfigur bei (3467, -399, 952) fern vom Bus, nicht auf der Schonliste`, `Freiräumung zerstörte 0 von …`, Boden nach der
Freiräumung da, Figur nach der Pause bei Z 90 (Labyrinth) bzw. Z 100 losgelassen. Client-Log je Zone `Freiräumung zerstörte 0 von …`,
Boden nach der Freiräumung da, Figur in Modus 1. `check_round.py` im Labyrinth: beide Figuren bei Host und Client bei
`(-250, 9350, 90)`, 365 vom Bus. Bild des Clients (PrintWindow): Nacht, Ziel „Finde die Benzinkiste!“, Figur am Bus; beide Figuren
stehen am selben Ort und liegen im Bild übereinander. Offen ist der Bestätigungstest auf zwei PCs.
