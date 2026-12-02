# hotjoin-spawn-host: Client landet beim Hot Join an seinem Bus statt beim Host

Wunsch des Nutzers aus dem Live-Test vom 02.12.2026: Tritt der Client mitten in einer Mission bei, soll seine Figur beim Host
erscheinen, nicht am Bus. Behoben mit Mod-Version 34: Der Host erkennt den Beitritt, sucht neben seiner Figur einen freien Platz mit
Boden und schickt ihn (`0x404`). Der Client räumt an seinem Bus nicht frei und setzt seine Figur nach seiner Kartenerzeugung dorthin.

## Reproduktion

Live, zwei PCs, Mod-Version 32: Host spielt, Client tritt der laufenden Mission bei. Die Client-Figur steht danach an seinem Bus,
weit vom Host.

Auf einem PC mit zwei Instanzen: Sitzung mit `-Mod -Godmode -Tunnel Lobby`, Zone betreten, die Host-Figur weit vom Bus stellen
(`Send-SpikeCommand <host-pid> '!shop to <x> <y>'`, Ort mit Boden), mindestens 15 s warten, dann `Test-Rejoin.ps1`. Der
Wiederbeitritt in dieselbe Mission ist für Host und Client derselbe Weg wie der Hot Join: neue Verbindung, neue Registrierung des
Controllers beim Host, eigene Kartenerzeugung des Clients.

## Belege

- [Belegt, Live 02.12.2026, Client-Log, Mod-Version 32, Zeiten UTC] 20:21:08 Welt `DDDynamic_Map`, eigene Figur am Startpunkt
  `(3467, -399, 952)`, Karte des Hosts übernommen. Von 20:21:09.9 bis 20:21:24.0 hielt eine fremde Pause die Weltzeit an, die
  Erzeugung des Clients lief so 16 s. 20:21:24.204 Busplatz des Clients, eigene Figur bei `(23950, 16750, 50)` neben dem Bus
  `(24200, 17000, 0)`, die Host-Figur bei `(3809, 6865, 90)` „fern vom Bus“, Freiräumung zerstörte 0 von 834 Actors. Die Figur
  stand also rund 23 000 Einheiten vom Host entfernt.
- [Belegt, Code] Den Ort der Client-Figur bestimmt der Client: Der Host übernimmt ihn (`AcceptClientPositions`, PlayerPatches.cpp),
  und an den Bus setzt sie die eigene Kartenerzeugung des Clients ([spawn-nach-kartenaufbau](spawn-nach-kartenaufbau.md)). Ein Teleport
  beim Host allein bliebe darum nicht stehen.
- [Belegt, Host-Log 01.12.2026] Bei jeder Reise in eine Zone registriert der Host die Controller 30 bis 60 ms vor seiner Karte
  (`SpawnedPlayers: Quelle=registration` und `swap` vor `Karte: Host erzeugt`). Eine Registrierung eines Remote-Controllers deutlich
  nach der eigenen Karte gibt es dort nicht; sie kennzeichnet den Beitritt in die laufende Mission.
- [Belegt, ein PC mit zwei Instanzen, 02.12.2026, Mod-Version 33 dieses Branches, vor dem Abgleich mit main] Zone über die Route (`Run-Route.ps1 -Days 1 -StayLast`,
  `MGP_City_LittleItaly`, Bus bei `(200, 5000, 0)`), Host-Figur mit `!shop to` versetzt, dann Wiederbeitritt (`Test-Rejoin.ps1`) oder
  Hot Join eines frisch gestarteten Client-Prozesses (`Restart-Instance.ps1`):

  | Lauf | Host-Figur | Registrierung nach Karte | Platz (Weg) | Client-Figur danach, bei Host und Client |
  |---|---|---|---|---|
  | Wiederbeitritt 1 | `(6000, -1000, 100)` | 79 s | `(6000, -780, 100)`, Navmesh, Platz 0 | `(6000, -780, 100)`, 8197 Einheiten vom Bus versetzt |
  | Wiederbeitritt 2 | `(6000, 10000, 100)` | – | Navmesh | `(6000, 10220, 100)` |
  | Wiederbeitritt 3 | `(9000, 4750, 100)` | – | Navmesh | `(9000, 4970, 100)` |
  | Wiederbeitritt 4, Host am Bus | `(-50, 4750, 100)` | – | Navmesh, Platz 0 am Bus belegt | `(-50, 4530, 100)` |
  | Hot Join, neuer Prozess | `(6000, -1000, 100)` | 37 s | `(6000, -780, 100)`, Navmesh, Platz 0 | `(6000, -780, 100)`, 8197 Einheiten vom Bus versetzt |

  In jedem Lauf kam der Platz vor dem Busplatz des Clients an (rund 0,6 s), der Client meldete `keine Freiräumung am Bus`, setzte die
  Figur 3 ms nach dem Ende seiner Erzeugung um und ließ sie sofort auf Boden los (`Boden … nach 0 ms da`). Der Host meldete nach 5 s
  `Client-Figur steht … bei der Host-Figur (220 Einheiten)` und schickte nichts mehr.
