# Game: Airdrop-Auswahl und Inventar

Teil von [Game](README.md). Wie der Client im Airdrop wählt und sein Inventar bearbeitet, während der Host bucht.

## Airdrop-Auswahl

Aufgabe `airdrop-auswahl`, Code in `RewardPatches.cpp` und `src/Sync/Inventory/RewardSync.cpp`, Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#airdrop-auswahl-mod-kompatibilität-3). Der Koop-Modus bleibt aus, jeder wählt im
normalen Einzelspieler-Panel.

- **Host:** `RewardChest.OpenAirdropChoices` gibt eine vom Remote-Spieler geöffnete Kiste an die Figur des Hosts (`RewardCharacter`).
  Der Hook auf `InventoryComponent.SetRewardItems` liest die Choices mit, `RewardSync` schickt sie als Sitzungsbild, bei
  Level-up-Kisten je Client eigene (`SeatFor`). Drückt der Host
  „Bestätigen“, hält der Hook auf `InventoryPanel.HandleConfirmButton` das Bestätigen zurück, bis die regulären Teilnehmer gewählt haben.
  Wer während der offenen Auswahl wieder eintritt, hält den Host nicht auf und kann bestätigen, solange die Auswahl offen ist und die
  regulären Teilnehmer fertig sind. Die Client-Wahl kommt als Inventar-Edit (`0x303`), siehe [Inventar lokal bearbeiten](#inventar-lokal-bearbeiten).
- **Client:** Die Mod legt lokale Anzeige-Instanzen über den nativen `CreateItemInstance` an (die UFunction ist `BlueprintAuthorityOnly`,
  über `ProcessEvent` liefert sie beim Client nichts) und öffnet das native Panel mit `SetRewardItems`. Solange es offen ist, laufen
  Inventar-RPCs lokal, siehe [Inventar lokal bearbeiten](#inventar-lokal-bearbeiten).
- **Reward-Queue:** Kisten laufen über die `RewardQueue` der öffnenden Figur, das Panel schaltet aber nur die Queue des Hosts weiter.
  `AdvanceQueues` loggt jede Zustandsänderung beider Queues und schaltet auch die des Hosts weiter, wenn sie belegt ist und ihre Kiste
  nicht mehr lebt (`opt-airdrop-uebertrag`). Über einen Kartenwechsel entstehen Figuren und Queues neu.
  Ohne Eingriff blieb die Queue von P2 nach einer vom Client geöffneten Kiste belegt, danach ging keine Kiste mehr auf. Die Mod ruft
  beim Host ohne offene Auswahl jede Sekunde `OpenNextReward` für P2 auf.

**Geprüft** (05.11.2026, ein PC, Lobby-Tunnel, Tag 1, vom Nutzer eingesammelt): Beide sehen ihre Auswahl, ob Host oder Client die Kiste
öffnet; mehrere Airdrops nacheinander öffnen sich wieder; ohne Absturz, Inventare gleich. Wählt der Client zuerst, wartet das Spiel auf
den Host. Bestätigt der Host zuerst, bleibt das Spiel bis zur Wahl des Clients pausiert; das nachgeholte Bestätigen wartet einen Drag ab und wird wiederholt, bis das Panel schließt (`airdrop-warten`). Die Wahl des
Clients landet im Lager statt im Rucksack: Er merkt sich die Ablage, sie kommt aber nicht beim Host an (`airdrop-rucksack`).

**Nachprüfung `airdrop-rucksack` (05.11.2026).** `TickClient` konsumierte die Ablage vor dem
Senden der Wahl, auch wenn noch keine Sitzungskennung vorlag. Jetzt wird zuerst die Wahl gesendet,
danach nur die Ablage derselben bestätigten Sitzung; fehlgeschlagene Sendeversuche behalten die Nachricht.
Die Game-Schicht bindet die gemerkte lokale Instanz zusätzlich an die Sitzung.

Im laufenden Tag-1-Test wurden die ersten zwei Choices beim Host tatsächlich in den Rucksack gelegt.
Der dritte Versuch scheiterte an einem für den Host noch belegten Feld `(1, 1)`. Screenshot und
Inventarvergleich bestätigten Client-Geisterdarstellung sowie einen abweichenden Pivot des vorher
verschobenen Revolvers. Ursache im Auswahl-Lebenszyklus: `AddToInventory` läuft schon beim
Drag-Beginn. Die Mod bestätigte daraufhin automatisch und entfernte lokale Instanzen, obwohl
das native Panel `HandleConfirmButton` mit gesetztem `IsDragging` (`+0x790`) sofort abbricht.
Die Entfernung lief damit während eines noch aktiven Drags.

Die automatische Bestätigung ist entfernt: Erst der echte Bestätigen-Klick veröffentlicht die
Wahl. Während eines Drags wird auch die Mod-Bestätigung verworfen. Die Host-Ablage nutzt die
nativen Setter für Drehung und Pivot statt direkter Feldschreibzugriffe. **Noch nicht live geprüft:**
dieser zweite Fix, erneutes Umsortieren und die Wirkung des gewählten Items im Kampf. Ein unabhängiger
Upstream-Sync der Pivot-/Drehungswerte bereits vorhandener Items ist hiermit nicht nachgewiesen.

**Zweite Gegenprobe:** Der Nutzer bestätigte die Wirkung des Revolvers im Kampf. Nach dem ersten
Airdrop meldeten beide Desync-Messungen wieder vollständige Gleichheit. Beim Öffnen des zweiten
Airdrops fehlte der Revolver dagegen im Client-Rucksackbild. Lesender Vergleich im offenen Panel:
Item, `IsInBackpack`, Pivot `(0, 1)` und beide belegten Slots waren korrekt vorhanden. Die echte
replizierte Instanz hatte aber `CachedBackpackLocalPosition=(0, 0)`, die lokale Anzeigeinstanz der
ersten Wahl `(0, 66)`. Dieser Pixelpositions-Cache ist nicht repliziert. `SetupInventory` verwendet
ihn zum Zeichnen; damit überlagert die Pistole den Revolver. `SetZeroPivotTile` schreibt nativ nur
das Pivot-Feld und repariert den Cache entgegen der ersten Annahme nicht.

Der Client-Hook nach `SetupInventory` richtet deshalb echte ausgerüstete Items mit vorhandener
Repräsentation über das native `SnapRepresentationToTile` aus ihren replizierten Pivot-Feldern aus.
Das setzt UI und Cache gemeinsam, ohne Slots, Itembesitz, Effekte oder Host-Inventar zu verändern.
Reward-Choices, fremde Inventare, Drags und Anzeigen außerhalb des Rucksack-Containers bleiben unberührt (`airdrop-rucksack-absturz`).
Sichtbare Gegenprobe
dieses zusätzlichen UI-Fixes steht noch aus. Der erste geführte Test wurde mit der gemeldeten
Abweichung beendet, nicht als bestanden gewertet.

**Dritte Gegenprobe:** Der Nutzer bestätigt den jetzt sichtbaren Revolver beim zweiten Airdrop,
meldet aber fehlende Nutzung im Kampf sowie abweichende/neue Equipmentfelder. Lesende Messung
im offenen zweiten Panel: Die Host-Waffeninstanz des Client-Inventars besitzt einen WeaponActor;
ihre nativen Zähler stehen auf 6 Angriffen und 5 Treffern. Das belegt bisherige hostseitige Nutzung,
nicht die Sichtbarkeit beim Client oder fortgesetzte Nutzung nach dem zweiten Panel. Die Getter
`WeaponInstanceBase.GetTimesAttacked/GetTimesHit` lesen `+0xB8/+0xBC`.

Die acht aktuellen Slot-Koordinaten und ihre Belegung für den Client-Spieler stimmen auf Host
und Client überein. `InventoryComponent.PlacedBagWrappers` (`+0x150`) ist dagegen nicht repliziert:
Host-Clientinventar 8 Wrapper, lokales Clientinventar 1 Wrapper; `HasCreatedDefaultBackpack`
(`+0x148`) ist beim Host gesetzt, beim Client nicht. Die Hintergrunddarstellung ist daher nicht
mit der logischen Feldmenge gleichzusetzen. Ein frischer Bag-Drop mit anschließendem Vergleich
der neu angelegten Slots und ihrer Nutzbarkeit steht noch aus. Nicht als rein optisch abgenommen.

**Rückmeldung und Feld-Gegenprobe:** Der Nutzer korrigiert die Waffenmeldung: Der Revolver wird
im Kampf korrekt angezeigt. Kein weiterer Waffen-Fix aus diesem Bericht nötig. Neue Equipmentfelder
bleiben fehlerhaft. Im offenen fünften Airdrop hat dasselbe Client-Inventar auf dem Host 17 Slots,
auf dem Client 14; die zusätzlichen Host-Koordinaten sind `(3, -1)`, `(2, 0)`, `(3, 0)`.
Die Auswahl ist dabei noch nicht bestätigt: Ob diese Differenz danach aufgelöst wird, ist offen.
Sitzung 2 vergab einen Rucksack als normales Lager-Item ohne Placement-Nachricht. Die Feldanlage
läuft separat über `Server_CreateSlotsFromBagItem`, nicht über den sitzungsgebundenen Wahl-/Ablagepfad.
Damit fehlt eine gemeinsame Transaktion für Bag-Verbrauch, Feldanlage und bestätigtes Client-Bild.
Weitere reine Pixelkorrekturen schließen diese Lücke nicht. Zielgrenze: lokale UI/Vorschau,
ein zusammengehöriger bestätigter Inventarvorgang mit stabilen Item-Identitäten und anschließender
Zustandsabstimmung; Effekte und Vergabe bleiben hostautoritativ. Das ist noch kein implementierter Fix.

**Abnahme `airdrop-rucksack-live` (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, `tools/spike/guided/airdrop-rucksack.txt`).**
Die oben fehlende gemeinsame Transaktion liefert inzwischen `inventar-lokal` (Edit beim Bestätigen), die sofortige Feldanzeige
`ausruestung-felder`; deren Läufe deckten zwei Airdrops, Umsortieren und gleiche Inventare ab. In diesem Lauf: Item in den Rucksack
gezogen, ohne zu bestätigen, das Panel blieb offen, keine automatische Bestätigung, kein Geister-Item. Die übrigen Schritte (Wirkung im
Kampf, zweiter Airdrop) wurden nicht mehr einzeln geführt, der Nutzer erklärte die Aufgabe nach eigener Prüfung ohne Befund für erledigt.

**Bestätigen-Logik, lesend geprüft (06.11.2026).** Gewünscht ist: Bei jeder Itemauswahl (Airdrop und Rundenende mit Lager) drücken alle
Spieler Bestätigen, der Knopf leuchtet gelb, und erst wenn alle samt Host bestätigt haben, setzt der Host Spiel oder nächste Runde fort.
Stand im Code:

- **Airdrop, teilweise:** Bestätigt der Host zuerst, hält `ConfirmHook` sein Bestätigen zurück (`Host.HeldPanel`), das Spiel bleibt
  pausiert, und `TickHost` holt es nach, sobald die Wahl des Clients da ist. Bestätigt der Client zuerst, schließt sein Panel sofort
  lokal (`ClientConfirm`), das Spiel läuft weiter, sobald der Host bestätigt. Es gibt keine gelbe Markierung und keine Anzeige, wer schon
  bestätigt hat. Der Client sieht nach seinem Bestätigen nur das pausierte Spiel.
- **Mehrere Clients:** Wahl und Bereit führt der Host je Peer (`Host.Clients`), gewartet wird auf jeden Client mit zugeordnetem
  Controller, siehe [Bis zu vier Spieler](../../docs/MEHR_SPIELER.md#airdrop-auswahl-und-lager).
- **Rundenende, fehlt:** Zum Zeitpunkt der Prüfung sah der Client Rundenübersicht und Lager noch nicht; das liefert inzwischen
  `rundenende-client`, das gemeinsame Bestätigen dort folgt als `bestaetigen-rundenende`. Das native „Bestätigen & Wechseln“ des
  Koop-Modus wartet zwar auf P2, hängt aber mit dem Remote-Spieler, darum bleibt der Koop-Modus aus.

**Alle bestätigen (`bestaetigen-alle`, 06.11.2026).** Ersetzt beim Airdrop das sofortige Schließen. Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#alle-bestätigen-mod-kompatibilität-5), Mod-Version 5.

- **Lokal:** Bestätigen markiert den Spieler nur als bereit. `ConfirmHook` ruft das native `HandleConfirmButton` nicht auf, färbt den
  Bestätigen-Knopf (`MainButton`, ein `DefaultFocusableButton` mit `ParentPanel` `+0x3A8` = Panel) über `UserWidget.SetColorAndOpacity`
  gelb, das Panel bleibt offen und bedienbar. Weitere Klicks ändern nichts. Ein Zurücknehmen per zweitem Klick gab es im ersten
  Lauf; ohne sichtbare Färbung klickte der Host erneut und hob sein Bereit auf, während der Client gerade bestätigte. Darum entfernt.
- **Geteilt:** Nur das Bereit des Clients (`0x305`, Sitzung und Revision) und dessen Echo im Sitzungsbild (Bit 3). Das Bereit des
  Hosts ist das vorhandene „Host wartet“ (Bit 2).
- **Entscheidet:** Der Host. Erst wenn das Sitzungsbild „Host wartet“ und das eigene Bereit zeigt, löst der Client sein natives
  Bestätigen aus und schickt den Edit (`inventar-lokal`). Nach der Übernahme holt der Host sein zurückgehaltenes Bestätigen nach
  (`airdrop-warten`), beide Panels schließen, das Spiel läuft weiter. Ohne Mod beim Client bleibt alles wie im Solo-Spiel.
- **Abbruch:** Eine neue Revision (Reroll) braucht ein neues Bereit; fehlt beim Auslösen die Wahl, nimmt der Client sein Bereit zurück.
  Schließt die Sitzung, setzt die Mod die Farbe zurück.

**Geprüft** (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, `tools/spike/guided/bestaetigen-alle.txt`): Zwei Airdrops, einmal
Host zuerst, einmal Client zuerst. Beide Knöpfe gelb, das Spiel blieb pausiert, bis beide bestätigt hatten, danach schlossen beide
Panels ohne weiteren Klick (`Bestätigen des Hosts nachgeholt (Versuch 1)`), Edits übernommen, darunter einer mit 3 neuen Feldern. Der
Nutzer bestätigte den Ablauf. Nicht geprüft: Reroll während eines Bereit, mehr als ein Client im Spiel. Das Rundenende mit
Lager folgt als `bestaetigen-rundenende`, sobald `rundenende-client` dem Client das Lager zeigt.

**Lager am Rundenende (`bestaetigen-rundenende`, 06.11.2026).** Dasselbe Verfahren für das Lager nach der Rundenübersicht. Das
Lager ist dasselbe `InventoryPanel` (`WP_Inventory_Panel_C`) wie beim Airdrop, sein Bestätigen läuft also durch denselben Hook. Format
in [Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#lager-am-rundenende-mod-kompatibilität-6), Mod-Version 6.

- **Lokal:** Bestätigen im Lager färbt den Knopf gelb und hält das native `HandleConfirmButton` zurück. Weitere Klicks ändern nichts.
  Inventar und Lager bleiben bedienbar. Die Rundenübersicht, das Lager und das Ordnen des Inventars laufen wie in
  `rundenende-client` beim Client lokal.
- **Geteilt:** Der Client meldet sein Rundenende (`Game::Map::RoundEnd::Id`, nur wenn er es selbst geöffnet hat) und sein Bereit
  (`0x306`), der Host seinen Stand (`0x307`: Host bereit, Bereit des Clients).
- **Entscheidet:** Der Host. Er wartet nur, solange ein Client mit der Mod verbunden ist, dasselbe Rundenende geöffnet hat und noch
  nicht bereit ist; den Stand führt er je Peer (`End.Clients`). Sind alle bereit, holen beide ihr Bestätigen einmal nativ nach, der Host kommt zur Routenkarte und wählt den Tag.
  Ist der Client schon bereit, läuft das Bestätigen des Hosts sofort.
- **Nie hängen:** Hat der Client die Runde nicht nachgezogen (andere Karte, kein GameState), wartet niemand. Trennt sich der Client,
  kommt 2 s lang keine Meldung von ihm oder fehlt ihm 5 s lang ein Stand des Hosts, holt die wartende Seite ihr Bestätigen nach. Die
  2 s sind nötig, weil `disconnect` beim Client nur das Spiel trennt; die Verbindung der Mod bleibt, der Client meldet nur nichts mehr. Bleibt das Nachholen ohne Wirkung,
  läuft ein zweiter Klick direkt nativ. Ein neues Rundenende (neue Welt) setzt alles zurück, auch die Farbe.
- Regeln `HostHoldsRoundEndConfirm`, `ClientHoldsRoundEndConfirm` und `ClientMayReleaseRoundEnd` in `PatchPolicy.h`, mit Tests;
  Laufzeit in `RewardPatches.cpp`, Nachrichten in `src/Sync/Inventory/RewardSync.cpp`, Rundenende aus `MapPatches.cpp`.
- **Nachholen nur mit lebendem Panel (`lager-bestaetigen-absturz`, 10.11.2026).** Jedes zurückgehaltene Panel (Lager, Airdrop beim
  Host und beim Client) und der gelbe Knopf werden als `Objects::Ref` gemerkt: Platz und Serial im Objekt-Array, dazu die Welt beim
  Zurückhalten. Vor dem nachgeholten `HandleConfirmButton` muss der Platz noch auf dasselbe, nicht abgebaute Objekt zeigen und die
  Welt dieselbe sein (`HeldObjectLive`, `MayReplayHeldConfirm` in `PatchPolicy.h`, mit Tests). Sonst verwirft die Mod das Bestätigen
  mit „Lager: Welt gewechselt“ oder „Panel weg“; der Client folgt ohnehin der Reise des Hosts. Vorher prüfte `Alive` nur Flags am
  alten Speicher, ein nach der Reise freigegebenes Panel bestand das, siehe
  [Befund](../../docs/archive/GAME_ANALYSIS.md#absturz-beim-bestätigen-im-lager-lager-bestaetigen-absturz).

**Geprüft** (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, Rundenende per `!finish`): Zwei Rundenenden hintereinander.
Tag 1 Host zuerst: Knopf des Hosts gelb, der Host blieb 23 s im Lager, bis der Client bestätigte, dann beide weiter
(„Lager: Bestätigen nachgeholt“), der Host auf der Routenkarte. Tag 2 Client zuerst: Knopf des Clients gelb, nach dem Bestätigen des
Hosts beide weiter. Reise bis Tag 3, Inventare gleich, Desync-Melder OK, kein Absturz. Das Rundenende über den Bus nimmt beim Client
denselben Weg (`tank-gemeinsam`).

**Trennen während des Wartens** (gleicher Tag, zweiter Lauf): Host bereit, dann `disconnect` beim Client. Im ersten Versuch wartete der
Host weiter, weil die Verbindung der Mod bestehen blieb. Seit dem 2-s-Ablauf: „Lager: Client meldet sich nicht mehr aus dem Lager“,
„Bestätigen nachgeholt (Client nicht mehr im Lager)“, der Host auf der Routenkarte. Mit diesem Build danach erneut Client zuerst
geprüft, Reise bis Tag 2, Inventare gleich, kein Absturz.

**Stummer Client und Absturz im Lager** (`lager-absturz-client`, 06.11.2026): Vorher hörte der Host nach 2 s ohne Meldung auf zu warten
und bestätigte als „alle bereit“, auch wenn der Client abgestürzt war (Live-Test 06.11.). Jetzt meldet der Client das Verlassen des
Rundenendes ausdrücklich (`0x306` mit Id 0, 3 s lang). Nur dann gibt der Host sofort frei. Bleibt der Client nur stumm, schreibt der
Host „Client stumm, Host wartet auf ihn bis zum Verbindungsabbau“ und gibt erst frei, wenn die Verbindung abläuft. Bestätigt der Host
ohne Client im Lager, steht „ohne Client im Lager“ statt „alle bereit“ im Log. Dazu fängt `InventoryPatches.cpp` den Absturz in der
Größenberechnung eines Item-Widgets ab, das sein Item verloren hat (`0x5AB5120`, Lesefehler `0xE0`).

Geprüft am selben Abend, ein PC, Lobby, Godmode, Rundenende per `!finish`: Zwei Rundenenden bis Tag 3, Inventare gleich, kein Absturz.
Host bereit, dann Client hart beendet: Der Host wartete 5 s, meldete den stummen Client und reiste 9 s später nach dem
Verbindungsabbau (5003) allein weiter, kein „alle bereit“. Host bereit, dann `disconnect` beim Client: Der Host gab binnen 4 s frei,
ohne die Wartezeit. Beide im Lager, der Host schließt sein Fenster (wie Alt+F4): Der Client kam ohne Absturz ins Hauptmenü, der
Widget-Wächter griff dabei aber nicht, der Absturz vom Live-Test ließ sich so nicht nachstellen. **Offen:** zwei PCs, und ob der
erste Absturz im Lager (Ende Tag 2) denselben Weg nahm; dafür fehlen Client-Log und Absturzbericht dieser Sitzung.

**Verworfen:** Zuerst nutzte die Mod die native Koop-Reward-Sitzung (Koop-Modus nur für den Airdrop, Client wählt im Overlay, Host ruft
`ClaimReward(1, …)`). Das Host-Panel zeigte beide Rucksäcke, nach dem Claim des Clients ging die UI-Autorität an P1 und der Host hing.
Die Auswahl im Overlay gefiel nicht, der Nutzer wollte für beide das normale Panel.

## Inventar lokal bearbeiten

Aufgabe `inventar-lokal`, Code in `InventoryEdit.cpp` (Laufzeit), `InventoryEditPlan.h` (reine Logik mit Tests in
`tests/GameTests/InventoryEditTests.cpp`), `RewardPatches.cpp` (Bestätigen und Host-Übernahme) und `src/Sync/Inventory/RewardSync.cpp`,
Format in [Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#inventar-lokal-mod-kompatibilität-4). Ersetzt die Fernsteuerung über Wahl
(`0x301`) und Ablage (`0x302`).

- **Lokal beim Client:** Solange das Airdrop-Panel offen ist, führt `RouteClientRpc` die Server-RPCs des Inventars (`AddToBackpack`,
  `AddToInventory`, `OccupyBackpackSlots`, `UnoccupyBackpackSlots`, `RemoveFromBackpack`, `RemoveFromInventory`,
  `Server_CreateSlotsFromBagItem`) und der Items (`SetZeroPivotTile`, `UpdateIsInBackpack`, `UpdateIsInStash`, `UpdateIsReward`,
  `UpdateIsTrash`) mit der nativen Logik lokal aus: `ProcessEventLocal` nimmt für den Aufruf `FUNC_Net` weg. Ablegen, Drehen, Sortieren,
  Rucksackteile und neue Felder sind damit sofort sichtbar. `RemoveFromInventory` zerstört beim Client nie, damit sich ein verbrauchter
  Rucksack zurücklegen lässt. `ApplyAddToBackpackEffect` merkt sich der Client nur, der Host löst ihn nach dem Ablegen aus. Alle
  anderen Server-RPCs (`FUNC_NetServer`, Client-RPCs und Multicasts vom Host laufen normal) verwirft der Client, bis der Host geantwortet hat, auch die anderer Klassen (Ausrüsten, Waffen); nur Bewegung
  geht weiter. Sie nennen oft Objekte, die es nur beim Client gibt: In den ersten beiden Spieltests stürzte der Host beim Bearbeiten ab
  (Lesezugriff `0xF0`), erst am Effekt der gewählten Belohnung, dann nach dem Verschieben des Revolvers. Verworfene RPCs stehen je
  Bearbeitung einmal im Log.
- **Geteilt:** Beim Bestätigen ein Edit: nur die geänderten Items als Endzustand (Index im Ausgangsbild und Prüfsumme des
  `ItemData`-Namens, vorhanden, im Rucksack, Papierkorb, Drehung, Pivot, Felder), die gewählte Belohnung und die neu entstandenen
  Felder, dazu Sitzung und Revision der Auswahl. Keine Objektzeiger, keine Zwischenschritte.
- **Entscheidet:** Der Host. Er ordnet die Items über Index und Prüfsumme dem Clientinventar zu, prüft Form, Sitzung und freie oder
  neue Felder, legt die Wahl mit `CreateAndAddItem` an und führt den Plan (`Plan`) in einem Durchgang mit den nativen Funktionen aus:
  erst aus dem Rucksack nehmen, entfernen, Felder anlegen, dann ablegen. Das Ergebnis repliziert nativ zum Client.
- **Ablehnung und Abbruch:** Der Client hält das Ausgangsbild, bis die Antwort (`0x304`) kommt. Bei Ablehnung, geschlossenem Panel
  ohne Wahl oder Verbindungsverlust rollt `RevertClient` mit demselben Plan lokal zurück: verbrauchte Items wieder hinein, lokale
  Belohnungen und neue Felder (`DestroySlotInstance`) wieder hinaus. Bis zur Antwort wiederholt der Client den Edit jede Sekunde, der
  Host übernimmt jede Kennung nur einmal.
- **Diagnose:** Logzeilen `Inventar lokal: …`, mit `DDCOOP_TRACE_INVENTORY=1` jeder einzelne Aufruf.

**Geprüft** (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, `tools/spike/guided/inventar-lokal.txt`): Der Client legte
Rucksackteile, verschob und drehte Revolver, Pistole, Schrotflinte und Baseballschläger, neue Felder erschienen sofort. Vier Edits,
darunter einer mit drei neuen Feldern und ein reines Umsortieren ohne Wahl, übernahm der Host jeweils vollständig. Danach meldete
`Get-Status -Inventory` beide Inventare vollständig und gleich. Tank per Speicherschreiben auf 118 von 120, echtes Rundenende über den Bus
bis Tag 2, dort gekämpft: kein Absturz, Inventare stabil. Der letzte Vergleich in Tag 2 wich nur um die drei lokalen
Anzeige-Instanzen einer gerade offenen Auswahl ab (`reward=1`), das ist so gewollt. Die ersten beiden Läufe stürzten beim Host ab, siehe
oben; behoben. Danach im Spiel nicht mehr geprüft: die Begrenzung des Verwerfens auf `FUNC_NetServer`, zuvor verwarf der Client auch
`ClientSetViewTarget`, `ClientEffectApplied` und Gameplay-Cues vom Host. Abbruch und Ablehnung sind nur in Tests und über das
Schließen ohne Wahl (`Ausgangsstand wiederhergestellt, vollständig=true`) belegt, eine Ablehnung durch den Host kam im Spiel nicht vor.
Offen und nicht Teil dieser Aufgabe: Beim Rundenende sieht der Client noch die alte Sperre statt Rundenübersicht und Lager
(`rundenende-client`).

### Ablehnung mit Grund

Aufgabe `lager-edit-ablehnung`, Code in `RewardPatches.cpp` (`ApplyClientEdit`, `ResolveClientEdit`), `InventoryEdit.cpp`
(`RevertClient`, `Apply`), `InventoryEditPlan.h` (`EditReason`, `Verdict`, mit Tests) und `src/Sync/Inventory/RewardState.h`. Format in
[Kontrollkanal](../../docs/CONTROL_PROTOCOL.md#antwort-mit-grund-mod-kompatibilität-14).

**Befund vorher** (Live-Test 10.11.2026 und Code): Ein großer Lager-Edit wurde abgelehnt, der Grund stand nur im Log des Hosts. Der
Client stellte seinen Ausgangsstand unvollständig her. Danach blieb er im Lager „bereit“ (Knopf gelb), denn das Bestätigen hielt bis
zur Antwort und wurde bei einer Ablehnung nicht zurückgenommen. Mit gehaltenem Bestätigen beginnt `BeginPanelEdit` nichts: Zwei
Aufwertungen liefen nur nativ beim Client, Verkäufe wurden verworfen, und der Host hätte ohne den Client weiterreisen können. Dazu
meldete `ApplyClientEdit` „übernommen“, auch wenn nur ein Teil der Schritte gelang.

- **Geteilt:** Die Antwort `0x304` trägt Stand und Grund (Mod-Version 14). Sonst nichts Neues.
- **Entscheidet:** Der Host wie bisher. Jede Ablehnung nennt einen Grund aus `EditReason`; nach einer Ablehnung hat er nichts geändert.
  Gelingt nach bestandener Prüfung nicht jeder Schritt, meldet er „teilweise übernommen“.
- **Beim Client:** Der Grund steht im Log (`Host hat Edit … abgelehnt: …`). Im Lager nimmt eine Ablehnung das Bereit zurück: Der Knopf
  verliert die Farbe, der nächste Zug beginnt eine neue Bearbeitung, der Spieler bestätigt erneut. Bei „teilweise übernommen“ rollt
  der Client nicht zurück, weil der Host schon geändert hat; er schreibt eine Warnung, sein Stand kann bis zur Replikation abweichen.
- **Zurückrollen:** `RevertClient` liest nach einem unvollständigen ersten Durchgang den Stand neu und versucht den Rest ein zweites
  Mal. Weicht ein Item danach noch ab, nennt das Log Ist und Soll (vorhanden, Rucksack, Drehung, Pivot, Felder, Papierkorb, kaputt).
- **Klon nach Aufwertung (`opt-airdrop-edit-ungueltig`, Nutzerentscheidung 13.11.2026):** Eine schon aufgewertete Eingabe kommt
  während der Bearbeitung nicht wieder ins Inventar. Inventar-Aufrufe für sie verwirft der Client (`… für schon aufgewertete Eingabe
  verworfen`), solange sie nicht im Inventar liegt. Liegt eine Eingabe direkt nach `UpgradeItems` noch im Inventar, entfernt
  `RecordUpgrade` sie sofort lokal. Das Aufräumen beim Bestätigen bleibt als Rückfall.
- **Ungültige Bearbeitung im Lager:** Nimmt der Client seine Bearbeitung beim Bestätigen selbst zurück (Edit ungültig), bestätigt er
  nicht und gilt nicht als bereit (`ClientFinishReverted`); vorher lief das Bestätigen mit still zurückgesetztem Lager weiter.

**Geprüft** (14.11.2026): Build und Unit-Tests. **Nicht im Spiel geprüft**, auch nicht nachgestellt: Die Ursache der Ablehnung vom
10.11. ist weiter unbekannt, das Host-Log dieser Sitzung liegt nicht vor; warum das Zurückrollen damals unvollständig blieb, ist nicht
belegt, der zweite Durchgang ist eine Absicherung, kein Nachweis. Offen ist auch, wie das Panel aussieht, wenn der Spieler eine schon
aufgewertete Belohnung erneut aus der Anzeige zieht und der Aufruf verworfen wird. Der Branch enthält `opt-rucksack-versatz` (#242)
und `opt-station-zug` (#243).

**Neue Felder sofort sichtbar (`ausruestung-felder`, 06.11.2026).** Fehlerbild: Legt der Client einen Rucksack-Block an, entstanden die
Felder lokal (Client-Inventar 11 statt 8 Slots, Log `Server_CreateSlotsFromBagItem lokal, 3 Felder`), das Panel zeigte sie aber erst,
nachdem der Host etwas repliziert hatte. Ursache: Die Feld-Widgets hängen an einem nativen Delegate am `InventoryComponent` (`+0x110`,
nicht im SDK benannt), den nur `OnRep_Slots` auslöst (Implementierung `0x596D970` ruft nur dessen `Broadcast`). Beim Client läuft
`OnRep_Slots` nur bei Replikation vom Host. Jetzt ruft der Client nach der lokalen Feldanlage und nach dem lokalen Zurückrollen mit
`DestroySlotInstance` `OnRep_Slots` mit dem alten Feldstand selbst auf (`NotifySlots`), also derselbe Weg wie bei der Replikation.
Logzeile `Inventar lokal: Felder neu angezeigt, 11 statt 8`.

**Geprüft** (06.11.2026, Build `26187885`, ein PC, Lobby, Godmode, `tools/spike/guided/ausruestung-felder.txt`): Vor dem Fix
nachgestellt (Felder unsichtbar), mit dem Fix erscheinen sie beim Anlegen sofort. Wahl eines anderen Items nimmt den Block wieder heraus.
Der Host übernahm den Edit mit 3 neuen Feldern, `Get-Status -Inventory` und der Desync-Melder meldeten die Inventare gleich, kein
Absturz. Nicht in diesem Lauf geprüft: Rundenende danach; der Nutzer schloss die Aufgabe vorher ab. Der Befund „Felder nach dem
Rundenende wieder im Lager“ stammt aus dem Test vor `inventar-lokal`. Seitdem übernimmt der Host neue Felder im Edit, und der
`inventar-lokal`-Lauf blieb über das Rundenende bis Tag 2 gleich. Das Tab-Inventar lässt sich im Run nicht öffnen, die Anzeige außerhalb
des Airdrop-Panels ist daher nicht eigens angesehen.

## Waffen aus der Itemauswahl des Clients (`waffe-client-auswahl`)

Im Live-Test am 06.11.2026 wirkten Waffen, die der Client in der Itemauswahl tauschte, im Spiel nicht. Drei Ursachen:

1. **Entfernstil vertauscht.** Beim Übernehmen nahm der Host ein Item mit `RetainEffects` (2) aus dem Rucksack, wenn es ihn
   verließ, und mit `ForceRemoveAllEffects` (0), wenn es nur verschoben wurde. Das native Panel macht es umgekehrt. Folge: Eine
   abgelegte Waffe schoss weiter, eine verschobene verlor ihre Wirkung. `RemovalStyle()` in `InventoryEdit.cpp` folgt jetzt dem Panel.
2. **Kein Auffrischen der Wirkungen beim Host.** Legt der Host selbst ab, folgt auf `OccupyBackpackSlots` ein vollständiges
   Auffrischen beider Figuren (`RemoveAllEffects`, `RemoveEffectsFromItem`, `ApplyEffectsFromItem` je Item, im Trace belegt). Beim
   Übernehmen eines Client-Edits fehlte es. Eine neue Waffe wirkte erst nach dem nächsten Levelaufstieg, der ebenfalls auffrischt.
   `ApplyClientEdit` ruft jetzt `InventoryComponent.RefreshItemEffects(false, GetEffectManager())` für das Inventar des Clients und
   das des Hosts. Das zusätzliche `ApplyAddToBackpackEffect` nach dem Ablegen ist entfallen: `AddToBackpack` ruft es beim Host
   selbst, der zweite Aufruf legte die Rucksackwirkung doppelt an.
3. **Waffenslots beim Client während der Bearbeitung.** Belegte Hände (`UDDCharacterAttributeSet.OccupiedHands`) setzt nur der
   Host über die Itemwirkungen. Der Client verwirft deren RPCs während der Bearbeitung, also gab eine abgelegte Waffe keinen Slot
   frei und das Panel ließ keine neue zu. Das war schon in `inventar-lokal` (`f42b6d6`) so, kein Rückschritt. Jetzt rechnet der
   Client lokal vor: Ausgangswert + (Hände der Rucksackitems jetzt - beim Start), je Item über
   `InventoryEffectHelperLibrary.GetHandsRequiredForItem`. Er schreibt nur `CurrentValue` und setzt den eigenen Hände-Balken über
   `HandBarDisplay.UpdateCurrentHandsBar`. Kein `OnRep_OccupiedHands`, sonst rechnet das ASC den Wert aus seinen Modifikatoren
   neu. `RefreshHandsBar` zeichnet den Balken nicht neu (im Spiel geprüft). Verbindlich bleibt der Host: Nach dem Übernehmen kommt
   sein Wert über die Replikation, bei Ablehnung oder Abbruch stellt `RevertClient` den Ausgangswert wieder her. Das Attributset
   gehört dem PlayerState, nicht der Figur.
4. **Zusätzliche Hände beim Client während der Bearbeitung (`client-roboterarm`).** Der Roboterarm gibt seine Hand als
   GameplayEffect (`GE_IncreaseHands_C`, `ExtraHands` +1), den nur der Host beim Übernehmen anlegt. Bis dahin hatte der Client
   keine Hand mehr frei, und das Panel lehnte die Waffe ab, für die der Arm gedacht war. Dieselbe Vorschau rechnet jetzt auch
   `ExtraHands` vor: Ausgangswert + (Hände, die die Rucksackitems geben, jetzt - beim Start). Die Hände eines Items kommen aus
   seinen Daten (`HandPreview.h`: nur additive Modifikatoren auf `ExtraHands` mit fester oder über Stufe und Kurve bestimmbarer
   Größe), gerechnet mit `FloatData.GetContextualValueForRarity` und `DataTableFunctionLibrary.EvaluateCurveTableRow`. Die Länge
   des Balkens setzt `HandBarDisplay.UpdateMaxHandsBar` aus `GetFreeHands` + belegt. Verbindlich bleibt der Host, wie bei den
   belegten Händen. Schalter `DDCOOP_HANDS_PREVIEW_NATIVE=1`: ohne diese Vorschau, zum Vergleich. Messung:
   [Roboterarm beim Client](../../docs/archive/GAME_ANALYSIS.md#roboterarm-beim-client-client-roboterarm).

**Geprüft** (07.11.2026, Build `26187885`, ein PC, Lobby, Godmode, Trace `DDCOOP_TRACE_INVENTORY=1`, vom Nutzer gespielt):
Waffen ablegen, tauschen und wieder ausrüsten in der Itemauswahl des Clients; der Hände-Balken des Clients folgt sofort
(Log „Hände-Vorschau 2 statt 1“ und zurück). Nach dem Bestätigen übernahm der Host den Edit vollständig; `tools/spike/weapons.py` zeigte beim Host für beide Figuren genau die Rucksackwaffen ausgerüstet (Client: abgesägte Schrotflinte und Pistole), die Rucksäcke gleich wie beim Client. Ein Rückbau auf `f42b6d6`
zeigte denselben Fehler bei den Waffenslots. Nicht geprüft: zwei PCs über das Internet, Ablehnung eines Edits mit Hände-Vorschau.

