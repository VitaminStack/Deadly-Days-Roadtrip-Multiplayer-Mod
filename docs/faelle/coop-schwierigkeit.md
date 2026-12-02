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

## Nächster Schritt

Der Nutzer entscheidet, welche native Koop-Skalierung online gelten soll:

1. nur die Gefahrstufe (Wurzel aus Spielerzahl mal Levelanteil),
2. Gefahrstufe und XP-Schwelle zusammen, wie im lokalen Koop (beide hängen am Level),
3. zusätzlich die Loot-Auswahl.

Danach die Blueprint-Prüfung an einer laufenden Instanz und der Vergleich unter Reproduktion. Eine Änderung greift nur beim Host und
nur an den gewählten Stellen.

## Abnahme

Siehe Zeile `coop-schwierigkeit` in `TODO.md`.
