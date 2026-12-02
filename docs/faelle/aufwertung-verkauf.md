# aufwertung-verkauf: Verkauft der Client eine eben aufgewertete Ausgabe, verwirft er die ganze Bearbeitung am Halt

## Reproduktion

1. Coop, Client am Halt mit Händler oder Lager, Bearbeitung offen.
2. Zwei gleiche Items aufeinanderlegen (Aufwertung), die Ausgabe sofort verkaufen.
3. Bestätigen: Bis Mod-Version 31 meldet der Client „Edit … ungültig (Aufwertung: Ausgabe verkauft), Bearbeitung zurückgenommen“.
4. Alle Züge der Bearbeitung sind weg: Verkäufe, Aufwertungen, neue Rucksackfelder.

Dasselbe galt für ein gekauftes Item („Kauf: Item kaputt oder verkauft“) und eine Kopie („Kopie: Item verkauft“), die im selben Edit verkauft wurden.
Ein Rezept der Werkbank ist eine Aufwertung und lief durch dieselbe Prüfung.

## Belege

- [Belegt] Live-Test 02.12.2026, Mod-Version 30, Client-Log: Aufwertung 1 zu `ItemData_Pistol` `Rarity_1_Uncommon` um 18:50:54.360.
- [Belegt] 0,6 s später `Verkauf beim Client lokal: ItemData_Pistol`, danach Aufwertung 2 (`ItemData_SMG` `Rarity_2_Rare`) und 3 (Pistole).
- [Belegt] 18:51:17 `Edit mit 26 Items, 3 Aufwertungen, 0 Käufen und 0 Kopien ungültig (Aufwertung: Ausgabe verkauft)`.
- [Belegt] Danach `Felder neu angezeigt, 30 statt 40` und `Ausgangsstand wiederhergestellt (Edit ungültig), vollständig=true`.
- [Belegt] Ursache im Code: `Malformed` in `src/Game/InventoryEditPlan.h` lehnte jede verkaufte Ausgabe, jeden verkauften Kauf und jede verkaufte Kopie ab.
- [Belegt] Der Host hätte den Verkauf auch nicht gebucht: `ApplyClientEdit` nahm Verkäufe nur aus den Items des Ausgangsbilds.
- [Belegt] Das Format trug den Verkauf schon: Die Ausgabe steht als Item mit `RemoveContext` 2 im Edit.

- [Belegt] Nachgestellt am 02.12.2026, ein PC mit zwei Instanzen, Mod-Version 32, Lager nach `!finish`:
  - Der Client wertete zwei gewöhnliche Pistolen auf (`!shop upgrade`), verkaufte die Ausgabe (`!shop sell 0`, lokal 18) und bestätigte.
  - Host: `Verkauf des im Edit … entstandenen Items 0xff00 geschätzt für 12`, `Aufwertung 1 geprüft (Ablegen)`.
  - Host: `entstandenes Item 0xff00 (ItemData_Pistol) wird verkauft für 18, geschätzt 12`.
  - Host: `gebucht, 1 von 1 verkauft …, Schrott 0 zu 18` und `übernommen …, vollständig=true`.
  - Client: `Host hat Edit … übernommen`, danach eine gewöhnliche Pistole wie beim Host, `Schrott: Stand 18 an den Client`.
- [Belegt] Die Schätzung (`GetBaseSellPrice`, 12) lag unter dem Preis der Instanz (`GetDynamicSellPrice`, 18); sie lehnt also eher zu streng ab.

## Hypothesen

- [Widerlegt] Der Client meldet den Verkauf nicht: `FinalState` liest den Kontext aus `Session.RemoveContext`, die Ablehnung nennt ihn.

## Nächster Schritt

Behoben auf `task/aufwertung-verkauf` (Mod-Version 32):
- Der Edit erlaubt den Verkauf.
- Der Host schätzt den Erlös vor jeder Änderung.
- Nach dem Anlegen liest er den Preis der Instanz, entfernt sie mit `SoldForScrap` und bucht einmal.

Auf einem PC nachgestellt (siehe Belege). Offen: Live zu zweit bestätigen; Kauf und Kopie mit sofortigem Verkauf sind nur in den Tests geprüft.

## Abnahme

Der Client wertet am Halt auf, verkauft die Ausgabe und bestätigt; der Host übernimmt vollständig und bucht den Erlös einmal.
Dasselbe für ein gekauftes Item, das sofort verkauft wird.
