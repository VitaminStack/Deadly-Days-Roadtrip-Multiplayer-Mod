# Game: Werkbank, Händler und Stationen

Teil von [Game](README.md). Werkbank, Verkauf, Reparatur, Stationen, Händler und Itemsack beim Client; der Host bucht.

## Werkbank und Aufwerten beim Client

Aufgabe `werkbank-client`, Code in `RewardPatches.cpp` (Hook auf `UpgradeItems`, Host-Prüfung, Seltenheiten), `InventoryEdit.cpp`
(Aufwertungen im Edit), `InventoryEditPlan.h` (reine Logik mit Tests in `tests/GameTests/InventoryEditTests.cpp`) und
`src/Sync/Inventory/RewardSync.cpp`. Format in [Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#aufwerten-und-seltenheiten-mod-kompatibilität-7).

**Befund vorher** (06.11.2026, Build `26187885`): Ablegen auf ein gleiches Item (`InventoryPanel.UpgradeDroppedItem`) und die Werkbank
rufen beide `UInventoryComponent::UpgradeItems` (`0x5980AE0`) direkt auf, keine UFunction über `ProcessEvent`. Die Funktion legt die
Ausgabe mit `CreateItemInstance` an und nimmt die Eingaben über die Inventar-RPCs heraus. Beim Client hieß das: Der Host entfernte die
Eingaben, die Ausgabe gab es nur beim Client. Dazu kam es aber gar nicht, denn `UInventoryItemInstance.ItemRarity` (`+0x118`) repliziert
nicht: Beim Client steht dort für jedes replizierte Item null, das Panel wertet ohne Seltenheit nie auf. Im Lager tauschte es nur die
beiden Pistolen. Der Host wertete im selben Lauf seine eigenen Pistolen ohne Fehler auf.

- **Lokal beim Client:** Das native Panel wertet auf, wie im Solo-Spiel. `UpgradeHook` lässt `UpgradeItems` nur innerhalb einer lokalen
  Bearbeitung laufen (`inventar-lokal`), die Inventar-RPCs der Aufwertung laufen dann lokal. Beim Airdrop ist das die Bearbeitung der
  Auswahl. Im Lager beginnt die erste Aufwertung eine Bearbeitung (`LagerEdit`), die bis zum Bestätigen im Lager läuft; vorher bleibt das
  Lager wie in `rundenende-client` bei den nativen RPCs. Seit `opt-rucksack-ueberlappung` beginnt sie schon mit dem ersten Zug im Rucksack
  (`ChangesInventory`): Als native RPCs kamen beim Host Pivot und Drehung nicht an. `RecordUpgrade` merkt sich Eingaben, Ausgabe, Daten und Seltenheit.
  Die Belohnungsanzeige behält eine schon aufgewertete Belohnung; nimmt der Spieler sie erneut auf, entfernt `FinishClient` sie
  beim Bestätigen lokal wieder (`RemoveConsumedInputs`, `opt-airdrop-edit-ungueltig`), sonst wäre der Edit ungültig. Einen
  ungültigen Edit nennt das Log mit Grund (`Malformed` in `InventoryEditPlan.h`).
- **Geteilt:** Beim Bestätigen trägt der Edit (`0x303`) zusätzlich die Aufwertungen: Eingaben als Quellen (Ausgangs-Item, Wahl oder eine
  frühere Ausgabe), Objektnamen von Ausgabe-`ItemData` und Seltenheit und der Endstand der Ausgabe. Dazu schickt der Host jede Sekunde bei
  Änderung (sonst alle 5 s) die Seltenheiten des Clientinventars (`0x308`); der Client setzt damit nur `ItemRarity` seiner replizierten
  Items, nicht während einer Bearbeitung.
- **Entscheidet:** Der Host. Er ordnet jedes Item des Edits einer eigenen Instanz zu (`ResolveSources`: Platz, Daten, Seltenheit und
  Zustand zu Beginn) und prüft jede Aufwertung, bevor sich etwas ändert: Ablegen nur mit zwei Eingaben
  gleicher Daten, Ausgabe in `URarity.NextUpgradableRarity` (`+0x58`) einer Eingabe, und nativ `CanItemsBeUpgradedTogether`. Sonst muss sie
  zu einem Rezept aus `DT_RecipeTable` passen; eine Zutat passt wie an der Werkbank (`IsIngredient`): gleiche Daten, nicht kaputt,
  mindestens die Seltenheit des Rezepts (`RarityValue`). Die Ausgabe trägt die Vorgabe oder keine Seltenheit
  ([Fall](../../docs/faelle/lager-rezepte-client.md)). Dann ruft er `UpgradeItems` am Clientinventar auf und setzt die Ausgaben wie jedes
  andere Item des Edits. Eine Reparatur bucht er nur, wenn der Client sie meldet (`ClaimsRepair`).
  Die Eingaben entfernt `UpgradeItems`, nicht der Plan. Liegt eine Eingabe beim Host noch im Rucksack, nimmt er sie vorher nativ heraus
  (`opt-schuss-animation`): Sonst blieb ihre Waffe als Geisterwaffe an den Händen der Client-Figur, siehe
  [Befund](../../docs/archive/GAME_ANALYSIS.md#schuss-animation-und-geisterwaffen-opt-schuss-animation). Im Spiel noch nicht bestätigt.
- **Ablehnung und Abbruch:** Wie beim Edit: Der Client rollt zurück, die lokalen Ausgaben kommen wieder heraus, und `MyItems` bekommt
  wieder die Reihenfolge vom Beginn (`RestoredOrder`, Quellen und `0x308` nennen Plätze). Verlässt der Client das
  Lager ohne Bestätigen (neues Rundenende), rollt er ebenso zurück. Bis zur Antwort bleibt sein Bestätigen im Lager zurückgehalten, und er
  meldet sich erst danach bereit, damit der Host nicht vor der Übernahme reist.
- **Freischaltung:** `OnetimeUnlock_Workbench` ist eine Meta-Freischaltung des eigenen Spielstands. Ob der Client die Werkbank sieht,
  entscheidet sein Spielstand, wie bei Figuren. Der Host prüft nur die Aufwertung selbst.
- **Diagnose:** Logzeilen `Aufwertung beim Client …` (mit Aufrufer-RVA), `Inventar lokal: Aufwertung …`, `Lager: …`, `Seltenheiten: …`.
  Beide nennen je Quelle des Edits Daten, Seltenheit und Zustand, der Host dazu Platz, Reparaturen und bei einer Ablehnung Eingaben und
  Rezept. Der Client loggt 200 Züge je Bearbeitung, Reparaturen immer.
  Aufwertungen beim Client außerhalb einer Bearbeitung laufen nativ weiter und stehen als Warnung im Log.

**Geprüft** (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, Items über die Spike-Testhilfe `!give`, Werkbank über
`DD_SetMetaUpgrade OnetimeUnlock_Workbench 1`):

- Lager Tag 1, Ablegen: Der Client legte eine Pistole (Gewöhnlich) auf die zweite. Der Host prüfte („Ablegen“), wertete nativ auf und
  übernahm vollständig; `inventory.py`: eine Pistole (Ungewöhnlich), vollständig und gleich, auch nach dem Bestätigen beider.
- Lager Tag 2, Werkbank und Ablegen in einer Bearbeitung: Abgesägte Schrotflinte aus Schrotflinte und Messer (Ungewöhnlich), danach zwei
  Pistolen zu einer. Ein Edit mit 2 Aufwertungen, der Host prüfte „Rezept“ und „Ablegen“ und übernahm vollständig. Solange Lager und
  Routenkarte offen waren, zeigte der Client seine lokalen Ausgaben, die Ausgaben des Hosts kamen nicht an (dieselbe Grenze wie
  `rundenende-client`: im Lager repliziert das Inventar sichtbar erst nach der Reise). Nach der Reise auf Tag 3 hatte der Client die
  Objekte des Hosts in derselben Reihenfolge, Seltenheiten gesetzt, `inventory.py` gleich.

**Nicht live geprüft:** Aufwertungen am Tagesende (`EndOfDayUpgradeManager`). Das Tagesende läuft beim Host nativ am replizierten
Inventar; beim Client gab es in allen Läufen keinen Aufruf von `UpgradeItems` außerhalb einer Bearbeitung. Verkettete Aufwertungen,
Ablehnung und Rezepte mit selteneren Zutaten: [Fall](../../docs/faelle/lager-rezepte-client.md).

## Verkaufen und Reparieren beim Client

Aufgabe `lager-handel-client`, Code in `RewardPatches.cpp` (Hook auf `HandleItemSold`, Beginn der Bearbeitung bei `RepairItem`,
Host-Prüfung und Buchung, Schrott), `InventoryEdit.cpp` (`RepairItem` lokal, Zustand `Broken`, Zurückrollen), `InventoryEditPlan.h`
(reine Logik mit Tests in `tests/GameTests/InventoryEditTests.cpp`) und `src/Sync/Inventory/RewardSync.cpp`. Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#verkaufen-reparieren-und-schrott-mod-kompatibilität-9).

**Befund vorher** (07.11.2026, Build `26495302`, Analyse der Exe, Adressen dieses Builds):

- `ItemRepresentation.ConfirmSell` (`0x5AA7E50`) holt das Schrottkonto (`ADDMissionGameState.ScrapWallet`, `+0x3C0`), schreibt den Preis
  mit `AbstractCurrency::AddAmount` **lokal** gut und ruft `UInventoryComponent::HandleItemSold` (`0x596BA70`, nativ, kein RPC). Das nimmt
  das Item über die Inventar-RPCs heraus: `RemoveFromBackpack`, `UnoccupyBackpackSlots`, `RemoveFromInventory` mit `SoldForScrap` (2).
- Reparieren läuft im Takt des Item-Widgets: Ist der Haltebalken voll, vergleicht es `CurrencyAmount` (`+0x100`) mit
  `GetDynamicRepairPrice`. Bei zu wenig Schrott blinkt es rot, sonst zieht `ConfirmRepair` (`0x5AA7CA0`) den Preis **lokal** ab und
  ruft den Server-RPC `InventoryComponent.RepairItem`.
- `ScrapWalletComponent` repliziert nicht. Beim Client stand ein eigener Stand, Gutschrift und Abzug blieben lokal. Der Host entfernte
  ein vom Client verkauftes Item ohne Schrott, eine Reparatur blieb an zu wenig Schrott hängen.
- **Kaputte Items sperrt das Spiel selbst**, auch beim Host: Ein kaputtes Item lässt sich nicht in den Rucksack legen, nur verkaufen
  oder reparieren (im Spiel geprüft). Ausrüsten geht also erst nach einer Reparatur.

**Umsetzung:**

- **Lokal beim Client:** Das native Panel verkauft und repariert wie im Solo-Spiel. Im Lager beginnt der erste Verkauf
  (`SoldHook` vor `HandleItemSold`) oder die erste Reparatur (`RepairItem` in `FilterRewardEvent`) eine lokale Bearbeitung
  wie die erste Aufwertung (`BeginLagerEdit`). Darin laufen die Entfern-RPCs lokal (das Item wird nicht zerstört), `RepairItem` lokal
  (`Broken` wird heil, das Item lässt sich sofort ablegen). Gutschrift und Abzug des Panels sind nur Vorschau.
- **Geteilt:** Der Edit (`0x303`) trägt je Item den Zustand kaputt; verkauft steht schon als `RemoveContext` drin. Dazu schickt der Host
  seinen Schrott (`0x309`), der Client übernimmt ihn außerhalb einer Bearbeitung. So stimmt die native Vorprüfung beim Client.
- **Entscheidet:** Der Host. Vor jeder Änderung prüft er am eigenen Bild: verkauft nur ein Ausgangs-Item ohne
  Belohnungsflag oder ein im Edit neues, repariert nur ein bei ihm kaputtes Item, nie heil zu kaputt.
  Preise rechnet er selbst, `TradeBalance` prüft den Schrott (erst Verkäufe, dann Reparaturen). Dann führt der Plan die Funktionen aus:
  `RepairItem` vor dem Ablegen, Verkauf als Entfernen mit `SoldForScrap`. Erst danach bucht er einmal mit `AddAmount` (`Handel: … gebucht`).
- **Ablehnung:** Der Client rollt wie bei jedem Edit zurück; reparierte Items setzt er wieder kaputt (`StepKind::Break`, nur lokal),
  verkaufte kommen zurück. Den Schrott gleicht danach der nächste Stand des Hosts an.
- **Außerhalb einer Bearbeitung** verwirft der Client `HandleItemSold` und `RepairItem` (Warnung im Log), der Host verwirft ein direktes
  `RepairItem` am Clientinventar. Ohne Lager gibt es beim Client keinen Verkauf, bei dem der Host keinen Schrott bucht.
- **Grenze:** Die Chance auf eine kostenlose Reparatur (`FreeRepairChance`) würfelt nur das Panel des Clients; der Host bucht immer den
  Preis. Die Vorschau des Clients gleicht der Stand des Hosts danach an.

**Geprüft** (07.11.2026, Build `26495302`, ein PC, Lobby, nur Mod, ein Mensch spielte; kaputte Items per Speicherschreiben beim Host,
Tank mit `fuel.py --fill`):

- Lager Tag 1: Der Client verkaufte eine Pistole (+12) und reparierte einen Baseballschläger (18). Der Host prüfte „1 Verkäufe,
  1 Reparaturen“, buchte einmal (Schrott 16 zu 10) und übernahm vollständig. Danach `Get-Status -Inventory` gleich, Schrott bei beiden
  10, die Pistole bei beiden weg, der Schläger bei beiden heil im Rucksack.
- Lager Tag 2, Ablehnung: Der Client reparierte Schrotflinte und Granate mit lokal erhöhtem Schrott. Der Host lehnte ab (27 reichen
  nicht), der Client stellte den Ausgangsstand her (beide wieder kaputt, die Schrotflinte aus dem Rucksack) und übernahm 27.
  Inventare gleich.
- Der Spiegel übernahm Schrott aus der Mission laufend (auch lokal eingesammelten Schrott des Clients überschrieb der Stand des Hosts).
- Gegenproben im selben Lauf: zwei Airdrops mit Wahl des Clients übernommen, Bestätigen im Lager an beiden Tagen mit Reise.
- Der Reparaturversuch mit 16 Schrott scheiterte beim Client zu Recht (Preis 18). Der Tooltip zeigte 10, das ist nicht der native
  Reparaturpreis. **Vermutung:** Er zeigt einen anderen Wert.

**Nicht live geprüft:** Werkbank als Gegenprobe (ohne Spike lässt sie sich auf `26495302` nicht freischalten), Verkaufen im
Airdrop-Panel, Verkaufen mehrerer Items auf einmal (`SellStashItems`) und `FreeRepairChance`. Die Unit-Tests decken die Regeln ab.

## Stations-Bearbeitung beim Client

Aufgabe `opt-werkbank-station`, Code in `RewardPatches.cpp` (`BeginPanelEdit`, `Station`, `TickStation`). Befund in
[Händler und Werkbank im Händler-Event](../../docs/archive/GAME_ANALYSIS.md#händler-und-werkbank-im-händler-event-opt-haendler-client-opt-werkbank-station).

**Befund vorher:** `werkbank-client` und `lager-handel-client` beginnen eine lokale Bearbeitung nur im Lager am Rundenende. Das
Inventar-Panel geht aber auch mitten in einer Mission auf, etwa im Händler-Event. Dort lief eine Aufwertung des Clients „außerhalb einer
Bearbeitung … nativ“: Ausgabe nur beim Client, der Host verwarf das `AddToInventory` der lokalen Instanz.

- **Lokal beim Client:** Das native Panel wie im Solo-Spiel. Ohne Rundenende und ohne Airdrop-Auswahl beginnt die erste Aufwertung, der
  erste Verkauf oder die erste Reparatur eine **Stations-Bearbeitung**, wenn ein Inventar-Panel zum eigenen Inventar offen ist. Den
  Offen-Zustand merkt sich die Mod aus `UAbstractPanel.OnOpenStateChanged` und `OnOpenStateChangedAndFinished`, die über
  `ProcessEvent` kommen; das Feld `AnimationContainer` der Basisklasse ist bei Inventar- und Händler-Panel leer (im Spiel geprüft) und
  dient nur als Rückfall. Ohne offenes Panel bleibt es beim bisherigen Verhalten samt Warnung im Log.
- **Geteilt:** Nichts Neues. Meldet das Inventar-Panel sein Schließen (Bestätigen) oder ist kein Panel der Station mehr offen
  (Abfrage alle 150 ms, nicht mitten in einem Drag), geht der Endstand als Edit `0x303` an den Host, mit Aufwertungen, Verkäufen und
  Reparaturen wie aus dem Lager.
- **Entscheidet:** Der Host, mit denselben Prüfungen wie für jeden Edit (`ApplyClientEdit`). Neu: Eingaben einer Aufwertung, die bei
  ihm noch im Rucksack liegen, nimmt er vorher heraus. `UpgradeItems` entfernt sie nur aus dem Inventar; landete die Ausgabe woanders,
  blieb ihr Rucksackfeld von einem zerstörten Item belegt (im Spiel gesehen, `inventory.py` brach daran ab).
- **Ablehnung und Abbruch:** Ablehnung rollt wie bei jedem Edit zurück. Wechselt die Welt, wird die Bearbeitung verworfen. Beginnt ein
  Rundenende oder kommt eine Airdrop-Auswahl des Hosts, geht die Stations-Bearbeitung vorher an den Host; die Auswahl erscheint nach
  seiner Antwort.
- **Diagnose:** Logzeilen `Station: …`.

**Geprüft** (13.11.2026, Build `26495302`, ein PC, Lobby, Godmode, Händler-Event über `DDCOOP_TEST_MAP_PROFILE` ohne laufenden Run,
Pistolen über `!give`). Bedient ohne Maus und Tastatur über die Spike-Befehle `!shop …`, die über `ProcessEvent` die Funktionen rufen,
die auch Knopf und Panel rufen:

- **Aufwerten an der Station:** Figur des Clients auf den Händler-POI, Zurück-Knopf des Händlers (das Inventar-Panel geht auf),
  `UInventoryComponent.UpgradeItems` mit zwei gewöhnlichen Pistolen (eine im Rucksack), „Bestätigen“. Die Stations-Bearbeitung begann
  mit der Aufwertung und endete mit dem Schließen des Panels; der Host prüfte („Ablegen“), nahm die Eingabe aus dem Rucksack, wertete
  auf und übernahm vollständig. `inventory.py`: vollständig und gleich.
- **Ohne offenes Panel:** Dieselbe Aufwertung vor dem Öffnen des Inventars begann keine Bearbeitung („ohne offenes Panel“) und lief
  wie bisher nativ, mit Warnung im Log.
- **Gegenprobe Lager:** Am Rundenende Aufwertung zweier Pistolen im Lager, Edit übernommen, Inventare gleich (auf dem Stand von
  `opt-haendler-client`, der diesen Code enthält).

**Nicht geprüft:** Die Aufwertung lief über `UpgradeItems` direkt, also durch denselben Hook wie Ablegen und Rezept, aber nicht über das
Rezept-Panel (`ConfirmAllStagedIngredients`) und nicht per Drag von Hand. Ebenso offen: Verkauf und Reparatur in einer
Stations-Bearbeitung, zwei PCs.

## Züge an einer Station

Aufgabe `opt-station-zug`, Code in `RewardPatches.cpp` (`BeginMoveEdit`, `InMissionWorld`) und `PatchPolicy.h` (`ClientMoveBegins`, mit
Tests in `tests/GameTests/PatchTests.cpp`).

**Befund vorher:** Eine [Stations-Bearbeitung](#stations-bearbeitung-beim-client) begann nur mit einer Aufwertung, einem Verkauf, einer
Reparatur oder einem Kauf. Ablegen, Drehen und Herausnehmen davor liefen als native Server-RPCs. Im Lager ist gemessen, dass solche
Züge beim Host ohne Pivot und Drehung ankommen
([Rucksack-Überlappung](../../docs/archive/GAME_ANALYSIS.md#rucksack-überlappung-beim-client-opt-rucksack-ueberlappung)); für die Station ist
das aus demselben Code geschlossen, dort nicht eigens gemessen.

- **Lokal beim Client:** Der erste Inventar-RPC am eigenen Inventar (Ablegen, Feldbelegung, Pivot, Lagerflags, Entfernen) beginnt
  eine lokale Bearbeitung: im Lager wie seit `opt-rucksack-ueberlappung`, sonst in einer Mission eine Stations-Bearbeitung, wenn ein
  Inventar-Panel zum eigenen Inventar offen ist. Ohne offenes Panel beginnt nie eine Bearbeitung, denn sie hält die übrigen
  Server-RPCs des Clients zurück (etwa Auto-Feuer). In der MetaBase und im Menü bleibt alles nativ. Neu ist damit: Schon der erste
  Zug an einer Station hält diese übrigen Server-RPCs zurück, bis das Panel schließt, vermutlich auch „Automatisch ausrüsten“.
  Begonnen wird nur bei ruhender Sitzung (`ClientIdle`): nicht während eine Antwort aussteht und nicht während des Zurückrollens,
  dessen verschachtelte Inventar-RPCs sonst eine neue Bearbeitung mitten im Wiederherstellen begonnen hätten (das galt vorher auch
  für das Lager).
- **Geteilt:** Nichts Neues. Der Endstand geht beim Schließen des Panels als Edit `0x303` an den Host, die Mod-Version bleibt.
- **Entscheidet:** Der Host, mit denselben Prüfungen wie für jeden Edit (`ApplyClientEdit`).
- **Ablehnung und Abbruch:** Wie bei jeder Stations-Bearbeitung: Ablehnung rollt zurück, ein Kartenwechsel verwirft, ein Rundenende
  oder eine Airdrop-Auswahl schickt die Bearbeitung vorher an den Host. Ein reines Öffnen und Schließen ohne Änderung endet ohne Edit.
- **Kein Verwerfen:** Was weiter nativ zum Host geht (kein offenes Panel, oder der Stand des letzten Edits ist noch nicht repliziert),
  bleibt nativ und steht je Funktion einmal im Log (`… außerhalb einer Bearbeitung geht nativ an den Host`). Erst mit diesen Zeilen aus
  einem Live-Test lässt sich entscheiden, ob solche Aufrufe verworfen werden können. Eine Aufwertung ohne Bearbeitung läuft wie bisher
  nativ.
- **Nicht abgedeckt:** Automaten und der dubiose Händler. Ein Item, das lokal entsteht und weder
  Belohnung, Ausgabe einer Aufwertung, Kauf noch Kopie ([Kopierladen](#kopierladen-beim-client)) ist, kennt der Edit nicht; `FinishClient` nennt jedes während der Bearbeitung
  dazugekommene Item im Log (`… kam während der Bearbeitung dazu und steht nicht im Edit`). Die Zeile trifft auch ein Item, das der
  Host in dieser Zeit repliziert hat.
- **Kosten:** Das eigene Inventar wird gemerkt statt je Aufruf im Objekt-Array gesucht; ein gescheiterter Versuch an einer Station
  wird erst nach 250 ms wiederholt. Die Einordnung der Funktion (`MayChangeInventory`, Sperre und Tabellensuche) läuft jetzt bei
  ruhender Sitzung für jedes `ProcessEvent` des Clients, nicht mehr nur am Rundenende. **Nicht gemessen**; im nächsten Lauf die
  `Takt:`-Zeilen des Clients vergleichen.

**Geprüft** (14.11.2026): Build und Unit-Tests. **Nicht im Spiel geprüft.** Der Test braucht Mauszüge im Fenster des Clients: im
Händler-Event über den Zurück-Knopf das Inventar öffnen, ein Item gedreht ablegen, bestätigen; erwartet „Station: Zug im Rucksack beim
Client“, ein übernommener Edit beim Host mit Pivot und Drehung und `inventory.py` gleich. Offen ist auch, ob ein Inventar-Panel in
einer Mission in Lagen aufgeht, die hier nicht bedacht sind.

## Kaufen beim Händler

Aufgabe `opt-haendler-client`, baut auf der [Stations-Bearbeitung](#stations-bearbeitung-beim-client) auf. Code in `RewardPatches.cpp`
(Hook auf `TryBuyItem`, Host-Prüfung und Buchung), `InventoryEdit.cpp` (`RecordPurchase`, Käufe im Edit), `InventoryEditPlan.h` (reine
Logik mit Tests) und `src/Sync/Inventory/RewardState.h`. Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#kaufen-beim-händler-mod-kompatibilität-13).

- **Lokal beim Client:** Das native Händler-Panel mit seinem eigenen Angebot, wie im Solo-Spiel. `TryBuyHook` lässt
  `UShopPanelItem::TryBuyItem` nur in einer lokalen Bearbeitung laufen. Ohne offenes Inventar-Panel ist jeder Kauf eine eigene, kurze
  Bearbeitung: Das Item kommt lokal ins Inventar, der Edit geht sofort an den Host. Das Händler-Panel meldet sein Schließen nie und lebt
  nach dem Besuch weiter; eine Bearbeitung über den ganzen Besuch hielte so lange die übrigen Server-RPCs des Clients zurück (etwa
  Auto-Feuer). Öffnet der Spieler danach über den Zurück-Knopf das Inventar, liegen dort schon die replizierten Items des Hosts;
  Aufwerten darin läuft als [Stations-Bearbeitung](#stations-bearbeitung-beim-client) bis zum Bestätigen. Der lokale Abzug ist nur
  Vorschau.
- **Geteilt:** Der Edit `0x303` trägt je Kauf Daten, Seltenheit, Preis und Endstand des Items. Den Schrott schickt der Host wie bisher
  (`0x309`).
- **Entscheidet:** Der Host. Er prüft vor jeder Änderung Daten, Preis und Schrott, legt das Item selbst im Inventar des Clients an
  (`CreateAndAddItem`, es repliziert wie jede Vergabe), führt Aufwertungen mit gekauften Eingaben aus und bucht einmal.
- **Preis:** Das Angebot würfelt das Panel des Clients, der Host sieht es nicht und vertraut dem gemeldeten Preis oberhalb einer
  Untergrenze: ein Viertel seines eigenen Verkaufspreises für das Item (`PurchaseFloor`). Der volle Preis lag im Test beim 1,9- bis
  2,3-Fachen des Verkaufspreises, Rabatte reichen bis 75 %; die Untergrenze lässt jeden echten Rabatt zu und weist nur offensichtlich
  falsche Preise ab. Das ist eine bewusste Grenze: Rabatte und Aufschläge des Panels lassen sich beim Host nicht nachrechnen.
- **Ablehnung:** Der Client rollt wie bei jedem Edit zurück, das gekaufte Item verschwindet, den Schrott gleicht der nächste Stand des
  Hosts an. Das Angebot im Panel bleibt als verkauft markiert.
- **Zwischen zwei Käufen:** Solange ein Edit unbeantwortet ist, verwirft der Client einen weiteren Kauf, ohne zu zahlen (Warnung im
  Log); ein sehr schneller zweiter Klick wirkt also nicht. Nach der Übernahme wartet eine neue Bearbeitung, bis die Replikation die
  lokale Instanz durch das Objekt des Hosts ersetzt hat (`ClientSettling`, höchstens drei Sekunden); sonst nähme sie die lokale Instanz
  als Ausgangs-Item und meldete sie danach als entfernt.
- **Nicht abgedeckt:** Der Hook greift nur im Händler-Panel (`WI_MerchantPanel_C`). Automaten (`VendingMachinePanel`,
  `ManuallyCallClearAndAdd`) und der dubiose Händler laufen weiter nativ, also wie bisher ohne Wirkung beim Host; im Log steht eine
  Warnung. Was das Neuwürfeln des Angebots kostet, ist nicht untersucht.
- **Diagnose:** Logzeilen `Station: Kauf …`, `Inventar lokal: Kauf …`, `Handel: Kauf … geprüft`, `Handel: … gebucht`.

**Geprüft** (13.11.2026, Build `26495302`, ein PC, Lobby, Godmode, Händler-Event über `DDCOOP_TEST_MAP_PROFILE` ohne laufenden Run,
Schrott über `!scrap`, Pistolen über `!give`). Bedient ohne Maus und Tastatur über die Spike-Befehle `!shop …`: Sie stellen die Figur des
Clients auf den POI und rufen über `ProcessEvent` die Funktionen, die auch Knopf und Panel rufen (das Klick-Ereignis des Angebots und
des Zurück-Knopfs, `HandleConfirmButton`, `UpgradeItems`). Dazu Unit-Tests (`tests/GameTests/InventoryEditTests.cpp`,
`tests/NetTests/RewardTests.cpp`).

- **Kauf über das Klick-Ereignis des Angebots:** Rucksack für 14 und Pistole für 13, je ein eigener Edit, vom Host nach rund 0,3 s
  übernommen und gebucht (Schrott 150 zu 123). `inventory.py`: vollständig und gleich, Schrott bei beiden gleich. Ein Klick, während
  der erste Edit unbeantwortet war, wurde verworfen, ohne zu zahlen.
- **Ablehnung:** Schrott des Hosts gesenkt und sofort für 24 gekauft. Der Host lehnte ab (13 reichen nicht), der Client stellte seinen
  Ausgangsstand vollständig wieder her und übernahm 13. Inventare gleich.
- **Aufwerten nach dem Kauf:** Zurück-Knopf, Inventar offen, zwei Pistolen (eine davon gekauft) aufgewertet, „Bestätigen“: ein Edit mit
  einer Aufwertung, übernommen, Inventare vollständig und gleich.
- **Käufe und Aufwertungen in einem Edit** (früherer Stand, in dem die Bearbeitung bis zum Bestätigen offen blieb; Format und Host-Seite
  sind unverändert): drei Käufe und zwei Aufwertungen, eine davon aus zwei gekauften Items, Schrott 100 zu 25, Inventare gleich. So
  läuft es weiter, wenn im Lager gekauft würde.
- **Airdrop während einer offenen Bearbeitung** (früherer Stand): Die Bearbeitung ging vor der Auswahl an den Host, danach öffnete
  sich die Auswahl beim Client mit drei Choices.
- **Gegenprobe Lager:** Am Rundenende Aufwertung zweier Pistolen im Lager, Edit übernommen, Inventare gleich. Die Rundenübersicht
  ließ sich ohne Klick nicht verlassen, das gemeinsame Bestätigen bis zur Reise ist darum nicht erneut geprüft.
- **Kauf während der Pause des Hosts:** Öffnet der Host seinen Händler, pausiert die Welt nativ für beide. Der Client kaufte
  währenddessen an seinem schon offenen Händler (54), der Host übernahm und buchte (148 zu 94), `inventory.py` war noch in der Pause
  vollständig und gleich. Öffnet nur der Client den Händler, pausiert nichts.

**Nicht geprüft:** Ablegen des gekauften Items per Drag, das Rezept-Panel von Hand, Wahl in der Airdrop-Auswahl nach einem Kauf, zwei
PCs mit echtem Ping, ein echter Run mit Händler-Knoten. Die Wartezeit bis zur Replikation (`ClientSettling`) griff in keinem Lauf, die
Replikation war jedes Mal schneller als der nächste Kauf; der Zweig ist also nur gelesen, nicht im Spiel gesehen. Bekannt: Direkt nach der Übernahme zeigt der Client für einen Augenblick noch
den alten Schrott des Hosts, bevor der neue Stand kommt.

## Kopierladen beim Client

Aufgabe `opt-kopierladen`, baut auf dem [Kauf beim Händler](#kaufen-beim-händler) auf. Code in `RewardPatches.cpp` (`FinalizeCopyHook`,
`CopyForClient`, Host-Prüfung und Buchung), `InventoryEdit.cpp` (`RecordCopy`, Kopien im Edit), `InventoryEditPlan.h` und `PatchPolicy.h`
(`ClientCopyStep`, reine Logik mit Tests) und `src/Sync/Inventory/RewardState.h`. Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#kopierladen-mod-kompatibilität-18), Befund in der [Fallakte](../../docs/faelle/opt-kopierladen.md).

- **Lokal beim Client:** Das native Panel `WI_CopyShopPanel_C` mit Auswahl, Preis und Scan-Animation. „Item kopieren“ ruft `HandleCopyItem`,
  danach `FinalizeCopyItem`; nur dieses ist gehookt. Für das eigene Inventar läuft es in einer kurzen Stations-Bearbeitung (wie ein Kauf ohne
  offenes Inventar-Panel): Die native Kopie kommt lokal ins Inventar (`AddToInventory` läuft in der Bearbeitung lokal), der lokale Abzug ist
  nur Vorschau, der Edit geht sofort an den Host. Ist ein Inventar-Panel offen, läuft die Bearbeitung bis zu dessen Schließen weiter; Original
  und Kopie lassen sich dann im selben Edit aufwerten.
- **Geteilt:** Der Edit `0x303` trägt je Kopie die Quelle des Originals, den Preis des Panels und den Endstand der Kopie. Den Schrott schickt
  der Host wie bisher (`0x309`).
- **Entscheidet:** Der Host. Er sucht das Original über Quelle und Prüfsumme im Inventar des Clients, prüft den Schrott (Kopien kosten wie
  Käufe), kopiert seine eigene Instanz mit `InventoryEffectHelperLibrary.CreateItemInstanceCopy` (Daten, Seltenheit und Zustand, auch
  kaputt), legt sie mit `AddToInventory` ab und bucht einmal. Den Preis rechnet nur das Panel; der Host übernimmt ihn, das ist eine bewusste
  Grenze wie beim Kauf.
- **Ablehnung:** Der Client rollt zurück, die lokale Kopie verschwindet, das Original bleibt, den Schrott gleicht der nächste Stand des Hosts
  an. Der POI des Kopierladens ist nach einer Kopie beim Client weg (`DestroyCopyShopPoi`), auch nach einer Ablehnung.
- **Keine Bearbeitung möglich:** Wartet noch ein Edit auf Antwort oder ist sein Stand noch nicht repliziert (`ClientSettling`), kopiert der
  Client nicht, statt eine Kopie anzulegen, die es nur bei ihm gäbe: Warnung im Log, Anzeige geleert und „Item auswählen“ wieder frei wie beim
  nativen Fehlschlag. Ebenso, wenn das Original erst in der laufenden Bearbeitung entstanden ist.
- **Diagnose:** `Station: Kopie …`, `Handel: Kopie …`, `Kopie beim Client verworfen`. Testhilfe `!shop copy <ItemData>`.

**Nicht im Spiel geprüft:** „Kopie verworfen“ und Aufwerten von Original und Kopie in einem Edit (nur Unit-Tests), zwei PCs.

## Itemsack für alle Spieler

Nutzervorgabe 06.11.2026: Ein aufgesammelter Itemsack zählt wie ein Airdrop für alle, jeder Spieler bekommt das Item. Die Vergabe bleibt
beim Host, der Client lässt seine lokale Vergabe weiter aus. `ItemLootHook` (`InventoryPatches.cpp`) merkt sich beim Host vor der nativen
Vergabe die Items aller Spielerinventare (über die `PlayerArray` und `UInventoryComponent.OwningPlayerState`, `+0x228`). Danach bekommt
jedes andere Inventar eine Kopie jedes neuen Items über `CreateAndAddItem`, mit derselben `ItemData`, Seltenheit und Beschädigung wie das
Original, wie `ClaimForClient` bei der Airdrop-Auswahl. Das Item repliziert nativ. Nur wenn genau ein Inventar etwas bekommen hat
(`ShareItemLoot` in `PatchPolicy.h`, mit Tests), damit nichts doppelt verteilt wird.

**Geprüft** (06.11.2026, Build `26187885`, Lobby, ein PC, Godmode): Host sammelte einen Rucksack-Block, der Client Rollerblades, beide
landeten bei beiden Spielern (`Itemsack: … auch an Spieler i vergeben, angelegt=true`). Im Lager nach der Busflucht lieferte
`inventory.py` für Host- und Client-Sicht `complete` und `equal`. Über die Reise in den nächsten Tag ist es nicht geprüft.

**Diagnose für `inventar-lokal`:** Mit der Umgebungsvariable `DDCOOP_TRACE_INVENTORY=1` schreibt die Mod jeden `ProcessEvent`-Aufruf an
Inventar, Item, Rucksackfeld, Reward-Queue und Inventar-Widgets als `InvTrace C|H Klasse.Funktion [Net]` ins Log, ohne Animations- und
Abfrageaufrufe, höchstens 20000 Zeilen. Seit `opt-werkbank-station` auch Händler, Rezepte, Währung und das Öffnen und Schließen der Panels. Ohne die Variable kostet sie nur einen Vergleich je Aufruf. Erste Spur: Schon beim Öffnen der
Airdrop-Auswahl ruft der Client an jeder Choice `UpdateIsReward` als Server-RPC.

## Item-Fähigkeiten der Client-Figur (`client-items-wirkung`)

Heil-Kit und Granate wirkten für die Figur eines Netz-Clients nicht. `ItemAbilityPatches.cpp` behebt das beim Host, ohne Patch der Exe
und ohne eigene Nachricht:

1. **Ausführungsrichtlinie.** Vor `CharacterEffectManager.ApplyEffectsFromItem` und `ApplyItemToBackpack` (aus dem `ProcessEvent`-Hook)
   stellt der Host die `LocalOnly`-Fähigkeitsklassen des Items (die Werfer) auf `ServerOnly`. Sonst reicht die Engine die Aktivierung
   für die Client-Figur nur an den Client weiter, wo sie ohne Autorität läuft. Umgestellt wird nur, was das Item selbst auslöst und
   keinen Eingabe-Tag trägt; `LocalPredicted` bleibt. Die Regel steht in `ItemAbilityPolicy.h` (Unit-Test `ItemAbilityPolicyTests.cpp`).
2. **Einrichtung.** Fähigkeiten mit Zustand (`UDDGameplayAbilityWithState`, etwa `GA_DelayedHeal_C`) bekommen ihr `SetupAbility` vom Spiel
   nur für lokal gesteuerte Figuren. Der Host holt den Aufruf für Client-Figuren vor der ersten Aktivierung nach.

Beim Client läuft nichts Neues: Projektile, HP und Lebensleisten kommen über die vorhandene Replikation. Vergleich mit dem Verhalten des
Spiels über `DDCOOP_ITEM_ABILITIES_NATIVE=1`. `DDCOOP_TRACE_INVENTORY=1` protokolliert jetzt auch `SetupAbility`, `K2_ActivateAbility` und
die übrigen Ereignisse der `GA_`-Klassen. Messung und Grenzen:
[Heil- und Wurf-Items beim Client](../../docs/archive/GAME_ANALYSIS.md#heil--und-wurf-items-beim-client-client-items-wirkung).


