# Gegner und Bosse

Gilt für Build `26786272`. Datierte Befunde und Messungen stehen im [Archiv](../archive/GAME_ANALYSIS.md), Abschnitte unten unter „Historie“.

## Überblick

- Gegner, Spawning und Pooling laufen beim Host; der Client sieht sie über die native Replikation.
- Was beim Host nur lokal entsteht, zeigt der Client nach: Warnanzeigen der Angriffe (Kreise, Sprint-Striche und die Anzeigen, die Blueprints von Fähigkeiten und Gegnerprojektilen direkt über die Niagara-Bibliothek anlegen, etwa der Kreis unter der Note des Yodlers), Schadenszahlen, Gegner-Sounds, Bedrohungsstufe.
- Boss-Leisten: Der Client zeigt wie der Host nur die HP der laufenden Phase und erst ab Kampfbeginn, umgesetzt für alle Bosse. Zu zweit bestätigt sind bisher der Lazy-Boss und der BlobBall (Client-Seite, Phase 1 und 2 bis zum Tod); offen sind der HQ-Endboss und ein Beitritt mitten im Kampf.
- Hält der Host die Weltzeit an (etwa nach dem Bosstod), schaltet der Client nach 1 s den Hinweis „A player paused the game“ ein. Zu zweit im randlosen Vollbild war er nicht oder erst viel später zu sehen, obwohl die Logs beider Seiten ihn als eingeschaltet melden ([opt-boss-tafel-client](../faelle/opt-boss-tafel-client.md)).
- Gefahrstufe und XP-Schwelle skaliert der Host nach Spielerzahl, siehe [Schwierigkeit nach Spielerzahl](#schwierigkeit-nach-spielerzahl).
- Boss-Komponenten (`UDDBossAttackComponent`) melden ihren Debug-Konsolenbefehl nicht an. Sonst gibt die Anmeldung der zweiten Komponente den Befehl der ersten frei, und deren EndPlay stürzte beim Verlassen der Welt ab ([reise-absturz-endplay](../faelle/reise-absturz-endplay.md)).
- Den Sensenmann erzeugt nur der Host. Kommt er beim Client an, holt dieser Ansage, Ton und Stoppuhr lokal nach, ohne Nachricht; die Ausweitung der Spawn-Biome bleibt beim Host ([Fallakte](../faelle/opt-sensenmann-ansage-client.md)).

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/EnemyTelegraphPatches.cpp`, `src/Game/TelegraphAdapter.h`, `src/Game/TelegraphPolicy.h` | Warnanzeigen der Gegnerangriffe | `tests/NetTests/TelegraphTests.cpp`, `tests/GameTests/TelegraphPolicyTests.cpp` |
| `src/Game/DamageNumberPatches.cpp`, `src/Game/DamageNumberAdapter.h` | Schadenszahlen beim Client | `tests/NetTests/DamageNumberTests.cpp` |
| `src/Game/EnemySoundPatches.cpp`, `src/Game/EnemySoundPolicy.h` | Gegner-Sounds | `tests/GameTests/EnemySoundPolicyTests.cpp` |
| `src/Game/ThreatAdapter.cpp`, `src/Game/ThreatPolicy.h` | Bedrohungsstufe | `tests/NetTests/ThreatTests.cpp` (Nachricht `ThreatState`) |
| `src/Game/CoopScalingPatches.cpp`, `src/Game/CoopScalingPolicy.h` | Schwierigkeit nach Spielerzahl (Liste `Exp`) | `tests/GameTests/CoopScalingPolicyTests.cpp` |
| `src/Game/BossBarAdapter.cpp`, `src/Game/BossBarPolicy.h` | Boss-Leiste | `tests/GameTests/BossBarPolicyTests.cpp` |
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

## Historie

Wortgleiche Befunde, nur zum Nachschlagen, nicht als Ist-Zustand lesen:

- [Boss-Dump (`boss-dump`)](../archive/GAME_ANALYSIS.md#boss-dump-boss-dump)
- [Warnanzeigen der Gegner beim Client (`opt-gegner-indikatoren`)](../archive/GAME_ANALYSIS.md#warnanzeigen-der-gegner-beim-client-opt-gegner-indikatoren)
- [Schadenszahlen beim Client (`opt-schadenszahlen`)](../archive/GAME_ANALYSIS.md#schadenszahlen-beim-client-opt-schadenszahlen)
- [Verlorene Schadenszahlen (`opt-schadenszahlen-verlust`)](../archive/GAME_ANALYSIS.md#verlorene-schadenszahlen-opt-schadenszahlen-verlust)
- [Gegner und Pausen](../archive/GAME_ANALYSIS.md#gegner-und-pausen)
- [Gegner-Spawning und Pooling](../archive/GAME_ANALYSIS.md#gegner-spawning-und-pooling)
- [Ein Gegnertyp synchron (`gegnertyp`)](../archive/GAME_ANALYSIS.md#ein-gegnertyp-synchron-gegnertyp)
- [Bedrohungsstufe beim Client (`opt-bedrohung-sound`)](../archive/GAME_ANALYSIS.md#bedrohungsstufe-beim-client-opt-bedrohung-sound)
- [Endboss erscheint nicht (`endboss-spawn`)](../archive/GAME_ANALYSIS.md#endboss-erscheint-nicht-endboss-spawn)
- [Stillstand des Clients nach dem Bosstod (`boss-client-einfrieren`)](../archive/GAME_ANALYSIS.md#stillstand-des-clients-nach-dem-bosstod-boss-client-einfrieren)
- [Phasen und Kampfstart der Boss-Leiste beim Client (`opt-boss-phasenleiste`)](../archive/GAME_ANALYSIS.md#phasen-und-kampfstart-der-boss-leiste-beim-client-opt-boss-phasenleiste)
- [Boss-Leiste aller Bosse beim Client (`opt-endboss-leiste`)](../archive/GAME_ANALYSIS.md#boss-leiste-aller-bosse-beim-client-opt-endboss-leiste)
- [Absturz beim Betreten der Boss-Karte (`boss-karte-absturz`)](../archive/GAME_ANALYSIS.md#absturz-beim-betreten-der-boss-karte-boss-karte-absturz)
- [Hinweis beim Client, wenn der Host die Welt anhält (`opt-boss-tafel-client`)](../archive/GAME_ANALYSIS.md#hinweis-beim-client-wenn-der-host-die-welt-anhält-opt-boss-tafel-client)
