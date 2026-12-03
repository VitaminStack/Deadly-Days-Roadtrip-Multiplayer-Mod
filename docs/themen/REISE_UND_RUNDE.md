# Reise, Karte und Rundenablauf

Gilt für Build `26786272`. Datierte Befunde und Messungen stehen im [Archiv](../archive/GAME_ANALYSIS.md), Abschnitte unten unter „Historie“.

## Überblick

- Die lokale Reise des Spiels (`SeamlessTravelToLevel`) wird beim Host zu `servertravel`, damit der Client mitkommt. Allein und ins Hauptmenü reist das Spiel wie gewohnt.
  Umgeleitet wird nur der innere Reiseschritt, der Ladeablauf des Spiels läuft beim Host nativ: Ladepause, Abräumen der Zeitanfragen,
  `OnLoadingStarted` und nach der Ankunft `OnLoadingFinished` an alle Empfänger, wie allein ([coop-nacht-fehlt](../faelle/coop-nacht-fehlt.md)).
  Der Testkanal `travel` (auch `Start-Session.ps1 -Map`) reist ebenso über `SeamlessTravelToLevel`; nur ein Konsolenbefehl `servertravel` läuft am Ablauf vorbei.
- Die Nacht startet nativ aus `OnLoadingFinished` (Übergang, Basis 150 s). Ihr Zustand repliziert nicht. Der Host meldet ihn (`0xF00`),
  der Client startet damit den nativen Übergang seiner eigenen Komponente mit der Restzeit des Hosts, stellt ihn bei mehr als 1 s
  Abweichung neu und beendet ihn, wenn der Host Tag meldet. Die Gefahr der Nacht bucht nur der
  Host, der Nacht-Takt ist beim Client gesperrt. Die Widgets der Haupt-UI warten beim Client auf den GameState; erst dann bindet sich die
  Stoppuhr an die Nacht. Von den übrigen Empfängern von `OnLoadingFinished` ruft der Client 2 s nach dem GameState nur die mit belegter lokaler Darstellung
  selbst: Levelmusik und ihren FMOD-Parameterbaustein (`LoadingEndAdapter.cpp`, Positivliste in `PatchPolicy.h`). Abläufe des Hosts bleiben aus ([client-ladeende](../faelle/client-ladeende.md)).
- Beide erzeugen dieselbe Karte: Der Host meldet Seed, Profil, Größe, Tags und PCG-Graph seiner Erzeugung über den Kontrollkanal, die Erzeugung des Clients wartet darauf.
  Jede Erzeugung übernimmt der Client nur einmal, außer bei einem Neuversuch des Spiels oder nach einem Verbindungswechsel: Tritt er ohne Neustart derselben laufenden Mission wieder bei, baut er dieselbe Karte erneut (`ClientMapLedger`, [wiedereintritt-karte](../faelle/wiedereintritt-karte.md)).
  Zusätzlich wartet die Erzeugung des Clients auf seine eigene Figur in der PlayerArray, höchstens 10 s. Sonst fehlt beim Wiederbeitritt sein Busplatz, und die Figur fällt am Startpunkt ([busplatz-vor-figur](../faelle/busplatz-vor-figur.md)).
  Das Inventar des Clients beginnt dabei mit der Startausrüstung, weil der Host einen neuen PlayerState anlegt ([wiedereintritt-inventar](../faelle/wiedereintritt-inventar.md)).
