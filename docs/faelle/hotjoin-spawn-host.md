# hotjoin-spawn-host: Client landet beim Hot Join an seinem Bus statt beim Host

Wunsch des Nutzers aus dem Live-Test vom 02.12.2026: Tritt der Client mitten in einer Mission bei, soll seine Figur beim Host
erscheinen, nicht am Bus. Behoben mit Mod-Version 33: Der Host erkennt den Beitritt, sucht neben seiner Figur einen freien Platz mit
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
- Offen: Messung auf einem PC mit zwei Instanzen, siehe Abnahme.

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

Auf einem PC mit zwei Instanzen: Wiederbeitritt in die laufende Mission, Host-Figur weit vom Bus. Die Client-Figur steht danach neben
der Host-Figur auf Boden, im Client-Log `Busplatz: Beitritt in die laufende Mission, keine Freiräumung am Bus` und
`Beitritt: eigene Figur … neben den Host … gesetzt`, im Host-Log `Beitritt: Client-Figur steht nach … s bei der Host-Figur`. Missionsstart
und Reise danach ohne `Beitritt:`-Zeilen, Figuren am Bus. Bestätigung zu zweit im [Live-Test](../LIVETEST_CHECKLISTE.md).
