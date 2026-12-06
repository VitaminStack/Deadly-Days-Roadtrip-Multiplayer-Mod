# Gegner und Bosse

Gilt für Build `26786272`.

## Überblick

- Gegner, Spawning und Pooling laufen beim Host; der Client sieht sie über die native Replikation.
- Was beim Host nur lokal entsteht, zeigt der Client nach: Warnanzeigen der Angriffe (Kreise, Sprint-Striche und die Anzeigen, die Blueprints von Fähigkeiten und Gegnerprojektilen direkt über die Niagara-Bibliothek anlegen, etwa der Kreis unter der Note des Yodlers), Schadenszahlen, Gegner-Sounds, Bedrohungsstufe.
- Boss-Leisten: Der Client zeigt wie der Host nur die HP der laufenden Phase und erst ab Kampfbeginn, umgesetzt für alle Bosse. Zu zweit bestätigt sind bisher der Lazy-Boss und der BlobBall (Client-Seite, Phase 1 und 2 bis zum Tod); offen sind der HQ-Endboss und ein Beitritt mitten im Kampf.
- Hält der Host die Weltzeit an (etwa nach dem Bosstod), schaltet der Client nach 1 s den Hinweis „A player paused the game“ ein. Zu zweit im randlosen Vollbild war er nicht oder erst viel später zu sehen, obwohl die Logs beider Seiten ihn als eingeschaltet melden ([opt-boss-tafel-client](../faelle/opt-boss-tafel-client.md)).
- Gefahrstufe und XP-Schwelle skaliert der Host nach Spielerzahl, siehe [Schwierigkeit nach Spielerzahl](#schwierigkeit-nach-spielerzahl).
- Boss-Komponenten (`UDDBossAttackComponent`) melden ihren Debug-Konsolenbefehl nicht an. Sonst gibt die Anmeldung der zweiten Komponente den Befehl der ersten frei, und deren EndPlay stürzte beim Verlassen der Welt ab ([reise-absturz-endplay](../faelle/reise-absturz-endplay.md)).
- Den Sensenmann erzeugt nur der Host. Kommt er beim Client an, holt dieser Ansage, Ton und Stoppuhr lokal nach, ohne Nachricht; die Ausweitung der Spawn-Biome bleibt beim Host ([Fallakte](../faelle/opt-sensenmann-ansage-client.md)).

## Warnanzeigen, Schadenszahlen, Bedrohung

- Warnanzeigen: Die Hooks auf die nativen Anzeigefunktionen (Kreis über `SpawnCircleTelegraph`, Strich über `UTackleAbilityExecution`) melden nur beim Host und schicken nur den Auslöser als `0x900`. Der Client spawnt dasselbe Niagara-System über `SpawnSystemAtLocation` und ruft für den Strich dieselben nativen Funktionen an seiner eigenen Komponente auf, Stand höchstens alle 50 ms. Ohne neue Nachricht blendet er einen Strich nach 3 s aus, einen Kreis nach Delay + Lifetime + 1 s. Beitritt, Reise und Wiederverbindung holen keine laufende Anzeige nach (`EnemyTelegraphPatches.cpp`).
- Schadenszahlen: Gegner-HP repliziert nicht zum Client, er hat kein eigenes Treffersignal. Ein Hook am Schadenszahl-Handler des `ADDPlayerController` merkt sich beim Host jeden Treffer (NetGUID des Ziels, Schaden, Flags, Ort) und schickt höchstens 64 je Takt als `0xA00`, auch im Sammelabruf alle 250 ms. Der Client ruft damit denselben Handler seines Controllers auf, Einstellung, Pool und Anzeige laufen nativ. Unbekannte oder gerade zerstörte Ziele verwirft er, verlorene Pakete werden nicht wiederholt. Der Host sieht wie ohne Mod nur seine eigenen Zahlen (`DamageNumberPatches.cpp`).
- Bedrohungsstufe: Die Komponente `ThreatLevel` repliziert, ihr Wert nicht. Der Host liest die Stufe viermal je Sekunde über `GetCurrentThreatLevel` und sendet sie als `0xC00` bei jeder Änderung und alle 2 s. Der Client ruft damit `CustomEvent(Old, New)` seiner eigenen Stoppuhr auf, so entstehen Zahl, Animation und Sound nativ; der erste Stand einer Welt setzt nur die Zahl. Gehen Zwischenstände verloren, hört der Client einen Sprung als einen Sound (`ThreatAdapter.cpp`).

## Bosse und Pausen

- Zu zweit läuft die Mission beim Host schon, wenn die Boss-Parzelle entsteht; sie verpasst `OnMissionStarted` und hat keinen Spawnpunkt. Der Host sucht die Parzelle nach der Kartengenerierung bis zu 120 s; fehlt ihr dann der Spawnpunkt und hat der Kampf nicht begonnen, ruft er einmal ihren nativen `OnMissionStarted` nach. Boss, Kampf und Tod bleiben nativ (`MapPatches.cpp`, `BossMapTileParcel`).
- Boss-Leiste: Aus `DA_BossSpawnLookup` sucht der Client zur Klasse des replizierten Bosses die Spawnpunkt-Klasse und liest `IsObjectivePhaseBased`. Bei phasenbezogenen Bossen rechnet er die Phase aus den replizierten HP und den `PhaseMarkers`. Die Leiste entsteht erst, wenn der Boss kein `State.Pause` mehr trägt oder Schaden hat (`BossFightStarted`). Unter mehreren Objectives wählt `PickBoss` nur Bosse mit HP über 0 und bevorzugt einen lebenden Boss mit Schaden (`BossBarAdapter.cpp`).
- Boss, Anzeigen, Objective-Subsystem und geladene Boss-Assets findet der Client im selben Durchlauf durch das Objekt-Array, verteilt auf 16 Takte (`ObjectSweepPolicy.h`). Er entscheidet erst danach und verwirft inzwischen abgebaute Treffer. Fehlende Assets fordert er asynchron über ihren Pfad an und sucht sie in den folgenden Durchläufen.
- Der Pausenhinweis folgt allein aus dem replizierten Zustand: Pauser gesetzt oder Zeitfaktor 0, und weder eigenes Pausemenü noch eigene Zeitanfrage noch eigene offene Airdrop- oder Belohnungsauswahl (`RemotePauseNotice`). Er ist ein Fenster des Overlays und erscheint darum nicht im exklusiven Vollbild und nicht mit `overlay_enabled=false`. Nach jedem Weltwechsel räumt der Client seine Zeitanfragen mit `UTimescaleManager::ClearAllRequests` ab, damit verwaiste Anfragen der alten Welt die Zeit nicht festhalten (`PauseAdapter.cpp`).

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/EnemyTelegraphPatches.cpp`, `src/Game/TelegraphAdapter.h`, `src/Game/TelegraphPolicy.h` | Warnanzeigen der Gegnerangriffe | `tests/NetTests/TelegraphTests.cpp`, `tests/GameTests/TelegraphPolicyTests.cpp` |
| `src/Game/DamageNumberPatches.cpp`, `src/Game/DamageNumberAdapter.h` | Schadenszahlen beim Client | `tests/NetTests/DamageNumberTests.cpp` |
| `src/Game/EnemySoundPatches.cpp`, `src/Game/EnemySoundPolicy.h` | Gegner-Sounds | `tests/GameTests/EnemySoundPolicyTests.cpp` |
| `src/Game/ThreatAdapter.cpp`, `src/Game/ThreatPolicy.h` | Bedrohungsstufe | `tests/NetTests/ThreatTests.cpp` (Nachricht `ThreatState`) |
| `src/Game/CoopScalingPatches.cpp`, `src/Game/CoopScalingPolicy.h` | Schwierigkeit nach Spielerzahl (Liste `Exp`) | `tests/GameTests/CoopScalingPolicyTests.cpp` |
| `src/Game/BossBarAdapter.cpp`, `src/Game/BossBarPolicy.h`, `src/Game/ObjectSweepPolicy.h` | Boss-Leiste | `tests/GameTests/BossBarPolicyTests.cpp`, `tests/GameTests/ObjectSweepPolicyTests.cpp` |
| `src/Game/ProjectilePatches.cpp`, `src/Game/ProjectileVelocityPolicy.h` | Projektile aus dem Pool beim Client sichtbar, Tempo der Bewegungskomponente beim Client wie repliziert | `tests/GameTests/ProjectileVelocityPolicyTests.cpp` |
| `src/Game/ReaperAnnouncementAdapter.cpp`, `src/Game/ReaperAnnouncementPolicy.h` | Ansage des Sensenmanns beim Client | `tests/GameTests/ReaperAnnouncementPolicyTests.cpp` |

Mehr: [src/Sync/Enemies/README.md](../../src/Sync/Enemies/README.md).

## Schwierigkeit nach Spielerzahl

Das Spiel skaliert im lokalen Koop über `GetSharedPlayerCount`, das online ohne Koop-Modus 1 liefert. `CoopScalingPatches.cpp` ersetzt
den Wert beim Host nur an den Aufrufstellen der Gefahrstufe und der XP-Schwelle (erkannt an der Rücksprungadresse). Loot-Auswahl
und Inventarraster behalten 1. Kein Blueprint ruft die Funktion. N zählt die Spieler mit eigener Figur, ein Beitritt zählt sofort,
ein Abgang nach 10 s.

| N | Benötigte XP | Gefahrstufe: Levelanteil | Aufschlag auf die Stufe |
|---|---|---|---|
| 1 | ×1 | `(Level − 1) · 1,00` | 0 % |
| 2 | ×2 | `(Level − 1) · 1,41` | 0 % |
| 3 | ×2 | `(Level − 1) · 1,73` | +10 % |
| 4 | ×2 | `(Level − 1) · 1,99` | +20 % |

- Levelanteil wie im lokalen Koop (`N^0,4975`). Tagesanteil und übrige Anteile bleiben. XP-Gewinn bleibt, der Client bekommt Level
  und XP-Anteil vom Host.
- Den Aufschlag setzt der Host über `ThreatLevel.AddAdditionalModifier` (additiv verrechnet), das plant auch die Neuberechnung bei
  geänderter Spielerzahl ein. Steht die Weltzeit (Pause), folgt die Stufe erst danach.
- Gemessen am 02.12.2026 auf einem PC (Host, Clients als eigene Instanzen): N = 2, Level 4/5 → Stufe 4/6. N = 3, Level 6 → Stufe 9
  plus Aufschlag 1 = 10. Solo 1000 XP → Level 4, zu zweit dafür 2000 XP. Abgang: nach 10,5 s N = 1, Stufe 4.
- „Max. Gefahrenlevel“ bucht das Spiel am Tagesende aus der aktuellen Stufe (`0x5909151`, Stat-Typ 0 als Maximum). Beim Host liefert
  die Mod dort das Maximum des Tages, damit ein Abgang kurz vor Schluss den Wert nicht senkt (gemessen: 5 statt 4).

## Offene Fehler

Der Pausenhinweis ist eingeschaltet, aber nicht zu sehen: [opt-boss-tafel-client](../faelle/opt-boss-tafel-client.md). Bestätigungstests stehen bei `opt-boss-phasenleiste`, `opt-endboss-leiste` und `opt-sensenmann-ansage-client` unter [Bestätigungstests ausstehend](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen).