- Rundenende, Busabfahrt, Tank und Tagesablauf entscheidet der Host. Der Client zeigt Rundenübersicht, Lager und Routenkarte des Hosts mit Eingabesperre.
  Die Werte der Rundenübersicht und der Wertung bucht nur der Host. Der Client übernimmt sie vor dem Öffnen der Übersicht (`0x402`, [opt-ergebnis-werte](../faelle/opt-ergebnis-werte.md)). Die Tagesstempel setzt er wie der Host: Tag statt Event, Fehlschlag genau bei Niederlage des Hosts ([opt-rundenstempel](../faelle/opt-rundenstempel.md)).
  Zu zweit bucht der Host Kills, Schaden, DPS, Items und Leben auch je Spieler (Host 0, Client 1), obwohl der Koop-Modus aus bleibt:
  Die Mod öffnet nur die beiden Koop-Sperren vor dem Buchen. Die Übersicht zeigt jedem in der Ansicht für einen Spieler seine
  eigenen Werte, Gefahr, Dauer, Level-ups und Nacht bleiben gemeinsam (`werte-je-spieler`, Regeln in `RoundStatsPolicy.h`). Bei drei
  oder vier Spielern zeigt sie die Gesamtwerte, weil das Spiel nur die Spieler 0 und 1 kennt.
- Die Routenkarte des Clients zeigt dieselben Knoten, Biome, Linien, Bus und Tag wie die des Hosts; wählen kann nur der Host. Die
  Run-Info der GameInstance repliziert nicht. Der Host meldet Seed, Wahl und Fortschritt seiner Route (`0x403`), der Client baut die
  Missionsstruktur daraus selbst und setzt die Route direkt vor dem Nachziehen des Tagesendes. Nach dem Weltwechsel steht wieder seine
  eigene Run-Info in der GameInstance ([opt-routenkarte](../faelle/opt-routenkarte.md)). Die Gefahrenstufe unter der Stoppuhr setzt
  beim Client die Haupt-UI mit der Stufe aus `0xC00`, auch nach jeder Reise neu (`ThreatAdapter.cpp`).
