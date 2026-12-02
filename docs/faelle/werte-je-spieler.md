# werte-je-spieler: Rundenübersicht zeigt bei allen Spielern dieselben Werte

## Reproduktion

Gemeldet am 02.12.2026 mit Bild: Ergebnisbildschirm der Niederlage bei Host und Client, beide mit 125 Kills, 6.777 Schaden,
29 DPS, 2 Level-ups. Das ist der Gesamtwert des Teams. Nachstellen: Mission zu zweit spielen, Niederlage oder `!finish`, beide
Übersichten vergleichen.

## Belege

- [Belegt, Code] Der Client übernimmt mit `0x402` den ganzen Stand des Hosts, gesamt und je Spieler (`opt-ergebnis-werte`,
  `src/Game/RoundStatsPolicy.h`). Gleiche Zahlen bei beiden sind daher gewollt, solange die Übersicht nur Gesamtwerte zeigt.
- [Belegt, Disassembly 26786272] Der Teil je Spieler von `IncrementGameStat` (`0x58F4520`) bricht bei `PlayerIndex < 0` ab und
  bucht nur, wenn `ULocalCoopSubsystem` fehlt oder `bCoopEnabled` (`+0x180`) gesetzt ist (`cmp byte ptr [rax+180h],0; je` bei
  `0x58F4553`). Dieselbe Sperre steht ein zweites Mal inline bei `0x58FABC0` (Funktion `0x58FA950`, ohne direkte Aufrufer,
  bucht Typ 2 je Spieler und danach Typ 3 über `IncrementGameStat`).
- [Belegt, Code] Die Mod lässt den Koop-Modus aus (`src/Game/README.md`, „Koop-Modus bleibt aus“): Mit ihm warten Lager und
  Airdrop-Auswahl auf P2. Darum bleiben die Werte je Spieler beim Host leer. Das deckt sich mit `opt-ergebnis-werte`, dort führte
  auch der Host nie Werte je Spieler.
- [Belegt, Disassembly] `URoundEndPanel::GenerateStats` schaltet auf die Ansicht je Spieler (Schleife über Spieler 0 und 1,
  Spielerfarbe über `0x58F1C70`, Felder `+0x3B0` und `+0x3B8`), wenn `bCoopEnabled` gesetzt ist und `0x58EC4A0`
  (Vermutung: `GetActivePlayerCount`) mehr als 1 liefert (`0x5AE376F` bis `0x5AE3785`, Ergebnis in `[rsp+42h]`).
- [Belegt, Disassembly] Den Spielerindex einer Figur liefert `0x58F20E0`: zuerst eine virtuelle Methode (`+0x330`) eines
  Interfaces, sonst die Suche unter den Spielern 0 und 1. Das Spiel kennt also höchstens zwei Indizes.

## Hypothesen

- [Vermutung] Beim Host liefert `0x58F20E0` für die Figur des Clients den Index 1, weil die Mod dessen Controller als Schlüssel 1
  in `ActivePlayers` einträgt. Prüfidee: Sperre beim Host öffnen, `round_stats.py` zeigt Werte unter Spieler 0 und 1.
- [Vermutung] Öffnet die Mod nur diese drei Sperren und nicht den Koop-Modus, bucht der Host je Spieler und beide Übersichten
  zeigen die native Ansicht für zwei Spieler. Lager und Airdrop bleiben unberührt. Prüfidee: ein PC, zwei Instanzen, Tagesende
  und Niederlage.

## Nächster Schritt

Patch in `src/Game/RoundStatsPatches.cpp`: drei Höhlen an `0x58F4553`, `0x58FABC0` und `0x5AE376F`. Buchen nur beim Host mit
verbundenem Client, Ansicht bei Host und Client im Online-Spiel. Solo bleibt unverändert. Danach Messung auf einem PC.

## Grenzen

- Das Spiel kennt nur die Spieler 0 und 1. Bei drei oder vier Spielern bucht und zeigt es nur Host und ersten Client.
