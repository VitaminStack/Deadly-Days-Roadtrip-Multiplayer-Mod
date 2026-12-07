# Spieler, Bewegung und Kamera

Gilt für Build `26786272`.

## Überblick

- Das Spiel kennt nur lokales Coop mit zwei `LocalPlayer`. Die Mod trägt den entfernten Spieler beim Host als P2 in die native Coop-Logik ein, ohne zweiten `LocalPlayer`.
- Der Host spawnt den entfernten Spieler, hält ihn in `SpawnedPlayers`, übernimmt seine Position und verliert ihn weder am Busplatz noch beim Run-Ende.
- An den Bus setzt der Client seine eigene Figur selbst, in seiner eigenen Kartenerzeugung; der Busplatz des Hosts bewegt sie nicht. Die Zeilen `Spawn-Messung` im Log zeigen das in den ersten 30 s jeder Missionswelt. Dieser Busplatz läuft nur, wenn die eigene Figur da ist, sobald die Erzeugung ihn erreicht; sonst bleiben Figur und Bus fern vom Busort. Darum wartet der Client mit seiner Erzeugung auf die eigene Figur, höchstens 10 s (beim Wiederbeitritt rund 0,5 bis 0,9 s). Die Freiräumung am Busplatz schont außer den Spielerfiguren auch den Actor des Bodens am Bus. Host und Client halten am Busplatz je ihre eigene Figur am Busort, solange die Weltzeit steht (Ladepause des nativen Ladeablaufs) oder dort kein Boden ist (Bodenprüfung der Bewegung, `K2_ComputeFloorDist`), höchstens 5 s laufende Weltzeit. Dann setzen sie die Figur knapp über den Boden statt mit der Kapsel hinein und fangen sie in den ersten 3 s laufender Weltzeit bis zu dreimal wieder am Bus auf, falls sie trotzdem durchfällt. Lokal, ohne Nachricht; im Log `Busboden: …`.
- Tritt ein Client der laufenden Mission bei (Hot Join oder Wiederbeitritt), landet er neben dem Host statt an seinem Bus ([hotjoin-spawn-host](../faelle/hotjoin-spawn-host.md)). Den Ort bestimmt der Host: Registriert er einen Remote-Controller mindestens 3 s nach seiner eigenen Karte, sucht er neben seiner Figur einen Platz im Kreis (220 Einheiten, Navmesh und Bodenprüfung der Bewegung) und schickt ihn jede Sekunde (`0x404`), bis die Client-Figur bei ihm steht. Der Client räumt an seinem Bus dann nicht frei und setzt seine Figur nach seiner Kartenerzeugung an den Platz, mit Halten, Loslassen und Auffangen wie am Busplatz. Bei Missionsstart und Reise registriert der Host die Controller vor seiner Karte, dort bleibt alles beim Bus. Im Log `Beitritt: …`.
- Lokale Eingabegeräte bleiben im Netzwerkspiel beim eigenen Spieler; ohne Netzwerk bleibt das Spiel unverändert.
- Beide sehen eine gemeinsame Kamera. Der Client nimmt die Kamera-Spieler aus der `PlayerArray` statt aus dem GameMode.
- Der Client macht die Mesh-Bauteile aller nicht replizierten Kacheln (`MapTile`, MetaBase-Kacheln) im ersten Bild jeder Welt und danach jede Sekunde vorab statisch, im Log `Kamera: … Kacheln vorab statisch gemacht`. Auf einem beweglichen Boden schickt der Client seinen Ort relativ zum Boden; der Host kennt die Kachel nicht und setzte die Client-Figur dann für einen Zug nahe den Weltursprung, die gemeinsame Kamera zog mit (`opt-kamera-ruck`, darum `ModVersion` 27, [Kontrollprotokoll](../CONTROL_PROTOCOL.md#kachelboden-beim-client-mod-kompatibilität-27)). Andere bewegliche, nicht replizierte Böden stellt die Mod erst unter der Figur um, im Log `Kamera: Boden erst unter der Figur statisch gemacht`.
- Nach dem Dodge (`GA_Dash`) repariert die Mod beim Client Reibung und Schwerkraft; die Figur des Clients dodgt bei HP 0 nicht.
- Lauftempo und Beschleunigung: Das Spiel setzt `MaxWalkSpeed` (gleich dem Attribut `MovementSpeed`) und `MaxAcceleration` (3,5-faches Attribut) nur beim Host. Beim Client übernimmt die Mod beide Werte bei jeder Änderung des replizierten Attributs, für die eigene und für fremde Figuren. Upgrades, Items, Trefferbremse und Kriechen im Tod bucht weiter nur der Host, es gibt keine eigene Nachricht. Lesewerkzeug: `tools/spike/movement_speed.py`.
- Die Figurenwahl der MetaBase geht in beide Richtungen; der Host spielt mit der Definition des Clients. Rucksackform und Startausrüstung
  (beim Astronauten der Anzug `ItemData_SpaceSuite_Character`, Rüstung 3) legt der Ausrüstungsschritt des Appliers einmal an: Er schreibt die
  Vorgaben der Definition ins Inventar und ruft das Server-RPC `CreateDefaultBackpack`, danach gilt `HasCreatedDefaultBackpack`. Der eigene
  Schritt des Clients schickt dieses RPC ohne Vorgaben an den Host; kam es dort vor dem Schritt des Hosts an, entstand der Rucksack aus den
  Klassen-Vorgaben (4 Felder, Pistole) und der Anzug fehlte (`client-raumanzug`, Live-Test). Der Host führt in diesem Fall den
  Ausrüstungsschritt mit der Wahl des Spielers aus, im Log `Charakterwahl: Rucksack des Clients aus … angelegt`. Kommt die Anfrage erst
  danach, lässt der Host sie aus (`… ausgelassen, Wirkungen bleiben`): Mit angelegtem Rucksack baut der native Rumpf nur alle
  Rucksack-Wirkungen neu auf. Dieser zweite Effektsatz fiel beim Wiedereinstieg in die erste Replikation der Figur, und beim Client blieb in
  2 von 10 Runden der erste, beim Host schon entfernte Satz zusätzlich stehen (Anzug doppelt, Maximum 8 statt 5). Warum der alte Satz
  verspätet ankommt, ist Vermutung (ein verlorenes zuverlässiges Paket, das Unreal unverändert neu schickt).
- Die Figur eines Clients bekommt beim Host im Ausrüstungsschritt immer die Wahl ihres Spielers. Fehlt die noch (Hot Join und
  Wiedereinstieg: neue PlayerId, die Wahl kommt 30 bis 300 ms nach dem Spawn), wartet der Schritt auf sie, höchstens 5 s. Dann wendet der
  Host die Wahl (oder nach der Wartezeit die native Definition) ganz neu an, nicht nur den Schritt: Die Rüstung der Startausrüstung füllt
  das Spiel erst in den Schritten danach. Vorher bekam die Figur zuerst die Ausrüstung des Hosts. Im Log
  `Charakterwahl: Ausrüstungsschritt der Client-Figur wartet …`.
- Tritt ein Client in eine Pause des Hosts ein, bleibt seine Rucksack-Anfrage manchmal aus, und auch der Schritt des Hosts steht.
  Fehlt der Rucksack nach 1 s noch, führt der Host den Ausrüstungsschritt selbst aus (`EquipInPause`), im Log `Rucksack des Clients in der Pause aus … angelegt`.
- Das Spiel wendet eine Definition über einen Zeitgeber im nächsten Bild an, der in der Pause (Laden, Routenkarte) steht. Der Abgleich
  wendet eine ausstehende Wahl darum nicht erneut an: in der Pause gar nicht, sonst frühestens nach 10 s. Regeln in `CharacterPolicy.h`.

## Kamera

- Am Kamera-Actor hängt der `UInViewportMovementRestrictor`: Er bremst eine Figur ab 60 % des Weges von der Bildmitte zum Rand und stoppt sie bei 90 %, so läuft niemand aus dem gemeinsamen Bild. Die Kamera ist auf beiden Seiten ein lokaler, nicht replizierter Actor im `PersistentLevel`; jede Seite berechnet sie selbst, ein Abgleich mit dem Host ist nicht nötig (`CameraPatches.cpp`).
- Der Restrictor liest `MissionGameState` nur in `BeginPlay`, ohne ihn stürzt die erste Bewegungseingabe ab. Beim Client behandelt ein Wächter an der Zählstelle einen fehlenden GameState wie einen einzelnen Spieler (dann bremst der Restrictor nicht), und der Client trägt jede Sekunde den aktuellen `ADDMissionGameState` nach (`RestrictorCountSite`, Log `Restrictor: MissionGameState nachgetragen`).
- Das Spiel setzt das ViewTarget beim Possess auf die Figur. Der Client prüft darum jede Sekunde das ViewTarget seines Controllers und setzt die Kamera des aktuellen `PersistentLevel` per `SetViewTargetWithBlend` ein, wenn sie es nicht ist (`ViewThroughSharedCamera`).
- `GetFirstPlayerController` nimmt Platz 0 der `PlayerControllerList`; nach einer Reise kann dort der alte Client-Controller ohne CameraManager stehen, woran etwa `AttachToCameraComponent` an Wetter-Actors abstürzt. Der Host schiebt seinen lokalen Controller darum beim Controller-Tausch und in jedem Frame an Platz 0 (`PlaceLocalControllerFirst`, Log `Controller-Liste: …`). Hat der Kamera-Folger trotzdem kein Ziel, setzt ein Rückfall-Hook den CameraManager des lokalen Controllers ein oder setzt den Tick aus (`CameraFollowTick`, Log `Kamera-Folger: …`).

## Dodge und Bewegung

- Der Host kennt die Eingabe des Clients nicht. Der Client meldet bei jedem eigenen `GA_Dash` die gelesene Eingabe mit dem Vorhersageschlüssel der Aktivierung (`0x500`), der Host trägt sie vor dem nativen Start ein. Fehlt die Meldung, hält er die Aktivierung höchstens 250 ms an und schätzt die Richtung aus der Ortsänderung; Meldungen ohne passende Aktivierung verfallen nach 2 s. Kosten, Unverwundbarkeit, Ende und Ausdauer bleiben nativ beim Host. Den Schub (`GA_Dash_C.DashStrength`) setzt der Host für die Client-Figur vor dem Start auf 0 (`HostDashStrength`): Ihren Ort übernimmt er vom Client, ein eigener Schub lief den Client-Orten voraus und die Kopie sprang danach zurück (`opt-dash-ruecksprung-host`, `MovementPatches.cpp`, `MovementPolicy.h`).
- Rückstoß von Gegnern (`LaunchCharacter` der Spielerfigur, etwa `TryPushbackPlayers` explodierender Gegner mit Tempo 5000) lässt der Host an der Client-Figur aus (`HostKeepsLaunch`, Hook `LaunchHook` in `MovementPatches.cpp`, im Log `Bewegung: Rueckstoss der Client-Figur beim Host ausgelassen`). Ihren Ort übernimmt er vom Client; die stehende Kopie lief sonst 1 bis 3 Frames weg und sprang zurück (`opt-kopie-ruhe-ruecksprung`). Beim Client wirkt der Rückstoß an der eigenen Figur nicht ([#468](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/468)).
- Endet `GA_Dash` ohne seine Aufgabe (etwa wenn der Host eine verkettete Aktivierung ablehnt), stellt das Spiel Reibung und Schwerkraft nicht zurück. Die Mod setzt sie zurück, sobald kein Dodge mehr läuft: beim Client an der eigenen Figur, beim Host an seiner Kopie der Client-Figur. Ein Dodge gilt als laufend für die Dauer seiner Schub-Aufgabe plus 60 ms, ohne lesbare Aufgabe 250 ms, höchstens 750 ms (`DashExpectedMs`, `DashLimitMs`).
- Steht eine Figur beim Host auf einer beweglichen, nicht replizierten Unterlage, schickt die Engine ihren Ort relativ zu dieser Unterlage, die der Client nicht kennt. Seine Kopie folgt dann jeden Frame weich dem absoluten replizierten Ort; hängt sie ohne Bewegungsmodus oder steht sie weit daneben, übernimmt die Mod Ort, Tempo und Modus (`BaseUnresolved`).

## Remote-P2

- Die Mod trägt nur `ActivePlayers[0/1]` ein: `GetPlayerController(1)` liefert den Remote-Controller, die Zahl aktiver Spieler ist 2. `SetCoopEnabled` bleibt aus, denn mit Koop-Modus hängen Lager und Airdrop-Auswahl. Ein Patch im Reconnect-Update nimmt die lokale P2-Gerätepflicht aus, solange die Bindung vollständig ist. Fehlt der Remote-Spieler, entfernt die Mod nur ihre eigene Bindung; ein Neubeitritt bindet den neuen Controller (`RemoteP2Patches.cpp`, `AllowRemoteCoop`).
- Betritt die Remote-Figur beim Host einen MetaBase-POI, übergeht die Mod das, sonst bliebe der Host gesperrt (`FilterRemotePoiOverlap`).
- Lokale Geräte binden im Netzwerkspiel nur an Index 0: `AssignPhysicalDevice`, `DraftAssignPhysicalDevice` und `SpawnLocalPlayer` lehnen Index ≥ 1 ab, Log `Eingaben: … abgelehnt` (`LocalDevicePatches.cpp`).
- Die Charakterwahl geht als Name der Definition über `0x800`, bei jeder Änderung und alle 2 s (`src/Sync/Players/CharacterSync.cpp`).

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/PlayerPatches.cpp` | Host: Spawn, Spielerindex, `SpawnedPlayers`, Position, Busplatz, Run-Ende | `tests/GameTests/PatchTests.cpp` |
| `src/Game/BusFloorPatches.cpp`, `src/Game/BusFloorPolicy.h` | Host und Client: Boden am eigenen Busplatz prüfen, Figur in der Ladepause und ohne Boden am Busort halten, über dem Boden loslassen, auffangen | `tests/GameTests/BusFloorPolicyTests.cpp` |
| `src/Game/BusFloorPatches.cpp`, `src/Game/JoinSpotPolicy.h`, `src/Sync/World/MapSync.cpp` | Hot Join: Host erkennt den Beitritt und sucht den Platz neben seiner Figur, Client setzt seine Figur dorthin (`0x404`) | `tests/GameTests/JoinSpotPolicyTests.cpp`, `tests/NetTests/MapTests.cpp` |
| `src/Game/MapPatches.cpp`, `src/Game/MapPolicy.h` | Client: Erzeugung wartet auf die eigene Figur, damit sein Busplatz läuft | `tests/GameTests/PatchTests.cpp` |
| `src/Game/RemoteP2Patches.cpp`, `src/Game/RemoteP2Policy.h` | Host: entfernter Spieler als P2 | `tests/GameTests/PatchTests.cpp` |
| `src/Game/LocalDevicePatches.cpp`, `src/Game/LocalDevicePolicy.h` | Lokale Geräte bleiben bei Spieler 0 | `tests/GameTests/PatchTests.cpp` |
| `src/Game/CameraPatches.cpp`, `src/Game/TileFloorPolicy.h` | Gemeinsame Kamera, Kacheln vorab statisch, Bewegungs-Restrictor ohne GameState | `tests/GameTests/PatchTests.cpp` (Restrictor), `tests/GameTests/TileFloorPolicyTests.cpp` |
| `src/Game/MovementPatches.cpp`, `src/Game/MovementPolicy.h`, `src/Game/DashAdapter.h` | Dodge-Reparaturen, Lauftempo und Beschleunigung aus dem Attribut, fremde Figur folgt repliziertem Ort, Host lässt Rückstoß an der Client-Figur aus | `tests/GameTests/PatchTests.cpp`, `tests/NetTests/MovementTests.cpp` |
| `src/Game/CharacterPatches.cpp`, `src/Game/CharacterPolicy.h`, `src/Sync/Players/CharacterSync.cpp` | Figurenwahl in beide Richtungen, Rucksack des Clients aus seiner Wahl | `tests/GameTests/CharacterPolicyTests.cpp` |
| `src/Game/ClientPatches.cpp` | Client: Stellen, die Host-Objekte erwarten | `tests/GameTests/PatchTests.cpp` |

## Offene Fehler

- Im Labyrinth-Event nahm die Freiräumung am Busplatz die Kachel unter dem Bus weg (`BP_Labyrinth_Entrance_C`), live fielen beide Figuren. Ursache: Die Mod setzte auch die andere Figur auf die Schonliste, während sie noch am Startpunkt stand; die Freiräumung räumt um jeden geschonten Actor und zerstörte dabei den Eingang samt Kachel. Jetzt kommen nur Figuren nahe am Bus auf die Schonliste, den Boden schont die Mod nicht mehr (das räumte Nebel am Rand mit weg); auf einem PC alle Labyrinth-Zonen sauber, Bestätigung zu zweit offen ([busplatz-ohne-boden](../faelle/busplatz-ohne-boden.md)). Die Vermutung „Host setzt die Figuren zu früh an den Bus“ ist widerlegt, siehe [spawn-nach-kartenaufbau](../faelle/spawn-nach-kartenaufbau.md). Bearbeitet sind zwei Ursachen: [busplatz-vor-figur](../faelle/busplatz-vor-figur.md) (Erzeugung des Clients vor seiner eigenen Figur; beim Wiederbeitritt belegt und behoben, beim Zonenstart über zwei PCs weiter Vermutung) und [busplatz-ohne-boden](../faelle/busplatz-ohne-boden.md) (Boden am Bus noch ohne Kollision; auf einem PC nie gesehen, mit Testschalter nachgestellt, die Mod hält die Figur jetzt bis zum Boden).
