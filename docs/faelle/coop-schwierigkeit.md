# coop-schwierigkeit: Zu zweit rechnet das Spiel die Gefahrstufe wie solo

Ziel: Online zu zweit skaliert die Schwierigkeit wie im lokalen Koop für zwei Spieler. Nur der Host bucht sie, solo bleibt alles
unverändert. Die Regeln hat der Nutzer festgelegt (unten).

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

- [Belegt, Laufzeit] Kein geladener Blueprint ruft `GetSharedPlayerCount` oder `GetActivePlayerCount` (laufende Instanz in
  `DDDynamic_Map`, 928 Blueprint-Klassen mit Spawnern, Gegnern und dem Schwierigkeits-Subsystem). `IsCoopEnabled` nutzen nur
  `BP_EnvironmentObjectLootspot_C.CalculateNewProgress` (Plündertempo, `CoopMultiplier`) und UI-Widgets, `GetPlayerController` nur
  `WP_PlayerPortrait_C`. `GetActivePlayerCount = 2` verändert online also nichts an der Schwierigkeit.
- [Belegt, Exe] `ThreatLevel.AddAdditionalModifier(Key, Value)` schreibt in `AdditionalModifiers` (`+0xF0`) und plant über einen Timer
  die Neuberechnung (`0x5925F80`) ein. Damit setzt die Mod den Aufschlag und erzwingt die Neuberechnung bei geänderter Spielerzahl.

## Hypothesen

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
- Der Client braucht keine eigene XP-Regel: Level und Anteil der XP-Leiste kommen vom Host (`src/Sync/ProgressState.h`).

## Umsetzung

- `CoopScalingPatches.cpp` hängt an `GetSharedPlayerCount` und ersetzt den Wert nur beim Host und nur an fünf Aufrufstellen, erkannt an
  der Rücksprungadresse: Gefahrstufe (`0x59261DE`) bekommt N, die vier XP-Stellen bekommen 2. Alle anderen Aufrufer (Loot, Raster)
  behalten den Wert des Spiels.
- N ist 1 plus die Remote-Controller der Welt mit Figur (`Controller.Pawn`), gehalten von `HeldPlayers` (Beitritt sofort, Abgang nach 10 s).
- Den Aufschlag setzt der Tick je Sekunde über `AddAdditionalModifier` (Schlüssel: die Komponente). Grundwert ist Stufe minus Aufschlag.
  [Vermutung] Verrechnet das Spiel `AdditionalModifiers` mit einem Faktor (Beitragsmodifikatoren), ist der Aufschlag nur ungefähr
  +10 %. Prüfidee: Log `Koop-Schwierigkeit: … Gefahrstufe … mit Aufschlag …` zu dritt mit der Stufe unter der Stoppuhr vergleichen.
- Bei einer neuen Komponente (Reise) und N ≥ 2 setzt der Tick den Wert einmal, damit die Stufe mit der aktuellen Spielerzahl neu
  gerechnet wird. Solo schreibt die Mod nichts in die Komponente.
- [Vermutung] Ist die Gefahrstufe eingefroren (`FreezeThreatLevelManager`) oder läuft schon ein Timer, plant `0x5940860` keine
  Neuberechnung ein. Der Wert steht dann, die Stufe folgt erst mit der nächsten Neuberechnung des Spiels.
- Logs: `Koop-Schwierigkeit: Spielerzahl N`, je Aufrufstelle `… rechnet mit X (Spiel Y)` bei Änderung.

## Nächster Schritt

Spieltest auf zwei PCs durch den Menschen (der Agent fährt auf Anweisung des Nutzers keine Spieltests mehr): Mission zu zweit, im
Host-Log `Koop-Schwierigkeit: Spielerzahl 2`, `Gefahrstufe rechnet mit 2` und `XP-Aufstieg rechnet mit 2`; solo rechnen alle Stellen mit 1. Client verlassen lassen: nach 10 s `Spielerzahl 1`.

## Abnahme

Siehe Zeile `coop-schwierigkeit` in `TODO.md`.
