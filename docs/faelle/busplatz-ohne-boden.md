# busplatz-ohne-boden: Figur fällt am Bus durch die Karte, weil dort kein Boden ist

Stand 01.12.2026, Build `26786272`. Belegt für das Labyrinth: Seit dem nativen Ladeablauf beim Host (`coop-nacht-fehlt`, #337) liegt
der Busplatz des Hosts in der Ladepause, und seine Freiräumung (`ClearSpawnArea`) nimmt dabei die Kachel unter dem Bus weg
(`BP_Labyrinth_Entrance_C`). Die Host-Figur fällt nach dem Ende der Pause durch das Loch. Die Freiräumung schont jetzt den Actor des
Bodens am Bus. Zusätzlich halten Host und Client ihre eigene Figur am Busort, solange die Weltzeit steht oder dort kein Boden ist,
setzen sie dann über den Boden und fangen sie auf, falls sie trotzdem fällt. Lokal, ohne Nachricht.
Herkunft: [spawn-nach-kartenaufbau](spawn-nach-kartenaufbau.md). Dort wurde die Vermutung „Host setzt die Figuren zu früh an den Bus“ widerlegt.

## Reproduktion

Live, zwei PCs: Im Labyrinth-Event fällt der Client nach dem Zonenstart durch die Karte, sein Bild ist schwarz bis auf die eigene Figur.
Auf einem PC mit zwei Instanzen ist das ohne Testschalter nicht nachgestellt.

Nachstellen mit spätem Boden: Wie in [spawn-nach-kartenaufbau](spawn-nach-kartenaufbau.md#reproduktion), dazu
`DDCOOP_TEST_CLIENT_FLOOR_DELAY_MS=1500` ([Testen](../TESTING.md#gezielt-in-eine-karte)). Mit `DDCOOP_TEST_CLIENT_BUS_HOLD_OFF=1`
hält die Mod die Figur nicht, dann fällt sie durch.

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
- [Belegt] Mit Schonen des Bodens: 3 von 3 Zonen `sauber`, `Tiles 50/50`. Host: `Busplatz: 1 geschont, 2 ergänzt, davon Boden
  BP_Labyrinth_Entrance_C (Host)`, Boden auch nach der Freiräumung, Figur in der Pause gehalten und nach 15 bis 47 ms laufender
  Weltzeit bei Z 90 losgelassen. Client stand wie vorher.
- [Vermutung, offen] Warum die Freiräumung die Kachel nur beim Host und erst seit der Pause wegnimmt, ist nicht geklärt; vermutlich
  steht der Eingang des Labyrinths beim Busplatz in der Pause schon, ohne Pause erst danach.
- [Belegt, Client-Log des Live-Tests 01.12., Stand vor dem Schonen] Auch der Client verlor seine Kachel durch die eigene
  Freiräumung, bei laufender Weltzeit (läuft wieder 13:42:32.888). 33.110 `Nacht begonnen` (Host Phase 2, Start in der Nacht),
  33.121 Busplatz mit Schonliste nur der eigenen Figur: vorher `Boden bei Z 0 (Road_tile_24x24_base27 von BP_Labyrinth_Entrance_C)`,
  direkt danach `kein Boden`. Die Figur hing bei Z 50 mit Tempo Z −238 und fiel ab Frame 3 (Z 17, −83 nach 328 ms, −97802 nach 26 s).
  Die Kacheln waren 2,1 s vor dem Busplatz entstanden (`Client übernimmt … nach 562 ms` um 31.043, `50 Kacheln vorab statisch gemacht`
  um 31.210).
- [Belegt, Client-Logs] Gleicher Busort `(-250, 9350, 50)`, gleiche Kachel, Boden blieb: Labyrinth am 28.11. (Busplatz 0,6 s nach dem
  Profil, noch ohne Nacht im Coop) und der Wiederbeitritt am 01.12. um 13:44:06 (Busplatz 0,3 s nach der Übernahme, mit Freiräumung).
  Die Zeile `Seeds für 0 ISM-Komponenten` steht auch im Lauf vom 28.11., sie hängt nicht mit dem Fall zusammen.

## Nächster Schritt

Bestätigungstest auf zwei PCs: im Labyrinth-Event mit nativem Ladeablauf beide Figuren am Bus stehen sehen; im Host-Log
`Busplatz: … davon Boden BP_Labyrinth_Entrance_C (Host)` und `Boden am Bus nach … da, eigene Figur bei Z 90 losgelassen`.

## Abnahme

Erfüllt auf einem PC: Im Labyrinth mit nativem Ladeablauf stehen Host- und Client-Figur nach jedem Zonenstart am Bus (3 von 3), auch
der Client mit 1,5 s spätem Boden (Testschalter, Stand 27.11.). Offen ist der Bestätigungstest auf zwei PCs.
