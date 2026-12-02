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
- [Belegt, Disassembly] Die Leser je Spieler der Übersicht (`0x58ED2F0`, `0x58ED230`) suchen nur in `+0x1E8`, ohne Koop-Sperre.
- [Belegt, Disassembly] Buchungsstellen (Typen laut `EGameStatType`):
  - `0x58FA950` (Kill): Index über `0x58F2170` aus Verursacher oder Ziel, sonst über das Item (`0x5B102E0`). Ohne Zuordnung
    reihum über die Spielerzahl (`+0x2EC`), die nur mit `bCoopEnabled` größer als 1 ist (zweite Sperre bei `0x58FAB21`), sonst
    Spieler 0. Dann Kills (2) je Spieler hinter der Sperre bei `0x58FABC0`, dann Schaden (3) über `IncrementGameStat`.
  - `StopTracking` (`0x5909010`) bucht Gefahr (0), Dauer (1), DPS (4), Schaden je Treffer (10) und Nachtsekunden (8) nur gesamt
    (Index -1).
  - DPS (4) je Spieler in `0x58D9FF0` und Leben (7) in `0x58DA410` (Index über `0x58F20E0`) rufen direkt `0x58F4520`.
  - Items (6) in `0x59B1F50` über `IncrementGameStatForCurrentDay` (`0x58F4490`). Level-ups (5) kommen vermutlich aus Blueprints
    über die Exec-Thunks (`0x56C1B40`, `0x56C1CA0`), Index unbekannt.

## Hypothesen

- [Vermutung] Beim Host liefert `0x58F20E0` für die Figur des Clients den Index 1, weil die Mod dessen Controller als Schlüssel 1
  in `ActivePlayers` einträgt. Prüfidee: Sperre beim Host öffnen, `round_stats.py` zeigt Werte unter Spieler 0 und 1.
- [Vermutung] Öffnet die Mod nur diese drei Sperren und nicht den Koop-Modus, bucht der Host je Spieler und beide Übersichten
  zeigen die native Ansicht für zwei Spieler. Lager und Airdrop bleiben unberührt. Prüfidee: ein PC, zwei Instanzen, Tagesende
  und Niederlage.

## Nächster Schritt

Messung vor jedem Patch, ein PC, zwei Instanzen: Beim Host in der Mission mit verbundenem Client `ULocalCoopSubsystem+0x180`
auf 1 setzen, beide Figuren kämpfen lassen (Mensch), dann `tools/spike/round_stats.py`. Zu klären: Bucht die Figur des Clients
unter Index 1, welche Typen kommen je Spieler an (auch Level-ups), schaltet die Übersicht des Hosts auf zwei Spalten, und wartet
„Fortsetzen“ am Tagesende dann auf P2.

Erst danach der Patch in `src/Game/RoundStatsPatches.cpp`: Höhlen an `0x58F4553` und `0x58FABC0` (Buchen, nur Host mit
verbundenem Client) und an `0x5AE376F` (Ansicht, ganze Bedingung ersetzen, weil der Client nur einen Eintrag in `ActivePlayers`
hat). Die Ansicht nur erzwingen, wenn der übernommene Stand Werte mit `Player >= 0` hat, sonst zeigt sie zwei Spalten mit Nullen.
Solo bleibt unverändert.

## Grenzen

- Das Spiel kennt nur die Spieler 0 und 1. Bei drei oder vier Spielern bucht und zeigt es nur Host und ersten Client.
