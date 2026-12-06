# Netzwerk, Lobby und Verbindung

Gilt für Build `26786272`.

## Überblick

- Zwei eigene Spielinstanzen verbinden sich über eine Steam-Lobby. Der Host ist Listen-Server, das Spiel repliziert klassisch (nicht Iris).
- Neben der nativen Replikation gibt es einen eigenen Kontrollkanal über Steam Networking Sockets für nachgewiesene Lücken. Nachrichtentypen: [Kontrollprotokoll](../CONTROL_PROTOCOL.md).
- Der Host lässt nur Konten aus seiner Lobby zu (`lobby-auth`). Ein verbundenes Konto trennt er mit 1005 erst, wenn es in neuen, gültigen Listen (eigenes Konto drin, vollständig) mindestens `RevokeAfterMs` (10 s) und dreimal hintereinander fehlt. Leere oder veraltete Listen halten die Frist an (`lobby-rauswurf`).
- Fehlt beim Client das eigene Konto 2 s in der Lobby, tritt er derselben Lobby neu bei. Beide Seiten loggen Lobby-Änderungen und den Grund vor einer Trennung, ohne IDs.
- Steam initialisiert das Spiel erst nach dem Laden der Mod; Transport und Lobby warten darauf.

## Senderate

Unter Last (mehrere hundert Gegner) reicht der Unreal-Standard von 100000 B/s nicht: Beim Client kamen nur 10 % der Ortsänderungen an,
Gegner ruckelten, neue Gegner erschienen bis 7,8 s später (`opt-gegner-spawnverzug`). Darum:

- **Host:** setzt je Sekunde `MaxClientRate`, `MaxInternetClientRate` (`UNetDriver`) und `CurrentNetSpeed` (`UPlayer`) jeder
  Client-Verbindung auf `Game::NetRate::CoopBytesPerSecond` = 1000000 B/s, über Reflexion. Der Client sendet wenig und bleibt beim Standard.
  `DDCOOP_TEST_NET_RATE` ersetzt den Wert zum Messen, 0 lässt die Engine-Werte stehen.
- **Steam-Tunnel:** `SendRateMin` (10) und `SendRateMax` (11) beide 1000000 B/s beim Öffnen. Steam schätzt die Bandbreite nicht; mit
  ungleichen Werten gilt der Startwert aus dem Ping (rund 4,8 KB je Ping) zwischen Min und Max, ab etwa 20 ms Ping also das Minimum
  (Standard 256 KB/s). Belegt am öffentlichen GameNetworkingSockets (`steamnetworkingtypes.h`, `SNP_ClampSendRate`). Die Transportzeile im
  Log nennt die zugestandene Rate („Steam-Senderate“, aus `m_nSendRateBytesPerSecond`).
- Auch der Test auf einem PC läuft über Steam Networking Sockets an 127.0.0.1; beide Grenzen gelten dort.

Messung auf einem PC (30.11.2026, Bedrohungsstufe 60, 360 bis 500 Gegner, Figur bewegt, je 20 s ohne Pause):

| Rate B/s | gesendet | Host-FPS | Anteil der Ortsänderungen beim Client | Spawnverzug höchstens |
|---|---|---|---|---|
| 100000 | 23 KB/s | 28 | 0,10 | 7,8 s |
| 500000 | 72 KB/s | 18 | 0,56 | 0 s |
| 1000000 | 158 KB/s | 19 | 0,76 | 0 s |

Messweg: Gegner aus `ULevel::Actors` beider Instanzen lesen und zählen, wie oft sich `ReplicatedMovement.Location` ändert
(`tools/spike/enemy_sync.py` für den Spawnverzug). Fenster mit offener Airdrop-Auswahl gelten nicht, die Welt pausiert dann.
Offen ist die Bestätigung auf zwei PCs: Ping und Anteil beim Client; steigt der Ping unter Last, die Rate auf 500000 senken.

## NetGUID-Cache