- Pausiert ein Spieler, zeigt der andere nach 1 s den Hinweis „A player paused the game“: der Client, wenn der Host die Welt anhält; der Host, solange er die Pause eines Clients mit offenem Pausemenü hält (das Pausemenü des Clients meldet sich beim Host). Wer selbst sein Pausemenü offen hat, sieht keinen Hinweis. Zu zweit im randlosen Vollbild war der Hinweis beim Client nicht und beim Host erst rund 90 s später zu sehen, obwohl die Logik ihn auf beiden Seiten nach 1 s einschaltet ([opt-boss-tafel-client](../faelle/opt-boss-tafel-client.md)).
- Beim Run-Ende (Sieg oder Niederlage) kehren beide in die MetaBase zurück; der Client übernimmt keinen fremden Run-Stand in seinen Spielstand.

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/TravelPatches.cpp` | Host: Reiseschritt des nativen Ladeablaufs als `servertravel` | `tests/GameTests/PatchTests.cpp` |
| `src/Game/NightAdapter.cpp`, `src/Game/NightPolicy.h`, `src/Sync/World/NightState.h` | Nacht beim Client nach dem Stand des Hosts | `tests/NetTests/NightTests.cpp` |
| `src/Game/MapPatches.cpp`, `src/Game/MapPolicy.h`, `src/Sync/World/MapSync.cpp` | Gleiche Karte und Vegetation bei Host und Client, Wiederbeitritt | `tests/NetTests/MapTests.cpp`, `tests/GameTests/PatchTests.cpp` |
| `src/Game/PauseAdapter.cpp`, `src/Sync/Players/PauseSync.cpp` | Pausen und Pausemenü | `tests/NetTests/PauseTests.cpp` |
| `src/Game/ProgressAdapter.cpp`, `src/Sync/ProgressSync.cpp`, `src/Game/DayView.cpp` | Rundenphase, Tag und Fortschritt beim Client | `tests/NetTests/ProgressTests.cpp` |
| `src/Game/RoundStatsPatches.cpp`, `src/Game/RoundStatsPolicy.h`, `src/Sync/World/MapSync.cpp` | Werte der Rundenübersicht: Host liest, Client übernimmt sie vor dem Rundenende; Tagesstempel des Clients; eigene Werte je Spieler | `tests/GameTests/RoundStatsTests.cpp`, `tests/NetTests/MapTests.cpp` |
| `src/Game/RouteMapPatches.cpp`, `src/Game/RouteMapPolicy.h`, `src/Sync/World/RouteSync.cpp` | Routenkarte des Hosts beim Client, Knotenwahl beim Client gesperrt | `tests/GameTests/RouteMapTests.cpp`, `tests/NetTests/RouteTests.cpp` |
| `src/Game/WidgetPatches.cpp` | Client: Haupt-UI und ihre Widgets warten auf den GameState | – |
| `src/Game/WorldAdapter.cpp` | Zugriff auf Welt und GameState | `tests/GameTests/WorldAdapterTests.cpp` |

## Offene Fehler

- [wiedereintritt-inventar](../faelle/wiedereintritt-inventar.md): Beim Wiederbeitritt beginnt der Client mit dem Startinventar.
- Was im Spiel noch zu prüfen ist: [Issues mit `spieltest-offen`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen), etwa `labyrinth-event-client`.
- [spawn-nach-kartenaufbau](../faelle/spawn-nach-kartenaufbau.md): Spawn vor dem Kartenaufbau des Clients.

## Historie

Wortgleiche Befunde, nur zum Nachschlagen, nicht als Ist-Zustand lesen:

- [Karte und Seed](../archive/GAME_ANALYSIS.md#karte-und-seed)
- [Karte und replizierte Kartenobjekte](../archive/GAME_ANALYSIS.md#karte-und-replizierte-kartenobjekte)
- [Run-Ablauf](../archive/GAME_ANALYSIS.md#run-ablauf)
- [Wege zwischen den Karten](../archive/GAME_ANALYSIS.md#wege-zwischen-den-karten)
- [Niederlage (`niederlage`)](../archive/GAME_ANALYSIS.md#niederlage-niederlage)
- [Run-Ende bei Host und Client (`run-ende`)](../archive/GAME_ANALYSIS.md#run-ende-bei-host-und-client-run-ende)
- [Was beim Kartenwechsel passiert](../archive/GAME_ANALYSIS.md#was-beim-kartenwechsel-passiert)
- [Was beim Client laufen darf](../archive/GAME_ANALYSIS.md#was-beim-client-laufen-darf)
- [Rundenende über Tank und Bus (`rundenende-absturz`)](../archive/GAME_ANALYSIS.md#rundenende-über-tank-und-bus-rundenende-absturz)
- [Tank als Gruppenwert (`tank-gemeinsam`)](../archive/GAME_ANALYSIS.md#tank-als-gruppenwert-tank-gemeinsam)
- [Busabfahrt nur beim Host (`bus-ende`)](../archive/GAME_ANALYSIS.md#busabfahrt-nur-beim-host-bus-ende)
- [Tagesablauf: Tag, Uhr, Tank, Nacht und Ziele (`tagesablauf`)](../archive/GAME_ANALYSIS.md#tagesablauf-tag-uhr-tank-nacht-und-ziele-tagesablauf)
- [Routenkarte beim Client (`routenkarte-client`)](../archive/GAME_ANALYSIS.md#routenkarte-beim-client-routenkarte-client)
- [Rundenende: Befund und offene Phasenübertragung (`rundenende`)](../archive/GAME_ANALYSIS.md#rundenende-befund-und-offene-phasenübertragung-rundenende)
- [Labyrinth-Event beim Client (`labyrinth-event-client`)](../archive/GAME_ANALYSIS.md#labyrinth-event-beim-client-labyrinth-event-client)
- [Client-Absturz am Sensenmann (`karte-nach-labyrinth-absturz`)](../archive/GAME_ANALYSIS.md#client-absturz-am-sensenmann-karte-nach-labyrinth-absturz)
- [Run-Ablauf auf Build 26786272 (`update-26786272-run`)](../archive/GAME_ANALYSIS.md#run-ablauf-auf-build-26786272-update-26786272-run)
