# lager-hp-abweichung: Desync-Melder meldet „ABWEICHUNG HP“ während der Lager-Bearbeitung

## Reproduktion

Gemeldet im Live-Test vom 28.11.2026 abends (zwei PCs, Dev-Build, Mod-Version 24), Nebenbefund von
[`lager-rezepte-client`](lager-rezepte-client.md#nebenbefund-abweichung-hp):

- Der Desync-Melder des Clients meldete ab 17:50:40 „ABWEICHUNG HP“, meist bei offener Lager-Bearbeitung und noch bis zum nächsten
  übernommenen Edit (zuletzt 18:08:48, der übernommene Edit kam 18:09:07).
- Der Host meldete dreimal `Desync: HP host=… client=…`. Alle drei Meldungen fielen in Bearbeitungen mit der Minigun, die der Host damals
  ablehnte (`lager-rezepte-client`, behoben in Mod-Version 25).
- Der Melder vergleicht je Spieler HP und MaxHP aus `HealthAttributeSet` (`DesyncAdapter.cpp`) als Prüfsumme, die Logs nennen nur diese.
  Welcher Spieler und welcher Wert abweicht, ist darum nicht bekannt.

Auf einem PC mit zwei Instanzen am 28.11.2026 nicht nachgestellt:

- Lager-Edit mit allen 20 Rezepten und 9 Ablegen-Aufwertungen, Bearbeitungen über 70 s offen: keine HP-Meldung. HP und MaxHP beider
  Spieler auf beiden Seiten gleich (100/100, mit Godmode).
- Ohne Godmode, Minigun gefertigt, Bearbeitung 70 s offen: keine HP-Meldung, 100/100 auf beiden Seiten.
- Hantel (`ItemData_Dumbell`, Legendär) in der Bearbeitung mit `!shop place` in den Rucksack: keine HP-Meldung.

## Belege

- [Belegt, Live-Log] Vor der ersten Meldung legte der Client die Minigun (16 s vorher) und eine Hantel (8 s vorher) lokal in den
  Rucksack. Frühere lange Bearbeitungen mit bis zu vier Aufwertungen ohne Rezept (17:21, 17:29) meldeten nichts.
- [Belegt, Log] Während der Bearbeitung verwirft der Client `CharacterEffectManager.RefreshAllItemsEffects` und
  `RemoveItemFromBackpack`. Wirkungen von Items legt er dort also nicht an; `ApplyAddToBackpackEffect` merkt er nur vor.

## Vermutung

Ein Item mit Wirkung auf HP oder MaxHP, das der Client während der Bearbeitung ablegt oder herausnimmt, ändert die Werte auf einer Seite,
etwa über eine Wirkung, die der Host schon auslöst oder die beim Client fehlt. Im Test hatten beide Figuren volle HP, und die Minigun passte
nicht in den Start-Rucksack; darum weder belegt noch widerlegt. Verwandt: [`opt-haende-vorschau-items`](../../TODO.md#probleme) (Hantel
senkt die Hände einer Waffe, Wirkungen in der Bearbeitung).

## Testweg

Ohne Godmode, beide Figuren vorher verletzen (Gegner, Mission ein paar Minuten laufen lassen). Items mit `!give` beim Host, nach `!finish`
im Lager beim Client mit `!shop place` und `!shop take` Items mit HP-Wirkung in den Rucksack legen und herausnehmen, 60 s halten. HP und
MaxHP je Spieler auf beiden Seiten lesen (`HealthAttributeSet` am PlayerState, `+0x380`; HP `+0xAC`, MaxHP `+0x3C`), dann bestätigen und
erneut lesen. Für die Minigun vorher einen größeren Rucksack anlegen.
