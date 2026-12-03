# airdrop-rucksack-absturz: Client stürzt ab, als er in der Airdrop-Auswahl einen gewählten Rucksack an den eigenen Rucksack legt

## Reproduktion

- Live-Test 02.12.2026 abends, zwei PCs, Mod-Version 32, Build 26786272, Client. Sitzung 50 mit drei Belohnungen, gewählt
  `ItemData_Backpack_1Slot_1x1`, angelegt als ein neues Feld; 0,26 s danach `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x80`.
- Der natürliche Auslöser ist nicht nachgestellt. Nachgestellt ist der Zustand mit dem Testschalter `DDCOOP_TEST_SNAP_RESERVE=1`
  (Anzeige eines Rucksack-Items nach `SetupInventory` in der Reserve), ein PC, zwei Instanzen, `DD_OpenAirdrop 1` beim Host.
- [Belegt] Mit Schutz: Logzeile „ItemData_Pistol nicht ausgerichtet, Anzeige hängt in ReserveContainer (VerticalBox)“, Client läuft weiter.
  Ohne Schutz (lokal abgeschaltet): Client stürzt ab, `EXCEPTION_ACCESS_VIOLATION` bei `0x80`, Stack `+3F5938D` ← `+5A9AD85` ← `+571CFE8`
  wie im Live-Test.

## Belege

- [Belegt] Aufrufkette (DDCoop-Offsets mit der PDB des Dev-Builds aufgelöst, Zeitstempel des Moduls im Dump gleich):
  `InventoryEdit` legt `Server_CreateSlotsFromBagItem` lokal an, `NotifySlots` ruft `OnRep_Slots`, das Panel ruft `SetupInventory`,
  `SetupInventoryHook` danach `RestoreBackpackVisuals`, dort `SnapRepresentationToTile` (`0x5A9AB50`).
- [Belegt] Disassembly `0x5A9ACE0` bis `0x5A9AD80`: Der Snap nimmt `Widget.Slot` der Anzeige, prüft per IsA auf `CanvasPanelSlot`
  und gibt bei Fehlschlag null an `CanvasPanelSlot::SetPosition` (`0x3F59380`), das `[rcx+0x80]` liest. Im Dump `rcx = 0`.
- [Belegt] Im Dump ist `Widget.Slot` der Anzeige nicht null: Der Slot hat eine andere Klasse, die Anzeige hing nicht im Rucksack-Canvas.
  In welchem Container sie hing, zeigt der Dump nicht.
- [Belegt] Das ausgerichtete Item (Platz 0 der Itemliste, Pivot (-1, 1), Drehung 2) ist nach Zählung der Items die Epic-Ballonpumpe aus
  der Doppel-Aufwertung in Sitzung 49 (Ausgabe auf dem Platz der Eingabe Quelle 38). Beim Öffnen von Sitzung 50 setzte das Panel an ihr
  `UpdateIsInStash`, nach den beiden Ausrichtungen beim Öffnen; sonst kommt `UpdateIsInStash` im Log nie im Öffnen vor.
- [Belegt] Zwei frühere Rucksäcke im selben Log (20:16:53 und 20:18:18, gleiche Abfolge) liefen ohne Absturz.

## Hypothesen

- [Widerlegt] `IsInStash` allein legt die Anzeige in die Reserve: Alle drei im Dump erfassten Items haben dieselben Flags; auf einem PC
  hängte `SetupInventory` die Pistole nach `UpdateIsInStash(true)` und neuem Feld wieder in den Rucksack-Canvas.
- [Widerlegt] Eine vorher in die Reserve gehängte Anzeige bleibt dort: `SetupInventory` hängt Rucksack-Items stets zurück, auch mit
  `IsInStash`.
- [Vermutung] Die frisch aufgewertete Ausgabe hatte nach dem Öffnen einen Zustand, in dem `SetupInventory` ihre Anzeige nicht in den
  Canvas legt (Belegung der Felder, Platz im Panel). Prüfidee: die Logzeile „nicht ausgerichtet“ der Mod nennt künftig Item, Container
  und beide Flags; nachstellen mit Doppel-Aufwertung in einer Auswahl, danach in der nächsten Auswahl einen Rucksack anlegen.

## Nächster Schritt

Fix im PR, auf Bestätigungstest gesetzt. Bestätigung zu zweit mit echtem Ablegen eines
Rucksacks in der Airdrop-Auswahl beim Client, am besten nach einer Doppel-Aufwertung in der Auswahl davor.

## Abnahme

Der Client legt in der Airdrop-Auswahl einen gewählten Rucksack an den eigenen Rucksack ohne Absturz; der Zustand ist auf einem PC
mit zwei Instanzen nachgestellt.
