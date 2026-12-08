# Inventar, Lager, Airdrop und Handel

Gilt für Build `26786272`.

## Überblick

- Koop-Modus (`coop-modus-wahl`): Der Host wählt im Overlay (F8) über „Create lobby“ zwischen „Own inventories“ (Standard) und
  „Shared inventory“. Der Modus steht in den Lobby-Daten (`ddcoop_mode`), jeder Client liest ihn beim Beitritt; Host und Client
  zeigen ihn im Overlay und schreiben ihn ins Log. Fest ist er ab „Create lobby“ bis zum Ende der Sitzung und während eines Runs
  (außerhalb von Hauptmenü und MetaBase). **Ist-Zustand:** Ein geteiltes Inventar gibt es noch nicht, im Modus „Geteiltes Inventar“
  hat weiter jeder Spieler sein eigenes Inventar wie unten beschrieben; das Konzept dafür steht in [Geteiltes Inventar](../KOOP_INVENTAR.md). Der Modus steht nicht im Spielstand: Nach einem Neustart des
  Spiels steht er auf „Eigene Inventare“, im Hauptmenü ist er wieder wählbar. **Vermutung, nicht geprüft:** Setzt der Host einen
  gespeicherten offenen Run nach dem Hauptmenü fort, kann er ihn so mit einem anderen Modus weiterspielen
  ([Kontrollprotokoll](../CONTROL_PROTOCOL.md#koop-modus-mod-kompatibilität-23)).
- Inventar-Unterobjekte laufen über den klassischen Replikationspfad.
- Der Client bearbeitet sein Inventar lokal mit den nativen Abläufen. Beim Bestätigen schickt er einen Edit, den der Host als einzige Autorität übernimmt oder ablehnt (Airdrop-Auswahl, Lager, Händler, Werkbank, Kopierladen).
  Der Edit nennt je Item Platz, Daten und den Zustand zu Beginn (Seltenheit, kaputt); der Host ordnet damit jedes Item einer eigenen Instanz zu, auch wenn die Reihenfolge beim Client abweicht.
  Rezepte der Werkbank prüft der Host wie das Spiel: jede Zutat mindestens in der Seltenheit des Rezepts und nicht kaputt. Eine Reparatur bucht er nur, wenn der Client sie meldet.
  Lehnt der Host ab, fällt die ganze Bearbeitung auf den Ausgangsstand zurück, in der ursprünglichen Reihenfolge ([lager-rezepte-client](../faelle/lager-rezepte-client.md)).
- Kopierladen (`opt-kopierladen`): Eine Kopie des Clients geht sofort als Edit an den Host. Der Host kopiert seine eigene Instanz des Originals
  (Daten, Seltenheit, Zustand), legt sie im Inventar des Clients ab und bucht den Preis des Panels; die Kopie repliziert wie jede Vergabe
  ([Kopierladen beim Client](../../src/Game/README-HANDEL.md#kopierladen-beim-client)).
- Kartenkisten (`client-truhe-fehlt`): `BP_MAIN_lootbox2_C` und die Varianten `BP_INST_lootbox1_C`, `…_lootcardboard_C`, `…_lootmilitaryCrate_C`,
  `…_loottoolbox_C` erzeugt nur der Host (`BP_MapCratesSpawner_C`, eingestellt auf 1 bis 3 je Karte). Er schaltet ihre Actor-Replikation ein, der Ort
  kommt nativ an; eine geöffnete Kiste bleibt stehen. Öffnen und Inhalt laufen nur beim Host, auch wenn die Client-Figur die Kiste berührt. Den Öffnungszustand
  trägt der Host in die Kistenliste des Fortschrittsbilds ein ([Kontrollprotokoll](../CONTROL_PROTOCOL.md#kartenkisten-mod-kompatibilität-26)).
  Öffnet der Host eine Kiste, die der Client geschlossen gesehen hat, spielt der Client Deckel-Animation und Ton selbst. Erreicht die Spur
  der Deckel-Timeline `SpawnLootProgressThreshold`, startet er wie `SpawnLoot` beim Host den Ausstoß `NS_LtBox_Open`, ohne Inhalt, und ruft
  `SetIsOpened`; die Schwelle prüft er jedes Bild (`TickMapCrateOpenings`). Danach nimmt er den leuchtenden Inhalt
  (`NS_LtBoxSquare_Opened_Common`) weg, den beim Host der Blueprint nur mit Autorität zerstört. Eine schon offene Kiste zeigt er ohne
  Animation offen. Den Seltenheitsschimmer der geschlossenen Kiste (Niagara-Parameter `RarityColor`) färbt der Client mit der Seltenheit,
  die der Host im Bild mitschickt. Das passende Seltenheits-Asset sucht der Client bei Bedarf in einem über 16 Frames verteilten Durchlauf für alle Kisten.
- Die Airdrop-Auswahl läuft ohne Koop-Modus für beide: Der Host schickt das Sitzungsbild, der Client wählt lokal.
  Bei gewürfelten Kisten bekommt jeder Client eigene Choices (`airdrop-auswahl-je-spieler`, im Spiel mit einem Client geprüft): Der Host merkt
  die Argumente jedes nativen Wurfs und würfelt je Client mit denselben Argumenten, nur mit eigenem `SeedModifier` (`ClientRewardSeed`,
  fest je Peer). Kisten mit festen Choices und ein Wurf ohne Ergebnis bleiben bei den Choices des Hosts.
- Rucksack-Platte beim Client (`rucksack-platte-client`): Das Panel zeichnet die Platte hinter den Feldern aus `PlacedBagWrappers`.
  Diese Einträge legt nur der Server in `CreateDefaultBackpack` an, sie replizieren nicht. Der Client trägt für jedes eigene Feld ohne
  Eintrag einen nach, mit denselben nativen Funktionen, vor dem Aufbau des Panels und danach alle 500 ms für später ankommende Felder.
  Felder aus Rucksäcken, die der Host angelegt hat, bekommen dabei das Einzelfeld-Bild statt des Rucksackbilds.
- Inventar-Panel beim Client (`airdrop-auswahl-absturz`): Nach jedem Laden baut der Client das Inventar-Panel des HUD auf, bevor PlayerState
  und Inventar repliziert sind. Die native Init holt das Inventar nur einmal je Widget. Darum hält die Mod sie beim Client zurück, bis das
  Inventar auflösbar ist, und holt dann Init und `SetupInventory` nach (Log „Init von … nachgeholt“, auf einem PC nach 0,04 bis 0,15 s).
  Solange eine Init wartet, öffnet der Client keine Airdrop-Auswahl. `SetupInventory` und `ForceUpdateFromComponent` lassen den Aufbau
  ohne Inventar weiter aus. Der native Aufruf zum Öffnen einer Airdrop- oder Level-up-Auswahl wartet ebenfalls auf das Panel-Inventar.
  Sobald es da ist, holt die Mod den neuesten Aufruf je Panel mit denselben Items und derselben Stufe nach, solange Panel und Items in derselben Spielsitzung noch leben.
- Item-Fähigkeiten der Client-Figur (Heil-Kit, Granate, Roboterarm) laufen beim Host, weil das Spiel sie nur für lokal gesteuerte Figuren ausführt.
- Hände-Wirkungen der Items (`opt-haende-vorschau-items`): Hantel und Hand des Blutes (`ItemEffectReduceRequiredHands`) senken die Hände
  einer Waffe über einen Abzug je Rucksackfeld im Welt-Subsystem `HandReductionTileSubsystem`, auf ihren Selektorfeldern
  (`GetSelectorTilePositions`) im eigenen Rucksack. Die Plasmahand (`BP_Effect_BuffOtherItems_IgnoreHandRequirements_C`) gibt jedem anderen Item
  in allen Rucksäcken den Buff „Hände ignorieren“, auch den Waffen des Mitspielers. Beides legt nur der Host beim Ausführen der Itemwirkungen
  an, beides repliziert nicht. Der Client spiegelt es aus dem Rucksack-Stand aller Spieler (`HandEffects.cpp`), jede Sekunde bei Änderung und
  vor jeder Hände-Vorschau, damit `GetHandsRequiredForItem` in Panel, Vorschau und Run wie beim Host rechnet. Die belegten Hände bucht
  weiter der Host. Werte mit Seltenheit, Stufe oder Skalierung spiegelt der Client nicht (bei diesen drei Items fest 1). Vergleich ohne
  Spiegel: `DDCOOP_HAND_EFFECTS_NATIVE=1`.
- Power-ups (`opt-powerups-client`): Die Slots aller Figuren füllt und löst der Host aus, Power-up-Fähigkeiten (Dosenessen, Level-Up) stellt
  er vorher auf `ServerOnly`. Der Client bucht beim Aufsammeln nichts, zeigt den Slot-Stand des Hosts (`0xE00`) und meldet das Auslösen
  eines eigenen Slots (`0xE01`); Taste, Klang und Anzeige bleiben lokal ([Kontrollprotokoll](../CONTROL_PROTOCOL.md#power-ups-mod-kompatibilität-22)).
  Die Taste und die Slot-Leiste im HUD bindet das Spiel beim Netz-Client oft nicht an das Inventar; der Client bindet beide dann selbst
  nach (`client-powerup-taste`, [Fallakte](../faelle/client-powerup-taste.md); `client-powerup-anzeige`,
  [Fallakte](../faelle/client-powerup-anzeige.md)).
- Ein Desync-Melder vergleicht offene Bearbeitungen mit dem Stand des Hosts.
- Wiederbeitritt und Hot Join (`wiedereintritt-inventar`): Der Host merkt sich das Inventar des Clients je Steam-Identität und ersetzt nach
  einer Trennung das Startinventar des neuen PlayerState damit, mit denselben nativen Funktionen wie bei einem Edit. Keine Nachricht. Der
  Schrott ist ein gemeinsames Konto der Mission und bleibt beim Host; die neue Figur beginnt mit der Rüstung ihrer Startausrüstung, und nach der Rückgabe setzt der Host die Punkte wieder so hoch, wie sie beim Trennen waren (höchstens das Maximum, er nimmt nichts weg; `ArmorPolicy.h`). Auf der Routenkarte steht die neue Figur bis zum Missionsbeginn bei 0 Rüstung, ohne Anzeige; dann füllt das Spiel auf. Schlüssel
  ist das Steam-Konto hinter dem Peer (`Net::Transport::PeerAccount`).
  Als Trennung gilt auch ein neues Inventar in derselben Welt des Hosts, ohne Lücke am Kontrollkanal (`disconnect` und `open` mit `-Tunnel Mod`, `loopback-wiederbeitritt-inventar`); ein neues Inventar in einer neuen Welt (Reise, neuer Tag) übernimmt der Host ohne Rückgabe. Powerups und Item-Modifikatoren sind nicht enthalten
  ([Fallakte](../faelle/wiedereintritt-inventar.md)).
- Wiederbeitritt in eine offene Airdrop- oder Level-up-Auswahl, auch im selben Client-Prozess (`loopback-wiederbeitritt-offene-auswahl`):
  - Eine lokale Bearbeitung gilt nur in ihrer Welt. Wechselt der Client die Welt, vergisst er Bearbeitung und Auswahl (`OutlivedWorld`); sonst verwürfe er die Server-RPCs seiner neuen Figur.
  - `ServerShortTimeout` geht immer an den Host. Ohne diesen Aufruf kam der Client in der Pause nicht herein.
  - Der Client öffnet die Auswahl erst, wenn sein Rucksack Felder hat, spätestens nach 5 s (`MayOpenChoice`).
  - Bekommt er vom Host noch sein gemerktes Inventar zurück, folgt das Angebot erst danach, höchstens 20 s später (`HoldOffer`). Andersherum nähme die Rückgabe das gewählte Item wieder weg.

## Schrott, Seltenheit und Bearbeitung im Einzelnen

- Schrott-Haufen bucht nur der Host. Sammelt die Client-Figur einen ein, laufen beim Client nur Anziehen, Klang und Delegates; den Kontostand bekommt er über `0x309` (`InventoryPatches.cpp`, `ScrapLootMayCredit`). Während einer Bearbeitung zeigt der Client den Stand des Hosts plus eigene Erlöse minus eigene Kosten. Fehlt im Lager beim Bestätigen Schrott, bestätigt er nicht; ein zweites Bestätigen ohne genug Schrott nimmt die Bearbeitung zurück. Nach einer Ablehnung oder einem Abbruch gilt sofort der letzte Stand des Hosts (`InventoryEditPlan.h`, `ScrapCovers`, `OnLagerConfirm`).
- Seltenheit repliziert nicht. Der Host schickt die Seltenheiten des Client-Inventars als `0x308`, der Client setzt sie nur, wenn weder eine Bearbeitung offen noch ein Edit unterwegs ist. Ohne sie würde das Panel beim Ablegen auf ein gleiches Item nie aufwerten (`RewardPatches.cpp`, `ApplyRarities`).
- Im Lager beginnt schon der erste Inventar-RPC des Clients die lokale Bearbeitung, auch Ablegen, Drehen oder Feldbelegung. Eine Aufwertung, ein Verkauf oder eine Reparatur nach dem Bereit nimmt das Bereit zurück und beginnt eine neue Bearbeitung (`ClientReopensLager`). Beim Zurückrollen verwirft der Client fremde RPCs, seine eigenen laufen nur lokal (Phase `Reverting`); Pivot und Drehung von Items außerhalb des Rucksacks setzt er auf den Ausgangsstand zurück (`InventoryEdit.cpp`).
- Ein zurückgehaltenes Bestätigen in Lager oder Airdrop-Auswahl holt die Mod nur nach, wenn das Panel noch dasselbe lebende Objekt in derselben Welt ist (Platz und Serial), sonst verwirft sie es (`HeldPanelUsable`).
- Händler-Event: Der Client öffnet das Händler-Panel bei sich, der Host übergeht Betreten und Verlassen des POI durch die Remote-Figur. Außerhalb von Lager und Airdrop-Auswahl beginnt eine Stations-Bearbeitung mit der ersten Aufwertung, dem ersten Verkauf oder der ersten Reparatur und endet, wenn kein Inventar-Panel mehr offen ist; dann geht der Edit an den Host. Ein Kauf ohne offenes Inventar-Panel geht sofort als eigener Edit an den Host (`TryBuyHook`). Automaten (`ManuallyCallClearAndAdd`) bleiben nativ.
- Desync-Melder: Bei offener Bearbeitung meldet der Client Inventar und Gegner nicht als stabil, der Host vergleicht sie dann nicht. Ist Airdrop-Auswahl oder Lager offen, aber nichts geändert, gilt das nur für die Gegner. Der Inventar-Hash zählt Rasterposition und Drehung nur bei Items im Rucksack (`DesyncSnapshot.h`, `StableWhileEditing`).
- Die Rucksack-Anzeige richtet beim Client jedes Item an der oberen linken Ecke seiner belegten Felder aus, nicht am Pivot (`SnapTile`). Die Hände-Vorschau rechnet auch `ExtraHands` vor (Roboterarm, `HandPreview.h`).

## Natives Koop-Inventar

Wie das Spiel ohne Mod im lokalen Koop (zwei Controller an einem PC) das Inventar teilt. Grundlage des [Konzepts für das geteilte Inventar online](../KOOP_INVENTAR.md).
**Belegt (Exe)** heißt im aktuellen Build über Namen, Texte oder Disassembly nachgewiesen; **Vermutung (SDK)** stammt aus dem SDK von Build `26187885` und ist im aktuellen Build nicht geprüft.
Offsets aus dem alten SDK stehen hier nicht; neue RVAs in [Offsets](../OFFSETS.md#coop).

### Datenmodell

| Befund | Markierung |
|---|---|
| Jeder Spieler hat seine eigene `UInventoryComponent` am PlayerState. `GetCoopPlayerInventory(Index)` holt sie über `ULocalCoopSubsystem::GetPlayerController(Index)` und den PlayerState des Controllers | Belegt (Exe) |
| Das Inventar-Panel zeigt im Koop beide Rucksäcke nebeneinander und das gemeinsame Lager: Konsolenvariable `dd.Coop.SplitBackpackView`, Standard 1, Hilfetext „0 = nur der Rucksack des angesehenen Spielers (plus gemeinsames Lager), 1 = beide Rucksäcke nebeneinander“ | Belegt (Exe) |
| Das gemeinsame Lager ist ein eigenes Inventar (`GetCoopStashInventory`) | Name belegt (Exe), Rolle Vermutung |
| Das Panel führt den zweiten Bereich über `SecondaryInventoryComponent`, `P2BackpackRegionOffset`, `IsDualBackpackLayoutActive`, `RefreshBackpackRegionDecorations(P1, P2, …)` und beim Ziehen über `DragSourceInventoryComponent` und `PlacementInventoryComponent` | Namen belegt (Exe), Rolle Vermutung (SDK) |
| P2 hat keinen eigenen Vorrat: `AddToInventory(…, bAllowP2Reserve)`, Fehler `P2ReserveProhibited`, `GetHiddenP2ReserveItemCount` | Namen belegt (Exe), Bedeutung Vermutung |
| Wer gerade bedient, regelt eine einzige UI-Autorität mit Übergabe: `dd.Coop.UIAuthorityMode` (Standard 0: nur Geräte der Autorität), `dd.Coop.UIHandoffMode` (Standard 3: Übernahme bei bedeutsamer Eingabe) | Belegt (Exe) |
| `CoopP1Field` und `CoopP2Field` sind Textfelder der Rundenübersicht, keine Inventarfelder | Vermutung (SDK) |

### Wirkregeln über Bereichsgrenzen

| Befund | Markierung |
|---|---|
| Jede Itemwirkung hat einen Zielbereich `TargetInventoryScope` vom Typ `EItemEffectTargetInventoryScope` mit `AllActivePlayerBackpacks` und `SourceBackpackOnly` | Belegt (Exe) |
| Standard ist `AllActivePlayerBackpacks` (Wert 0), der Bereich sitzt im Wrapper der Itemwirkung neben den Zusatz-Selektoren | Vermutung (SDK) |
| Die Plasmahand (`BuffOtherItems_IgnoreHandRequirements`) wirkt online ohne `bCoopEnabled` auf die Waffen beider Spieler | Belegt (gemessen, `opt-haende-vorschau-items`) |
| Hantel und Hand des Blutes wirken über Selektorfelder im eigenen Rucksack (`GetSelectorTilePositions(Item, Inventar)`) | Belegt (gemessen, Modus Eigene Inventare) |
| Den Abzug je Feld führt `HandReductionTileSubsystem` mit dem Schlüssel Inventar plus Feld (`GetReductionForTile(Inventory, X, Y)`); Feldwirkungen rechnen in den Koordinaten eines Rucksacks | Belegt (`HandEffects.cpp`) |
| Die Selektor-Rechnung kennt mehrere Ziel-Inventare (`FSelectorCalculationData::TargetInventories`, Ergebnis je Inventar) und einen Ziel-Spieler (`FItemEffectContext::TargetCharacter`, `TargetInventoryComponent`) | Namen belegt (Exe), Rolle Vermutung |
| Ob Selektorfelder im lokalen Koop über den Rand in den Nachbar-Rucksack reichen (gemeinsames Raster) oder je Rucksack in eigenen Koordinaten rechnen | Offen, Spieltest |
| `IsCrossBackpackEffectsEnabled` gab es in Build `26187885`, im aktuellen Build fehlt der Name | Belegt (Exe) |
| Zuordnung Waffe zu Figur: Eine Waffe gehört der Figur, in deren Inventar sie liegt (`UInventoryComponent::CharacterReference`, `WeaponLookup`) | Vermutung (SDK) |

### Native Andockpunkte

| Andockpunkt | Nutzen für online | Markierung |
|---|---|---|
| Geteilte Ansicht des Panels (`dd.Coop.SplitBackpackView`, `SecondaryInventoryComponent`, `IsDualBackpackLayoutActive`) | Zwei Bereiche ohne eigene Darstellung, falls sie ohne `bCoopEnabled` einschaltbar ist | Vermutung |
| Sammelstelle der Ziel-Inventare einer Wirkung (`TargetInventories`) | Bereiche 2 und 3 in die Wirkung aufnehmen | Vermutung, Stelle nicht gefunden |
| `HandReductionTileSubsystem` (`AddReductionToTile`, `RemoveReductionFromTile`, `GetReductionForTile` je Inventar und Feld) | Abzug einer Feldwirkung auf Felder des Mitspielers buchen ([Regel 3](../KOOP_INVENTAR.md#wirkregeln-über-bereichsgrenzen)) | Funktionen belegt (`HandEffects.cpp`), fremdes Inventar Vermutung |
| Abbildung der Selektorfelder (`GetSelectorTilePositions`, `SelectedTilePositions`, `ApplicableSlots`) | Felder im gemeinsamen Raster den Bereichen der Mitspieler zuordnen | Namen belegt (Exe), Stelle Vermutung |
| `GetCoopPlayerInventory`, `GetSharedPlayerCount` | Liefern höchstens zwei Inventare; auch XP und Koordinator hängen daran, darum kein Hook | Belegt (Exe) |
| `UCoopInventoryCoordinatorComponent` (`TransferItem`, `ClaimReward`, Reward-Sitzung mit `AwaitingClaims`) | Nicht genutzt: repliziert nicht, nur zwei Spieler, braucht die lokale UI-Autorität | Namen belegt (Exe), Verhalten belegt für `26187885` ([Archiv](../archive/GAME_ANALYSIS.md#airdrop-auswahl-für-beide-spieler-airdrop-auswahl)) |
| `bCoopEnabled` | Bleibt aus: Das Lager hing mit Remote-P2 bei „Bestätigen & Wechseln“ | Belegt für `26187885` |

Noch ohne Bildvergleich: Aussehen der geteilten Ansicht, Wirkung am Rand zwischen den Rucksäcken, Ablegen im fremden Rucksack, Airdrop mit zwei Wahlen und Lager am Rundenende im lokalen Koop ([Offen vor der Umsetzung](../KOOP_INVENTAR.md#offen-vor-der-umsetzung)).

## Code

Abläufe im Einzelnen: [Airdrop-Auswahl und Inventar](../../src/Game/README-AUSWAHL.md), [Werkbank, Händler und Stationen](../../src/Game/README-HANDEL.md).

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Net/CoopMode.h`, `src/Net/Session.cpp`, `ModeBlocker` in `src/Mod/Lobby.cpp`, Auswahl in `src/UI/UI.cpp` | Koop-Modus wählen, in den Lobby-Daten übertragen, sperren | `tests/NetTests/SessionTests.cpp`, `tests/UITests/OverlayModelTests.cpp`, `tests/UITests/WindowTests.cpp` |
| `src/Game/InventoryPatches.cpp` | Inventar-Unterobjekte, Lebensdauer-Fixes, Itemsack-Vergabe | `tests/GameTests/PatchTests.cpp` |
| `src/Game/InventoryEdit.cpp`, `src/Game/InventoryEditPlan.h`, `src/Game/InventoryEditRuntime.h` | Lokale Inventarbearbeitung des Clients | `tests/GameTests/InventoryEditTests.cpp` |
| `src/Game/RewardPatches.cpp`, `src/Game/RewardAdapter.h`, `src/Sync/Inventory/RewardSync.cpp` | Airdrop-Auswahl, Lager, Händler, Kopierladen, Edits und Ablehnung | `tests/GameTests/PatchTests.cpp`, `tests/NetTests/RewardTests.cpp` |
| `src/Game/PatchPolicy.h` (`ClientCopyStep`) | Kopierladen: wann der Client lokal kopiert | `tests/GameTests/PatchTests.cpp` |
| `src/Game/AirdropPatches.cpp`, `src/Game/AirdropAdapter.cpp`, `src/Game/AirdropPolicy.h` | Airdrop-Kisten, Replikation und Öffnungszustand der Kartenkisten | `tests/GameTests/AirdropTests.cpp` |
| `src/Game/ItemAbilityPatches.cpp`, `src/Game/ItemAbilityPolicy.h` | Item-Fähigkeiten der Client-Figur beim Host | `tests/GameTests/ItemAbilityPolicyTests.cpp` |
| `src/Game/PowerUpPatches.cpp`, `src/Game/PowerUpPolicy.h`, `src/Sync/Players/PowerUpState.h` | Power-up-Slots der Client-Figur beim Host, Aufsammeln beim Client nur angezeigt | `tests/GameTests/PowerUpPolicyTests.cpp`, `tests/NetTests/PowerUpTests.cpp` |
| `src/Game/HandPreview.h` | Vorschau der Hände | `tests/GameTests/HandPreviewTests.cpp` |
| `src/Game/HandEffects.cpp`, `src/Game/HandEffectPolicy.h` | Hände-Wirkungen von Hantel, Hand des Blutes und Plasmahand beim Client | `tests/GameTests/HandEffectPolicyTests.cpp` |
| `src/Game/DesyncAdapter.cpp`, `src/Sync/DesyncSync.cpp` | Desync-Melder | `tests/NetTests/DesyncTests.cpp` |
| `src/Game/RejoinPolicy.h`, `TickRejoin` in `src/Game/RewardPatches.cpp` | Inventar des Clients über Trennung und Wiederbeitritt | `tests/GameTests/RejoinPolicyTests.cpp` |

Mehr: [src/Game/README.md](../../src/Game/README.md).

## Offene Fehler

- Was im Spiel noch zu prüfen ist: [Issues mit `spieltest-offen`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen), etwa `lager-edit-ablehnung` und `opt-metabase-inventar`.
