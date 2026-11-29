# opt-haende-vorschau-items: Hantel, Hand des Blutes und Plasmahand senken die Hände einer Waffe beim Client nicht wie beim Host

## Reproduktion

- Live-Test 28.11.2026, zwei PCs, ModVersion 24: Im Lager des Clients lagen Minigun (3 Hände), Hantel und Roboterarm nebeneinander, alle gold markiert.
  Die Minigun zeigte im Rucksack 2 Hände (●●), laut Tester verbrauchte sie 3.
- Ein PC, zwei Instanzen (`Start-Session.ps1 -Mod -Tunnel Lobby -Godmode`, Profil MGP_Forest): `!give`, beim Host `!shop place` und
  `DD_CheatAddExperience` (Levelaufstieg frischt die Wirkungen auf), Client-Bearbeitung über `DD_OpenAirdrop 1`, `!shop place <Item> <x> <y>`,
  `!shop choose 0`, `!shop confirm 0` auf beiden Seiten, Messung mit `!shop hands` auf beiden Seiten.

## Belege

- [Belegt, SDK 26786272] Hantel und Hand des Blutes tragen `BP_Effect_ReduceWeaponRequiredHands_C` (`ItemEffectReduceRequiredHands`, Wirkung
  mit Feldauswahl), die Plasmahand `BP_Effect_BuffOtherItems_IgnoreHandRequirements_C` (Buff an anderen Items). Beide mit Bereich
  `AllActivePlayerBackpacks`. Der Abzug landet im Welt-Subsystem `HandReductionTileSubsystem` (je Inventar und Feld), der Buff in
  `UInventoryItemInstance.ItemBuffs`. Beides ist nicht repliziert. `GetHandsRequiredForItem` liest beides; `BP_Effect_Occupy_Hands_Reducable`
  setzt damit beim Host die belegten Hände.
- [Belegt, Messung ein PC] Host nativ: Hantel auf (1,1)/(2,2) gibt nach dem Auffrischen Abzug 1 auf (1,0) und (0,1). Plasmahand senkt die
  Schrotflinte (2 Hände) auf 0 (ohne Buff 2), belegt 0. Hand des Blutes auf (1,0)/(1,1) und auf (0,0)/(0,1): kein Abzug sichtbar.
- [Belegt, Messung ein PC] Client in der Bearbeitung und nach dem Übernehmen: Subsystem ohne Abzug, Waffen ohne Buff, `GetHandsRequiredForItem`
  ungesenkt (Schrotflinte 2, wo der Host 0 rechnet). Der Host bucht für das Client-Inventar Abzug (1,0)=1, (0,1)=1 und belegte Hände 3; dieser
  Wert kommt über die Replikation beim Client an.
- [Belegt, Messung ein PC] Die Auswahl des Hosts repliziert: `CharacterEffectManager.EffectedSpecifications` (+0xC0) beim Client enthält je
  Wirkung Quelle, Vorlage, `GenericData` (`1Absolute`), betroffenes Item, Zielinventar und Felder, etwa Hantel → Felder (0,1), (1,0).
  Wirkungsinstanzen gibt es beim Client nicht.
- [Belegt, Messung ein PC] Die Plasmahand des Hosts senkte auch die Pistole im Rucksack des Clients (Bereich aller Rucksäcke).
- [Belegt, Live-Log Host] Der Host lehnte den Edit mit der Minigun ab (ModVersion 24, behoben in #329). "Verbrauchte 3" war die Vorschau
  des Clients, nicht die Buchung des Hosts.

## Hypothesen

- [Vermutung] Ursache: Itemwirkungen laufen nur beim Host (`CharacterEffectManager`), ihre Nebenwirkungen auf die Hände (Abzug je Feld,
  Buff) entstehen darum beim Client nie. Prüfung: Spiegel aus den replizierten Specs, danach gleiche Werte auf beiden Seiten.
- [Vermutung] Die Live-Sprünge der Vorschau um +2 nach dem Fertigen der Minigun passen zu einer Minigun mit 3 Händen nur, wenn ein Abzug
  wirkte. Prüfung: ungesenkte Hände der Minigun lesen.

## Nächster Schritt

Spike: Drehung für `!shop place`, ungesenkte Hände auch außerhalb des Rucksacks, Selektorfelder je Item; Plasmahand nur beim Client und nur
beim Host messen; Zwei-Hand-Waffe auf ein gesenktes Feld. Dann der Spiegel beim Client.

## Abnahme

`GetHandsRequiredForItem` beim Client folgt in Bearbeitung, Panel und Run dem Host, für Hantel, Hand des Blutes und Plasmahand, ein PC mit zwei Instanzen.
