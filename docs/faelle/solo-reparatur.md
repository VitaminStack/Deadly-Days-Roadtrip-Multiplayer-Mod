# solo-reparatur: Mit Mod lassen sich im Einzelspieler keine Items reparieren

## Reproduktion

Solo mit Mod (Rolle allein, ohne Lobby), ModVersion 27, Build `26786272`: in einer Mission ein Item im Rucksack ziehen, danach im Lager ein kaputtes Item reparieren.
Das Item bleibt kaputt, der Schrott wird nicht abgezogen.

## Belege

- [Belegt] Solo-Log des Nutzers vom 29.11.2026, durchgehend `Rolle=allein`, `Verbindungen=0`.
- [Belegt] 13:18:15 im selben Log: `Inventar lokal: Bearbeitung beginnt, 9 Items …` und `Station: Zug im Rucksack beim Client, Inventar wird lokal bearbeitet, bis das Panel schließt (1 Panels)`.
  Ein `Station: Bearbeitung beendet` folgt nie.
- [Belegt] Ab 13:52:49 kommt elfmal `Reparatur beim Client außerhalb einer Bearbeitung verworfen`, jeweils ohne `Lager:`- oder `Station:`-Zeile davor.
- [Belegt] Code auf main (e6b3411): `FilterRewardEvent` (`src/Game/RewardPatches.cpp`), aufgerufen aus `ProcessEventHook` (`src/Game/WidgetPatches.cpp`), prüft nur `CurrentRole() == NetRole::Host`.
  Jede andere Rolle, auch allein, nimmt den Weg des Clients: `NotePanelState`, `BeginPanelEdit` bei `RepairItem`, `BeginMoveEdit` bei Zügen, Verwerfen von `RepairItem` außerhalb einer Bearbeitung und `RouteClientRpc`.
- [Belegt] Ablauf: `BeginMoveEdit` beginnt solo eine Stations-Bearbeitung.
  `Rewards::Tick` setzt außerhalb der Rolle Client nur `Station` zurück, die Sitzung in `InventoryEdit` bleibt auf `Editing`.
  Danach überspringt `FilterRewardEvent` bei `RepairItem` den Beginn einer Bearbeitung (`ClientEditing()` ist wahr), `ClientEditingInventory` ist falsch, und die Reparatur wird verworfen.

## Hypothesen

- [Vermutung] `ClientEditingInventory` war falsch, weil das Inventar-Objekt mit dem Weltwechsel um 13:23 ein anderes wurde. Für den Fix ist das egal, der Weg dorthin entfällt solo.
- [Widerlegt] `RouteClientRpc` greift solo: `InventoryEdit.cpp` prüft dort selbst `CurrentRole() != NetRole::Client`.
- [Widerlegt] Verkauf, Aufwertung, Kauf und Kopie sind solo betroffen: `SoldHook`, `UpgradeHook`, `TryBuyHook` und `FinalizeCopyHook` prüfen `== NetRole::Client` beziehungsweise `!= NetRole::Client`.

## Geprüfte Stellen

Gesucht wurde nach `NetRole::Host`, `NetRole::Client`, `NetRole::Standalone`, `IsHost` und `IsClient` in `src/Game`, `src/Sync` und `src/Mod`.
Solo falsch war nur `FilterRewardEvent`; dazu prüft `BeginPanelEdit` jetzt selbst auf die Rolle Client.

- `RewardPatches.cpp`: `ConfirmHook`, `ClientConfirm`, `HoldRoundEndConfirm` (allein ausgenommen), `SoldHook`, `UpgradeHook`, `TryBuyHook`, `FinalizeCopyHook`, `RestoreBackpackVisuals`, `Tick`, `ShowForClient`, `ClientReadyState`, `FinishClientIfAllReady`, `ClientRoundEnd`, `SetHostRoundEndStatus`, `ApplyRarities`, `ApplyScrap`, `TickRejoin`: richtig.
- Weitere Filter in `ProcessEventHook`: `PrepareItemAbilities` (Client ausgenommen), `PrepareRemoteAbilityState` (nur Host), `PrepareRemoteDash` (nur Host oder Client), `FilterRemotePoiOverlap` (nur fremde Figuren), `FilterLootSoundEvent` (nur Client): richtig.
- `MapPatches.cpp` `TickMap`: `SetRoundEnd` bekommt allein 0, solo gibt es kein Rundenende der Mod.
- Policies in `PatchPolicy.h` und `PowerUpPolicy.h` mit `!= NetRole::Client` (Item- und Schrottvergabe, Power-ups): allein wie Host, also nativ richtig.
- `InventoryPatches`, `HealthBarPatches`, `EnemyTelegraphPatches`, `ExpPatches`, `MovementPatches`, `PowerUpPatches`, `WeaponSoundPatches`, `ItemAbilityPatches`, `ClientPatches`, `RoundStatsPatches`, `RouteMapPatches`, `TravelPatches`: Client-Wege prüfen `== NetRole::Client`.
- `src/Sync`: `TickReward`, `TickRoute`, `TickMap`, `TickCharacter`, `TickPause` enden ohne Transport oder Peer ohne Client-Weg. `AbortClientEdit` wirkt nur mit offenem Edit.

## Nächster Schritt

Spieltest solo auf diesem PC: Rolle allein über den Testkanal (`state` meldet `standalone`), Zug im Rucksack in der Mission, dann `!give … broken`, `!shop repair`, `!shop upgrade` und ein Verkauf.
Im Log darf bei Rolle allein kein `beim Client`, `des Clients`, `Inventar lokal` oder `Station:` stehen.
Danach Gegentest zu zweit auf einem PC (Reparatur und Verkauf im Lager beim Client wie `lager-handel-client`).

## Abnahme

Solo laufen Reparatur, Verkauf und Aufwertung wie ohne Mod, im Log steht bei Rolle allein kein Client-Weg, und der Coop läuft unverändert.
