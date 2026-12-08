# opt-waffen-hover: Beim Client hebt das Inventar beim Überfahren einer Waffe die Items nicht hervor, die auf sie wirken

Stand: im getesteten Fall nicht nachgestellt, Client hebt wie der Host hervor. Keine Codeänderung an der Mod.
Offen sind die Fälle unter [Offen](#offen); `spieltest-offen` bleibt.

## Reproduktion

Gemeldet im Ein-PC-Test vom 09.11.2026 (älterer Build), ohne Angabe von Ansicht und Items:
Run zu zweit, im Rucksack eine Waffe und ein Item, das auf sie wirkt. Inventar öffnen, Maus über die Waffe.
Host: die wirkenden Items leuchten, der Rest blendet aus. Client: nichts.

Nachgestellt am 08.12.2026, Build 26786272, ein PC: Run starten, ein Tag, Host gibt beiden Figuren per Spike
`!give`/`!equip` `ItemData_Magazines` (wirkt auf die Pistole) und `ItemData_Scope` (wirkt nicht auf die Pistole), `!finish`,
`run continue` ins Lager. Hover einmal per Testhilfe `!shop influence ItemData_Pistol` in beiden Fenstern, einmal mit
echter Maus im Client-Fenster (`Game-Input.ps1 Client move … -AllowRealInput`, ein Mausweg mit Zusage des Nutzers).

## Belege

- [Belegt] Hover der Waffe: Die Hover-Auffrischung der Item-Darstellung (`0x5AA9EC0`, prüft Hover-Flags, kein Ziehen,
  Item im Rucksack) ruft `InventoryPanel::SetHoveringPreviewForItem` (`0x5A90CF0`). Diese ruft `ShowSelectorPreviewForItem`
  (`0x5A99600`) und `ShowItemsThatInfluenceItem` (`0x5A99180`, `HideIrrelevant` = 1, `Additive` = 1).
  Die Liste kommt von `InventoryEffectHelperLibrary::GetItemsThatEffectItem(Item, Inventar)` (`0x596A2B0`).
  Ist die Liste leer, hebt das Panel nichts hervor (Disassemblierung).
- [Belegt] `GetItemsThatEffectItem` liest zwei Quellen: die Einträge `EffectedSpecifications` und `EffectedBackpackSpecifications`
  der `CharacterEffectManager` aller Figuren (Eintrag zählt, wenn `EffectedItem` das Item ist und `TargetInventoryComponent` leer oder
  das Inventar), dazu die eigenen Selektor-Wirkungen des Items (`0x5969CE0`).
- [Belegt] Die Gegenrichtung (`ShowSelectorPreviewForItem`, Hover über ein Unterstützungs-Item) rechnet lokal aus den Selektoren
  (`0x595C500`), ohne Manager-Einträge.
- [Belegt, Speicher beider Prozesse] Die Manager-Einträge sind beim Client vorhanden, nativ repliziert. Sie zeigen auf die
  Pistole und das Inventar des Clients selbst.
- [Belegt, Spike-Log beider Seiten gleich] `GetItemsThatEffectItem(ItemData_Pistol)` liefert 1 Item, `ItemData_Magazines`;
  für `ItemData_Scope` 0. `ShowItemsThatInfluenceItem` am Lager-Panel (`WI_BusScreen_C`) gibt 1 zurück.
  Das HUD-Inventar (`Inventory_C`) hatte im Lager keine Darstellung für die Pistole.
- [Belegt, Bildvergleich] Testhilfe: Host und Client zeigen die Magazine hervorgehoben (Funkeln, blaue Fläche).
  Der Client blendet das Zielfernrohr aus.
- [Belegt, Bild] Echte Maus im Client-Fenster: Tooltip der Pistole, links „Reserve-Magazine“ hervorgehoben, Zielfernrohr
  ausgeblendet. Der native Weg ab der Hover-Auffrischung läuft also beim Client durch.
- [Einschränkung] Die Testhilfe ruft `ShowItemsThatInfluenceItem` mit `Additive` = 0, der native Hover mit 1.
  Sie überspringt die Hover-Auffrischung davor; die belegt erst der echte Mausweg.
- [Einschränkung] Das Host-Fenster zeichnete im selben Lauf die Magazine nur als ein Feld und das Zielfernrohr gar nicht,
  obwohl die Inventardaten stimmten (#469). Ein sauberes Vergleichsbild des Hosts fehlt darum.
  Ein Fenster ohne Darstellung eines Items kann es auch nicht hervorheben; ob #469 und die Meldung zusammenhängen, ist offen.

## Hypothesen

- [Widerlegt] Beim Client sind die Manager-Einträge leer, weil nur der Host die Itemwirkungen ausführt.
  Die Einträge replizieren nativ, die Liste ist beim Client gleich.
- [Vermutung] Die Meldung kam aus einem Fall, den dieser Lauf nicht abdeckt: Items, die der Client selbst gelegt oder
  verschoben hat (lokale Lager-Bearbeitung vor der Bestätigung durch den Host, eigenes Aufheben), oder das Inventar in der Mission.
  Dort können die replizierten Einträge auf einen älteren Stand zeigen, bis der Host bestätigt.

## Offen

1. Hover in der Mission (HUD-Inventar `Inventory_C`), Waffe und Wirk-Item vom Client selbst aufgehoben.
2. Hover im Lager, nachdem der Client das Wirk-Item lokal verschoben hat, vor dem Bestätigen.
3. Vergleichsbild des Hosts mit richtig gezeichnetem Rucksack (nach #469).

Werkzeuge: `!shop influence [<ItemData>]` (Spike, Testhilfe ohne Maus), `Game-Input.ps1 <Rolle> move` (echter Mausweg,
nur mit Zusage), `tools/spike/hand_effects.py` (Manager-Einträge beider Seiten).

## Abnahme

Client sieht beim Überfahren dieselben Items hervorgehoben wie der Host, auf einem PC im Bildvergleich belegt.
