# coop-schwierigkeit: Zu zweit ist die Schwierigkeit nicht sinnvoll nach Spielerzahl skaliert

Ziel: Online zu zweit gilt dieselbe Skalierung, die das Spiel im lokalen Koop für zwei Spieler nutzt. Nur der Host bucht sie, solo
bleibt alles unverändert.

## Reproduktion

Noch nicht gemessen. Vergleich nötig: derselbe Seed und Tag solo, im lokalen Koop mit zwei Controllern ohne Mod und online zu zweit.
Zu vergleichen sind Gegnerzahl je Welle, Leben und Schaden der Gegner, Titanen ab Tag 5 und Belohnungen.

## Belege

- [Belegt, Code] Die Mod hat keine eigene Skalierung nach Spielerzahl. Kein Code ändert Gegnerzahl, Leben, Spawns oder Schaden je
  Spieler.
- [Belegt, Code] Die Schwierigkeit bucht nur der Host. `DDDifficultyModifierSubsystem` und `DayModifierRule` bleiben beim Client aus
  ([client-ladeende](client-ladeende.md), Positivliste in `src/Game/PatchPolicy.h`).
- [Belegt, Code] Der native Koop-Modus bleibt aus, `SetCoopEnabled(true)` läuft nie (`src/Game/README.md`, Abschnitt „Remote-Spieler
  als P2“). Eine Skalierung, die das Spiel an dieses Flag knüpft, greift also nicht.
- [Belegt, Code] Der Host trägt den Client in `ULocalCoopSubsystem::ActivePlayers` ein. Danach liefert `GetActivePlayerCount()` beim
  Host 2 (`RemoteP2Patches.cpp`).

## Hypothesen

- [Vermutung] Das Spiel skaliert im lokalen Koop über `GetActivePlayerCount` oder `IsCoopEnabled`. Prüfidee: Aufrufer beider Funktionen
  in der Exe suchen, Blueprints im SDK nach Verwendung in Schwierigkeit, Spawnern und `DayModifierRule` durchsuchen.
- [Vermutung] Hängt die Skalierung an `GetActivePlayerCount`, wirkt sie online schon heute beim Host. Prüfidee: Gegnerzahl und Leben
  online zu zweit mit solo bei gleichem Seed vergleichen.
- [Vermutung] Hängt sie an `bCoopEnabled`, fehlt sie online. Prüfidee: nur die Skalierung freischalten, ohne den Koop-Modus einzuschalten,
  der Lager und Airdrop-Auswahl hängen lässt.

## Nächster Schritt

Native Skalierung im Spiel finden: Aufrufer von `GetActivePlayerCount` und `IsCoopEnabled` sowie die Felder von
`DDDifficultyModifierSubsystem` nach Spielerzahl auswerten. Danach festlegen, was online fehlt.

## Abnahme

Siehe Zeile `coop-schwierigkeit` in `TODO.md`.
