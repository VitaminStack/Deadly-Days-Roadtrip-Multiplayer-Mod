# airdrop-rucksack-absturz: Client stürzt ab, als er in der Airdrop-Auswahl einen gewählten Rucksack an den eigenen Rucksack legt

## Reproduktion

- Live-Test 02.12.2026 abends, zwei PCs, Mod-Version 32, Build 26786272, Client. Sitzung 50 mit drei Belohnungen, gewählt
  `ItemData_Backpack_1Slot_1x1`, angelegt als ein neues Feld; 0,26 s danach `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x80`.
- Ohne Eingaben auf einem PC: `!shop reserve <ItemData> <x> <y>` beim Client in einer Airdrop-Bearbeitung hängt die Anzeige eines
  Rucksack-Items in die Reserve und legt danach ein Feld an wie das Ablegen eines Rucksacks (siehe PR).

## Belege

- [Belegt] Aufrufkette (DDCoop-Offsets mit der PDB des Dev-Builds aufgelöst, Zeitstempel des Moduls im Dump gleich):
  `InventoryEdit` legt `Server_CreateSlotsFromBagItem` lokal an, `NotifySlots` ruft `OnRep_Slots`, das Panel ruft `SetupInventory`,
  `SetupInventoryHook` danach `RestoreBackpackVisuals`, dort `SnapRepresentationToTile` (`0x5A9AB50`).
- [Belegt] Disassembly `0x5A9ACE0` bis `0x5A9AD80`: Der Snap nimmt `Widget.Slot` der Anzeige, prüft per IsA auf `CanvasPanelSlot`
  und gibt bei Fehlschlag null an `CanvasPanelSlot::SetPosition` (`0x3F59380`), das `[rcx+0x80]` liest. Im Dump `rcx = 0`.
- [Belegt] Im Dump ist `Widget.Slot` der Anzeige nicht null: Der Slot hat eine andere Klasse, die Anzeige hing also nicht im
  Rucksack-Canvas.
- [Belegt] Das ausgerichtete Item (Platz 0 der Itemliste) hat `IsInBackpack = 1` und `IsInStash = 1`, ist weder Belohnung noch Müll.
  Das Panel hat die Reserve als `ReserveContainer` (`UVerticalBox`, `+0x440`); deren Slots sind keine Canvas-Slots.
- [Belegt] Zwei frühere Rucksäcke im selben Log (20:16:53 und 20:18:18, gleiche Abfolge) liefen ohne Absturz. Vor dem Absturz setzte
  das Panel beim Öffnen der Auswahl `UpdateIsInStash` an `ItemData_BalloonPump`, nach den beiden Ausrichtungen beim Öffnen.

## Hypothesen

- [Vermutung] Das Item ist die zweimal aufgewertete Ballonpumpe; das Panel legte ihre Anzeige beim Öffnen in die Reserve, ohne
  `IsInBackpack` zu löschen. Prüfidee: Logzeile „nicht ausgerichtet“ der Mod nennt künftig Item, Elternwidget und beide Flags.

## Nächster Schritt

Fix im PR: Die Mod richtet nur Anzeigen aus, deren Slot im Rucksack-Container hängt. Bestätigung zu zweit mit echtem Ablegen eines
Rucksacks in der Airdrop-Auswahl beim Client.

## Abnahme

Der Client legt in der Airdrop-Auswahl einen gewählten Rucksack an den eigenen Rucksack ohne Absturz; nachgestellt auf einem PC
mit zwei Instanzen.
