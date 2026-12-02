# coop-schwierigkeit: Zu zweit rechnet das Spiel die Gefahrstufe wie solo

Ziel: Online zu zweit skaliert die Schwierigkeit wie im lokalen Koop für zwei Spieler. Nur der Host bucht sie, solo bleibt alles
unverändert. Welche Teile der nativen Koop-Skalierung online gelten sollen, entscheidet der Nutzer (siehe Nächster Schritt).

## Reproduktion

Noch nicht im Spiel gemessen. Vergleich nötig: derselbe Seed, Tag und dasselbe Level solo, im lokalen Koop mit zwei Controllern ohne Mod
und online zu zweit. Zu vergleichen sind die Gefahrstufe (Zahl unter der Stoppuhr), die XP bis zum nächsten Level und die Loot-Auswahl.

## Belege

Statische Analyse der Exe von Build `26786272` und des SDK, RVAs in [OFFSETS.md](../OFFSETS.md#coop).

- [Belegt, Code] Die Mod hat keine eigene Skalierung nach Spielerzahl. Die Schwierigkeit bucht nur der Host, beim Client bleiben
  `DDDifficultyModifierSubsystem` und `DayModifierRule` aus ([client-ladeende](client-ladeende.md), `src/Game/PatchPolicy.h`).
- [Belegt, Code] Der native Koop-Modus bleibt aus, `SetCoopEnabled(true)` läuft nie (`src/Game/README.md`, „Remote-Spieler als P2“).
  Der Host trägt den Client nur in `ULocalCoopSubsystem::ActivePlayers` ein, `GetActivePlayerCount()` liefert dann 2.
- [Belegt, Exe] Die Skalierung nach Spielerzahl läuft über `UDDBlueprintFunctions::GetSharedPlayerCount`. Die Funktion holt das
  `LocalCoopSubsystem` und liefert bei `bCoopEnabled` (`+0x180`) `max(1, MaxLocalPlayers)` (`+0x184`), sonst 1. `ActivePlayers` liest
  sie nicht. Online zu zweit liefert sie also heute 1, alles dahinter läuft wie solo.
- [Belegt, Exe] Die Gefahrstufe hängt daran. `UThreatLevel` berechnet die Stufe aus Grundwert, Modifikatoren und mehreren Anteilen. Der
  Anteil aus dem Level ist `(Level − 1) · N^0,4975` mit `N = GetSharedPlayerCount`, also etwa Wurzel aus der Spielerzahl. Dazu kommt
  `2 · (Tag − 1)` ohne Spielerzahl. Level aus `ADDMissionGameState::LevelSystem` (`+0x3B8`), Tag aus `DayNum` (`+0x390`), beides per SDK
  bestätigt. Die Gefahrstufe treibt die Skalierung von Leben und Schaden der Gegner (`UHealthScalingFunction`,
  `UDamageScalingFunction` und Verwandte am `UThreatScalingCalculationFunction`).
- [Belegt, Exe] Weitere native Aufrufer von `GetSharedPlayerCount` (17 insgesamt):
  - XP bis zum nächsten Level mal `N` (zwei Stellen im Level-System, dazu `GetExperiencePercentage`).
  - `FLootSelectionParams::CoopPlayerCount` (`+0x1C4`) für die Loot-Auswahl, vier Stellen.
  - Inventar: Rasterhälften je Spieler, Schleifen über die Inventare der Spieler, `CanBenefitFromBags`.
- [Belegt, Exe] Rund 55 Stellen lesen `bCoopEnabled` direkt. Soweit benannt, sind es Inventar, UI, Airdrop- und Belohnungsauswahl,
  Rundenwechsel und Eingabe. Über 20 Stellen sind nicht benannt.
- [Belegt, Exe] `GetActivePlayerCount` (der Wert, den die Mod verändert) hat 12 native Aufrufer. Benannt sind
  `ApplyDeviceAssignmentDraftAndJoin`, `RequestReturnToSolo`, `OnCharacterUnlockedWhileInBase` und Panel-Funktionen. Vier sind nicht
  benannt (`0x58FEC9A`, `0x59C8140`, `0x59D0910`, `0x5AE3510`).
- [Belegt, Doku] Drei Zeilen der Coop-Tabelle in `OFFSETS.md` stimmten für diesen Build nicht (`SetCoopEnabled`,
  `GetPlayerController`, `GetActivePlayerCount`). Sie sind korrigiert.

## Hypothesen

- [Vermutung] Blueprints nutzen `GetSharedPlayerCount`, `GetActivePlayerCount` oder `IsCoopEnabled` ebenfalls, etwa
  `BP_EnvironmentObjectLootspot` mit seinem Feld `CoopMultiplier`. Die Pak-Container sind komprimiert, eine Textsuche findet darin nichts.
  Prüfidee: an einer laufenden Instanz `tools/spike/blueprint_refs.py` mit den drei Funktionen als Ziel und Spawnern, Gegnern und
  Lootspots als Besitzern. Bis dahin ist offen, ob `GetActivePlayerCount = 2` online schon etwas verändert.
- [Vermutung] Die Gegnerzahl je Welle hängt nicht direkt an der Spielerzahl, sondern nur über die Gefahrstufe. Prüfidee: die nicht
  benannten Stellen oben den Klassen zuordnen, Spawner-Blueprints wie oben prüfen.
- [Vermutung] `GetSharedPlayerCount` global auf 2 zu heben schaltet auch das geteilte Inventar ein (Rasterhälften, Loot), das die Mod
  bewusst nicht nutzt. Prüfidee: nur gezielte Stellen ändern, nicht den Getter.

## Regeln (vom Nutzer festgelegt)

N ist die Zahl der Spieler mit eigener Figur in der laufenden Mission, Host eingeschlossen, 1 bis 4.

| N | XP-Gewinn je Orb | Benötigte XP für Levelaufstieg | Gefahrstufe: Levelanteil | Gefahrstufe: Aufschlag gesamt |
|---|---|---|---|---|
| 1 | ×1 | ×1 | `(Level − 1) · 1,00` | 0 % |
| 2 | ×1 | ×2 | `(Level − 1) · 1,41` | 0 % |
| 3 | ×1 | ×2 | `(Level − 1) · 1,73` | +10 % |
| 4 | ×1 | ×2 | `(Level − 1) · 1,99` | +20 % |

- Gefahrstufe, Levelanteil: `(Level − 1) · N^0,4975` wie im lokalen Koop. Tagesanteil und übrige Anteile bleiben.
- Gefahrstufe, Aufschlag: `Stufe · (1 + 0,10 · max(0, N − 2))`, gerundet. Bei N ≤ 2 genau wie im lokalen Koop.
- Benötigte XP: ×2 ab N = 2, unabhängig von der Spielerzahl (lokaler Koop: ×N). XP-Gewinn bleibt unverändert.
- Loot-Auswahl (`CoopPlayerCount`) und Inventarraster bleiben bei 1. `GetSharedPlayerCount` selbst wird nicht geändert, nur die
  Stellen der Gefahrstufe und der XP-Schwelle.
- Nur der Host rechnet und bucht. Tritt ein Spieler bei, zählt er ab seiner Figur. Verlässt er das Spiel, sinkt N nach 10 s ohne
  Wiederbeitritt. Bei N = 1 ist alles wie heute, auch die XP-Schwelle (×1).
- Der Client wendet die XP-Schwelle für seine Anzeige lokal genauso an, gebucht wird das Level beim Host.

## Nächster Schritt

Blueprint-Prüfung an einer laufenden Instanz (siehe Hypothesen). Danach die Regeln als Policy mit Tests umsetzen und beim Host an der
Neuberechnung der Gefahrstufe und an den Stellen der XP-Schwelle anwenden.

## Abnahme

Siehe Zeile `coop-schwierigkeit` in `TODO.md`.
