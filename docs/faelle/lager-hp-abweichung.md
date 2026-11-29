# lager-hp-abweichung: Desync-Melder meldet „ABWEICHUNG HP“ während der Lager-Bearbeitung

## Reproduktion

Gemeldet im Live-Test vom 28.11.2026 abends (zwei PCs, Dev-Build, Mod-Version 24), Nebenbefund von `lager-rezepte-client`.
Drei Abschnitte im Lager, Beginn laut Client-Log 17:50:40, 17:55:38 und 18:05:20, Ende jeweils mit dem Weltwechsel.

Auf einem PC mit zwei Instanzen am 28.11.2026 nicht nachgestellt (volle HP, Hantel und Minigun im Rucksack, keine Meldung).

## Belege

- [Belegt, beide Logs] Beide Seiten melden die Abweichung zur selben Zeit; die Uhr des Hosts geht rund 3 s vor. Host:
  `Desync: HP host=… client=…` um 17:50:43, 17:55:41 und 18:05:23, danach alle 30 s „ABWEICHUNG HP“. Der Client zeigt nur das Urteil
  des Hosts (`P->Alerts`, `DesyncSync.cpp`), HP ist kein zurückgehaltenes Feld. Beide Prozesse hatten also minutenlang stabile,
  verschiedene HP- oder MaxHP-Werte; ein Fehlalarm allein des Client-Melders ist das nicht.
- [Belegt, beide Logs] Die Abweichung endet nicht mit dem nächsten übernommenen Edit, sondern mit dem Weltwechsel (17:53:11, 17:57:05,
  18:08:54), der den Melder zurücksetzt. Nach der Ablehnung um 17:52:20 bleibt sie bis zur Reise.
- [Belegt, Log] Alle drei Abschnitte fallen in lange Bearbeitungen des Clients mit der Minigun, die der Host damals ablehnte
  (behoben in Mod-Version 25). Zwischen 17:57 und 18:03 liefen zwölf übernommene Edits ohne HP-Meldung.
- [Belegt, Log] Vor dem ersten Abschnitt legte der Client eine Hantel in den Rucksack (17:50:32), 0,3 s später war HP „offen“. Vor dem
  zweiten fertigte er lokal ein Pizzastück (17:55:15), HP „offen“ ab 17:55:29. Vor dem dritten nennt das Client-Log keinen Zug.
- [Belegt, Messung 29.11.] Wirkungen auf Health haben unter den geladenen Items `ItemData_PizzaSlice`, `ItemData_Pizza`,
  `ItemData_PizzaLauncher`, `ItemData_VampireBat` (`GE_IncreaseMaxHP_C`), `ItemData_RottenHeart` und `ItemData_Syringe`
  (`GE_MultiplyMaxHealth_C`), dazu Heilungen (Heil-Kit, Verband). Die Hantel nicht (`py tools/spike/health.py <pid> --items`).
- [Belegt, Log] Während der Bearbeitung verwirft der Client `CharacterEffectManager.RefreshAllItemsEffects` und
  `RemoveItemFromBackpack`; `ApplyAddToBackpackEffect` merkt er nur vor.

- [Belegt, Messung 29.11., ein PC, `26786272`] Nachgestellt: Host-Spieler (Id 257) und Client (Id 258) verletzt (70 und 55 HP),
  im Lager Faules Herz bei beiden in den Rucksack, Lager bestätigt. Beim Host danach je Spieler MaxHealth Basis 100, aktuell 200
  (`GE_MultiplyMaxHealth_C`). Beim Client hat der eigene Spieler 100/200, der Host-Spieler aber 100/**100**; der Client kennt für ihn
  keinen aktiven GameplayEffect (0 statt 5). 8 s später „ABWEICHUNG HP“ auf beiden Seiten. HP gleich.
- [Belegt, Messung] Nach der Reise in die nächste Mission bleibt es so (Host 100/200, Client sieht 100/100 für den Host-Spieler,
  Melder weiter „ABWEICHUNG HP“). Mit dem Lager hat es nichts zu tun, das Lager ist nur der Ort, an dem Rucksackwirkungen wechseln.
- [Belegt, Messung] Ablegen von Pizzastück und Faulem Herz während der offenen Bearbeitung ändert HP und MaxHP nicht, weder beim
  Client noch beim Host-Spieler; die Wirkung kommt erst mit dem Bestätigen.

## Vermutung

Für die fremde Figur repliziert der Host im Modus Mixed keine GameplayEffects. Beim OnRep von MaxHealth rechnet der Client den
aktuellen Wert aus dem replizierten Basiswert und seinem Aggregator ohne Modifikatoren neu und überschreibt die replizierten 200 mit
100. Prüfidee: im Hook `OnRepMaxHealthHook` (`HealthBarPatches.cpp`) den aktuellen Wert vor und nach dem Original loggen.

## Testweg

Ohne Godmode, beide Figuren mit `DD_DamagePlayerAtIndex` verletzen. Items mit `!give` beim Host, nach `!finish` im Lager mit
`!shop place` und `!shop take` legen und herausnehmen, einmal beim Client, einmal beim Host, je 15 s halten. Daneben
`py tools/spike/health.py <host-pid> <client-pid> --watch 600`. Dann Ablehnung, Übernahme und Reise.

## Nächster Schritt

Messung auf einem PC mit zwei Instanzen nach dem Testweg.