- [Belegt, Gegenprobe] Missionsstart über die Route und Reise in den nächsten Tag (`MGP_City`): keine `Beitritt:`-Zeile, Freiräumung
  bei Host und Client am Bus, beide Figuren bei `(7150, 2350, 100)` am Bus. Beim direkten Kartenstart mit `-Map` registriert der Host
  den Controller 2 ms nach seiner Karte; die 3 s Abstand fangen das ab.
- [Belegt] Die ausgelassene Freiräumung kostet nichts: Beim Missionsstart zerstörte sie beim Client 0 von 555 Actors (beim Host 1
  `BP_Explosive_01_C`, ein Actor des Hosts). Live am 02.12. ebenfalls 0 von 834.
- [Belegt, Randbefund, nicht diese Aufgabe] Lief beim Hot Join eine Airdrop-Auswahl des Hosts, blieb die Weltzeit stehen. Die
  Erzeugung des Clients kam bis dahin nicht zum Busplatz, die Figur stand am Startpunkt. Bestätigen beim Host über den Testkanal wurde
  nach 10 Versuchen nicht übernommen, der Host blieb verklemmt. Das ist die offene Aufgabe `wiedereintritt-airdrop-pause`. Endet die
  Pause, setzt der Client die Figur wie oben, weil er den Platz erst nach seiner Erzeugung anwendet. Mit einer kurzen Pause kam das live
  am 02.12. vor (14 s).

## Lösung

- Host (`NoteRemoteRegistration`, BusFloorPatches.cpp): Registriert er einen Remote-Controller mindestens 3 s nach seiner Karte dieser
  Welt, merkt er einen Beitritt mit zufälliger Id. Für ihn sucht er jede Sekunde einen Platz neben seiner Figur: acht Plätze im Kreis
  von 220 Einheiten, jeder aufs Navmesh projiziert (`K2_ProjectPointToNavigation`) und ohne Hindernis von der Host-Figur aus
  (`NavigationRaycast`), dann mit der Bodenprüfung der Bewegung (`K2_ComputeFloorDist`) mit Boden 20 bis 300 Einheiten unter der
  Kapselmitte des Hosts. Ohne Navmesh zählt nur der Boden. Gibt es keinen Platz, nimmt er den Ort der Host-Figur. Er schickt den Platz
  als `0x404`, bis die Client-Figur nach mindestens 5 s höchstens 1500 Einheiten von ihm steht, höchstens 180 s.
- Client: Liegt beim Busplatz seiner Erzeugung ein Platz für die Karte dieser Welt vor, lässt er die Freiräumung am Bus aus. Am Bus
  hat der Host längst freigeräumt, dort wird jetzt gespielt. Nach dem Ende seiner Erzeugung setzt er die Figur an den Platz und hält,
  lässt los und fängt auf wie am Busplatz ([busplatz-ohne-boden](busplatz-ohne-boden.md)). Kommt der Platz erst nach dem Busplatz an,
  hat der Client am Bus schon freigeräumt; die Figur kommt trotzdem zum Host.
- Bei Missionsstart, Reise und in der MetaBase bleibt alles wie bisher: Die Registrierung liegt vor der Karte oder es gibt keine Karte.

## Architektur-Prüfliste

- Lokal bleibt: Kartenerzeugung, Busplatz, Halten und Loslassen der Figur beim Client; er bleibt Autorität für den Ort seiner Figur.
- Geteilt wird nur der Platz nach dem Beitritt, weil der Client Beitritt und Missionsstart nicht unterscheiden kann und die native
  Replikation den Ort der Client-Figur vom Client zum Host trägt, nicht umgekehrt.
- Entscheidet: allein der Host, ob es ein Beitritt ist und wo der Platz liegt.
- Wiederverwendet: Kartenfamilie `0x400` im Kontrollkanal, Halten und Loslassen aus BusFloorPatches.cpp, Peer-Zuordnung aus
  RemotePlayers.h.
- Wiederholung und Neuaufbau: Der Host schickt jede Sekunde; der Client nimmt jede Id einmal und nur für die Karte dieser Welt. Ein
  Wiederbeitritt bekommt eine neue Id, eine Reise eine andere Karte. Drahtformat in `tests/NetTests/MapTests.cpp`, Regeln in
  `tests/GameTests/JoinSpotPolicyTests.cpp`.

## Abnahme

Auf einem PC mit zwei Instanzen erfüllt (Belege oben). Offen ist nur die Bestätigung zu zweit.

Auf einem PC mit zwei Instanzen: Wiederbeitritt in die laufende Mission, Host-Figur weit vom Bus. Die Client-Figur steht danach neben
der Host-Figur auf Boden, im Client-Log `Busplatz: Beitritt in die laufende Mission, keine Freiräumung am Bus` und
`Beitritt: eigene Figur … neben den Host … gesetzt`, im Host-Log `Beitritt: Client-Figur steht nach … s bei der Host-Figur`. Missionsstart
und Reise danach ohne `Beitritt:`-Zeilen, Figuren am Bus. Bestätigung zu zweit im [Live-Test](../LIVETEST_CHECKLISTE.md).