Eigene Nachrichten nennen Actors über ihre Unreal-NetGUID (Schadenszahlen, Warnanzeigen, Airdrop-Kisten, Nachladesound, Fortschritt, Desync-Melder).
Sie steht in `ObjectLookup` im GUID-Cache des NetDrivers, Layout in [OFFSETS](../OFFSETS.md#felder-fuer-den-eigenen-sync-sdk-sync-bedarf) (Zeile `FNetGUIDCache`). Auf `26786272` gemessen: gesetzte Belegt-Bits = Num − NumFree; die Mod prüft das bei jedem Durchlauf selbst.

- Der Slot-Höchststand wächst über die Sitzung und fällt nie, auch nicht bei einer Reise: 117 504 Slots nach 62 Minuten zu zweit, unter Last rund 5000 neue Slots je Minute.
- `src/Game/NetworkObjects.cpp` hält darum ein Abbild mit Suche in beide Richtungen (`NetworkGuidFor`, `NetworkObjectFor`). Ein Treffer prüft nur seinen einen Slot im Spiel.
- Erst ein Fehltreffer liest den Cache neu: höchstens einmal je Takt (16 ms), wenn sich sein Kopf geändert hat, sonst nach 250 ms. Der Durchlauf liest blockweise und ändert die Suche nur für geänderte Slots.
- `WatchNetworkObjects` führt eine Teilmenge nach Klasse mit (Kisten und Airdrops), damit niemand alle Einträge durchgeht.
- Die NetGUID des GameState merkt sich `ReadProgressContext` je Cache und Zustand (`NetworkObjectsPolicy::GuidMemo`).
- Grenze sind 2^24 Slots (`NetworkObjectsPolicy::MaxSlots`). Sie weist nur unmögliche Zählerstände ab; jedes Lesen ist abgesichert und der Cache über seinen Rückverweis auf den NetDriver geprüft.
- Scheitert das Lesen, steht einmal je Grund `Netz-GUIDs: Lesen abgebrochen (…)` im Log, danach einmal `Netz-GUIDs: Lesen wieder in Ordnung`. Level und Fortschritt laufen mit der gemerkten NetGUID weiter.
- Je 65 536 Slots und wenn der Stand fällt (neue Verbindung) steht `Netz-GUIDs: Slots im Cache …` im Log.
- Testschalter: `DDCOOP_TEST_GUID_TIMING=1` schreibt alle 10 s `Netz-GUIDs: Messung, Slots … von …, Einträge …` mit Abfragen, Durchläufen und deren Dauer. `DDCOOP_TEST_GUID_SLOT_LIMIT=<n>` senkt die Grenze, um die Meldung ohne kaputten Cache zu prüfen.
- Nur lesend von außen: `py tools/spike/guidcache.py <pid>` zeigt Einträge und Slots.
- Gemessen im Lasttest auf einem PC (02.12.2026, Host bis 82 278 Slots): ein Durchlauf im Mittel 0,06 ms unter 10 000 Slots und 0,64 ms bei 80 000, rund vier Durchläufe je Sekunde; bis zu 1800 Abfragen in 10 s ohne eigenen Durchlauf. Einzelne Durchläufe dauerten bis 24 ms, wenn der Cache gerade gewachsen war.

## Transport und Sitzung

- Das Spiel hat keinen Steam-NetDriver und nutzt den `IpNetDriver`. Ein eigener Tunnel leitet jedes UDP-Paket unverändert über Steam P2P weiter, unzuverlässig und ohne Nagle; die Zuverlässigkeit übernimmt die Engine. Weg des Clients: UDP `127.0.0.1:7778` → Tunnel → Steam → Tunnel → UDP `127.0.0.1:7777` beim Host, der je Client einen eigenen UDP-Socket öffnet. Auf einem PC mit einem Konto läuft der Client über `127.0.0.1:7790`, weil Steam P2P zum eigenen Konto ablehnt (`src/Net/Transport.h`).
- Die erste Nachricht beider Seiten ist `Hello` mit Protokollversion, Spiel-Build, `ModVersion` und Rolle. Weichen die Werte ab oder haben beide dieselbe Rolle, lehnt die Gegenseite ab; Log und Overlay nennen Grund und beide Versionen (`src/Net/Protocol.h`).
- Beitreten geht per Steam-Einladung oder Freundesliste (`GameLobbyJoinRequested`, eine laufende Sitzung endet zuerst), bei geschlossenem Spiel über `+connect_lobby <id>` (Beitritt, sobald die erste Welt geladen ist) oder per Lobby-ID im Overlay (`src/Net/SteamLobbyApi.cpp`, `src/Mod/Lobby.cpp`).
- Der Host schließt seine Lobby selbst, wenn sein Spiel keinen Server mehr anbietet: 2 s im Hauptmenü (`HostGameLost`) oder binnen 60 s nach dem Erstellen kein Listen-Server (`HostListen`). Der Tunnel sendet dann Grund 1001 (`HostLeft`); der Client meldet „Der Host hat die Sitzung verlassen“, trennt mit `disconnect` und landet im Hauptmenü. Ein Beitritt zur geschlossenen Lobby endet mit einer Meldung (`src/Net/Session.h`, `src/Net/SteamSockets.h`).
- Der Tunnel loggt keine SteamIDs und keine IP-Adressen, Routen und Steam-Meldungen laufen durch `MaskAddresses`. `Stats` liefert Zustand, Clients, Ping, Qualität, Pakete und Route (`Relay fra` oder `ohne Relay`). Endet die Verbindung, meldet der Client `Failed` mit Grund und verlässt die Lobby (`src/Net/Transport.cpp`).
- Fällt der Client ohne Abmeldung weg, bliebe seine Figur in der `Players`-Liste jedes `UReaperComponent` und der Zeitgeber des Sensenmanns läse beim Host einen Nullzeiger. Darum nimmt der Host im selben Tick, in dem die Remote-Figur abgebaut ist, alle null- oder abgebauten Einträge heraus (`TickReaperPlayers`, `RemoveDeadPlayers`). Grenze: Läuft die Garbage Collection im selben Frame vor dem Tick der Mod, kommt der Schutz zu spät.
- Jeder Patch-Tick misst seine Dauer mit `GameThread::SlowScope`, ab 8 ms steht „Takt: <Name> hielt den Frame <ms> ms auf“ im Log. Abgleiche im Sekundentakt lesen die Actor-Liste des Levels (`Objects::ForEachLevelActor`) statt des ganzen Objekt-Arrays; `Memory::CachedRva` merkt sich die Adressen von `GObjects` und `GNames`, `IsA` sein Ergebnis je Klasse.

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Net/Transport.cpp`, `src/Net/SteamSockets.cpp` | Kontrollkanal über Steam Networking Sockets | `tests/NetTests/TransportTests.cpp`, `tests/NetTests/NetSimTests.cpp` |
| `src/Net/Session.cpp` | Sitzung, Lobby-Mitglieder, Zugriffskontrolle, Neubeitritt | `tests/NetTests/SessionTests.cpp`, `tests/NetTests/AuthorizationTests.cpp` |
| `src/Net/LobbyMembership.cpp` | Wann eine Lobby-Liste gilt und wann der Host trennt | `tests/NetTests/LobbyMembershipTests.cpp` |
| `src/Net/ControlProtocol.cpp` | Format der Kontrollnachrichten, `ModVersion` | `tests/NetTests/ControlProtocolTests.cpp`, `tests/NetTests/ProtocolTests.cpp` |
| `src/Net/SteamLobbyApi.cpp`, `src/Mod/Lobby.cpp` | Steam-Lobby erstellen und beitreten | `tests/NetTests/SessionTests.cpp` |
| `src/Sync/SessionLog.cpp` | Zustandszeile und Testermarken im Log | `tests/NetTests/SessionLogTests.cpp` |
| `src/Game/NetRatePolicy.h`, `src/Game/NetRatePatches.cpp` | Senderate des Hosts je Client | `tests/GameTests/NetRatePolicyTests.cpp` |
| `src/Game/NetworkObjectsPolicy.h`, `src/Game/NetworkObjects.cpp` | NetGUID-Cache lesen, Abbild und Suche | `tests/GameTests/NetworkObjectsPolicyTests.cpp` |

Mehr zum Aufbau: [src/Net/README.md](../../src/Net/README.md).

## Offene Fehler

- [lobby-rauswurf](../faelle/lobby-rauswurf.md): Host trennt einen gesunden Client wegen „nicht mehr in der Lobby“. Fix und Logzeilen sind drin, die Ursache belegt erst der nächste Live-Test auf zwei PCs (Vermutung: Steam nimmt den Client aus der Lobby oder liefert dem Host keine gültige Liste).
- [trennen-weltleck](../faelle/trennen-weltleck.md): Client-Absturz beim Verlassen einer Mission; der Besitzer der Referenz auf die alte Welt ist offen.
