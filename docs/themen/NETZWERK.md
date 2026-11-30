# Netzwerk, Lobby und Verbindung

Gilt für Build `26786272`. Datierte Befunde und Messungen stehen im [Archiv](../archive/GAME_ANALYSIS.md), Abschnitte unten unter „Historie“.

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

Mehr zum Aufbau: [src/Net/README.md](../../src/Net/README.md).

## Offene Fehler

- [lobby-rauswurf](../faelle/lobby-rauswurf.md): Host trennt einen gesunden Client wegen „nicht mehr in der Lobby“. Fix und Logzeilen sind drin, die Ursache belegt erst der nächste Live-Test auf zwei PCs (Vermutung: Steam nimmt den Client aus der Lobby oder liefert dem Host keine gültige Liste).

## Historie

Wortgleiche Befunde, nur zum Nachschlagen, nicht als Ist-Zustand lesen:

- [Netzwerk](../archive/GAME_ANALYSIS.md#netzwerk)
- [Technische Andockpunkte: neue statische Prüfung](../archive/GAME_ANALYSIS.md#technische-andockpunkte-neue-statische-prüfung)
- [Vorhandene Netzwerkbefunde](../archive/GAME_ANALYSIS.md#vorhandene-netzwerkbefunde)
- [Konfiguration](../archive/GAME_ANALYSIS.md#konfiguration)
- [Verbindungstest](../archive/GAME_ANALYSIS.md#verbindungstest)
- [Replikation zur Laufzeit](../archive/GAME_ANALYSIS.md#replikation-zur-laufzeit)
- [Ergaenzung: SDK-Schnittstellen fuer eigenen Sync](../archive/GAME_ANALYSIS.md#ergaenzung-sdk-schnittstellen-fuer-eigenen-sync)
- [Trennen ins Hauptmenü (`trennen`)](../archive/GAME_ANALYSIS.md#trennen-ins-hauptmenü-trennen)
- [Host-Absturz nach hartem Wegfall des Clients (`opt-host-absturz-trennung`)](../archive/GAME_ANALYSIS.md#host-absturz-nach-hartem-wegfall-des-clients-opt-host-absturz-trennung)
- [Steam-Lobby über das Internet (`lobby-live`)](../archive/GAME_ANALYSIS.md#steam-lobby-über-das-internet-lobby-live)
- [Sekündlicher Ruckler beim Host (`host-lagspike`)](../archive/GAME_ANALYSIS.md#sekündlicher-ruckler-beim-host-host-lagspike)
