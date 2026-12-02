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

- [Belegt, Spiel 02.12.2026, ein PC, Host und Client, Seed 20795, Godmode] Mit `bCoopEnabled` = 1 nur beim Host (von Hand im
  Speicher, Mission Tag 1) bucht der Host je Spieler. Die Figur des Clients bekommt Index 1. `round_stats.py` am Tagesende:
  gesamt 21 Kills, 1.050 Schaden, DPS 13. P0: 12 Kills, 600 Schaden, DPS 8, Leben 100. P1: 7 Kills, 350 Schaden, DPS 4, Leben 100.
  Die Differenz zur Summe sind die Kills vor dem Setzen. Der Client hatte über `0x402` dieselben Werte je Spieler („gleich“).
  Level-ups und Items kamen in dem Lauf nicht vor.
- [Belegt, Spiel] Die Übersicht des Hosts zeigt dann zwei Porträts. Getrennt nach Spieler sind nur DPS (8 | 4) und Leben, Kills und
  Schaden bleiben Summen. Die native Koop-Ansicht trennt Kills also nicht. Der Client zeigte die Ansicht für einen Spieler.
- [Belegt, Spiel] Mit dem Byte zeigt das Lager des Hosts nach „Fortsetzen“ zwei Inventare und „Bestätigen & Wechseln“. Nach dem
  Zurücksetzen auf 0 ging „Bestätigen“ normal weiter zur Routenkarte von Tag 2. Das Byte selbst zu setzen kommt also nicht in Frage.

## Hypothesen

- [Vermutung] Öffnet die Mod nur die Sperren an `0x58F4553` und `0x58FABC0` und nicht den Koop-Modus, bucht der Host je Spieler,
  ohne dass Lager und Airdrop sich ändern. Prüfidee: Patch, ein PC, Tagesende mit Lager.
- [Vermutung] Welche Zeilen `GenerateStats` je Spieler zeigt, legt das Panel selbst fest (nur DPS und Leben). Prüfidee:
  Disassembly von `GenerateStats` ab `0x5AE38E0`.

## Nächster Schritt

Der Nutzer entscheidet die Anzeige: native Koop-Ansicht (nur DPS und Leben getrennt) oder jeder sieht seine eigenen Kills, Schaden,
DPS und Leben in der Ansicht für einen Spieler. Danach der Patch in `src/Game/RoundStatsPatches.cpp`: Höhlen an `0x58F4553` und `0x58FABC0` (Buchen, nur Host mit
verbundenem Client) und an `0x5AE376F` (Ansicht, ganze Bedingung ersetzen, weil der Client nur einen Eintrag in `ActivePlayers`
hat). Die Ansicht nur erzwingen, wenn der übernommene Stand Werte mit `Player >= 0` hat, sonst zeigt sie zwei Spalten mit Nullen.
Solo bleibt unverändert.

## Grenzen

- Das Spiel kennt nur die Spieler 0 und 1. Bei drei oder vier Spielern bucht und zeigt es nur Host und ersten Client.
