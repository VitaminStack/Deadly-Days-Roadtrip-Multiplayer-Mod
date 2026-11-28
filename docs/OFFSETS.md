# Offsets für Build 26786272

Der Quelltext (`src/`, Spike, `tools/spike`) nennt seit `spiel-update-26786272` (21.11.2026) RVAs von Steam-Build `26786272` (Patch 1.0.3),
Exe `DDSurvivors-Win64-Shipping.exe`; die Mod unterstützt nur diesen Build. **Die Abschnitte dieser Datei sind zu ihrem jeweiligen Stand
entstanden und nennen die RVAs des damaligen Builds** (`26495302`, davor `26187885`); sie sind nicht umgeschrieben. Umrechnung:
[Referenz-Build 26786272](archive/OFFSETS-ALTE-BUILDS.md#referenz-build-26786272-spiel-update-26786272). Feld-Offsets sind gleich geblieben, außer wo vermerkt.
Nach einem Spiel-Update müssen sie neu bestimmt werden, siehe [Spiel-Updates](../CONTRIBUTING.md#spiel-updates).
Sie sind hier zum Nachschlagen gesammelt, damit niemand sie erneut suchen muss. Wer neue findet, trägt sie hier ein.

RVAs sind relativ zur Image-Base `0x140000000`. Die Patchstellen stehen als Konstanten am Anfang der jeweiligen
[Spike-Datei](../research/spikes/a-connect/README.md#dateien), ihre Bedeutung in der [Patch-Tabelle](../research/spikes/a-connect/README.md#patches).
Die Spielfehler-Fixes nutzt auch die Mod, mit denselben Werten am Anfang von `src/Game/*Patches.cpp`, siehe [Patches der Mod](../src/Game/README.md#patches).

## Dumper-7 liest hinter das Image-Ende (`dumper7-image-ende`)

Stand 21.11.2026. Der Absturz des Dumpers auf `26669225` (siehe oben, bisher **[Vermutung]**) ist jetzt **belegt** und behoben.

- **Ursache:** `PlatformWindows::FindStringInRange` liest jede Bytefolge `48 8D` / `4C 8D` in `.text` als `lea`, rechnet das Ziel aus
  und prüft nur dessen **erstes** Byte (`IsAddressInProcessRange`, lesbare Sektion oder `IsBadReadPtr`). Danach vergleicht `wcsncmp` ab
  dort. In der Exe von `26669225` zeigt eine solche Bytefolge bei RVA `0x6E757B8` (mitten in einem anderen Befehl) auf `0xB749FFF`, das
  letzte Byte des Images (SizeOfImage `0xB74A000`). Schon das erste 2-Byte-Zeichen reicht damit ein Byte über das Image hinaus.
  Jede Suche, die diese Stelle erreicht, bevor sie einen Treffer hat, stürzt ab, wenn die Seite dahinter frei ist.
- **Zählung über die Exes** (alle `lea`-Kandidaten in ausführbaren Sektionen mit Ziel im Image, je rund 1,19 Millionen): Ziel in den
  letzten `0x41` Byte des Images hat nur `26669225` (genau der eine Kandidat). `26187885`, `26495302` und `26786272` haben keinen. Das
  erklärt, warum der Absturz nur auf `26669225` auftrat. **[Vermutung]** Auf `26786272` trifft der Fehler den unveränderten Dumper
  nicht: Die Zählung erfasst nur Ziele im Image der Exe (der Dumper nimmt auch Ziele in anderen geladenen Modulen an), und der Stand
  `2570b5b` lief dort nie im Spiel. Der Fehler kann mit jedem neuen Build wiederkommen.
- **Fix:** Vor dem Vergleich prüft die neue Hilfsfunktion `IsRangeReadable` das erste **und** das letzte Byte des gelesenen Bereichs
  (Länge der gesuchten Zeichenkette samt Abschluss, mindestens 8 Byte für die Zeigerprüfung `bCheckIfLeaIsStrPtr`); dasselbe für den
  Zeiger, den diese Variante danach liest. Der 32-Bit-Zweig (`push`) ist nicht angefasst. Der Fix liegt als
  [`tools/dumper7/image-ende.patch`](../tools/dumper7/image-ende.patch) im Repo; `Build-Dumper7.ps1` wendet ihn auf seine Baukopie an,
  solange der Fork ihn nicht enthält. **Das Submodul zeigt unverändert auf `2570b5b`**, in den Fork ist nichts gepusht.
- **Nachweis:** Ein Testprogramm (nicht im Repo) blendet die Exe nur als Image ein und ruft `FindByStringInAllSections` des Dumpers
  auf. Auf `26669225` enden Suchen ohne frühen Treffer mit Stand `2570b5b` mit Zugriffsfehler bei Image+`0xB74A000`, mit Patch nicht;
  `26495302` und `26786272` liefern mit und ohne Patch dieselben Treffer ohne Fehler. **[Vermutung]** Am 16.11. lief die Suche nach
  `L"ByteProperty"` für GNames über die Stelle. Ein voller Suchlauf ohne Treffer dauert mit Patch 2,5 s statt 1,5 s.
- **Spieltest 21.11.2026** (ein PC, `26786272`): Dumper mit Patch in den Host geladen, SDK in rund 4 s, Host und Client liefen weiter.
  `Basic.hpp`, `Engine_classes.hpp` und `DDSurvivors_classes.hpp` sind bytegleich zum SDK vom 20.11. **Nicht geprüft:** `2570b5b`
  ohne Patch im Spiel auf `26786272`.
- **Offen, braucht einen Menschen:** den Commit in den Fork `VitaminStack/Dumper-7` übernehmen (derselbe Inhalt wie der Patch), danach
  das Submodul auf den neuen Stand stellen und `image-ende.patch` samt dem Schritt im Skript entfernen. Bis dahin baut das Skript den
  Fix über den Patch ein.
- **Nicht geprüft:** ein Dump im Spiel auf `26669225` (der Build wird seit `spiel-update-26786272` nicht mehr gestartet), der
  32-Bit-Zweig, andere Spiele.

## Diagnoseadapter (`desync-melder`)

Quelle: Felddeklarationen des lokalen Dumper-7-SDK für denselben Build. Optionale
`DDCOOP_WITH_SDK`-Assertions in `DesyncAdapter.cpp` prüfen die Offsets beim Bauen.
Neue Messung noch nicht im Spiel abgenommen, siehe [Testgrenzen](DESYNC.md).

| Klasse/Feld | Offset | Verwendung |
|---|---|---|
| DDPlayerState.HealthAttributeSet | `0x380` | aktuelle/maximale HP |
| CommonAttributeSet.Health / MaxHealth | `0xA0` / `0x30` | FGameplayAttributeData.CurrentValue jeweils `+0xC` |
| InventoryComponent.Slots / MyItems | `0x100` / `0x120` | replizierte Arrays |
| BackpackSlot.Coordinates / Occupier | `0x28` / `0x30` | Inhalt und Position |
| InventoryItemInstance.ZeroPivotTile / Turns / ItemData | `0x28` / `0xD8` / `0xE0` | kanonischer Iteminhalt |
| InventoryItemInstance.Broken / IsInBackpack / IsReward / IsTrash | `0x110` / `0x180` / `0x182` / `0x184` | replizierte bool-Felder |
| Level.Actors / WorldSettings | `0xA0` / `0x2B8` | Gegnerzählung und Pause |
| WorldSettings.TimeDilation / PauserPlayerState | `0x3E0` / `0x4A8` | Diagnosephase 0/1 |
| Actor-Flagbyte, Hidden-Maske | `0x58`, `0x80` | versteckte Pool-Actors ausnehmen, wie AirdropAdapter |

## Fingerabdruck der Exe

Daran erkennt die Versionsprüfung in `src/Core/Version.cpp` den Build, Werte aus dem PE-Header.

| Feld | Wert |
|---|---|
| `TimeDateStamp` | `0x32C34474` |
| `SizeOfImage` | `0x0B742000` |

`TimeDateStamp` ist kein Datum, sondern ein Hash des deterministischen Builds.

## Globale Objekte

| Name | RVA | Hinweis |
|---|---|---|
| `GObjects` | `0x0AA61B00` | Eintrag `0x18` groß, Objekt bei +8, Seriennummer für schwache Verweise bei +0x10, `0x10000` Einträge je Chunk |
| `GNames` | `0x0A993AC0` | Blöcke ab +0x10, Stride 2, Header `len >> 6`, Bit 0 = Wide |
| `GWorld` | `0x0AAE46F0` | |
| `GEngine` | `0x0AAE7408` | |
| `ProcessEvent` | `0x160C040` | Vtable-Index `0x4A` |

## Native Funktionen

Statische Gegenprüfung durch Aufgabe `andockpunkte` (02.11.2026): Die bekannten
RVAs für `ProcessEvent`, `SetClientTravel` und `SeamlessTravelToLevel` werden von
den drei Mustern in `research/spikes/andockpunkte/audit.py` jeweils eindeutig
gefunden. Geprüfte Exe, SHA-256:
`3afbf18e051fbceb1fec17a8da20165ba64e0f6c3c88cbe88cb046704a4eefb5`.
Keine neuen RVAs und keine Bestätigung eines direkten nativen C++-Prototyps. Nur
dieser Build ist geprüft. Nachtrag: alle drei Muster auch in den geladenen
ausführbaren Sektionen auf Host und Client je eindeutig gefunden; der kleine
ProcessEvent-VTable-Test mit Rückgabeprüfung und Slot-Wiederherstellung bestand.
Fremde Änderungen an den Einsprungbytes müssen weiterhin zur Ablehnung führen.

| Funktion | RVA |
|---|---|
| `SetClientTravel` | `0x3262830` |
| `SeamlessTravelToLevel` | `0x5976AD0` (Settings: Paket-`FName` bei +0x10) |
| `LoadLevelByObjectReference` | `0x596B9F0` |
| `LoadMapByInformation` | `0x5B11170` |
| Exec-Thunks | `0x57359D0`, `0x5733B60`, `0x5694050`, `0x5694260`, `0x5734200`, `0x56C30B0` |
| `UInventoryComponent::ReplicateSubobjects` | `0x5974C30`, Vtable `+0x2D0`; sendet Items und Slots über `UActorChannel` |
| `UInventoryComponent::ReadyForReplication` | `0x5969750`, Vtable `+0x3D8`; ursprünglicher Sprung nach `0x2819AA0` |
| UObject-Standard `IsSupportedForNetworking` | `0x1512250`, Vtable `+0x200`; delegiert an `IsFullNameStableForNetworking` |
| `CreateItemInstance`, `CreateSlotInstance` | `0x5959700`, `0x5959900`; nur im Diagnoseversuch gehookt, nicht im Teilfix |
| `AItemLoot::Loot` (nativer Interface-Pfad) | `0x59AB040`; `this` ist `Actor+0x2A8`, ItemData bei `Actor+0x2E0`, Role bei `Actor+0x168`. Exec-Thunk `0x57145E0`, Item-Erzeugung bei `0x59AB0AE`. Bytegeprüfter Hook in `InventoryPatches.cpp`, [Befund](../research/spikes/itemsack-absturz/README.md) |

### Trennen

Ablauf siehe [Trennen ins Hauptmenü](archive/GAME_ANALYSIS.md#trennen-ins-hauptmenü-trennen).

| Funktion | RVA | Hinweis |
|---|---|---|
| `AActor::EndPlay` | `0x25E3350` | Ruft `EndPlay` der gestarteten Komponenten (Vtable `+0x3F0`) |
| `UInventoryComponent::EndPlay` | `0x595BBD0` | Vtable `0x94BA3F0` `+0x3F0`, Schleife über `MyItems` ab `0x595C01A` |
| `UInventoryComponent::RemoveAllItemEffects` | `0x5971BB0` | Exec-Thunk `0x5717A90`, aufgerufen von `LoadMapByInformation` |
| Zustandsobjekte eines Items durchgehen | `0x5975A40` | Ohne Null-Prüfung, Absturzstelle `0x5975A6A` liest `Item+0x340` |

### Kamera

Ablauf siehe [Kamera und Sichtbereich](themen/SPIELER_UND_KAMERA.md).

| Funktion | RVA | Hinweis |
|---|---|---|
| `CalculateViewportEdgesInWorldSpace` | `0x5B02DD0` | Über alle Controller in `SpawnedPlayers`, Rückgabe 4 Bodenpunkte |
| Bildecken eines Controllers auf den Boden projizieren | `0x5B028D0` | `GetViewportSize` (`0x2E722B0`), `DeprojectScreenPositionToWorld` (`0x2A6CD50`) |
| Spawnort des Gegner-Spawners | `0x58AA0F0` | Prüft `UseViewportEdgesForSpawningPositions` |
| Spieler der Kamera aus `SpawnedPlayers` | `0x5A0DA90` | Spike-Patch beim Client |
| `UInViewportMovementRestrictor::PreProcessMovementInput` | `0x5A17AB0` | Interface-Vtable `0x94C8678` Slot 2, Absturzstelle `0x5A17ACC` (`cmp [rax+2C8h],1; jle 0x5A17B88`, weiter bei `0x5A17AD9`), Mod-Wächter dort; Exec-Thunk `0x57525C0` |
| `UInViewportMovementRestrictor::BeginPlay` | `0x5A03C20` | Vtable `0x94C8138` Slot 129, setzt `MissionGameState` aus `World->GameState` |

### Gegner

Ablauf siehe [Gegner-Spawning und Pooling](archive/GAME_ANALYSIS.md#gegner-spawning-und-pooling).

| Funktion | RVA | Hinweis |
|---|---|---|
| Spawn-Schleife des `AEnemySpawner` | `0x58CECE0` | Spielerwahl, `RecycleArray`, Spawn je Gegner |
| Blockaden-Laden abgeschlossen | `0x58BB360` | Gemeinsames `UBlockadeEventComponent::OnLoadingFinished`, Exec-Thunk `0x5666F90`; legt Timer an `+0x118` an. Client darf hier keinen Host-Ablauf starten (`guidcache`) |
| Verzögerter Blockadenstart | `0x58AA5F0` | Timeradapter ruft VTable-Byteoffset `0x4E8`; Highway-Implementierung `0x58B4E40`, spezifischer Spawn `0x58C9180` |
| GameMode-Mengen-Kopie im Spawner | `0x58CED42`, `0x58CED70`, `0x58CED7B` | Lädt `EnemySpawner+0x3C8`, addiert `SpawnedPlayers+0x388`, ruft Kopierer `0x56B16C0`. Null-GameMode führt bei `0x56B16D9` zu Lesen `0x3D0` |
| `AEnemySpawner::TrySpawnFreshEnemy` | `0x58CE600` | Exec-Thunk `0x56EE100` |
| `AEnemySpawner::SpawnSpecificEnemy` | `0x58C8A30` | Exec-Thunk `0x56ED7F0` |
| `AEnemySpawner::ForceSpawnWave` | `0x58B2780` | Exec-Thunk `0x56E4C90` |
| Initialisierung des Spawners, leert `RecycleArray` | `0x58A58E0` | VTable `0x94710D8`, Slot 213 |
| `PlaceCharacterOnGroundAtPosition` | `0x5B12DB0` | Versetzt recycelte Gegner |
| `PooledDestroy` (Blueprint-Helfer) | `0x5B12E10` | Exec-Thunk `0x5697410` |

### Karte

Ablauf siehe [Karte und Seed](archive/GAME_ANALYSIS.md#karte-und-seed).

| Funktion | RVA | Hinweis |
|---|---|---|
| Aufbau: Profil, `MapSeed`, Start | `0x58F7710` | Aufgerufen von `0x58D9F40`, VTable `0x9522280` (`MapGenProfileInjectorAndBuildTrigger`) Slot 125 |
| `AMapGenerator::StartMapGeneration` | `0x59EF6D0` | Exec-Thunk `0x57560E0`, Zufalls-Seed bei `MapSeed == 0` (`0x59EF79A`) |
| `AMapGenerator::StartMapGenerationWithRetryAttempts` | `0x59EFE00` | Exec-Thunk `0x5756100` |
| `AMapGenerator::TryToRegenerate` | `0x59F4210` | Exec-Thunk `0x5756A60` |
| `UDDMissionGameInstance::GetCurrentMissionSeed` | `0x58EABF0` | Exec-Thunk `0x56BC5E0` |
| `UDDMissionGameInstance::DD_SetCurrentRunSeed` | `0x58E1B90` | Exec-Befehl, Exec-Thunk `0x56BAB80` |
| `UDDMissionGameInstance::DD_ForceStartRunSeed` | `0x58DF7A0` | Exec-Befehl, Exec-Thunk `0x56BA490` |
| `UGameplayStatics::BeginDeferredActorSpawnFromClass` | `0x2A678F0` | Exec-Thunk `0x2A95230`; Spike-Patch beim Client gegen doppelte PowerUp-Objekte |
| `UChildActorComponent::CreateChildActor` | `0x288B510` | Vtable `0x87DAC90` Slot 202, Spike-Patch beim Client |
| Child-Klasse repliziert (Prüfung in `CreateChildActor`) | `0x289DB60` | Wahr, wenn das Default-Objekt von `ChildActorClass` (`+0x250`) oder die Vorlage `ChildActorTemplate` (`+0x260`, gleiche Klasse) `bReplicates` hat |
| `UChildActorComponent::SetChildActorClass` | `0x28A86C0` | Benennt die Vorlage `%s_%s_CAT` |
| `FSoftObjectPtr::LoadSynchronous` | `0x15E9550` | Lädt im Starter das Profil |
| IAT der Exe: WS2_32 `sendto` (Ordinal 20), `recvfrom` (Ordinal 17) | `0x82786F8`, `0x8278710` | Spike-Patch für die Lastmessung |
| `UPCGVolumeGenerator`, Slot 85: PCG-Volume spawnen, Graph wählen | `0x59EE6A0` | Vtable `0x95626D8`, Spike-Patch |
| `UPCGVolumeGenerator`, Slot 86: Graph laden, PCG starten | `0x59D95E0` | Asynchron mit Callback |
| Kartengenerator: Erzeugung fortsetzen, aus einem Timer | `0x59F0C30` | Ruft `StartMapGeneration` und `0x59D9090` |
| Kartengenerator: Schritt nach `StartMapGeneration` | `0x59D9090` | Absturzort nach der Reise auf Tag 3 |

### Airdrop-Auswahl

Aufgabe `airdrop-auswahl`, Ablauf in [Airdrop-Auswahl](archive/GAME_ANALYSIS.md#airdrop-auswahl-für-beide-spieler-airdrop-auswahl).

| Funktion oder Feld | RVA oder Offset | Hinweis |
|---|---|---|
| `RewardChest.OpenAirdropChoices` | `0x5A42F50` | Hook in `AirdropPatches.cpp` |
| `InventoryComponent::SetRewardItems` | `0x5979B30` | `(this, TArray*, Level)`, öffnet das Panel |
| `InventoryPanel.HandleConfirmButton` | `0x5A6CB20` | liest `+0x7A0`, dann `+0x3E0`; bricht bei `IsDragging` (`+0x790`) ab; ruft `OpenNextReward` der Queue `+0x6B8` |
| `HandleConfirmButton` in `26495302` | `0x5A71900`, Aufruf `0x5A71960` → `0x5AF5030` | lädt `[[Panel+0x798]+0x3E0]` und springt über dessen VTable-Slot `+0x2A8`; bei freigegebenem Panel Sprung nach 0 (`lager-bestaetigen-absturz`) |
| `UObject.InternalIndex` | `+0x0C` | Platz im Objekt-Array; `Objects::RefTo`/`IsLive` vergleichen ihn mit `FUObjectItem.Object` |
| `InventoryPanel.SetupInventory` | `0x5A941D0` | liest `InventoryComponent` bei `+0x370` ohne Prüfung; positioniert aus `InventoryItemInstance.CachedBackpackLocalPosition` (`+0x150`, FVector2D, nicht repliziert). Hook in `RewardPatches.cpp` lässt den Aufruf ohne Inventar aus (`airdrop-dodge-absturz`) |
| `InventoryPanel::ForceUpdateFromComponent` | `0x5A70050`, Exec-Thunk `0x570E5B0` | `void(this)`; ruft `SetupInventory`, lädt danach `[this+0x370]` und gibt es an `0x59660C0` weiter (addiert `0x100`, liest `[+8]`): ohne Inventar Lesen bei `0x108`. Sechs direkte Aufrufer. Hook in `RewardPatches.cpp` lässt den Aufruf ohne Inventar aus (`airdrop-auswahl-absturz`) |
| `DefaultFocusableButton.ParentPanel` | `+0x3A8` | Panel des Knopfs (UUserWidget); der Bestätigen-Knopf des Inventar-Panels heißt `MainButton`, gefärbt über `UserWidget.SetColorAndOpacity` (`bestaetigen-alle`) |
| `InventoryPanel.SnapRepresentationToTile` | `0x5A92030` (Build `26495302`: `0x5A96EF0`, Aufrufer `0x5A6A23A`, `0x5A8105E`, Exec-Thunk `0x571C283`) | richtet UI und Pixelpositions-Cache an einem Feld aus (Feld mal 66 px, Ausgleich nur bei Drehung 1 und 3); der native Ablage-Weg übergibt nicht den Pivot, vermutlich die obere linke Ecke der belegten Fläche; reflektierte Parameter: ItemRepresentation `+0`, FIntVector2 `+8`, CanvasPanel `+0x10`, Größe `0x18` |
| `UItemRepresentation`, Größe aus der Itemform | `0x5AB5120` | `void(this)`; liest `ItemInstance` (`+0xA28`), davon `ItemData` (`+0xE0`) und Form (`+0xE8`) ohne Prüfung, setzt die Größe des Canvas-Slots (`+0x30`) auf je 66 px minus 3; neun direkte Aufrufer. Hook in `InventoryPatches.cpp` (`lager-absturz-client`) |
| `InventoryItemInstance.SetZeroPivotTile` | `0x5979ED0` | schreibt ausschließlich `+0x28`; berechnet den Pixelpositions-Cache nicht neu |
| `InventoryComponent::CreateItemInstance` | `0x5959700` | `(this, ItemData, FlagAsNew, Rarity)`, nativ; UFunction `BlueprintAuthorityOnly` |
| `URewardQueueComponent::OpenNextReward` | `0x59ADAC0` | Exec-Thunk `0x57975F0` |
| `URewardQueueComponent::RegisterReward` | `0x59B07B0` | Exec-Thunk `0x5797F10` |
| `BP_DD_Character_C.RewardQueue` | `+0x980` | |
| `URewardQueueComponent` Kiste offen, aktuelle Kiste | `+0x108`, `+0x10C` | Byte; schwacher Zeiger |
| `ARewardChest.CanBeOpened` | `+0x2E1` | |
| `UInventoryItemInstance` `ZeroPivotTile`, `Turns`, `IsInBackpack`, `IsReward` | `+0x28`, `+0xD8`, `+0x180`, `+0x182` | |
| `UInventoryItemInstance` `Broken`, `Rarity`, `ItemInstanceId` | `+0x110`, `+0x118`, `+0x120` | `ItemInstanceId` ist eine FGuid, nicht repliziert |
| `UInventoryItemInstance` `IsInStash`, `IsTrash` | `+0x181`, `+0x184` | `IsInStash` nicht repliziert |
| `UBackpackSlot` `Coordinates`, `Occupier` | `+0x28`, `+0x30` | |
| `UInventoryComponent.PlacedBagWrappers` | `+0x150` | nicht repliziert |
| `UInventoryComponent` Feld-Delegate | `+0x110` | nativer Multicast-Delegate ohne SDK-Namen, an ihm hängen die Feld-Widgets des Panels |
| `InventoryComponent.OnRep_Slots` | `0x596D970`, Exec-Thunk `0x5716370` | ruft nur `Broadcast` des Delegates `+0x110`; Parameter TArray OldValue, Größe `0x10` (`ausruestung-felder`) |
| `InventoryComponent.Server_CreateSlotsFromBagItem` | Exec-Thunk `0x57192F0` | Implementierung über die Vtable `+0x510`; löst `OnRep_Slots` nicht aus |
| `InventoryComponent.RemoveFromInventory` Parameter | Item `+0`, Context `+8`, Destroy `+9`, Größe `0x10` | `inventar-lokal` |
| `InventoryComponent.AddToInventory` Parameter | Item `+0`, SystemAdd `+8`, Position `+0xC`, AllowP2Reserve `+0x10`, Größe `0x18` | |
| `InventoryComponent.OccupyBackpackSlots` Parameter | Item `+0`, TArray Slots `+8`, Größe `0x18` | |
| `InventoryComponent.TryGetSlotWithCoordinates` Parameter | X `+0`, Y `+4`, Slot `+8`, Found `+0x10`, Größe `0x18` | |
| `UFunction` `FunctionFlags`, `ParmsSize` | `+0xB0`, `+0xB6` | `FUNC_Net` = `0x40`, `FUNC_NetServer` = `0x200000` |
| `AController` `PlayerState`, `Pawn` | `+0x2B0`, `+0x2E8` | |
| `InventoryComponent::UpgradeItems` | `0x5980AE0`, Exec-Thunk `0x571DA70` | `(this, TArray* Inputs, Data, Rarity, FlagAsNew, Position)`, nativ; ruft `CreateItemInstance` und `AddToInventory` (`werkbank-client`) |
| Aufrufer von `UpgradeItems` | `0x5A98843` in `InventoryPanel.UpgradeDroppedItem` (`0x5A98490`), `0x5A5A7CE` Werkbank, `0x5980A0B` in `UpgradeItemToNextLevelAndReEquip` (`0x5980900`) | Rücksprungadressen |
| `URarity.NextUpgradableRarity` | `+0x58` | Ziel beim Ablegen auf ein gleiches Item |
| `UInventoryItemInstance.ItemRarity` | `+0x118` | **nicht repliziert**, beim Client null für replizierte Items |
| `UDataTable` `RowStruct`, `RowMap` | `+0x28`, `+0x30` | `RowMap` als TSet: Elemente `0x18` Byte (Wert bei `+8`), Anzahl `+0x38`, Belegungsbits ab `+0x40` oder Zeiger `+0x50`, freie Plätze `+0x64` |
| `FRecipeTableRow` `OutputItem`, `OutputRarityOverride`, `RequiredItems` | `+0x18`, `+0x20`, `+0x28` | `RequiredItems` je `0x10`: Item, RequiredRarityOverride; Tabelle `DT_RecipeTable` |
| `InventoryPanel.WorkbenchUnlock` | `+0x4D0` | `OnetimeUnlock_Workbench` |
| `InventoryComponent::HandleItemSold` | `0x5967900` (`26495302`: `0x596BA70`), Exec-Thunk `0x57128B0` | `(this, Item)`, nativ; `RemoveFromBackpack`, `UnoccupyBackpackSlots`, `RemoveFromInventory(SoldForScrap)`, `RefreshItemEffects` (`lager-handel-client`) |
| `ShopPanelItem::TryBuyItem` (`opt-haendler-client`) | `0x58CFD10` | `(this)`, nativ; Preis aus `CostDisplay` (`+0x850`, Wert `+0x384`), zahlt lokal, dann `AddToInventory` mit `ItemInstance` (`+0x868`); `ManuallyCallClearAndAdd` `+0x848` |
| `CopyShopPanel::FinalizeCopyItem` | `0x58B4250` | `opt-kopierladen`; Preis `+0x398` (int32, nicht reflektiert) |
| `InventoryPanel.ConfirmAllStagedIngredients` | `26495302`: `0x5A5F060`, Exec-Thunk `0x570B460` | Rezept bestätigen, ruft `UpgradeItems` (`opt-werkbank-station`); nicht gepatcht |
| `ItemRepresentation.ConfirmSell`, `.ConfirmRepair` | `0x5AA2F60`, `0x5AA2DB0` (`26495302`: `0x5AA7E50`, `0x5AA7CA0`) | buchen Schrott lokal über `AddAmount`, dann `HandleItemSold` bzw. Server-RPC `RepairItem` |
| `ADDMissionGameState.ScrapWallet`, `UAbstractCurrency.CurrencyAmount` | `+0x3C0`, `+0x100` | nicht repliziert; `AddAmount` begrenzt auf 0 bis INT32_MAX und löst `OnCurrencyChanged` aus |
| `UAbstractCurrency::AddAmount` (nativ) | `26495302`: `0x586B2B0`, Exec-Thunk `0x5662130` | `(this, Delta)`; schreibt `+0x100`, Broadcast `+0xC8` (`opt-schrott-anzeige`) |
| `AScrapLoot::Loot_Implementation`, `ALootBase::Loot_Implementation` | `26495302`: `0x59AF660`, `0x59AF3F0` | `(ILootableInterface* = Actor + 0x2A8, ULootAttractor*)`; ScrapLoot liest `ScrapAmount` (`+0x2D0`), bucht ohne Rollenprüfung über `AddAmount` und springt in die Basis (Klang-RPC, Delegate). Beim Client gesperrt (`opt-schrott-anzeige`) |
| `UInventoryItemInstance.GetDynamicRepairPrice` | `26495302`: `0x5965960` | Seltenheit `+0x54` mal Faktor, mal `DDGameStatsSubsystem +0xD0 / 8 + 1` |

### Coop

Funktionen von `ULocalCoopSubsystem` und ihre Aufrufer, Ablauf siehe [Coop-Ablauf](archive/GAME_ANALYSIS.md#coop-ablauf).

| Funktion | RVA | Hinweis |
|---|---|---|
| `SetCoopEnabled` | `0x59003E0` | Exec-Thunk `0x5735F10` |
| `SetMaxLocalPlayers` | `0x5900770` | Exec-Thunk `0x57363C0` |
| `SpawnLocalPlayer` | `0x5901E90` | Exec-Thunk `0x57374E0`; in der Mod `LocalDevicePatches.cpp` |
| `GetPlayerController(Index)` | `0x58EE0D0` | |
| `GetActivePlayerCount` | `0x58E8890` | Zählt die nichtleeren Ergebnisse von `GetPlayerController(0/1)`, nicht die Map-Slots |
| `ActivePlayers`: natives Map-Add | `0x58D1940` | `Map, int32*-Schlüssel, WeakController*-Wert`; benutzt in `SpawnLocalPlayer` bei `0x590214E` |
| `ActivePlayers`: nativer SparseArray-Entferner | `0x1344470` | Elemente `0x14` Byte, `Map, Index, Count`; Hash-Link vorher aushängen, nicht der `SpawnedPlayers`-Entferner für `0x10`-Byte-Elemente |
| Lokale P2-Gerätepflicht im Reconnect-Update | `0x59072AA` | In der Mod `RemoteP2Patches.cpp`, früher Spike-Probe. Ersetzt nur fehlende P2-Bindung bei echtem aktuellem Remote-P2; P1-Test davor, Solo-Verlusttest ab `0x59072AF`, Reconnect-Pfad ab `0x59072B4` |
| Script-Multicast-Broadcast | `0x24E9410` | `OnPlayerJoined`: Delegate an `LocalCoopSubsystem+0x38`, Parameter Index bei `+0`, Controller bei `+8`, Größe `0x10`; [Probe](../research/spikes/a-connect/RemoteP2.md) |
| `GetPlayerIndex` | `0x58EE2A0` | Rückgriff ohne `LocalPlayer` |
| `IsSecondaryPlayer` | `0x58F47C0` | Rückgriff ohne `LocalPlayer` |
| `ApplyDeviceAssignmentDraftAndJoin` | `0x58D8AA0` | Ruft `SpawnLocalPlayer(1)` |
| `ApplyDeviceAssignmentDraft` | `0x58D8720` | Exec-Thunk `0x5730E90` |
| `AssignPhysicalDevice(DeviceId, PlayerIndex)` | `0x58D93B0` | Exec-Thunk `0x5731400`; Index 0 bis 1. In der Mod `LocalDevicePatches.cpp` |
| `DraftAssignPhysicalDevice(DeviceId, PlayerIndex)` | `0x58E5690` | Exec-Thunk `0x5731AD0`; Index -1 bis 1, nur bei offenem Entwurf (`+0x188`). In der Mod `LocalDevicePatches.cpp` |
| Run-Zustand laden (`IRunPersistable`) | `0x58F5330` | VTable des Subsystems `0x94ED340`, Slot 91 |
| P2 nach Kartenwechsel neu anlegen | `0x58D9810` | VTable von `ADDMissionGameMode` `0x9430630`, Slot 111 |
| Figur spawnen | `0x5901C60` | Gleiche VTable, Slot 234, Spike-Patch bei `0x5901CE8` |
| Moduswechsel: Coop aus und Coop wieder an | `0x5914B30`, `0x593BCA0` | |
| `APlayerController::GetLocalPlayer` | `0x2E706D0` | |
| `DDMissionGameInstance.TriggerEndRound` (Implementierung) | `0x5907ED0` | `(this, ERoundChangeReason)`: `NewDay` 1, `Win` 2, `Lose` 3. Aufrufer `FinishMission` und Exec-Thunk. Hook `run-ende`: Host meldet die Niederlage, Client führt sie nie aus |
| `DDMissionGameInstance.TriggerStartRun` | `0x5908150` | Exec-Thunk `0x56CB140`; ruft zuerst `PrepareForNewRun`, am Ende `0x591F1D0` am `RunPersistencyManager` (`opt-metabase-inventar`) |
| `DDMissionGameInstance.PrepareForNewRun` | `0x58FB3E0` | Exec-Thunk `0x56C6BF0`; leert `PendingGameStateComponentTravelStates` (`+0x248`, Helfer `0x58FEA50`), `+0x298` (Wort, samt `LastRoundChangeReason`), Seed aus `+0x398`. Leert den Run-Container nicht |
| `DDMissionGameInstance.FinalizeRunStart` | `0x58E9D80` | Exec-Thunk `0x56BC230`, nur aus Blueprints |
| `URunPersistencyManager::OnRoundChanged` | `0x5936BE0` | Exec-Thunk `0x57974E0`. `NewDay`: Container `+0x80` neu, `RunDataState` (`+0x88`) `EndOfDay`, Persistables serialisieren, speichern. `Win`/`Lose`: Container leeren (`0x591F280`), `OriginalVersion` (`+0x148`) −2, speichern. Einziger Aufrufer ist der Thunk. `26669225`: `0x5937870`. Hook der Mod: Bei einem Netz-Client läuft es nicht (`client-runstand-abbruch`) |
| `URunPersistencyManager::ResavePersistable` | `0x593EBA0` | Exec-Thunk `0x57989A0`, dazu fünf native Aufrufer (`0x5854E11`, `0x5854E9F`, `0x59076BE`, `0x595DA0E`, `0x5A02907`). `(this, TScriptInterface&)`: Nur wenn `RunDataState` (`+0x88`) nicht 0 ist, serialisiert die Komponente in den Container (`+0x80`) und speichert. `26669225`: `0x593F830`. Hook der Mod wie bei `OnRoundChanged` |
| Native-Tabelle `{Name, Exec-Thunk}` von `URunPersistencyManager` | Thunks `0x5792500` bis `0x579B3B0` | 18 Einträge, darunter `RegisterPersistable` (Rumpf `0x593CE40`), `LoadRunData` (`0x5934760`), `SaveRun`, `TryContinueRun`, `IsSavedRunCoop` (`0x5934010`). `ERunDataState` im Spielstand: ohne Feld (leer), `BeginOfDay`, `EndOfDay` |
| `URunPersistencyManager.ClearRunData` | `0x591FD50` | Exec-Thunk `0x57927A0`; nativ nur von `DD_CleanRunSave` (`0x58DF610`) aufgerufen |
| Handler je Controller beim Run-Ende | `0x584CD20` | `GetLocalPlayer()` und `+0x330` ohne Nullprüfung bei `0x584CD82`, weiter bei `0x584CD90`. Spike-Patch `RunEnd.cpp` |
| `UGameInstance::CreateLocalPlayer` | `0x2A6B5B0` | |
| `UGameplayStatics::GetPlayerController` | `0x2A76140` | |
| Tabelle `{Name, Exec-Thunk}` von `LocalCoopSubsystem` | um `0x94F6EE0` bis `0x94F7190` | Einträge `0x10` groß |

### Absturzberichte

Ablauf siehe [Crash-Reporter](../research/spikes/a-connect/README.md#sperre-in-mod-und-spike-crash-reporter).

| Funktion | RVA | Hinweis |
|---|---|---|
| Start des Crash-Reporters nach einem Absturz | `0x145DD6E` | Baut die Kommandozeile, ` -Unattended` bei unattended oder `bImplicitSend` |
| `FPlatformProcess::CreateProc` | `0x144D740` | Ruft `CreateProcessW` über den Import |
| Import `KERNEL32!CreateProcessW` | `0x82774D8` | Eintrag in der Importtabelle, Spike-Patch |

### Laden, Zeitanfragen und Busplatz (`testumgebung`)

Ablauf siehe [Pausierte Welt und Busplatz](archive/GAME_ANALYSIS.md#pausierte-welt-und-busplatz-testumgebung).

| Funktion | RVA | Hinweis |
|---|---|---|
| Ladestart von `ULoadingSubSystem` | `0x595C910` | Fordert eigene Pause an (Priorität 1000) und ruft `ClearAllRequests(Exclude=[self])`. Aufrufer `0x596BB14`, `0x596BB2E`, `0x5976BF4`, `0x5976C0E` |
| `UTimescaleManager::ClearAllRequests(TArray<UObject*>)` | `0x46A5320` | Exec-Thunk `0x46A4830` |
| `UTimescaleManager::RequestTimescale` | `0x46A5980` | |
| `UCommonAttributeSet::OnRep_Health`, `OnRep_MaxHealth` | `0x57DC840`, `0x57DCEA0` | Implementierungen hinter den exec-Thunks `0x5696760`, `0x56968C0`; Spike-Hook `HealthBars.cpp` |
| `BusSpawnPositionGenerator`, Bus und Figuren setzen | `0x59A6CE0` | VTable-Slot 86, indirekt aus dem Timer `0x59D9090` |
| Spawnplatz freiräumen | `0x5991B70` | `(const TArray<AActor*>* Keep, ctx)`, schont Keep und deren Besitzer-Kette über `AActor+0x158`. Spike-Hook, Einsprung `48 89 5C 24 18` |

| Klasse | Feld | Offset |
|---|---|---|
| `ULoadingSubSystem` | TimescaleManager | `0xE0` |
| `UTimescaleManager` | TimeRequests: Num, freie Plätze | `0x50`, `0x7C`; ein Mapelement ist `0x1C` groß: Weak-Zeiger auf den Anfragenden, dann `FTimeRequest` |
| `UTutorialStateSubsystem` | SkipTutorialFlag | `0xB8`, `int32`, nicht im Spielstand, nach jedem Start aus. Zur Laufzeit über `Game::Reflection` |
| `UDDBalanceTelemetrySettings` | bEnabled, ServerBaseURL (`FString`), bAttachSaveFile | `0x38`, `0x40`, `0x60`, am Klassen-Defaultobjekt, ab Werk an. Zur Laufzeit über `Game::Reflection` |
| `UDDCorruptedSaveAutoReportSettings` | bEnableAutomaticCorruptedSaveReports | `0x38`, am Klassen-Defaultobjekt, ab Werk an. Zur Laufzeit über `Game::Reflection` |
| `USceneComponent` | Weltposition (Translation von ComponentToWorld) | `0x210`; `RelativeLocation` `0x148` ist bei angehängten Actors relativ |
| `APlayerState` | PawnPrivate | `0x320` |
| `APawn` | Controller | `0x2D8` |
| `APlayerController` | NetConnection | `0x520` |
| `UObject` | Flags (Klassen-Defaultobjekt `0x10`); `UStruct::SuperStruct` | `0x08`; `0x40`. In `src/Game/Offsets.h` |
| `FUObjectItem` | Flags, interne Flags, Objekt, Serial | `+0`, `+4` (Garbage `0x00200000`, Unreachable `0x10000000`), `+8`, `+0x10` |

## Klassen

Was die Mod nutzt, steht zusätzlich in `src/Game/Offsets.h` und wird dort beim Bauen gegen das SDK geprüft, siehe [Game](../src/Game/README.md#sdk).

| Klasse | Feld | Offset |
|---|---|---|
| `UObject` | Flags, Index, Class, Name, Outer | `0x08`, `0x0C`, `0x10`, `0x18`, `0x20` |
| `UStruct` | Super, Children (`UField*`), ChildProperties (`FField*`), PropertiesSize, Script | `0x40`, `0x48`, `0x50`, `0x58`, `0x60` |
| `UField` | Next | `0x28` |
| `FField` | ClassPrivate (`FFieldClass*`), Next, Name (`FName`) | `0x08`, `0x18`, `0x20` |
| `FFieldClass` | Name (`FName`, etwa `IntProperty`) | `0x08` |
| `FProperty` | ArrayDim, ElementSize, Offset_Internal | `0x30`, `0x34`, `0x44` |
| `FBoolProperty` | FieldMask (`0xFF` = natives `bool`) | `0x73` |
| `UFunction` | FunctionFlags (Native `0x400`), ExecFunction | `0xB0`, `0xD8` |
| `FFrame` | Node, Object, Code | `0x10`, `0x18`, `0x20` |
| `AActor` | Rep-Bits (Bit 3 `bReplicates`), RemoteRole | `0x5B`, `0x60` |
| `AActor` | Owner, Role, NetPriority, RootComponent | `0x158`, `0x168`, `0x190`, `0x1B8` |
| `USceneComponent` | RelativeLocation, RelativeRotation, Mobility | `0x148`, `0x160`, `0x1AB` |
| `UActorComponent` | bIsActive | `0x9A` |
| `APawn` | PlayerState, Controller | `0x2C8`, `0x2D8` |
| `AController` | Pawn | `0x2E8` |
| `UGameInstance` | LocalPlayers (`TArray`) | `0x38` |
| `UPlayer` | PlayerController | `0x30` |
| `UAbstractPanel` | Parameter von `OnOpenStateChanged`: `bOpen` | `0x00` |
| `APlayerController` | Player, AcknowledgedPawn, NetConnection | `0x348`, `0x350`, `0x520` |
| `APlayerState` | PawnPrivate | `0x320` |
| `ADDPlayerController` | LastMovementInput (`FVector2D`, Doubles, gelesen von `GetLastNormalizedMovementInput`; beim Host für Client-Controller jeden Frame (0, 0), `ausweichen-client`) | `0x910` |
| `GA_Dash_C` | CachedCharacter, laufende `ApplyRootMotionConstantForce`-Aufgabe (erst nach dem Start gesetzt) | `0x3B0`, `0x400` |
| `UGameplayAbility` | Schlüssel der Aktivierung (`CurrentActivationInfo` `0xD4` + `PredictionKeyWhenActivated` `0x04` + `FPredictionKey.Current`, int16; beim Client und beim Host gleich, `dodge-client-live`), bIsActive | `0xD8`, `0x388` |
| `UAbilityTask_ApplyRootMotionConstantForce` | FinishVelocityMode, WorldDirection, Strength, Duration | `0x88`, `0xD0`, `0xE8`, `0xEC` |
| `BP_DD_Character_C` | Attributset mit Ausdauer; darin MaxStamina, Stamina (`FGameplayAttributeData`, CurrentValue je `+0x0C`) | `0x7D8`; `0x30`, `0x50` |
| `APlayerController` | CheatManager, CheatClass | `0x410`, `0x418` |
| `UBossSpawnLookup` | BossSpawnInfos (je `0x68`: BossID `0x00`, IsEndBoss `0x08`, BossEnemyType `0x10`, SpawnPointClass `0x38`) | `0x28` |
| `UDDBossObjective` | MaxHealth `0xD0` (int64, per Reflexion aufgelöst, `BossBarAdapter`); `UDDObjectiveWidget.ObjectiveManager` `0x378`, `DescriptionText` `0x338`, `ProgressText` `0x340`, `ProgressBar` `0x348` (`26786272`, per Reflexion, `boss-leiste-wiederbeitritt`); `UCommonAttributeSet` MaxHealth `0x30`, Health `0xA0` (FGameplayAttributeData, Wert bei `+0xC`) | Build `26495302` gemessen, `gegner-alle` |
| `FBossSpawnInfo.BossEnemyType` (weicher Verweis) | Paketpfad als FName bei Eintrag `+0x18`, Assetname bei `+0x20` (Build `26495302` gemessen, `gegner-alle`); Zeiger `LoadObjectByPath(Paket.Asset)` lädt den `EnemyType` | |
| `UEnemyType` | EnemyBlueprint (`TSoftClassPtr`) | `0x128` |
| `ACharacter` | CharacterMovement, BasedMovement, ReplicatedMovement-Block | `0x330`, `0x340`, `0x398` |
| `ACharacter` (Spiel) | AttributeSet | `0x7D8` |
| `ADDCharacterBase` | CommonAttributeSet | `0x700` |
| `UCommonAttributeSet` | Health, MovementSpeed (`FGameplayAttributeData`, BaseValue `+0x8`, CurrentValue `+0xC`) | `0xA0`, `0xE8` |
| `UCommonAttributeSet` | MaxHealth, OnMaxHealthChanged, OnHealthChanged (Multicast, Einträge je `0x10`: schwacher Zeiger, `FName`) | `0x30`, `0x40`, `0xC0` |
| `UDDCharacterAttributeSet` (Outer ist der PlayerState) | ExtraHands, OccupiedHands (`FGameplayAttributeData`, CurrentValue bei `+0xC`) | `0x100`, `0x110` |
| `UHandBarDisplay` | PlayerIndex, CachedCharacter | `0x328`, `0x348` |
| `FDamageInformation` | Damage, DamagedActor, InstigatedBy, DamageCauser (je `TWeakObjectPtr`) | `0x00`, `0x04`, `0x14`, `0x1C` |
| `FBasedMovementInfo` | MovementBase, Location | `0x10`, `0x18` |
| `UCharacterMovementComponent` | Velocity, MovementMode, MaxWalkSpeed, MaxAcceleration, Acceleration; Handler `0x5819000` setzt MaxWalkSpeed = MovementSpeed und MaxAcceleration × 3,5 (`0x8A1E460`) | `0xD8`, `0x241`, `0x288`, `0x29C`, `0x338` |
| `UCharacterMovementComponent` | Flags: Bit 1 `bIgnoreClientMovementErrorChecksAndCorrection`, Bit 3 `bServerAcceptClientAuthoritativePosition` | `0x579` |
| `UWorld` | PersistentLevel, NetDriver, GameMode, GameState, GameInstance | `0x30`, `0x38`, `0x1A8`, `0x1B0`, `0x228` |
| `AGameStateBase` | PlayerArray | `0x2C0` |
| `UNetDriver` | ServerConnection, ClientConnections | `0x100`, `0x108` |
| `UNetDriver` | bClampListenServerTickRate (Bit 0), NetServerMaxTickRate, MaxNetTickRate, MaxInternetClientRate, MaxClientRate | `0xAC`, `0xB0`, `0xD0`, `0xD4`, `0xD8` |
| `UNetConnection` | RemoteAddr, `sockaddr_in` bei `+0x8` ([MEHR_SPIELER](MEHR_SPIELER.md)) | `0x170` |
| `UPlayer` (auch `UNetConnection`) | CurrentNetSpeed, ConfiguredInternetSpeed, ConfiguredLanSpeed | `0x38`, `0x3C`, `0x40` |
| `UTutorialStateSubsystem` | SkipTutorialFlag | `0xB8` |
| `UDDBalanceTelemetrySettings` | bEnabled, ServerBaseURL, bAttachSaveFile | `0x38`, `0x40`, `0x60` |
| `UDDCorruptedSaveAutoReportSettings` | bEnableAutomaticCorruptedSaveReports | `0x38` |
| `FWorldContext` | TravelURL | `0xA8` |
| `ADDMissionGameMode` | SpawnedPlayers (TSet) | `0x388` |
| Controller-TSet | Eintrag / HashNext / HashIndex | Stride `0x10`, Felder `+0`, `+8`, `+0xC` |
| Controller-TSet | Allokationsbits / sekundäre Bits / Bitanzahl | Inline `+0x10`, Zeiger `+0x20`, Anzahl `+0x28` |
| Controller-TSet | FirstFree / NumFree / Hash | `+0x30` / `+0x34`; Inline-Hash `+0x38`, sekundär `+0x40`, Größe `+0x48` |
| Controller-TSet | Nativer Add-Helfer (RVA) | `0x57BD5E0`, `(Set*, int32* ResultIndex, Controller* const*, bool* AlreadyPresent)` |
| `ADDMissionGameMode` | Nativer Controller-Registrierungsweg (RVA) | `0x58FB020`, `(GameMode*, Controller*)`; TSet-Add bei `0x58FB11D`, danach Broadcast bei `0x58FB133`. Hook hängt **nach** dem Original an, ohne erneuten Registrierungsaufruf. Travel-Abdeckung offen. |
| Controller-TSet | Nativer SparseArray-RemoveAt-Helfer (RVA) | `0x12D6BA0`, `(Set*, int32 Index, int32 Count)`; Hash vorher aushängen |
| TSet | Data, Num, FirstFree, NumFree, Element-Stride | `+0`, `+8`, `+0x30`, `+0x34`, `0x10` |
| GameInstance | PendingGameStateComponentTravelStates, LastRoundChangeReason | `0x248`, `0x299` |
| GameInstance | CurrentRunInfo (`FCurrentRunInfo`, `0xE8` Byte), Felder siehe [Routenkarte](#routenkarte-opt-routenkarte) | `0x2A0` |
| GameInstance / `FRoute` | `CurrentRoute.MissionChain` (TArray), Num; CurrentMissionIndex; CachedCurrentMissionIndex | `0x2B0`, `0x2B8`; `0x2C0`; `0x2C4` |
| GameInstance / `FCurrentRunInfo` | IsEndOfMissionChain, PreviousRoute, ChosenMissionIndexes (TArray) | `0x2C8`, `0x2E8`, `0x328` |
| `ADDMissionGameState` | SecondsSinceMissionStart, DayNum | `0x38C`, `0x390` |
| `UAbstractPanel` | AnimationContainer | `0x330`; im `rundenende`-Test nicht als zuverlässiger Phasenindikator lesbar |
| `UPanelAnimationContainer` | IsOpen | `0x328`; nur lokaler Containerzustand, keine Netz-/Sichtbarkeitszusage |
| `UInventoryComponent` | Slots, MyItems | `0x100`, `0x120` |
| `UInventoryComponent` | Vtable-RVA | `0x94BA3F0` |
| `UActorComponent` | `bReplicateUsingRegisteredSubObjectList` | `0x98`, Bit 6 (`0x40`) |
| `UBackpackSlot` | Vtable-RVA; Coordinates, Occupier, ComponentOwnerPrivate | `0x939CE08`; `0x28`, `0x30`, `0x38` |
| `UInventoryItemInstance` | Vtable-RVA; ZeroPivotTile, Turns, ItemData | `0x94B46E8`; `0x28`, `0xD8`, `0xE0` |
| `UInventoryItemInstance` | StateObjectLookup (`TMap`, Belegungsbits-Anzahl bei `+0x340`) | `0x318` |
| `UInventoryItemInstance` | Broken, IsInBackpack, IsReward, IsTrash | `0x110`, `0x180`, `0x182`, `0x184` |
| `APlayerState` | PlayerId (numerischer Replikationsschlüssel, keine Steam-ID) | `0x2AC` |
| `AAllPlayerFramingCamera` | Camera, MaxMovementDistance, UseZoomOutAtEdge, ZoomOutDistance, CameraSpringArm, GameMode | `0x2A8`, `0x2F0`, `0x2F4`, `0x2F8`, `0x310`, `0x318` |
| `UInViewportMovementRestrictor` | SlowdownZone, FullStopZone (je 4 Floats L, R, D, U) | `0xD8`, `0xE8` |
| `UCharacterMovementComponent` | Velocity, GravityScale, MovementMode, GroundFriction (`bewegung`) | `0xD8`, `0x1A8`, `0x241`, `0x244` |
| `ACharacter` | ReplicatedBasedMovement (`FBasedMovementInfo`: Flags `+0x02`, MovementBase `+0x10`), ReplicatedMovementMode (gepackt) | `0x398`, `0x472` |
| `AActor` | ReplicatedMovement (`FRepMovement`: LinearVelocity `+0x00`, Location `+0x30`), RootComponent, Role | `0xD0`, `0x1B8`, `0x168` |
| `USceneComponent` | RelativeLocation | `0x148` |
| `UClass` | ClassDefaultObject | `0x118` |
| `UInViewportMovementRestrictor` | Interface `IMovementPreProcessorInterface`, MovementInputPreprocessorSubsystem, MissionGameState | `0xC0`, `0x100`, `0x110` |
| `USpringArmComponent`, `UCameraComponent` | TargetArmLength, FieldOfView | `0x250`, `0x250` |
| `APlayerController` | PlayerCameraManager | `0x360` |
| `APlayerCameraManager` | ViewTarget.Target, ViewTarget.POV.Location | `0x340`, `0x350` |
| `AEnemySpawner` | AutoSpawn, UseViewportEdgesForSpawningPositions, AllowedViewportEdgesForSpawning | `0x348`, `0x34A`, `0x358` |
| `BP_PowerUpCrate_C` | DestructablePowerUp | `0x390` |
| `AActor` | Bits: `bHidden` (`0x58` Bit 7), `bActorEnableCollision` (`0x5D` Bit 0), `bActorIsBeingDestroyed` (`0x5D` Bit 1) | `0x58`, `0x5D` |
| `AEnemySpawner` | CurrentSpawnedEnemiesCount, MaxSpawnedEnemies, EnemyCap, GameMode, RecycleArray | `0x2F8`, `0x36C`, `0x370`, `0x3C8`, `0x478` |
| `UPoolManagerSubsystem` | PoolsInternal, AllFactoriesInternal | `0x38`, `0x48` |
| `AMapGenerator` | MapGenProfile, MapSeed, MaxAttempts, MaxTilePosition, CycleTimeBudget, GenerateOnStart | `0x2B8`, `0x2D8`, `0x2DC`, `0x2E8`, `0x2F8`, `0x2FD` |
| `AMapGenerator` | GenerationTags, CurrentGenData | `0x300`, `0x320` |
| `UMapGenerationState` | Seed, BaseSeed, SpawnedActors, HasFailedGeneration, RetryAttemptsRemaining, RandomGeneratorLookup | `0x50`, `0x54`, `0x88`, `0x111`, `0x114`, `0x258` |
| `UMapGenerationState` | QueuedSubGenerators, QueuedPostGenerators, CurrentSubGenerator | `0x60`, `0x70`, `0x80` |
| `UChildActorComponent` | ChildActorClass, ChildActorTemplate | `0x250`, `0x260` |
| `UActorComponent` | OwnerPrivate | `0xA8` |
| `UPCGVolumeGenerator` | bUseGraphFromBiome, GraphToGenerate, PCGActor, PCGComponent, BiomeGraphToGenerate | `0x28`, `0x30`, `0x40`, `0x48`, `0x50` |
| `UDDMissionGameInstance` | Route: Einträge (je `0x290`), Anzahl, Index; Biom im Eintrag | `0x2B0`, `0x2B8`, `0x2C0`; `0x1A8` |
| `UBiomeDefinition` | GraphToGenerate | `0x118` |
| `ABP_PCGVolume_C` | PCG_Component | `0x2B0` |
| `UPCGComponent` | Seed, bGenerated | `0xC8`, `0x6F8` |
| `UStaticMeshComponent` | StaticMesh | `0x5E8` |
| `UInstancedStaticMeshComponent` | PerInstanceSMData (je `0x80`), InstancingRandomSeed | `0x6A8`, `0x734` |
| `ULocalCoopSubsystem` | ActivePlayers (TMap, Element `0x14`), bCoopEnabled, MaxLocalPlayers | `0x100`, `0x180`, `0x184` |
| `ULocalCoopSubsystem` | Flag „P2 nach Kartenwechsel neu anlegen“ | `0x18A` |
| `ULocalCoopSubsystem` | OnPlayerJoined (Script-Delegate), Gerätebindungen (TArray), ReconnectRequired | `0x38`, `0x150` (Element `0x38`), `0x189`; reine lokale Zustände, kein Netzwerk-Sync |
| `UThreatLevel` | FreezeThreatLevelManager | `0x190` |

In einem TSet ist ein freier Platz daran zu erkennen, dass der Wert hohe Bits gesetzt hat.

`CurrentRoute` ist eine **eingebettete Struktur**, kein UObject-Zeiger. Ihre ersten acht Bytes sind `RouteMissionStructureIdentifier`. Die Num bei `0x2B8` darf nicht aus einem vermeintlichen Zeiger bei `0x2A8` abgeleitet werden. Im `rundenende`-Test: Host Num 1 / Index 0, Client Num 0 / Index -1. Die reflektierten Funktionen `FinishMission`, `TriggerEndRound`, `SetFreezeTime` tragen kein `FUNC_Net` (`0x40`); ihre lokalen Aufrufe sind kein Client-Transport.

## Blueprint-Referenzinventar (`blueprint-logik`)

### Darstellungsdiagnose (`client-visuell`)

Ergänzung vom 04.11.2026 für Build `26187885`, aus dem lokalen SDK und begrenzten
lesenden Laufzeitvergleichen. Keine zusätzlichen Produktionspatches.

| Klasse | Feld | Offset |
|---|---|---|
| `AActor` | bReplicateMovement, bHidden | `0x58`, Masken `0x10`, `0x80` |
| `AActor` | bActorIsBeingDestroyed | `0x5D`, Maske `0x02` |
| `AActor` | RootComponent | `0x1B8` |
| `UActorComponent` | bReplicates | `0x98`, Maske `0x80` (`kampf`) |
| `USceneComponent` | RelativeScale3D (Net, RepNotify) | `0x178` |
| `ULevel` | Actors (TArray) | `0xA0` |
| `AProjectile` | ProjectileVisualComponent | `0x400` |
| `AExpEmissionHandler` | ExpEmitter | `0x2F8` |
| `AExpEmissionHandler` | ExpBoundsBuffer / ExpBoundsName | `0x2D0` / `0x2E0` |
| `AExpEmissionHandler` | berechnete Sicht-Halbausdehnung / Spielerzentrum (FVector) | `0x320` / `0x338` |
| `AExpEmissionHandler` | PlayerCameraWorldSubsystem | `0x3E8` |
| `UPlayerCameraWorldSubsystem` / `ABasePlayerCameraActor` | CurrentPlayerCamera / Camera | `0x38` / `0x2A8` |
| `AExpEmissionHandler` | ExpData, PendingExpData (TArray) | `0x378`, `0x388` |
| `AExpEmissionHandler` | SpawnLocationsInNiagara, EndLocationsInNiagara (TArray) | `0x398`, `0x3A8` |
| `AExpEmissionHandler` | OrbValuesInNiagara, OrbColorsInNiagara (TArray) | `0x3B8`, `0x3C8` |
| `ADDMissionGameState` | DayNum, LevelSystem | `0x390`, `0x3B8` |
| `UDDWidgetController` | PlayerState | `0x30` |
| `WP_PlayerOverlay_C` | ExperienceProgressBar, ExperienceProgress, TargetExpProgress | `0x3D0`, `0x3E8`, `0x3F0` |
| `WP_PlayerOverlay_C` | OverlayWidgetController | `0x418` |

Ergänzung 05.11.2026: XP-Anzeige liest native Levelsystem-Getter und ändert nur
HUD-Zustand. Gegen stale Widgets werden PlayerState-Zugehörigkeit zur aktuellen
GameState-PlayerArray sowie lokale Objektindex-/Serial-Identität geprüft. Letztere
bleibt lokal. Die Weltzuordnung im Snapshot verwendet die originale GameState-
NetGUID aus dem unten beschriebenen Cache; vor dessen Verfügbarkeit kein Apply.
Die neuen SDK-Felder haben optionale `static_assert`s in `ProgressAdapter.cpp`.

Airdrop-Anbindung, Build `26187885`, 05.11.2026: lokale SDK-Deklarationen und
begrenzte Laufzeitprüfung der nativen Einstiegspunkte; keine generierten Körper
übernommen. `AirdropAdapter.cpp` prüft die SDK-Felder optional beim Bauen.

| Objekt | Feld / Funktion | Offset / RVA |
|---|---|---|
| `ACrate` | bIsOpened, bMapLootDistributionReady | `0x2A8`, `0x2A9` |
| `ARewardChest` | CanBeOpened | `0x2E1` |
| `BP_Airdrop_Lootable_C` | SK_AirDropAnimMerged, LootableReady | `0x358`, `0x360` |
| `ARewardChest` | OpenCrate, nativer virtueller Einstieg | `0x5A43400` |
| `ARewardChest` | OpenAirdropChoices, nativer Einstieg | `0x5A42F50` |

Hook-Präfixe: OpenCrate `48 89 5C 24 08 48 89 6C 24 10`, OpenChoices
`48 89 5C 24 08 57 48 83 EC 20`. Beide werden vor der Installation geprüft.
Hooks unterdrücken nur Airdrop-Gameplay auf Netzwerkclients bzw. Nichtautorität;
andere Kistentypen bleiben unverändert. Anzeige verwendet `Crate.SetIsOpened`,
nicht `OpenCrate`/`OpenAirdropChoices`. Fehlende Host-Actors werden nur verborgen,
nicht zur Erzeugung von Rewards oder künstlichen Öffnungsereignissen benutzt.

XP-Bälle, Build `26187885`, 05.11.2026, aus Aufrufzielen und Laufzeitprüfung:

| Objekt | Funktion | RVA |
|---|---|---|
| `UExpSubsystem` | Spawn-Anfrage, gemeinsamer Kern aller Ausstöße (rcx Subsystem, rdx Anfrage) | `0x58C1030` |
| `UExpSubsystem` | RequestExpSpawning, nativer Einstieg (ruft `0x58C1030`) | `0x58C1260` |
| `UExpSubsystem` | ReceiveExp, nativer Einstieg | `0x58BE8B0` |
| `AExpEmissionHandler` | Sichtbereich aktualisieren (CPU-Grenze und Niagara-Variable) | `0x58BE7C0` |
| `DDBlueprintHelperFunctions` | native vier Viewport-Bodenecken; rcx Ausgabe (4 FVector), rdx Controller, r8 CameraComponent, r9 Ausgabe Spielerposition | `0x5B028D0` |
| `DDBlueprintHelperFunctions` | Mehrspieler-Viewport-Ecken über GameMode.SpawnedPlayers / BoundsAroundPlayers | `0x5B02DD0` / `0x5B0C210` |
| `UExpSubsystem` | exec-Thunks RequestExpSpawning / ReceiveExp | `0x56EAD70` / `0x56EA930` |

Spawn-Anfrage, 0x58 Byte: Menge `int32` @0x00, Start `3×double` @0x08, Ziel `3×double` @0x20,
Farbe `4×float` @0x38, Zusatz `double` @0x48, Zusatz `float` @0x50. Die beiden Zusatzwerte sind
in ihrer Bedeutung offen und werden bitgenau übertragen. Hook-Präfixe: Spawn-Anfrage
`48 89 5C 24 08 48 89 6C 24 10`, ReceiveExp `48 89 5C 24 18 55 56 57 48 83 EC 30`.

Projektile: `AProjectile.OnTakeFromPool_BP` läuft bei jeder Pool-Entnahme über ProcessEvent,
auch ohne Blueprint-Implementierung. Daran schaltet der Host `Actor.SetReplicateMovement(true)`
einmal je Actor ein. Keine neue RVA. **Korrektur 05.11.2026 (`kampf`):** Beim Host wurde der Aufruf über
ProcessEvent nie gesehen. Der Host erfasst neue Projektile stattdessen am Ende von `Level->Actors`, siehe
[Kampf beim Client](archive/GAME_ANALYSIS.md#kampf-beim-client-kampf).

Arraygrößen sind gespeicherte CPU-Daten, keine lebenden GPU-Partikelzahlen.
[Beobachtungen und verworfener Schalterversuch](../research/spikes/client-visuell/README.md).

Nachtrag 03.11.2026: Grenzpruefung fuer 42 Funktionen und 25 Eventgraph-Einspruenge
sowie gezielte Runtime-Traces bestanden; keine neuen nativen RVAs. Zusaetzlich
im Mission-SDK nachgeschlagen: `Projectile.BulletSize` bei `0x2FC` (nicht Net),
`BP_Effect_Add_ImpactEffect_Template.ApplyToSelf` bei `0x48`. Der Effekt-Guard wurde
am frisch erzeugten Testobjekt mit beiden Werten ausgefuehrt. Keine SDK-Dateien
oder Script-Rohbytes gespeichert; [Testgrenzen](../research/spikes/blueprint-logik/README.md#nachtrag-03112026-grenzpruefung-und-ereignistests).

Ergaenzung aus Mission-SDK/lesender Pruefung von Build `26187885`:

| Klasse | Feld | Offset |
|---|---|---|
| `UClass` | ClassDefaultObject | `0x118` |
| `UStruct` | Script TArray: Data, Num | `0x60`, `0x68` |
| `BP_Effect_Add_ImpactEffect_Template_C` und Kinder | ImpactActor (Default-Objekt) | `0x40` |

Der Referenzscanner liest bekannte FunctionFlags (`UFunction+0xB0`) und das Script,
gibt aber keine Rohbytes/Adressen aus. Keine neuen nativen RVAs. `ShowEffect` der
PowerUpCrate: Flags `0x0C0040C0`; `StartFallDown` des Airdrops: `0x0C004040`.
Das Vorhandensein eines Multicast-Flags beweist keine Zustellung.

## Pausenfelder (Mission-SDK, Aufgabe `pausen`)

| Klasse | Feld | Offset |
|---|---|---|
| `UTimescaleManager` | ActiveRequester, TimeRequests | `0x40`, `0x48` |
| `FTimeRequest` | timescale, Priority, PauseRegardlessOfTimescale | `0x00`, `0x04`, `0x08` (Größe `0x0C`) |
| `UPauseScreenManager` | PauseScreen, TimeRequest, TimescaleManager | `0xD8`, `0xE4`, `0xF0` |
| `UPauseScreenManager` | PauseScreenBlockers, PauseScreenRequests | `0x100`, `0x110` |
| `UAbstractPanel` | bUseCoopUISession, bCoopBlocksGameplay, PauseGameWhileOpen | `0x348`, `0x349`, `0x34B` |
| `UCoopInputRouterSubsystem` | SessionStack | `0xA8` |
| `FCoopUISession` | SessionId, ParentSessionId, AuthorityPlayerIndex, bBlocksGameplay | `0x00`, `0x04`, `0x10`, `0x1A` (Größe `0x1C`) |
| `AWorldSettings` | TimeDilation, CinematicTimeDilation, PauserPlayerState | `0x3E0`, `0x3E4`, `0x4A8` |

Aus dem lokal erzeugten Mission-SDK von Build `26187885`; die genannten
Timescale-/Sitzungs-/Weltzustände wurden lesend verglichen. Nicht alle
Panel-Öffnungspfade und nicht jedes Feld wurden durch gezielte Änderung bestätigt.

## Felder fuer den eigenen Sync (SDK, `sync-bedarf`)

| Klasse | Feld | Offset |
|---|---|---|
| `ADDMissionGameState` | LevelSystem, ScrapWallet, RerollCurrency | `0x3B8`, `0x3C0`, `0x3C8` |
| `ADDMissionGameState` | MetaCurrencyWallet, RareMetaCurrencyWallet, CoopInventoryCoordinator | `0x3D0`, `0x3D8`, `0x3E0` |
| `UAbstractCurrency` | OnCurrencyChanged, PaidReceipts, CurrencyAmount | `0xC8`, `0xF0`, `0x100` |
| `URerollCurrency` | OnRerolled, RerollCountsPerContext | `0x148`, `0x158` |
| `UCoopInventoryCoordinatorComponent` | OnRewardSessionChanged, RewardSession, QueuedRewards | `0xC0`, `0x170`, `0x268` |

Nur SDK-Nachschlagewerte von Build `26187885`, hier nicht durch Mutation getestet.
Fuer rohe XP-/Level-Interna ist kein neuer Offset bestimmt worden. Keine
Speicherbereiche aus dem Padding als Protokollquelle behandeln.
`inventar`-Testgrenze: Reise auf Tag 3 führte zweimal beim Host in den Callback `0x57CC390` (Fehler bei `0x57CC395`/`0x57CC398`, indirekter Aufruf `+0x490`; nächster Stack-Eintrag `0x315A764`). `tag3` ordnet ihn nun `HitByEnemyTypeAchievementDetectorComponent` zu. Ein nachfolgender Client-Absturz lag bei `0x57D080C`; im neuen direkten Traveltest bei `0x178BA90` (Lesen `0x8C`).

Timer-Lebensdauerfix `tag3`, nur Build `26187885`:

| Stelle | RVA / Layout | Befund |
|---|---|---|
| Detector-Vtable | `0x94C1758`, BeginPlay `+0x3E8`, EndPlay `+0x3F0` | BeginPlay `0x57CB220`, EndPlay `0x57D0A40` |
| Next-Tick-Timer registrieren | CALL `0x57CB3C5` → `0x314D4D0` | `(TimerManager*, uint64* ResultHandle, TFunction*)`, roher Capture bei `TFunction+0x18` |
| FindTimer | `0x31471C0` | `(TimerManager*, const uint64* Handle)`; vollständigen Handle vor Clear prüfen |
| Timer intern löschen | `0x314D0B0` | `(TimerManager*, uint64 Handle)`; nativer K2_ClearTimerHandle-Pfad |

Neuer Client-Folgefehler: Spawner-Initialisierung `0x58A58E0`, Aufruf `0x58A6060` → Aggregationsschleife `0x58B4160`, dort Aufruf `0x58B41A6` → Attribut-Getter `0x178BA90`. `Character+0x7D8` wird ohne Prüfung genutzt, Attribut `+0x80`, Getter-Lesefeld `+0xC`; fehlendes AttributeSet ergibt `0x8C`. Inzwischen behoben über den Einstieg `0x58B4160`, siehe unten.

Route bis Tag 4, `tag3`, nur Build `26187885`:

| Stelle | RVA / Layout | Befund |
|---|---|---|
| MapGen-Lambda | Vtable `0x9613280`, Execute `+0x0` = `0x59CAE70`, ExecuteIfSafe `+0x8` = `0x59CB020` | Capture: Generator `+0x18`, `&CurrentGenData` `+0x20`; Schritt `0x59D9090` |
| Exp-Aggregation | `0x58B4160`, Figuren-Snapshot `0x5B07680`, Array freigeben `0x12F8400` | Ergebnis bei Handler `+0x314`; Aufrufer `0x58A6060` (BeginPlay), `0x58B0F6E` (Update) |
| AbilitySystem-Suche | `0x4B68180`, Lesen `[rcx+0x1080]` bei `+0x15` | ohne Prüfung; `tageswechsel` prüft `rcx` am Einstieg |
| Suche im Attribut-Tick | Call `0x59B7E17`, Ausgang `0x59B858A` | Client ohne PlayerState |
| Suche nach `OnRep_DayNum` | Call `0x5847AE6`, Ausgang `0x5847AF2` | Tag 4, Client; Patch durch den Einstieg ersetzt |
| Kartengenerator-Schritt | Funktion `0x59DFC70`, Lesen `+0xC8` bei `0x59DFD5A`, Ausgang `0x59DFE07` | `+0xC8` nur beim Host |
| Dritter Aufrufer | Rücksprung `0x59A4B90` | Aufrufer von `0x4B68180` mit leerem Besitzer, Tag 4; durch den Einstieg gedeckt |

NetGUID-Cache und neue Actors, `tageswechsel`, nur Build `26187885`:

| Stelle | RVA / Layout | Befund |
|---|---|---|
| `SerializeNewActor` | `0x2D09B90` (PackageMap-Vtable `+0x2C0`), Archetyp-Prüfung `0x2D0A426` (`cmp qword [rsp+38h],0`) | `Archive+0x28 & 1` = Laden; Spawn-Aufruf `0x2BFB580` |
| `UActorChannel::ProcessBunch` | IsValid-Prüfung `0x2995F58`, Broken `0x2995F7B`, `NMT_ActorChannelFailure` `0x29A2310` | Host ignoriert die Meldung |
| UChannel | Connection `+0x28`, Flags `+0x30` (OpenAcked `0x1`, Broken `0x20`, OpenedLocally `0x1000`), Index `+0x34` | UActorChannel: Actor `+0x68`, ActorNetGUID `+0x70` |
| `FNetGUIDCache` | `NetDriver+0x1C8` = `PackageMapClient+0x310` (Connection `+0x68`) | ObjectLookup: Daten `+0x8`, Num `+0x10`, Max `+0x14`, Bitarray `+0x18` inline oder Zeiger `+0x28`; NetGUIDLookup `+0x58` |
| ObjectLookup-Element | `0x40` Bytes | Schlüssel `+0x0` (Maske `0x3FFFFFFFFFFFFF`, statisch = ungerade), Weak-Pointer `+0x8` (Index, Serial), OuterGUID `+0x10`, Pfad-FName `+0x18`, Prüfsumme `+0x20`, Stempel `+0x28` (double), Flags `+0x30` (1 NoLoad, 2 IgnoreWhenMissing, 4 Pending, 8 Broken), HashNext `+0x38` |
| `CleanReferences` | `0x2CF34B0`, Stempel lesen `0x2CF3622`, Ablauf `0x2CF362E`, Löschen `0x2CF363F`, Schleife weiter `0x2CF3C38`, Stempel setzen `0x2CF3C33` | Ablauf 90 s, Weak-Pointer gültig? `0x1643520` |
| Test-Invincibility | `DDCharacter.DD_ToggleInvincible` Exec `0x56BB350`, Implementierung `0x5809390`; Tag `0xAC61FE8` | Laufzeitdekodierung ergibt `State.Invincible`; Character-ASC `+0x6E0`, Tag-Interface `ASC+0x148`, Query-VTable `+0x18`; Loose-Tag-Delta `0x4B7D7D0(ASC, Tag*, Delta, 0)`. Nur Spike-Testhilfe, nicht allgemeiner Damage-Fix |
| `FNetGUIDCache` eigener NetDriver | `+0x150` | Laufzeitbeobachtung mit identischem Driver wie `World+0x38`; Rückverweis über `Driver+0x1C8` prüfen. `GWorld` kann während Travel-GC null sein und eignet sich dann nicht zur Cache-Rollenprüfung |
| `SneakApproachComponent` Tick / Zustandsabfrage | `0x58CBBB0`, `0x58C5D40` | Tick-VTable `0x95D1428`, Slot 128; Zustandsabfrage dereferenziert PlayerCharacterMesh bei `0x58C5D8B` (`+0xA8`) |
| Sneak-Zielinitialisierung / Wiederverwendung | `0x58A51F0`, Same-Target-Zweig `0x58A5266` | CachedPlayer `+0xE0`, Mesh `+0xE8`, PlayerState `+0xD8`; normale Initialisierung `0x58A526C`, vollständiger Erfolg `0x58A530D`. Wiederverwendung muss die Abhängigkeiten erneut prüfen |
| `ObjectLookup.Remove` | `0x2D05470`, Aufrufer `0x2D04C2D`, `0x2D04CB9` in `0x2D04BE0` | SparseArray `RemoveAt` `0x15B44B0` |
| Einfügen mit Ersetzen | `0x2CE9BA0`, Ersetzen `0x2CE9D42`, Aufruf `0x2D04B94` | noch nicht untersucht |
| GUObjectArray-Element | `0x18` Bytes | Flags `+0x0`, interne Flags `+0x4` (Garbage `0x00200000`, Unreachable `0x10000000`, RootSet `0x40000000`), Objekt `+0x8`, Serial `+0x10` |

## Enums

`ERoundChangeReason`: `NoReason` 0, `NewDay` 1, `Win` 2, `Lose` 3.

## Tank (`rundenende-absturz`)

| Stelle | Wert |
|---|---|
| `UFuelMeter` | `MaxRequiredFuel` `0xF4`, `CurrentFuel` `0xF8` (Net) |

## Ausdauerbalken (`opt-ausdauerbalken`)

Build `26495302`, Exec-Thunks `0x56C6000` und `0x56C54E0`, im Spieltest vom 10.11.2026 belegt.

| Stelle | Wert |
|---|---|
| `OnRep_Stamina` | `0x57DDE40`, Prolog wie `OnRep_Health` |
| `OnRep_MaxStamina` | `0x57DD080`, Prolog wie `OnRep_Health` |
| `UDDCharacterAttributeSet` | `MaxStamina` `0x30`, `OnMaxStaminaChanged` `0x40`, `Stamina` `0x50`, `OnStaminaChanged` `0x60` |

## Rüstung (`opt-astronaut-ruestung`)

Stand 18.11.2026, beide Builds offline aus der Exe gelesen: `OnRep_*` über die Exec-Thunks der `FNameNativePtrPair`-Tabelle (gleiche Tabelle
wie `OnRep_Health`), Feld-Offsets aus den Eigenschaftsparametern der Reflection (`FPropertyParamsBase`, Wort `ArrayDim | Offset << 16`).
Felder und Delegates sind auf beiden Builds gleich. Befund in [Rüstung beim Client](archive/GAME_ANALYSIS.md#rüstung-beim-client-opt-astronaut-ruestung).

| Stelle | 26495302 | 26669225 |
|---|---|---|
| Exec-Thunk `OnRep_Armor` | `0x5696C20` | `0x56973B0` |
| Exec-Thunk `OnRep_MaxArmor` | `0x5696F90` | `0x5697720` |
| `UCommonAttributeSet::OnRep_Armor` | `0x57DBA40`, Prolog wie `OnRep_Health`, liest `+0x1B0` | `0x57DC250` |
| `UCommonAttributeSet::OnRep_MaxArmor` | `0x57DCD60`, Prolog wie `OnRep_Health`, liest `+0x190` | `0x57DD570` |
| `UCommonAttributeSet` | `MaxArmor` `0x190`, `OnMaxArmorChanged` `0x1A0`, `Armor` `0x1B0`, `OnArmorChanged` `0x1C0` | gleich |
| `UCommonAttributeSet::PostAttributeChange` (vtable-Platz 88, `+0x2C0`) | `0x57DF690` | `0x57DFE50` |
| darin `call FGameplayAttribute::SetNumericValueChecked` (Klemmung auf ein gesunkenes Maximum, für Rüstung und Leben) | `0x57DF8EB` | `0x57E00AB` |
| `FGameplayAttribute::SetNumericValueChecked` | `0x4BDDD80` | `0x4BDE540` |
| `UCommonAttributeSet::GetArmorAttribute` (statisches Attribut, Name „Armor“) | `0x57D48A0` | `0x57D50B0` |
| `UCommonAttributeSet::PreAttributeChange` (vtable-Platz 87) | – | `0x57E14A0` |
| `UAbilitySystemComponent::ActiveGameplayEffects` | `ASC+0x8D8`, Elemente `GameplayEffects_Internal` bei `+0x130`, je `0x328` Byte, `Spec` `+0x20`, `PredictionKey` `+0x270` | gleich |

Stand 19.11.2026: Platz 88 und die Aufrufstelle aus der vtable des laufenden `26669225` gelesen und disassembliert, auf `26495302` über
denselben Befehlsablauf gefunden, `tools/rva_map.py` bestätigt die Zuordnung (`eindeutig`). Die Elementgröße der aktiven Effekte stammt
aus der Reflection (`ActiveGameplayEffect`, `PropertiesSize`) im laufenden Spiel.

- Ein zweiter Satz Delegates `OnHealthChanged` `0x40` bis `OnMaxArmorChanged` `0x90` (Leben, Ausdauer, Rüstung, je Wert und Maximum) gehört zu
  einer anderen Klasse mit eigener Delegate-Signatur; welche, ist offline nicht bestimmt. **[Vermutung]** Ein Hörer am ASC für die HUD-Leiste.

## Schadenszahlen (`opt-schadenszahlen`)

Build `26495302`, Disassembly und Live-Speicher, Befund in [Schadenszahlen beim Client](archive/GAME_ANALYSIS.md#schadenszahlen-beim-client-opt-schadenszahlen).

| Stelle | Wert |
|---|---|
| Schadenszahl-Handler des `ADDPlayerController` | `0x5A22DB0(Controller, FDamageInformation*)`, Prolog `48 8B C4 48 89 58 18 55 56 57`; Aufrufer im Schadenspfad `0x5816538`, `0x5816C42` |
| `FDamageInformation`, Konstruktor | `0x56591B0`, Prolog `48 89 5C 24 10 48 89 4C 24 08` |
| `TagMagnitudes` freigeben | `0x12BC260`, Prolog `48 89 5C 24 08 57 48 83 EC 30`; `FMemory::Free` `0x12F85E0`, Prolog `48 85 C9 74 2E 53 48 83 EC 20` |
| `FDamageInformation` (0xA0) | `Damage` `0x0`, schwache Zeiger `DamagedActor` `0x4`, `DamagedAvatarActor` `0xC`, `InstigatedBy` `0x14`, `DamageCauser` `0x1C`, `SourceObject` `0x24`, `HitDirection` `0x30`, `DamageFlags` `0x48`, `TagMagnitudes` `0x50` |
| `ADDPlayerController` | `DamageNumberClass` `0x940` (`BP_FloatingText_C`), `EnableDamageNumbersSettingInstance` `0x950`, letzter Ort `0x8C0` |
| `ShowDamageText` | Exec-Thunk `0x569BCD0`, Implementierung `0x5A94C80`, Pool-Rückruf `0x5A093F0` |

## Dev-Tab (`opt-dev-tab`, Entwicklerwerkzeug)

Feldoffsets aus dem SDK, Aufrufe per `ProcessEvent`. Im Spieltest vom 09.11.2026 belegt.

| Stelle | Wert |
|---|---|
| `AEnemySpawner` | `SelectionComponent` `0x3E8`; `SpawnSpecificEnemy` Parameter 0x90 Byte, `FTransform` bei `0x10`, Rückgabe `0x88` |
| `UEnemySpawner_SelectionComponent` | `FallbackEnemyType` `0xE0` |
| `AEnemyBase` | `Type` (`UEnemyType*`) `0x9B0` |
| `UInventoryItemData` | `MinimumItemRarity` `0xF0`, `IsBag` `0x178`, `IsHiddenItem` `0x190` |
| `ALootSpot` | `ItemLootTemplate` `0x2E0` |
| `BP_EnvironmentObjectLootspot_C` | `Widget` `0x3A8`, `Progress` `0x3C0` (double, Net), `IsLooting` `0x3C8` (RepNotify); Funktion `Update Progress Indicator(double)` mit Leerzeichen im Namen ([Lootbalken](archive/GAME_ANALYSIS.md#lootbalken-beim-client-opt-lootbalken)) |
| `UAbstractProgressWidget` | `Progress` `0x328` |
| `UObject` | `InternalIndex` `0x0C` |
| `UGameplayCueManager::ExecuteGameplayCue_NonReplicated` | `0x4BC58D0`, statisch (Ziel, Tag als FName in einem Register, Parameter); ohne Rollenprüfung ([Körperteile](archive/GAME_ANALYSIS.md#körperteile-beim-client-opt-koerperteile)) |
| `UGameplayCueFunctionLibrary::ExecuteGameplayCueOnActor` | Exec `0x4BE04C0`; mit ASC nur bei `AActor::Role` `0x168` = Autorität |
| `ADDCharacterBase` | `StartupAbilities` `0x708` (TArray) |
| `UEnemyDyingAbility` | `ChaosDestructionCueTag` `0x3A8` (FGameplayTag), `DestroyDelay` `0x3B0` |
| `UChaosDestructionProxyGameplayCue` | `ProxyActorClass` `0x40` |
| `UClass` | `ClassDefaultObject` `0x118` |
| `FGameplayCueParameters` | Größe `0xD8`, `Location` `0x70` |
| `LootBlueprintFunctionLibrary.SpawnSpecificItemLoot` | Parameter 0x50 Byte, Ort `0x18`, Vorlage `0x38`, Rückgabe `0x48` |

## Blickrichtung (`opt-blickrichtung-client`)

Build `26495302`, SDK und Disassembly, im Spieltest vom 11.11.2026 belegt ([Blickrichtung](archive/GAME_ANALYSIS.md#blickrichtung-beim-client-opt-blickrichtung-client)).

| Stelle | Wert |
|---|---|
| `ADDCharacter` | `Hands` `0x7B0` (Net), `DirectionalMeshComponent` `0x7E0` (beim Client leer) |
| `BP_DD_Character_C` | `DirectionalCharacterMesh` `0x8F0` |
| `UDirectionalCharacterMesh` | `UseHandsDirection` `0x700`, `Mode` `0x703`, `Hands` `0x750`, `VelocityProvider` `0x768`, `FacingRight`/`FacingDown` `0x7F0`/`0x7F1`, gemerkter Winkel `0x7F4` |
| `AHands` | Blickwinkel (float, Grad, nicht repliziert) `0x31C`, `ParentCharacter` `0x320` (beim Client leer) |
| `USceneComponent` | `ComponentToWorld.Rotation` (FQuat, 4 double) `0x1F0` |
| Richtung des Mesh aus `Hands+0x31C` | `0x586BE20` |
| Drehung der Hände zum Ziel (schreibt `+0x31C`) | `0x593FDD0`, erreicht über `ProxyRotateTowards`-Implementierung `0x581A1E0` (VTable `0xA20`), Exec-Thunk `0x56C6D50` |
| Autoritätszweig von `ADDCharacter` (setzt `+0x7E0`, `+0x7B0`, `SetParentCharacter`) | `0x58022A0` |
| `Hands::SetParentCharacter` | Implementierung `0x5942290`, Exec-Thunk `0x571B240` |

## Laufanimation (`opt-laufanimation-client`)

Build `26495302`, [Befund](archive/GAME_ANALYSIS.md#laufanimation-beim-client-opt-laufanimation-client).

| Stelle | Wert |
|---|---|
| `BP_DD_Character_C` | `PlayerAnimationVelocityProvider` `0x910` (nicht `0x768`: das ist `UDirectionalCharacterMesh.VelocityProvider`) |
| `ADDCharacter` | `WobbleAnimation` `0x780` |
| `UWobbleAnimationComponent` | `Progress` `0x258`, `MaxInputVelocity` `0x25C`, `VelocityToProgressFactor` `0x260`, `MaxSpeed` `0x264`, `OverrideVelocity` `0x268`, `OverrideVelocityToProgressFactor` `0x26C`, `VelocityProvider` `0x288`, `bCanStretch` `0x308` |
| `UPlayerAnimationVelocityProvider` (0xF8 Byte) | Schalter „manuell“ `0xC0` (bool), gemessenes Tempo `0xC8` (FVector), letzter Ort `0xE0` (FVector); Owner `0xA8` |
| RVA `0x5848450` | natives `UPlayerAnimationVelocityProvider::GetVelocity`: manuell → `+0xC8`, sonst `Owner->GetVelocity()` (vtable `+0x340`); gerufen nur vom Exec-Thunk `0x5770E80`, vom Richtungs-Mesh (`0x586BF17`) und vom Wackeln (`0x5B1BF2B`) |
| RVA `0x5857890` | natives `SetManualTrackingActive`: setzt `+0xC0`, `+0xE0` = Ort der Root-Komponente (`+0x210`), dann vtable `+0x410`; einziger Aufrufer ist der Exec-Thunk `0x57761F0` |

## Schuss-Animation (`opt-schuss-animation`)

Build `26495302`, SDK, im Spieltest vom 13.11.2026 gelesen ([Befund](archive/GAME_ANALYSIS.md#schuss-animation-und-geisterwaffen-opt-schuss-animation)).
Das SDK stammt vom Vorgänger-Build; die Werte unten lieferten im Spiel plausible Listen, Klassen und Namen.

| Stelle | Wert |
|---|---|
| `AHands` | `InnerRotationContainer` `0x2C8`, `AutoFire` `0x378` (Net), `ChildActorComponents` `0x3A0`, `CurrentRangedWeapons` `0x3B0`, `CurrentMeleeWeapons` `0x3C0` (alle drei Listen beim Client leer) |
| `ADDCharacter` | `EquippedWeapons` `0x7B8` (nicht repliziert) |
| `UWeaponInstanceBase` | `InventoryItemInstance` (weak) `0x38`, `WeaponData` `0x40`, `ChildActorComponent` `0x50`, `WeaponActor` `0x58` |
| `UInventoryComponent` | `MyItems` `0x120`, `CharacterReference` `0x220`, `WeaponLookup` (TMap Item → Waffeninstanz, Element 0x18) `0x238` |
| `UChildActorComponent` | `ChildActor` `0x258` (Net) |
| `USceneComponent` | `AttachParent` `0xD0`, `AttachSocketName` `0xD8`, `AttachChildren` `0xE8`, `RelativeLocation`/`Rotation`/`Scale3D` `0x148`/`0x160`/`0x178`, `bVisible` `0x1A8` Bit 5, `bHiddenInGame` `0x1A9` Bit 3, `ComponentToWorld.Translation` `0x210` |
| `UDDCharacterAttributeSet` | `ExtraHands` `0x100` (`BaseValue` `+0x8`, `CurrentValue` `+0xC`) |
| `InventoryPanel.UpgradeDroppedItem` | `0x5A9D370`, Exec-Thunk `0x571E400`; ruft `UpgradeItems` (`0x5984CD0`) bei `0x5A9D71E` |
| Exec-Thunks | `RemoveFromBackpack` `0x5718980`, `UnoccupyBackpackSlots` `0x56627D0`, `RemoveEquippedWeapon` `0x56C6F80` (Implementierung `0x581C860`), `AddEquippedWeapon` `0x56B9050` (`0x57FE920`) |

## Charakterwahl (`charakter-wahl`)

Build `26495302`, Disassembly und SDK, im Spieltest vom 10.11.2026 belegt.

| Stelle | Wert |
|---|---|
| `UCharacterDefinitionApplier::ApplyInitialCharacterDefinition` | `0x5837220`, Prolog `40 57 48 83 EC 20 80 B9 10 01` |
| Definition anwenden (intern, aus `CharacterSelectionChanged`) | `0x5840DF0(Applier, Definition)`, Prolog `48 89 5C 24 10 48 89 74 24 18` |
| `UCharacterDefinitionApplier` | `AppliedCharacterDefinition` (`TSoftObjectPtr`, Assetname bei `+0x10`) `0xE8` |
| `UCharacterSelectionManager` | `CharacterDefinitions` `0x58`, `SelectedCharacters` (`TMap<int32, Def*>`) `0x68`, `SelectedCharacterID` `0xB8` |
| Spielerindex des Appliers | vfunc `+0x330` von `Pawn.Controller.Player`, ohne LocalPlayer Index 0 |

## Warnanzeigen der Gegner (`opt-gegner-indikatoren`)

Build `26495302`, Disassembly der Exec-Thunks (`UFunction::ExecFunction` `+0xD8`) und SDK. Im Spieltest vom 11.11.2026 belegt, siehe
[Warnanzeigen der Gegner](archive/GAME_ANALYSIS.md#warnanzeigen-der-gegner-beim-client-opt-gegner-indikatoren).

| Stelle | Wert |
|---|---|
| `UEnemyAttackAbility::SpawnCircleTelegraph` | `0x58908C0(Ability, System, const FVector*, Delay, Lifetime, Size, AutoDestroy, Pool, Attached)`, Thunk `0x56EDBE0`, Prolog `48 8B C4 48 89 58 08 48 89 70 18 57`; direkte Aufrufer `0x586ADCB`, `0x586AE86`, `0x58914BA` |
| `UTackleAbilityExecution::ActivateLineTelegraph` | `0x58A3DB0(Execution)`, Thunk `0x57AF280` (`jmp`), Prolog `48 89 5C 24 08 57 48 83 EC 70`; nur aus Blueprints |
| `UTackleAbilityExecution::CalculateLineTelegraphEndPoint` | `0x58A9D30(Execution, const FVector*, Percentage)`, Thunk `0x57AFC40`, Prolog `40 53 48 81 EC D0 00 00 00` |
| `UTackleAbilityExecution::EndTackle` | `0x58B1130(Execution, bool)`, Thunk `0x57B0950`, Prolog `40 53 57 48 83 EC 38` |
| `UTackleAbilityExecution::ExecuteTackle` | `0x58B1F40(Execution, float)`, Thunk `0x57B09E0`, Prolog `48 89 5C 24 10 57 48 83 EC 60`; blendet zuerst `LineTelegraph` aus (vfunc `+0xAD0`) |
| `UEnemyAttackAbility` | `SizeVariableName` `0x440`, `LifetimeVariableName` `0x448`, `DelayVariableName` `0x450` (FName), `CachedTelegraphAttachComponent` `0x468` |
| `UTackleAbilityExecution` | `SwitchTelegraphColorPercentage` `0x108`, `LockTelegraphColor` `0x10C`, `DefaultTelegraphColor` `0x11C`, `LastTargetingPercentage` `0x208`, `LineTelegraph` `0x238`; ohne Reflexion: `0x268` (gesetzt: kein Endpunkt), `0x26A` (Farbe gewechselt), Niagara-Parameternamen `0x398` (Endpunkt), `0x3A0` (Farbe), `0x3A8` (Breite) |
| `UActorComponent` | `OwnerPrivate` `0xA8` (ohne Reflexion), `bIsActive` `0x9A` Bit 4 |
| `AProjectile` | `OptionalProjectileTelegraph` `0x378` |
| `UNiagaraComponent` | `Asset` `0x580`; vfunc `+0xA78` setzt einen Float-Parameter (wie `SetVariableFloat`) |
| `NiagaraFunctionLibrary.SpawnSystemAtLocation` | Parameter 0x68 Byte, Ort `0x10`, Rotation `0x28`, Skala `0x40`, `bAutoDestroy` `0x58`, Rückgabe `0x60` |

Anzeigen aus der Niagara-Bibliothek (`gegner-warnkreise-client`), Build `26786272`, Disassembly der Exec-Thunks am 28.11.2026, im
Spieltest belegt, siehe [Fallakte](faelle/gegner-warnkreise-client.md).

| Stelle | Wert |
|---|---|
| Thunk `NiagaraFunctionLibrary.SpawnSystemAtLocation` | `0x4A502E0(Context, FFrame&, Result)`, enthält die Implementierung selbst; Prolog `48 8B C4 48 89 58 08 55 56 57 41 54` |
| Thunk `NiagaraFunctionLibrary.SpawnSystemAttached` | `0x4A50940(Context, FFrame&, Result)`, ruft `0x4A4AB80(System, AttachTo, FName, const FVector*, const FRotator*, const FVector* Scale, LocationType, AutoDestroy, Pool, AutoActivate, PreCull)`; Prolog `48 89 5C 24 08 55 56 57 41 56 41 57` |
| Native `SpawnSystemAtLocation` | `0x4A4A6A0(WorldContext, System, const FVector*, const FRotator*, const FVector* Scale, AutoDestroy, AutoActivate, Pool, PreCull)`, 20 direkte Aufrufer, darunter `SpawnCircleTelegraph` (`0x5891BF7`); Prolog `48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55` |
| Native `SpawnSystemAttached` ohne Skala | `0x4A4AE80`, ruft `0x4A4AB80`; von der Mod nicht benutzt |
| `UNiagaraComponent` vfunc `+0xA78` | `0x4940F90`, springt nach `SetVariableFloat` `0x4941A90` |
| `FFrame` | `Object` `+0x18` (aufrufendes Blueprint-Objekt), `Code` `+0x20` |
| `UNiagaraComponent::SetVariableFloat` | `0x4941A90(Component, FName, float in xmm2)`, aus den Thunks `0x494DAF0` und `0x494C0C0` (`SetNiagaraVariableFloat`); Prolog `48 89 5C 24 10 57 48 83 EC 60 48 8B DA` |
| `UNiagaraComponent::SetVariableInt` | `0x4941B90(Component, FName, int32)`, Thunk `0x494DBC0`; Prolog `48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 50` |
| `UNiagaraComponent::SetVariableLinearColor` | `0x4941C90(Component, FName, const FLinearColor*)`, Thunk `0x494DC90`; Prolog `48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 60` |
| `UNiagaraComponent::SetVariablePosition` | `0x49420C0(Component, FName, const FVector*)`, Thunk `0x494E050`; Prolog `48 89 5C 24 08 48 89 74 24 18 48 89 54 24 10 57` |
| `UNiagaraComponent::SetVariableVec3` | `0x49425C0(Component, FName, const FVector*)`, Thunk `0x494E860`; Prolog `48 89 5C 24 18 48 89 54 24 10 55 56 57` |
| `NiagaraFunctionLibrary.SpawnSystemAttached` | Parameter 0x58 Byte: System `0x00`, Komponente `0x08`, Socket `0x10`, Ort `0x18`, Rotation `0x30`, `LocationType` `0x48`, `bAutoDestroy` `0x49`, `bAutoActivate` `0x4A`, Pool `0x4B`, `bPreCullCheck` `0x4C`, Rückgabe `0x50` |
| `UEnemyType` | `AttackAbilitiesWithoutWeights` `0x1D8` (je 0x80), `AttackAbilitiesWithWeights` `0x1E8` (je 0x88), Klasse als weicher Verweis ab `+0x58` |

## Boss-Parzelle (`endboss-spawn`)

Build `26495302`, im laufenden Spiel gemessen (Tag-8-Karte `MGP_Burger_Boss_Nature`, `BP_Parcel_BurgerBoss_01_C`) und per Frida
beobachtet, 13.11.2026. Der BossSelector liegt gegenüber dem SDK verschoben. Siehe
[Boss erscheint nicht](archive/GAME_ANALYSIS.md#endboss-erscheint-nicht-endboss-spawn).

| Stelle | Wert |
|---|---|
| `ABossMapTileParcel` | `StartFightZone` `0x370`, `BossSelector` `0x378`, `NightController` `0x380`, `BossComponent` `0x388`, `BossSpawnPoint` `0x390`, `ArenaBounds` `0x398`, `SequenceDelay` `0x3A0`, `LoadingSubSystem` `0x3D0`, `GameState` `0x3D8`, `BossProgress` `0x3E0`, Kampf gestartet `0x3E8` (bool, ohne Reflexion) |
| `UBossSelectorComponent` | `DA_BossSpawnLookup` `0xC8`, `NumBossesBeforeEndBoss` `0xD0` (3), `BossProgressSubsystem` `0xD8`, `SpecialRunSubsystem` `0xE0`, `EndlessModeSubsystem` `0xE8`, `BossfightSpawnPoint` `0xF0`, `EnemySpawnBounds` `0xF8`, `BossProxyLocation` `0x108`, `BossSpawnerLocation` `0x110`, Kandidaten `0x1E8` (TArray, je `0x68`) |
| `ABossfightSpawnPoint` | `SpawnedBoss` `0x498` |
| `ADDMissionGameState` | `OnMissionStarted` `0x328` (TArray `FScriptDelegate` je `0x10`: Objektindex, FName), `OnMissionFinishing` `0x338`, `SecondsSinceMissionStart` `0x38C` |
| `ABossMapTileParcel::OnBossfightTriggerZoneBeginOverlap` | Thunk `0x5666A90`, Implementierung `0x59AFFF0` (vtable `0x778`); ohne `BossfightSpawnPoint` kein Kampf |
| `ABossMapTileParcel::OnMissionStarted` | Thunk `0x56677B0`, Implementierung `0x59B09A0` (vtable `0x770`); plant einen Timer, dessen Lambda (`0x599FD30`) mit `rcx = Parcel+0x378` die Selector-Funktion `0x58C3370` ruft, die `BossfightSpawnPoint` setzt |
| `ABossMapTileParcel::OnLoadingFinished` | Thunk `0x56676C0`, nativ leer (`0x468AAB0`, vtable `0x768`) |
| Statischer FName `OnMissionStarted` | global `0x4AC558E0`, angelegt in `0x11E4170` (UTF-16-Text `0x9387630`) |

## Kamera-Folger und Controller-Liste (`host-absturz-start`)

Build `26495302`, Disassembly und Klassenregistrierung, 13.11.2026. Siehe
[Host-Absturz beim Rundenstart](archive/GAME_ANALYSIS.md#host-absturz-beim-rundenstart-host-absturz-start).

| Stelle | Wert |
|---|---|
| `UAttachToCameraComponent` | Größe `0xE0`, Vtable `0x93A09D0`, Versatz (FVector) `0xC0`, Ziel (CameraManager) `0xD8`, Actor `0xA8` |
| `UAttachToCameraComponent::TickComponent` | `0x585AEA0` (Vtable `0x400`), liest `[Ziel+0x1B8]` ohne Nullprüfung |
| `UAttachToCameraComponent::BeginPlay` | `0x583B2D0` (Vtable `0x3E8`), setzt das Ziel einmal aus `GetFirstPlayerController()` |
| `UAttachToCameraComponent` Registrierung | `GetPrivateStaticClass` `0x5655980`, Name `0x93A0EF0`, `InternalConstructor` `0x5658430`, Konstruktor `0x5830DC0` |
| `UWorld::GetFirstPlayerController` | `0x31B9600` |
| `UWorld` | `PlayerControllerList` `0x268` (TArray `TWeakObjectPtr`, Num `0x270`) |
| `APlayerController` | PlayerCameraManager `0x360` (wie oben), Player `0x348` |
| Wetter mit Kamera-Folger | `BP_Rain_C` unter `/Game/RetroParticles/Particles/Systems/WeatherEffects/BP_Rain`, dazu `BP_Snow_C`, `BP_BaseWeatherEffect_C` |
| Client-Absturz bei der dritten Reise (eigener Fehler) | RIP `0x163B33F` lesend an `0xD8`, Aufrufer `0x58DE4B1` |

## Bedrohungsstufe (`opt-bedrohung-sound`)

Build `26786272`, Speicher gelesen und Reflexion zur Laufzeit, siehe [Bedrohungsstufe beim Client](archive/GAME_ANALYSIS.md#bedrohungsstufe-beim-client-opt-bedrohung-sound).
Die Mod nutzt davon nur die Funktionen, die Offsets sind Belege.

| Was | Wert |
|---|---|
| `UThreatLevel` (Komponente am GameState, 0x1C0) | `OnThreatLevelChanged` `0xC0`, `OnThreatLevelFreezeChanged` `0xD0`; Stufe ohne Reflexionsdaten bei `0x1B8` (`int32`, beim Client −1) |
| `ThreatLevel.GetCurrentThreatLevel` | native Funktion, Rückgabe `int32` |
| `WBP_Stopwatch_C.CustomEvent` | Blueprint-Ereignis `(int32 Old, int32 New)`, 8 Bytes Parameter, an `OnThreatLevelChanged` gebunden |
| `WBP_Stopwatch_C.ThreatLevel`, `DangerLevel_Bind` | `0x430` (Komponente), `0x3D8` (`FString`, Zahl unter der Uhr) |

## Aufsammelsound (`opt-item-sound`)

Build `26495302`, Disassembly, siehe [Aufsammelsound](archive/GAME_ANALYSIS.md#aufsammelsound-von-benzin-und-items-beim-client-opt-item-sound).

| Stelle | Wert |
|---|---|
| `ALootBase::Loot_Implementation` | `0x59AF3F0(LootableInterface, Looter)`, Actor = Interface − `0x2A8`; ruft das Ereignis `Client_PlaySound` (`0x572F970`, Aufruf `0x59AF417`) und gibt das Objekt an den Pool zurück (Pool-Rückgabe korrigiert, siehe `opt-loot-aufnahme-client` unten) |
| `AItemLoot::Loot_Implementation` | `0x59AF200`, ruft zuerst die Basis `0x59AF3F0` |
| `0x59AF480` | ruft zuerst die Basis `0x59AF3F0`, dann `0x5834880` mit einem Wert aus `this+0x28`; **Vermutung:** `AFuelLoot::Loot_Implementation` (Tank) |
| `LootBase.Client_PlaySound` | NetClient-RPC, beim Client vom Netz über `exe+299CFFB` (ProcessEvent), lokal aus `0x59AF417` |
| `LootBlueprintFunctionLibrary.DropRequiredFuel` | Parameter 0x30 Byte: `World` `0x0`, `FuelClass` `0x8`, `Location` `0x10`, `Radius` `0x28`, `AdditionalFuel` `0x2C` (Spike-Testhilfe `!fx fuel`) |

## Gegner-Sounds (`opt-gegner-sound`)

Build `26786272`, Disassembly und Reflexion zur Laufzeit, siehe [Gegner-Sounds beim Client](archive/GAME_ANALYSIS.md#gegner-sounds-beim-client-opt-gegner-sound).
Die Mod liest die Felder über `Reflection::Property`, die Offsets stehen hier nur als Beleg.

| Was | Wert |
|---|---|
| Native Trefferbehandlung des Projektils (hinter `Projectile.OnValidOverlap`) | Funktion ab `0x5A1C310`; Einschlagsound über `PlayEventAtLocation` (`0x47B9D90`) bei `0x5A1CE54` |
| `AProjectile.bUseImpactSounds`, `UseRandomSoundFromArray` | `0x3C1`, `0x3C2` (bool) |
| `AProjectile.HitImpactSoundEvent`, `ImpactSoundEvents` | `0x3C8` (`UFMODEvent*`), `0x3D0` (Array) |
| `ACharacter.ReplicatedMovementMode` | `0x472` (gepackt: unter 16 untere drei Bits der Modus, 3 = `MOVE_Falling`) |
| `FDamageInformation.DamageCauser` | `0x1C` (`TWeakObjectPtr`), beim Projektiltreffer das Projektil |

## Loot-Aufnahme beim Client (`opt-loot-aufnahme-client`)

Build `26786272`, Reflexion zur Laufzeit (nur gelesen) und Disassembly, siehe
[Loot-Aufnahme beim Client](archive/GAME_ANALYSIS.md#loot-aufnahme-beim-client-opt-loot-aufnahme-client).

| Stelle | Wert |
|---|---|
| `ALootBase` | `LootClaimer` `0x2B8`, `InitialLootabilityDelay` `0x2C8` (float, bei Schrott, Benzin und Power-up 0,5), Größe `0x2D0`; `ILootableInterface` bei `+0x2A8` |
| `AScrapLoot.ScrapAmount`, `APowerUpLoot.CantBeLootedCooldown` | `0x2D0`, `0x2EC` |
| Power-ups (`opt-powerups-client`) | `APowerUpLoot::Loot_Implementation` `0x59B2250`, `UPowerupSlot::TryActivateSlot` `0x5A288B0`; Felder per Reflexion |
| `ULootAttractor` | `RadiusBuffFactor` `0xC0`, `AttractionRadius` `0xC4` (500), `StopAttractionTags` `0xD0`, `AttractedLoot` `0x100` (80 Byte), Größe `0x170`; je Spielerfigur einer, beim Client auch an der Figur des Mitspielers |
| `LootAttractor.RemoveAttractedLoot`, `AddAttractedLoot` | UFunctions, ein Parameter (Objektzeiger, 8 Byte), nativ `0x5736920`, `0x57321b0` |
| `ALootBase::Loot_Implementation` | `0x59B2140(LootableInterface, Looter)`: virtueller Aufruf Slot `+0x4E0` am Actor (`0x25F50A0`) mit `Looter+0xA8`, Ereignis `Client_PlaySound` (`0x57306A0`), dann GameState (`World+0x1B0`), Klassenprüfung und Aufruf `0x24E95F0` an `GameState[+0x3B0]+0xD0` mit dem Actor. **Vermutung:** Besitzer setzen und ein Delegate oder eine Sammelliste; wo der Host das Objekt wegnimmt, ist nicht belegt |
| Actor-Flagbyte `+0x58` der Loot-Objekte | `0x60`. **Vermutung:** Bit `0x10` ist `bReplicateMovement` und aus. Belegt ist, dass der Ort nach dem Spawn nicht repliziert |
| Zerstörtes Objekt bis zur nächsten GC | Objekt-Flags (`+0x08`) `0x40000000`, Flags im Objekt-Array `0x00200000` |
| `ALootSpot` | `LootSpawnRadius` `0x2E8` (float, 300 an `BP_EnvironmentObjectLootspot_C`), `MinSpawns`/`MaxSpawns` `0x318`/`0x31C`; `SpawnLoot` hat einen Parameter (8 Byte) |

## Waffensounds (`opt-waffen-sound`)

Build `26495302`, SDK und Disassembly, siehe [Waffensounds beim Client](archive/GAME_ANALYSIS.md#waffensounds-beim-client-opt-waffen-sound).
Die Mod hängt nur am Event-Wrapper von `PlayReloadSound` (Host), sonst nutzt sie die Felder und reflektierten Funktionen.

| Stelle | Wert |
|---|---|
| `UWeaponData` | `ClipSize` `0x6C`, `ProjectileClass` `0x80`, `ProjectileCount` `0x88`, `WeaponActorToSpawn` `0xB0`, `FireWeaponSoundEvent` `0xB8`, `ReloadWeaponSoundEvent` `0xC0` |
| `AHands` | `DefaultReloadSound` `0x330`, `AutoFire` `0x378` (Net), `CurrentRangedWeapons` `0x3B0`; ohne Reflexion: Feuern aktiv `0x318` |
| `UWeaponInstanceBase` | `WeaponData` `0x40` (ohne Reflexion gelesen in `FireIfPossible`) |
| `AHands::FireIfPossible` | `0x59278C0(Hands)`, Thunk `0x570D150`; startet bei `0x5927FE0` den Schusssound über `0x47B98D0` |
| `AHands::PlayReloadSound` (Event-Wrapper) | `0x5707870(Hands, Override)`, Prolog `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B FA`; ohne Blueprint-Überschreibung `jmp [vtable+0x740]`, sonst `ProcessEvent`; Aufrufer `0x5A45F5C` (Nachladen der Waffeninstanz, `WeaponData+0xC0` als Override) |
| `AHands::PlayReloadSound_Implementation` | `0x5939AA0(Hands, Override)`, vfunc `+0x740`, Thunk `0x5666D80`; `Override`, sonst `DefaultReloadSound`, am Ort der Root-Komponente |
| `AWeapon::TriggerWeaponShotFX_Implementation` | `0x5B1C760(Weapon)`, vfunc `+0x738` (`BP_Pistol_C`), Thunk `0x5667BE0`; Multicast, unzuverlässig |
| `UFMODBlueprintStatics::PlayEventAtLocation` | nativ `0x47B98D0(WorldContext, Event, const FTransform*, bAutoPlay)`; Parameter der UFunction 0x80 Byte, `Location` `0x10`, `bAutoPlay` `0x70`, Rückgabe `0x78` |

## Item-Fähigkeiten (`client-items-wirkung`)

Felder aus dem SDK beider Builds (`26495302`, `26669225`, gleich), eines ohne Reflexion. Keine Code-Stelle, kein Patch der Exe.

| Stelle | Wert |
|---|---|
| `UInventoryItemData` | `ItemEffectWrappers` `0x118` (`TArray<FItemEffectWrapper>`, Element `0xB0`) |
| `FItemEffectWrapperBase` | `Type` `0x00`, `StandardEffectTemplate` `0x08`, `GameplayEffect` `0x20`, `GameplayAbility` `0x48`, `ActivateGameplayAbilityOnGive` `0x50`, `TriggerableGameplayAbility` `0x51` |
| `FItemEffectContext` | `Character` `0x00`, `Item` `0x08`, `InventoryComponent` `0x18` |
| `UDDGameplayAbility` | `StartupInputTag` `0x3A0` |
| `UGameplayAbility` | `InstancingPolicy` `0xCF`, `NetExecutionPolicy` `0x198` (0 LocalPredicted, 1 LocalOnly, 2 ServerInitiated, 3 ServerOnly), `AbilityTriggers` `0x1A8`; ohne Reflexion: `CurrentActorInfo` `0x328` (Zeiger, auf beiden Builds gemessen) |
| `FGameplayAbilityActorInfo` (`0x48`) | `OwnerActor` `0x08`, `AvatarActor` `0x10`, `AbilitySystemComponent` `0x20` (schwache Zeiger: Index, Serial) |
| `UAbilitySystemComponent` | `OwnerActor` `0x3F8`, `AvatarActor` `0x400`, `ActivatableAbilities.Items` `0x520` (`TArray<FGameplayAbilitySpec>`, Element `0x108`) |
| `FGameplayAbilitySpec` | `Handle` `0x0C`, `Ability` `0x10`, `Level` `0x18`, `ActiveCount` `0x28`, `NonReplicatedInstances` `0x88`, `ReplicatedInstances` `0x98` |
| `DDGameplayAbilityWithState.SetupAbility` | Parameter `0x150`: `ActorInfo` `0x00` (`0x48`), `Spec` `0x48` (`0x108`) |
| `UGA_DelayedHeal_C` | `CachedCharacter` `0x3B0`, `CachedAbilityComponent` `0x3B8`, `CachedCommonAttributes` `0x4E0`, `OldHealth` `0x4E8`, `PulsesRemaining` `0x4F0` |
| `UItemShapeDefinition` | `Tiles` `0x28` (`TArray<FIntVector2>`), genutzt von `!equip` |

## Roboterarm (`client-roboterarm`)

Felder aus dem SDK von Build `26786272`, im Spiel gelesen. Keine Code-Stelle, kein Patch der Exe.

| Stelle | Wert |
|---|---|
| `UDDCharacterAttributeSet` | `ExtraHands` `0x100`, `OccupiedHands` `0x110` (`FGameplayAttributeData`: `BaseValue` `+0x8`, `CurrentValue` `+0xC`), Outer ist der PlayerState |
| `UInventoryItemInstance` | `ItemData` `0xE0`, `Broken` `0x110`, `Rarity` `0x118`, `IsInBackpack` `0x180`, `IsInStash` `0x181`, `IsReward` `0x182` |
| `FItemEffectWrapperBase` | `ForceGameplayEffectLevel` `0x28`, `ForceScalingGameplayEffectLevel` `0x29`, `GameplayEffectLevel` `0x2C`, `ScalingGameplayEffectLevel` (`UFloatData*`) `0x30`; `Type` 1 ist `GameplayEffect` |
| `URarityScalingFloatData` | `RarityMappings` `0x40`, `UsePlayerLevelScaling` `0x50` |
| `UGameplayEffect` | `Modifiers` `0x428` (`TArray<FGameplayModifierInfo>`, Element `0x338`) |
| `FGameplayModifierInfo` | `Attribute.AttributeName` (FString) `0x00`, `ModifierOp` `0x38` (0 additiv), `ModifierMagnitude` `0x40`: `MagnitudeCalculationType` `+0x0` (0 ScalableFloat), `ScalableFloatMagnitude.Value` `+0x8`, `.Curve.CurveTable` `+0x10`, `.Curve.RowName` `+0x18` |
| `UAbilitySystemComponent` | `ActiveGameplayEffects.GameplayEffects_Internal` `0x8D8 + 0x130` (`TArray<FActiveGameplayEffect>`, Element `0x328`, `Spec.Def` `+0x20`, `bIsInhibited` `+0x29C`); beim Client nur für den eigenen PlayerState gefüllt |
| `UCharacterEffectManager` | `EffectedSpecifications` `0xC0`, `EffectedBackpackSpecifications` `0xD0` (`FEffectedSpecification`, Element `0xF0`: `ItemInstance` `0x00`, `EffectWrapper` `0x08`, `EffectedItem` `0xB8`), `Character` `0xE0` |
| `APlayerState` | `PlayerId` `0x2AC`, `PawnPrivate` `0x320` |
| `UHandBarDisplay` | `CachedCharacter` `0x348`; `UpdateCurrentHandsBar(int32)`, `UpdateMaxHandsBar(int32)` |
| `InventoryEffectHelperLibrary.GetFreeHands` | Exec-Thunk `0x57105B0`, Implementierung `0x5968520` (liest `ExtraHands` `+0x100` und `OccupiedHands` `+0x110` des Attributsets), weiterer direkter Aufrufer `0x5A40C2E`; Parameter `0x10`: `Character` `0x00`, `ReturnValue` (int32) `0x08` |
| `FloatData.GetContextualValueForRarity` | Parameter `0x10`: `Rarity` `0x00`, `PlayerLevel` `0x08`, `ReturnValue` (float) `0x0C` |
| `DataTableFunctionLibrary.EvaluateCurveTableRow` | Parameter `0x30`: `CurveTable` `0x00`, `RowName` `0x08`, `InXY` `0x10`, `OutResult` `0x14` (0 gefunden), `OutXY` `0x18`, `ContextString` `0x20` |

## Zeitanfragen und Weltzeit (`boss-client-einfrieren`)

Build `26495302`, Disassembly und Speicherlesen am 19.11.2026. Ablauf siehe
[Stillstand des Clients nach dem Bosstod](archive/GAME_ANALYSIS.md#stillstand-des-clients-nach-dem-bosstod-boss-client-einfrieren). Die Mod
ruft `ClearAllRequests` und liest die Felder über Namen (Reflection), die RVAs dienen nur der Analyse.

| Funktion | RVA | Hinweis |
|---|---|---|
| `UTimescaleManager::RemoveRequest` | `0x46A5920` | Exec-Thunk `0x46A4BA0`. Entfernt den Eintrag; ist die Liste danach leer (`+0x50` gleich `+0x7C`), setzt es `ActiveRequester` auf null und wendet die Standardanfrage `+0x9C` an. Sonst Neuwahl, aber nur, wenn der Entfernte der aktive Anfragende war |
| Neuwahl der aktiven Anfrage | `0x46A6160` | `ActiveRequester = null`, beste Anfrage suchen, ohne Treffer Rückkehr ohne Anwenden |
| Beste gültige Anfrage suchen | `0x46A5F70` | Prüft je Eintrag den Weak-Zeiger (`0x1643700`), entfernt ungültige, sonst höchste Priorität (`+0x0C` im Element) |
| Anfrage anwenden | `0x46A62C0` | Faktor zwischen `AWorldSettings` `+0x3EC` und `+0x3F0` begrenzen, Zeitfaktor setzen (`0x2A8D080`), bei Pause oder kleinstem Faktor die Pause setzen (`0x2A8CFF0`), Zustand in `+0x98` |
| `UTimescaleManager::ClearAllRequests` | Exec-Thunk `0x46A4A30` | ruft `0x46A5520` |
| `UTimescaleManager::RequestTimescale` | Exec-Thunk `0x46A4C30` | **[Vermutung]** native Funktion `0x46A5B80` (liegt direkt hinter `RemoveRequest`, vergleicht die Priorität mit der aktiven Anfrage) |

| Klasse | Feld | Offset |
|---|---|---|
| `UTimescaleManager` | ActiveRequester, TimeRequests (Daten, Plätze), Belegungsbits (inline, ausgelagert), freie Plätze | `0x40`, `0x48`, `0x50`, `0x58`, `0x68`, `0x7C` |
| `UTimescaleManager` | Pausenzustand, Standardanfrage (`FTimeRequest`) | `0x98`, `0x9C` |
| Element von `TimeRequests` | Weak-Zeiger (Objektindex, Seriennummer), Faktor, Priorität, Pause | `0x00`, `0x04`, `0x08`, `0x0C`, `0x10` (Größe `0x1C`) |
| `UWorld` | TimeSeconds, UnpausedTimeSeconds, RealTimeSeconds, AudioTimeSeconds | `0x858`, `0x860`, `0x868`, `0x870` (`double`). **[Vermutung]** Zuordnung nach der üblichen Reihenfolge und dem Verhalten: Bei pausierter Welt steht `0x858`, `0x868` läuft immer. Auf `26669225` dieselben Offsets gemessen |
| `UObject` | Index im Objekt-Array | `0x0C` (`int32`), damit löst `pause_state.py` den Weak-Zeiger auf, ohne die Seriennummer zu prüfen |

Die Felder `0x48`, `0x50`, `0x58`, `0x68` und `0x7C` gelten nach der Kontrolle am Rundenende (je zwei Anfragen, `GS_DDMissionState_C`
und `WP_Round_Stats`) auch auf `26669225`. Ein verwaister Eintrag erscheint in `pause_state.py` mit dem Namen des Objekts, das den
Platz im Objekt-Array inzwischen belegt (gesehen: eine `Function`, ein `BorderSlot`).

## Phasenbezogene Boss-Leiste (`opt-boss-phasenleiste`)

Build `26786272`, per Reflexion und Disassembly im laufenden Spiel gelesen (21.11.2026). Die Mod löst die reflektierten Felder zur
Laufzeit auf; fest sind nur die mit „fest“ markierten Stellen.

| Stelle | Wert |
|---|---|
| `UDDBossObjective` phasenbezogen | `+0x98`, ein Byte, nicht reflektiert (fest). Geschrieben von `StartBossObjective` |
| `BossfightSpawnPoint::StartBossObjective` | Thunk `0x566B060`, Rumpf `0x58CBAC0`: Objective anlegen (`0x58E0190`, ohne Autostart), bei `0x58CBC2D` `[Spawnpunkt+0x528]` nach `[Objective+0x98]`, dann `AddBossEnemy` nativ (`0x5A06B90`) mit `SpawnedBoss` und Anmelden am Subsystem (`0x5907F70`) |
| `ABossfightSpawnPoint` | `SpawnedBoss` `0x498`, `BossComponent` `0x4A0`, `BossEnemyType` `0x520`, `IsObjectivePhaseBased` `0x528`, `BossObjectiveClass` `0x530`, `CurrentBossObjective` `0x550` |
| `UBossSpawnLookup` (`DA_BossSpawnLookup`) | `BossSpawnInfos` `0x28` (`TArray<FBossSpawnInfo>`) |
| `FBossSpawnInfo` (0x68, fest) | `BossID` `0x0`, `IsEndBoss` `0x8`, `BossEnemyType` `0x10` (Soft-Verweis), `SpawnPointClass` `0x38` (Soft-Klasse), `OptionalContentLocker` `0x60` |
| Soft-Verweis (0x28, fest) | Paketname `+0x8`, Assetname `+0x10` (je `FName`) |
| `UEnemyType` | `EnemyBlueprint` `0x128` (Soft-Klasse), `IsBoss` `0x1D2` |
| `AEnemyBase` | `MySpawner` `0x878`, `Type` `0x9B0` (beide beim Client leer) |
| `UAbilitySystemComponent` | `ActiveGameplayEffects` `0x8D8` (beim Client leer), `GameplayTagCountContainer` `0xF18` (0xF0); darin die eigenen Tags als `TArray<FGameplayTag>` bei `+0xC8` (fest), also `0xFE0` |
| Einträge der Tabelle | `spike`/`SpikeBoss`, `Franky`/`FrankensteinBoss`, `BlobBall`/`BlobBallBoss`, `ballerina`/`BallerinaBoss`, `laz`/`LazyBoss`, `Endboss`/`HQBoss` (Klasse `BP_HQ_Endboss_C`); Spawnpunkte `BP_<Typ>SpawnPoint_C` unter `/Game/DDSurvivors/Blueprints/Enemies/Bosses/` |

## Boss-Leiste aller Bosse (`opt-endboss-leiste`)

Per Reflexion im laufenden Spiel gelesen, auf beiden Builds (`26495302`, `26669225`) gleich. Die Mod nutzt davon nur die bisherigen Felder
aus `gegner-alle` (oben); der Rest ist Befund für `tools/spike/boss_hp.py` und spätere Arbeit an der Phasenanzeige.

| Stelle | Wert |
|---|---|
| `UDDObjective` | `OnProgressChanged` `0x28`, `TargetValue` `0x68`, `CurrentValue` `0x70` (int64), `CachedWorld` `0x78` |
| `UDDBossObjective` | `TrackedBosses` `0xA0`, `WeakBossComponent` `0xB0`, `PhaseMarkers` `0xB8` (`TArray<float>`, Anteil am Maximum), `bUseAlternateBar` `0xC8`, `MaxHealth` `0xD0`; UFunction `OnPhaseChanged(LastPhase, NewPhase)` |
| `UDDObjectiveSubsystem` | `CurrentObjective` `0x60`, `ObjectiveInstances` `0x68`, `ObjectiveTypeToInstanceMap` `0x78` |
| `UBlockadeEventComponent` (`26786272`, per Reflexion) | `ObjectiveClass` `0xC8`, `ObjectiveSubsystem` `0x100`, `ObjectiveInstance` `0x108` (nur beim Host gesetzt), `CachedSpawner` `0x128`; `UDDObjectiveWidget.CurrentObjective` `0x380` |
| `UBossComponent` | `OnNextPhase` `0xC0`, `HealthCeilValue` `0xE0`, `EnemyBase` `0x118`, `BossAIController` `0x180` (nur Host), `PhasePercentages` `0x220` (`TArray<float>`) |
| `UDDEnemyAttributeSet` | `Phase` `0x40` (`FGameplayAttributeData`, Wert bei `+0xC`) |
| Phasenmarken je Boss | SpikeBoss 0,5; Ballerina 0,5; Frankenstein 0,65; BlobBall 0,7; HQ-Endboss 0,8 und 0,4 |
| `CreateAndStartObjective` (Thunk) | `26669225`: `0x56BAB70`, ruft `0x58DED20`, das ruft `0x163B300` mit einem `FStaticConstructObjectParameters`-artigen Block (Klasse bei `+0x0`, Outer bei `+0x8`); dort liest `+0x163B33F` `[Klasse+0xD8]`. **[Vermutung]** `StaticConstructObject_Internal` und `ClassFlags`, ohne Symbole nicht belegt |

## Spielerliste des Sensenmanns (`opt-host-absturz-trennung`)

Build `26786272`, aus Disassembly und Absturzbericht des Hosts. Die Mod nutzt davon nur `Players` (`src/Game/RemoteP2Patches.cpp`).

| Stelle | RVA | Hinweis |
|---|---|---|
| Zeitgeber des `UReaperComponent` | `0x589A650` | kleinster Abstand der Spieler zum Sensenmann; `mov rax,[rcx]` bei `0x589A8A0`, `mov rdx,[rax+1B8h]` bei `0x589A8A3` ohne Nullprüfung, Absturzadresse des Hosts |
| Weitere Schleifen über `Players` ohne Nullprüfung | `0x5885E50`, `0x58860A6` | nicht als Absturz belegt |
| Schleifen mit Nullprüfung | `0x5878FF0`, `0x5885980` | `EndPlay` und Entfernen |
| Figur aus `Players` nehmen | `0x58858F0` | `(this, Controller)`, liest `Controller+0x2E8` (Pawn), ohne Figur sofort zurück; Entfernen über `0x588AB30` |

| Klasse | Feld | Offset |
|---|---|---|
| `UReaperComponent` | Reaper, Players (`TArray<ADDCharacter*>`: Daten, Num `+8`, Max `+0xC`) | `0x168`, `0x178` |
| `AActor` | RootComponent | `0x1B8` |

## Sensenmann (`karte-nach-labyrinth-absturz`)

Build `26786272`, aus Disassembly, SDK und Absturzbericht. Eine Tabelle `RvaMap26786272.inc` gibt es nicht mehr, `26786272` ist der
Referenz-Build; die Adressen stehen direkt hier und in `src/Game/ClientPatches.cpp`.

| Stelle | RVA | Hinweis |
|---|---|---|
| `UReaperComponent::BeginPlay` | `0x5871F20` | Vtable-Slot 125 (`+0x3E8`), Eintrag bei Datei-Offset `0x95A51D0` |
| GameMode merken | `0x5872149` | `mov [rdi+188h],rbx`, Sprung der Mod in den Wächter |
| Bindung `OnNewPlayerSpawned` | `0x5872160` bis `0x587216D` | `lea rcx,[rbx+340h]`, `call 0x46985F0`; Rücksprung `0x5872172` steht in der Aufrufliste |
| Bindung `OnPlayerDespawned` | `0x587218F` | `lea rcx,[rbx+350h]` |
| Weiter mit GameMode | `0x5872150` | Ziel des Wächters, wenn `rbx` gesetzt ist |
| Hinter beiden Bindungen | `0x587219B` | Ziel des Wächters ohne GameMode: Zeitgeber für den Ton (`+0x210`), Konsolenbefehl (`+0x208`) |
| `UReaperComponent::EndPlay` | `0x5878ED0` | Vtable-Slot 126, prüft `GameMode` selbst (`test r14,r14` bei `0x5879073`) |
| Delegat binden (`AddDynamic`) | `0x46985F0` | ruft `0x15C03F0`; dort `cmp [rcx+8],edi` bei `0x15C0407`, Absturzadresse |
| `AActor::BeginPlay` (Komponenten) | `0x25DDAD0` | `call [rax+3E8h]` bei `0x25DDC95` |
| `AReaperSpawner`, Zeitgeber stellen | `0x58CC8B0` | `(this, float Minuten, bool ab Kartenstart)`, Timer-Handle `+0x538`, Startzeit `+0x530` |
| `AReaperSpawner`, Start nach dem Laden | `0x58BD820` | stellt den Zeitgeber auf `SpawnAfterMinutes`, wenn `+0x528` gesetzt ist |
| `AReaperSpawner`, Sensenmann erzeugen | `0x58C9E20` | nur mit `+0x528`, setzt `+0x529`, ohne Autoritätsprüfung; Hook der Mod, beim Client ohne Wirkung |
| Konsolenbefehle registrieren | `0x58A8B70` | `SpawnReaper`, `SetSpawnReaperAfterMinutes`, `KillReaper`; im Shipping-Build ohne Wirkung (gemessen) |
| Nach dem Erzeugen (`opt-sensenmann-ansage-client`) | `0x58CA1EF` bis `0x58CA3D7` | `reaper+0x878` = Spawner, Broadcast `OnReaperSpawned` (`0x24E95F0`), Ton (`0x47B9D20`), Sprechblase (`0x5A53780`), dann `+0x529` = 1 |
| `UFMODBlueprintStatics::PlayEvent2D` | `0x47B9D20` | Einheits-Transformation aus `.rdata`, dann `PlayEventAtLocation`; die Mod ruft die UFunction `PlayEvent2D` |
| `UCharacterSpeechSubSystem::TriggerSpeechDefinition` | `0x5A53780` | `FAdditionalSpeechData` des Sensenmanns: `UseAbsolutePosition` 1, `ScreenLocation` (-1, -1) aus `0x839B830`, `ScreenPercentages` (0,5, 0,75) aus `0x8A52A40`, `TweenTime` 0,5, `TweenType` 8 |

| Klasse | Feld | Offset |
|---|---|---|
| `UReaperComponent` | Reaper (`AEnemyBase`), ReaperASC, Players, GameMode, PlayerCameraWorldSubsystem | `0x168`, `0x170`, `0x178`, `0x188`, `0x190` |
| `ADDMissionGameMode` | OnNewPlayerSpawned, OnPlayerDespawned (Delegatlisten) | `0x340`, `0x350` |
| `AReaperSpawner` | SpawnAfterMinutes (Float, 12), ReaperEnemyType, PlayerLocations | `0x4A8`, `0x4F8`, `0x518` |
| `AReaperSpawner` | ShouldSpawnReaper, WasReaperSpawned (aus den Exec-Funktionen `0x5795DB0`, `0x579C4A0`) | `0x528`, `0x529`; `0x529` in `Offsets.h` (`AReaperSpawner::WasReaperSpawned`), nicht reflektiert |
| `AReaperSpawner` | OnReaperSpawned, ReaperSpawnedSpeech, ReaperSpawnedSoundEvent (reflektiert, die Mod liest sie über `Reflection`) | `0x498`, `0x4F0`, `0x500` |
| `WBP_Stopwatch_C` | IsReaperActive (nur Lesewerkzeug `tools/spike/reaper_state.py`) | `0x484` |
| `UEventMapSetupGenerator` | DisableReaperSpawning | `0x29` |
| Dieselbe Aufrufkette je Build (Absturz-Stack, `boss-karte-absturz`) | `26495302`: `+163b33f`, `+58de4b1`, `+56ba4bb`; `26669225`: `+163b33f`, `+58deda1`, `+56bac4b`; `26786272` (21.11.2026): `+163b33f`, `+58e0221`, `+56bad7b`. Darüber auf `26495302` und `26786272` `+1527c28`, `+160c55b` und die Rahmen der Mod (für `26669225` sind nur die ersten drei notiert) |
| Outer und Flags (`26786272`, gemessen) | `DDObjectiveSubsystem` einmal, Outer `GI_DDMissionGameInstance_C`; jedes `DD_BaseBossObjective_C` hat das Subsystem als Outer und bleibt über Reisen liegen; `WI_ObjectiveDisplay_C` der laufenden Welt hat Outer `WidgetTree` < `WP_UI_C` < GameInstance, `ObjectiveManager` `0x378` gesetzt; die Vorlage im `WidgetTree` der Klasse `WP_UI_C` (Flags `0x280008`) hat keinen Manager |

## HUD-Porträt (`opt-portraet`)

Build `26786272`, SDK und Speicherlesen. Lesewerkzeug `tools/spike/portraits.py`, Befund unter
[HUD-Porträt](archive/GAME_ANALYSIS.md#hud-porträt-opt-portraet). Die Mod nutzt keinen dieser Werte.

| Klasse | Feld | Offset |
|---|---|---|
| `WP_PlayerPortrait_C` | ColorableBackground, BlinkingChar, Player_Controller, FlipIfPlayer2, IndexFindAttempts | `0x330`, `0x340`, `0x348`, `0x350`, `0x354` |
| `WP_PlayerOverlay_C` | WP_PlayerPortrait | `0x340` |
| `UImage` | Brush (`FSlateBrush`, ResourceObject `+0x38`), ColorAndOpacity | `0x180`, `0x240` |
| `UMaterialInstance` | Parent, VectorParameterValues (Element `0x30`, Wert `+0x10`), TextureParameterValues (Element `0x28`, Wert `+0x10`) | `0x170`, `0x200`, `0x220` |
| `APlayerController` | Player (`LocalPlayer` oder Netzverbindung) | `0x348` |
| `UPlayerColorDeveloperSettings` | AllPlayerColors (`TArray<TSoftObjectPtr>`, Element `0x28`: Blau, Grün) | `0x38` |
| `UPlayerColorDefinition` | PrimaryColor, ShadowColor | `0x28`, `0x38` |

## Routenkarte (`opt-routenkarte`)

Reflexion und Disassembly am 26.11.2026, [Fallakte](faelle/opt-routenkarte.md). Die Mod löst die Felder per Reflexion auf.

| Stelle | RVA oder Offset | Hinweis |
|---|---|---|
| `FCurrentRunInfo` (`0xE8`) | Seed `+0`, PermanentThreatLevelIncrease `+4`, CurrentRoute `+8`, PreviousRoute `+0x48`, ChosenMissionIndexes `+0x88`, ForcingCategoryProgressSnapshot `+0x98` | in der GameInstance bei `0x2A0` |
| `FRoute` (`0x40`) | RouteMissionStructureIdentifier `+0` (Gruppe, Route je int32), MissionChain `+8` (`FRouteMission` je `0x290`, Biom `+0x1A8`), CurrentMissionIndex `+0x18`, CachedCurrentMissionIndex `+0x1C`, IsEndOfMissionChain `+0x20`, bIsSpecialRun `+0x21`, SpecialRunId `+0x24`, Position `+0x2C`, LinkedNextMissionIndexes `+0x30` | PreviousRoute ohne Missionen: Kennung ungültig |
| `UMissionGenerationSubsystem` | CachedMissionStructure `+0x30` (`FPossibleMissionGroup` je `0x20`: Day `+0`, Biome `+8`, PossibleRoutes `+0x10` als `FRoute`) | `CurrentRoute` ist eine Kopie von `Struktur[Gruppe].PossibleRoutes[Route]` |
| `UBusPanel` | MissionChoicesPanel `+0x330`, MissionChoiceBackButton `+0x338`, Merker „Karte überspringen“ `+0x358` | |
| `UBusPanel::OpenPanel`, `OpenMapIfRequired` | `0x5ABA540`, `0x5ABA2D0` | Exec-Thunks `0x5698120`, `0x5698100`. Rollenprüfung in OpenPanel bei `0x5ABA627` (vtable `+0x2C8`, `cmp byte ptr [rax+168h], 3`, `jne` bei `0x5ABA63A`) |
| `UMissionChoicePanel::SetChoices` | `0x5AC0820` | Exec-Thunk `0x57553C0`; liest Seed, CurrentRoute und ChosenMissionIndexes der GameInstance |
| `UMissionGenerationSubsystem::GetMissionStructure` | `0x58EFD10` | `(Subsystem, TArray* Out, int32 Tag)`, baut den Cache bei jedem Aufruf neu |
| Route setzen | `0x59056C0` | `(GameInstance, const FRoute&)`: PreviousRoute = CurrentRoute, CurrentRoute = neu |
| `LoadMapByInformation`, `LoadNonMissionMap` | `0x5B1B260`, `0x5B1B4F0` | Route setzen, reisen: Klick auf Knoten bzw. ins Hauptmenü |
| `WP_UI_C.OnThreatLevelChanged_Event` | `(Old, New)` je int32 | setzt die Zahl unter der Stoppuhr |
| `FRoute::operator=`, Abbau `FRoute`, Abbau `FPossibleMissionGroup` | `0x57487D0`, `0x56ADFB0`, `0x56ADF20` | Abbau je `(Data, Num)` |
| `SetCurrentRunSeed` (hinter `DD_SetCurrentRunSeed`), `FMemory::Realloc` | `0x58E5030`, `0x1304360` | SetCurrentRunSeed leert den Struktur-Cache und setzt `+0x2A0` |

## Werte der Rundenübersicht (`opt-ergebnis-werte`)

Disassembly und Speicherlesen, Ablauf in der [Fallakte](faelle/opt-ergebnis-werte.md). Die Mod rechnet die Container über `CurrentGameData` (`0xD0`, `0xC8` Byte, zuerst `TimeIdentifier`).

| Stelle | RVA oder Offset | Hinweis |
|---|---|---|
| Gesamtwerte im `UDDGameStatsSubsystem` | `0x198` | `TMultiMap<FMissionTimeIdentifier, FGameStat>`, Element `0x20`: Tag, Teilmission, Typ `+8`, Wert `+0x10` |
| Werte je Spieler | `0x1E8` | `TMap<int32, Container>`, Element `0x60`, Container `+8` |
| Suchen, Erhöhen (Typ 0 und 4: Maximum), Spieler-Container | `0x58EBFD0`, `0x58F45A0`, `0x58D56F0` | `(Container, Typ, Tag)`, `(Container, Typ, Tag, Erhöhung)`, `(Map, Index, Index*)` |
| `GetGameStat`, `IncrementGameStat`, dessen Teil je Spieler | `0x58EF260`, `0x58F4420`, `0x58F4520` | Increment meldet danach über `0x58FD520` (Vermutung: `ExecuteStatNotification`) |
| `OnRoundChanged`, `StopTracking`, `StartNewDay`, `OnRunStarted` | `0x58FC4B0`, `0x5909010`, `0x5907E70`, `0x5900A00` | Tagesend-Buchung; Tag `+0xD0` hochzählen; alles leeren |
| `GenerateStats`, Aufruf von `WasFinalMission` (`0x590D930`) darin | `0x5AE3510`, `0x5AE367D` | Summen aller Tage bei letzter Mission oder allen Figuren tot |
| Stempel in `GenerateStats`: Merker alle tot, Routenvergleich (`opt-rundenstempel`) | `0x5AE3676` (`[rsp+41h]`), `0x5AE3D84` | Current ≠ Cached: Event-Stempel (`0x5AD6CD0`) statt `SetupDayStamp` (`0x5AFE0E0`, Tag 0-basiert) |
| `TriggerEndRound`, Ende | `0x5909FE0`, `0x590A1E4` | Cached = Current, Current = clamp(Current+1, 0, Kette-1). GI: Current `0x2C0`, Cached `0x2C4` |
| `WP_Round_Stats_C` Day8Stamp…Day1Stamp; `URoundEndSticker` Sticker, Event, Restbilder | `0x4D8`…`0x510`; `0x328`, `0x330`, `0x360` | Bilder aus Figur 0 des `CharacterSelectionManager` (`+0x120` der Definition) |
