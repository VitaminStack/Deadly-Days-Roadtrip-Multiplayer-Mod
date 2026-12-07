# Konzept: geteiltes Inventar online für zwei bis vier Spieler

Konzept der Aufgabe `coop-inventar-konzept` für Build `26786272`. Umgesetzt wird es von `coop-inventar-zwei` (zwei Spieler) und `coop-inventar-geteilt` (drei und vier Spieler).
Die Befunde zum nativen Koop-Inventar, auf die es sich stützt, stehen in [Natives Koop-Inventar](themen/INVENTAR_UND_HANDEL.md#natives-koop-inventar).
**Belegt** heißt durch Code, Test, Exe oder Messung gedeckt, **Vermutung** heißt abgeleitet und nicht geprüft.

**Stand:** Vom Team freigegeben: nur im eigenen Bereich ablegen, Vorrat und Lager je Spieler, Anordnung für drei und vier Spieler, Modus neben dem gespeicherten Run.
Auf Vorgabe des Teams wirken Feldwirkungen auch auf Items der Mitspieler, sofern diese im Wirkbereich liegen ([Regel 3](#wirkregeln-über-bereichsgrenzen)).
Der Spieltest im lokalen Koop steht noch aus, siehe [Offen vor der Umsetzung](#offen-vor-der-umsetzung).

## Kurzfassung

- Ein Inventar je Spieler bleibt, wie im lokalen Koop und im Modus „Eigene Inventare“: je Spieler eine native `UInventoryComponent` an seinem PlayerState, nativ repliziert. Das geteilte Inventar ist eine gemeinsame Ansicht mit einem Bereich je Spieler und Wirkregeln über die Bereichsgrenzen, kein neuer Container.
- Jeder Spieler legt nur im eigenen Bereich ab. Damit bleibt jeder Bereich genau einem Bearbeiter und einer Buchung beim Host zugeordnet, der vorhandene Edit-Weg (`0x300`–`0x309`) trägt ohne Sperren.
- Wirkungen von Unterstützungs-Items rechnet beim Host das Spiel selbst über alle Bereiche; der Client rechnet dieselben nativen Funktionen lokal für Anzeige und Hervorhebung. Gebucht wird nur beim Host.
- Feldwirkungen (Hantel, Nachbarfelder) wirken über die Bereichsgrenze auf Items der Mitspieler, sofern sie im Wirkbereich liegen. Gerechnet wird in einem gemeinsamen Raster aus den Bereichen und ihrem Versatz.
- Der native `CoopInventoryCoordinatorComponent` und `bCoopEnabled` bleiben aus. Airdrop-Wahl, Lager und Rundenende laufen in beiden Modi über die vorhandenen Abläufe der Mod.

## Datenmodell

| Begriff | Inhalt | Wer schreibt | Wie kommt es zum Client |
|---|---|---|---|
| Bereich | Die `UInventoryComponent` eines Spielers: Felder (`Slots`), Items (`MyItems`), Rucksäcke | Host, über native Server-RPCs und Edits | Native Replikation, wie heute (Belegt: `HandEffects.cpp` liest die Rucksäcke aller Spieler über `PlayerArray`) |
| Spieler-Slot | Zahl 0 bis 3 je Spieler, fest für den Run; 0 ist der Host | Host | Neu: im Fortschrittsbild oder einer eigenen Nachricht, Format vor der Umsetzung in [CONTROL_PROTOCOL](CONTROL_PROTOCOL.md) eintragen |
| Anordnung | Lage jedes Bereichs in der gemeinsamen Ansicht, abgeleitet aus Slot und Spielerzahl | Niemand, jeder rechnet sie aus dem Slot | Nicht übertragen |
| Seltenheit | `ItemRarity` aller Items aller Bereiche | Host | Heute nur für das eigene Inventar (`0x308`); im geteilten Modus für alle Bereiche nötig, damit Anzeige und Wirkung beim Client stimmen |
| Rucksack-Platten | `PlacedBagWrappers` je Bereich | Client trägt sie nach (`rucksack-platte-client`) | Heute nur für das eigene Inventar; im geteilten Modus für alle Bereiche |
| Koop-Modus | `Own` oder `Shared` | Host vor „Create lobby“ | Lobby-Daten `ddcoop_mode` (Belegt, `src/Net/CoopMode.h`) |

Der Spieler-Slot ist vom Spielerindex des Spiels getrennt. Das Spiel kennt nur 0 und 1 (`ULocalCoopSubsystem::GetPlayerController`), alle Remote-Controller gelten im Spielcode als Index 1 ([Bis zu vier Spieler](MEHR_SPIELER.md#spielseite)).
Der Slot ist der Schlüssel der Mod für Bereich, Anordnung und Farbe; vergeben wird er in Beitrittsreihenfolge, ein Wiederbeitritt mit demselben Steam-Konto bekommt denselben Slot zurück (wie `RejoinPolicy.h`).

## Anordnung und Größe der Bereiche

- **Zwei Spieler:** wie im lokalen Koop nebeneinander, Slot 0 links, Slot 1 rechts. Nativ gibt es dafür die geteilte Ansicht des Inventar-Panels (`dd.Coop.SplitBackpackView`, Standard 1 „beide Rucksäcke nebeneinander“, Belegt in der Exe).
- **Drei und vier Spieler:** zwei Reihen, oben Slot 0 und 1, unten Slot 2 und 3. Jeder Bereich behält seine eigene Größe, denn Rucksäcke wachsen je Spieler.
  Das native Panel kennt nur einen zweiten Bereich (`P2BackpackRegionOffset`, `InventoryDecorationBackpackP2`, `SecondaryInventoryComponent`, Vermutung aus dem SDK), Slot 2 und 3 muss die Mod selbst darstellen.
  Fällt das zu teuer aus, zeigt das Panel den eigenen Bereich und einen umschaltbaren Mitspieler (nativ `SetViewingPlayerIndex`); die Wirkungen gelten trotzdem über alle Bereiche. Die Entscheidung trifft `coop-inventar-geteilt`.
- Jeder Spieler sieht alle Bereiche, nur den eigenen kann er bearbeiten. Fremde Bereiche sind Anzeige: Überfahren zeigt Werte und Hervorhebung, Ziehen ist gesperrt.

### Gemeinsames Raster

Die Anordnung legt zugleich die Geometrie der Feldwirkungen fest: Was in der Ansicht nebeneinander liegt, ist auch für Wirkungen benachbart.

- Jeder Bereich behält seine eigenen Feldkoordinaten (`UBackpackSlot::Coordinates`). Im gemeinsamen Raster liegt er um einen ganzzahligen Versatz in Feldern verschoben: gemeinsames Feld = eigenes Feld + Versatz des Slots.
- Slot 0 hat den Versatz 0. Ein rechter Nachbar beginnt eine Spalte nach der rechtesten belegbaren Spalte des linken Bereichs, oben bündig an dessen oberster Zeile. Eine untere Reihe beginnt eine Zeile nach der untersten Zeile der oberen Reihe, links bündig.
- Zwischen den Bereichen liegt keine Leerspalte. So erreicht eine Nachbarfeld-Wirkung am Rand die angrenzenden Felder des Mitspielers.
- Der Versatz ändert sich, wenn ein Rucksack wächst oder schrumpft. Host und Clients rechnen ihn aus denselben replizierten Feldern und brauchen keine Nachricht.
- Ob der Versatz des lokalen Koops (`P2BackpackRegionOffset`, in Pixeln) dieselbe Lage ergibt, zeigt der Spieltest. Die Regel oben gilt online unabhängig davon (Festlegung, kein Befund).

## Wer legt wo ab

Ein Spieler legt nur im eigenen Bereich ab. Gründe:

- Jeder Bereich hat genau einen Bearbeiter. Gleichzeitige Bearbeitungen desselben Containers kommen nicht vor, es braucht keine Sperre und keine Revision je Bereich.
- Der vorhandene Edit-Weg bleibt gültig: Der Host wendet den Edit eines Peers auf das Inventar des Controllers dieses Peers an ([Sync je Peer](MEHR_SPIELER.md#sync-je-peer)).
- Im lokalen Koop serialisiert das Spiel Bearbeitungen über eine einzige UI-Autorität mit Übergabe (`ECoopUIHandoffMode`, `dd.Coop.UIAuthorityMode`). Online bearbeiten alle gleichzeitig; das ersetzt die Regel „nur im eigenen Bereich“.

Ein Item an einen Mitspieler geben ist eine eigene, spätere Stufe: ein Vorgang „Übergabe“, den der Host als Ganzes bucht (aus Bereich A entfernen, in Bereich B in den Vorrat legen), mit Ablehnung, wenn eine der beiden Seiten gerade eine offene Bearbeitung hat. Er ist nicht Teil von `coop-inventar-zwei`.

## Vorrat und Lager

- Im lokalen Koop teilen sich beide Spieler ein Lager (`GetCoopStashInventory`, Hilfetext der geteilten Ansicht), und P2 hat keinen eigenen Vorrat (`P2ReserveProhibited`, Vermutung).
- Online behält im geteilten Modus jeder Spieler seinen eigenen Vorrat und sein eigenes Lager, wie im Modus „Eigene Inventare“. Ein gemeinsames Lager hätte mehrere gleichzeitige Bearbeiter desselben Containers und bräuchte Revision und Sperre beim Host.
- Ein gemeinsames Lager ist eine mögliche spätere Stufe, zusammen mit der Übergabe zwischen Spielern. Nicht Teil von `coop-inventar-zwei`.

## Wirkregeln über Bereichsgrenzen

**Was das Spiel mitbringt (Belegt für `26786272`):**

- Jede Itemwirkung hat einen Zielbereich `EItemEffectTargetInventoryScope` mit den Werten `AllActivePlayerBackpacks` und `SourceBackpackOnly` (Feld `TargetInventoryScope` im Wrapper der Itemwirkung). Namen in der Exe belegt; dass `AllActivePlayerBackpacks` der Standardwert 0 ist, stammt aus dem SDK von Build `26187885`.
- Die Plasmahand wirkt online ohne `bCoopEnabled` auf die Waffen beider Spieler (gemessen, [Inventar](themen/INVENTAR_UND_HANDEL.md#überblick), `HandEffectPolicy.h`).
- Hantel und Hand des Blutes wirken über ihre Selektorfelder im eigenen Rucksack (`GetSelectorTilePositions` je Inventar).
  Das Spiel führt den Abzug je Feld im `HandReductionTileSubsystem` mit dem Schlüssel Inventar plus Feld (`GetReductionForTile(Inventory, X, Y)`, genutzt in `HandEffects.cpp`). Feldwirkungen rechnen also in den Koordinaten eines Rucksacks; ein gemeinsames Raster gibt es dort nicht.
- `GetCoopPlayerInventory(Index)` geht über `ULocalCoopSubsystem::GetPlayerController(Index)` zum PlayerState und dessen Inventar. Mehrere ihrer Aufrufer begrenzen die Spielerzahl über `GetSharedPlayerCount` (ohne Koop 1). Die nativen Koop-Wege reichen damit höchstens zu zwei Inventaren.

**Regel im Modus „Geteiltes Inventar“:**

1. Wirkungen mit `AllActivePlayerBackpacks` treffen Items in allen Bereichen, für zwei bis vier Spieler.
2. Wirkungen mit `SourceBackpackOnly` bleiben im eigenen Bereich.
3. Wirkungen über Selektorfelder (Nachbarfelder, Form, Abstand) wirken auch auf Items der Mitspieler, sofern deren Felder im Wirkbereich liegen (Vorgabe des Teams).
   Der Wirkbereich wird im [gemeinsamen Raster](#gemeinsames-raster) bestimmt: die Selektorfelder der Quelle in ihren eigenen Koordinaten, plus Versatz ihres Bereichs. Jedes Feld, das dabei in einem anderen Bereich liegt, gehört zu diesem Bereich, in dessen Koordinaten zurückgerechnet (minus dessen Versatz).
   Felder in Lücken zwischen den Bereichen oder außerhalb aller Bereiche treffen nichts, wie ein Feld außerhalb des Rucksacks heute.
   Abstände (Manhattan, Chebyshev, Kantenabstand) rechnen ebenfalls im gemeinsamen Raster.
   `SourceBackpackOnly` hat Vorrang: Eine Wirkung mit diesem Zielbereich bleibt auch mit Selektorfeldern im eigenen Bereich.
   Das ist eine Erweiterung der Mod, kein Befund: Im Spiel führt der Abzug je Feld Inventar und Feld getrennt (oben), ein gemeinsames Raster gibt es dort nicht. Ob der lokale Koop über den Rand rechnet, zeigt der Spieltest; er ändert an dieser Regel nichts, liefert aber den Vergleich.
4. Im Modus „Eigene Inventare“ bleibt alles wie heute. Dort wirkt `AllActivePlayerBackpacks` schon zwischen Host und erstem Client (Plasmahand, oben). Der geteilte Modus fügt die Spieler 3 und 4, die gemeinsame Ansicht und die Hervorhebung über alle Bereiche hinzu.
   Wie der Host heute für die Spieler 3 und 4 rechnet, ist offen: Der Spiegel des Clients (`HandEffects.cpp`) nimmt alle Spieler aus `PlayerArray`, das Spiel vermutlich nur die Indizes 0 und 1. Prüfen mit `Start-Session.ps1 -Clients 2`; weicht es ab, ist das ein Fund für den Modus „Eigene Inventare“.

**Wo gerechnet wird:**

- Host: Das Spiel führt die Itemwirkungen aus und bucht sie (Buffs, Werte, belegte Hände). Die Mod erweitert dort den Kreis der Ziel-Inventare auf die Spieler 3 und 4 und ergänzt für Feldwirkungen die Felder in fremden Bereichen.
  Die ergänzten Wirkungen bucht der Host mit den nativen Funktionen auf das Ziel-Inventar: Abzug der Hände über `AddReductionToTile(Inventar des Mitspielers, X, Y)`, Werte und Buffs über `ApplyEffectToOther`/`ApplyEffectToBackpackSlot` mit dem Item oder Feld des Mitspielers.
  Vermutung: Die Funktionen nehmen ein fremdes Inventar an; `HandReductionTileSubsystem` ist ein Welt-Subsystem und schlüsselt nach Inventar.
  Beim Entfernen, Verschieben und Wachsen eines Rucksacks baut der Host die ergänzten Wirkungen ab und neu auf, wie das Spiel es für den eigenen Rucksack tut (`RefreshItemEffects`).
- Client: dieselben nativen Funktionen, lokal, für Anzeige, Überfahr-Hervorhebung (`ShowItemsThatInfluenceItem`, `ShowSelectorPreviewForItem`) und Hände-Vorschau, wie heute `HandEffects.cpp` für die Hände.
  Die Hervorhebung beim Client für den eigenen Rucksack baut `opt-waffen-hover` (#373, Draft-PR #464); der geteilte Modus erweitert deren Weg auf alle Bereiche und baut keinen zweiten.
  Versatz und Zuordnung der Felder zu Bereichen stehen in einer reinen Policy (`*Policy.h`), die Buchung beim Host und Spiegel beim Client gemeinsam nutzen; so rechnen beide Seiten denselben Wirkbereich. Abweichungen meldet der Desync-Melder; der Hash bekommt dafür die Waffenwerte aller Bereiche.

**Andockpunkte (Vermutung, vor der Umsetzung zu belegen):**

- Wo das Spiel die Ziel-Inventare einer Wirkung sammelt (`FSelectorCalculationData::TargetInventories`, `FSelectorInventoryResult`, `FItemEffectContext::TargetInventoryComponent`): hier die Inventare der Slots 2 und 3 ergänzen.
- Wo das Spiel die Selektorfelder einer Wirkung auf Felder abbildet (`GetSelectorTilePositions(Item, Inventar)`, `FSelectorCalculationData::SelectedTilePositions`, `ApplicableSlots`): hier die Felder im gemeinsamen Raster den fremden Bereichen zuordnen.
- `HandReductionTileSubsystem` (`AddReductionToTile`, `RemoveReductionFromTile`, `GetReductionForTile`, je Inventar und Feld; Belegt, genutzt in `HandEffects.cpp`): nimmt den Abzug auf Felder des Mitspielers auf.
- `GetCoopPlayerInventory` und `GetSharedPlayerCount`: liefern heute höchstens zwei Inventare. Ein Hook darauf wirkt aber auch auf XP und Koordinator, darum besser die Sammelstelle selbst.
- `IsCrossBackpackEffectsEnabled` gab es im SDK von `26187885`, im aktuellen Build fehlt der Name. Kein Andockpunkt.

## Was lokal bleibt, was geteilt wird, wer bucht

| Teil | Lokal beim Client | Über die Leitung | Bucht |
|---|---|---|---|
| Anzeige aller Bereiche, Anordnung, Farben | Ja, aus Slot und replizierten Inventaren | Nur der Slot je Spieler | – |
| Drag, Drehen, Platzierungsvorschau im eigenen Bereich | Ja, natives Panel | – | – |
| Hervorhebung beim Überfahren, Wirkungsberechnung zur Anzeige | Ja, native Funktionen über alle Bereiche | – | – |
| Ablegen, Aufwerten, Verkauf, Reparatur | Lokale Bearbeitung | Edit wie heute (`0x300`–`0x309`) | Host |
| Wirkungen auf Waffen (Werte, Buffs, Hände) | Nur Anzeige | Native Replikation der Ergebnisse, wo vorhanden; sonst Spiegel wie `HandEffects.cpp` | Host |
| Seltenheiten fremder Bereiche | Anzeige | Erweiterung von `0x308` auf alle Bereiche | Host |
| Airdrop-Wahl, Lager, Rundenende | Wie heute | Wie heute | Host |

## Beide Modi nebeneinander

- Gemeinsam: Inventar je Spieler, Edit-Weg, Ablehnung und Rücknahme, Airdrop-Auswahl je Client, Lager mit Bereit, Wiederbeitritt (`RejoinPolicy.h`), Schrott als Gruppenkonto.
- Nur „Geteiltes Inventar“: die gemeinsame Ansicht mit allen Bereichen, die Wirkungen über alle Bereiche und Slots 2 und 3, die Seltenheiten und Rucksack-Platten aller Bereiche.
- Gewählt wird der Modus vom Host vor „Create lobby“, er steht in den Lobby-Daten und ist während der Sitzung fest (Belegt). Jeder modusabhängige Pfad fragt genau diesen Wert; es gibt keinen zweiten Schalter.
- Keine doppelte Buchung: Der geteilte Modus fügt keinen Buchungsweg hinzu. Er ändert nur, welche Ziel-Inventare eine native Wirkung beim Host sieht und was der Client anzeigt.
- Spielstand: Der Modus steht heute nicht im Spielstand. Die Mod legt ihn neben dem gespeicherten Run ab und lehnt beim Fortsetzen einen anderen Modus ab (vom Team freigegeben).

## Beitritt, Ausstieg, Spielstand

- **Beitritt:** Der Host vergibt den kleinsten freien Slot und schickt ihn. Der neue Spieler beginnt mit seiner Startausrüstung in seinem Bereich, wie heute.
- **Ausstieg mitten im Run:** Der PlayerState verschwindet und mit ihm sein Inventar. Der Host merkt es sich wie heute je Steam-Konto; der Slot bleibt für dieses Konto reserviert, der Bereich wird leer und grau angezeigt. Wirkungen seiner Items enden, Wirkungen anderer auf ihn ebenso.
- **Wiederbeitritt:** gleicher Slot, Inventar zurück über `RejoinPolicy.h`, dann rechnen die Wirkungen beim nächsten Auffrischen wieder über alle Bereiche.
- **Spielstand:** Inventare speichert das Spiel je Spieler wie heute. Die Slot-Zuordnung gilt nur für die Sitzung; nach dem Laden vergibt der Host neu nach Beitrittsreihenfolge, gemerkte Inventare gehen per Steam-Konto an ihren Spieler.

## Warum nicht der native Koordinator und nicht `bCoopEnabled`

- `UCoopInventoryCoordinatorComponent` hängt am GameState und repliziert nicht; seine Wege (`TransferItem`, `ClaimReward`, Reward-Sitzung mit `EligiblePlayers` und `ClaimQuotas`) rechnen mit den Indizes 0 und 1 (Belegt in der Exe: `ClaimReward` und `GetHiddenP2ReserveItemCount` holen Inventare über `GetCoopPlayerInventory`).
- Mit `bCoopEnabled` hing das Lager, weil „Bestätigen & Wechseln“ die UI-Autorität an das lokale Gerät von P2 übergeben will, das online fehlt; `ClaimReward` für einen Remote-P2 ließ das Panel offen (Belegt für Build `26187885`, [Archiv](archive/GAME_ANALYSIS.md#airdrop-auswahl-für-beide-spieler-airdrop-auswahl)).
- Beides ist weiter richtig verworfen: Die Abläufe der Mod (Auswahl je Client, Host hält Bestätigen, Lager mit Bereit) decken zwei bis vier Spieler ab, der Koordinator höchstens zwei, und er bräuchte einen Fernsteuerweg für die lokale UI-Autorität.
- Übernommen wird vom nativen Koop nur, was ohne `bCoopEnabled` geht: die geteilte Ansicht des Panels, falls sie sich ohne Koop einschalten lässt, und die Wirkungsfunktionen.

## Antworten auf das Architekturprinzip

Fragen aus [ARCHITECTURE](ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren).

### Was bleibt lokal?

Anzeige aller Bereiche, Anordnung, Farben, Drag und Platzierungsvorschau im eigenen Bereich, Hervorhebung beim Überfahren und die Berechnung der Wirkungen für die Anzeige, jeweils mit den nativen Funktionen des Panels und der Wirkungsbibliothek.

### Was muss geteilt werden und warum?

Der Spieler-Slot, weil das Spiel nur P1 und P2 kennt und alle Seiten dieselbe Anordnung brauchen. Die Seltenheiten und Rucksack-Platten aller Bereiche, weil sie nicht replizieren und sonst Anzeige und Wirkung beim Client abweichen. Alles andere kommt über native Replikation (Inventare) oder die vorhandenen Edits.

### Wer entscheidet?

Der Host bucht jede Bearbeitung und jede Wirkung. Clients bearbeiten nur den eigenen Bereich lokal und bekommen Bestätigung oder Rücknahme wie heute.

### Welcher bestehende Weg wird wiederverwendet oder ersetzt?

Wiederverwendet: Edit-Weg `0x300`–`0x309`, Seltenheiten `0x308` (erweitert auf alle Bereiche), Rucksack-Platten des Clients, Hände-Spiegel `HandEffects.cpp`, Airdrop-Auswahl, Lager, Rundenende, Wiederbeitritt, Koop-Modus aus der Lobby.
Nicht genutzt: Koordinator, `bCoopEnabled`, UI-Autorität des lokalen Koops.
Neu: Slot je Spieler, gemeinsames Raster, Erweiterung der Ziel-Inventare und der Feldwirkungen beim Host, Darstellung der Bereiche 2 und 3.

### Wie werden Ablehnung, Wiederholung und Zustandsneuaufbau getestet?

- Unit-Tests ohne Spiel: Slot-Vergabe und Wiederbeitritt (Policy wie `RejoinPolicy.h`), Versatz im gemeinsamen Raster bei wachsenden Rucksäcken, Zuordnung von Selektorfeldern zu fremden Bereichen (Rand, Lücke, außerhalb), Zielmenge einer Wirkung je Zielbereich und Spielerzahl.
- Ablehnung: ein Edit, der nach einer fremden Wirkungsänderung nicht mehr passt, fällt wie heute ganz zurück (`InventoryEditTests.cpp`).
- Zustandsneuaufbau: Wiederbeitritt mitten im Run mit Prüfung, dass die Waffenwerte aller Spieler danach bei Host und Clients gleich sind (Desync-Melder mit Waffenwerten aller Bereiche).
- Spieltest: die Abnahmen von `coop-inventar-zwei` und `coop-inventar-geteilt`.

## Grenzen der fest auf zwei Spieler ausgelegten Typen

| Typ oder Funktion | Zwei-Spieler-Annahme | Folge für drei und vier Spieler | Markierung |
|---|---|---|---|
| `ECoopInventoryLocationType` | `P1Backpack`, `P2Backpack`, dazu `Held`, `Stash`, `Workbench`, `RewardChoice`, `Trash` | Kein Ort für Slot 2 und 3; die Mod nutzt den Typ nicht | Belegt (Exe) |
| `ULocalCoopSubsystem::GetPlayerController(Index)` | Index 0 und 1 | `GetCoopPlayerInventory` liefert für 2 und 3 nichts | Belegt (Exe, [Bis zu vier Spieler](MEHR_SPIELER.md#spielseite)) |
| `GetSharedPlayerCount` | Mit Koop `MaxLocalPlayers` (höchstens 2), sonst 1 | Schleifen des Koordinators enden nach zwei Spielern | Belegt (Exe) |
| `UInventoryPanel` | Ein zweiter Bereich: `SecondaryInventoryComponent`, `P2BackpackRegionOffset`, `InventoryDecorationBackpackP2`, `HandBarCoopP1`/`P2`, `RefreshBackpackRegionDecorations(P1, P2)` | Bereiche 2 und 3 stellt die Mod selbst dar | Namen belegt (Exe), Rolle Vermutung |
| `FCoopRewardSessionState` | `EligiblePlayers`, `ClaimQuotas`, `ClaimedPlayers` je Spielerindex | Nicht genutzt; die Airdrop-Wahl der Mod läuft je Client | `ClaimQuotas` belegt (Exe), übrige Felder Vermutung (SDK) |
| `CoopP1Field`, `CoopP2Field` | Textfelder der Rundenübersicht (`RoundEndStatRepresentation`), keine Inventarfelder | Betrifft die Rundenstatistik, nicht das Inventar | Vermutung (SDK `26187885`) |

## Offen vor der Umsetzung

Diese Punkte klärt nur ein Spieltest im lokalen Koop ohne Mod (zwei Controller an einem PC); sie gehen mit Bildvergleich in [Natives Koop-Inventar](themen/INVENTAR_UND_HANDEL.md#natives-koop-inventar) ein:

1. Aussehen der geteilten Ansicht: Lage der beiden Rucksäcke, Vorrat, gemeinsames Lager (Bild).
2. Wirkung über die Bereichsgrenze: Hantel am rechten Rand von P1, eine Waffe am linken Rand von P2 (Bild der Hervorhebung beim Überfahren, benötigte Hände der Waffe vorher und nachher). Vergleich zu Regel 3 und zum gemeinsamen Raster.
3. Ablegen im fremden Bereich: Lässt das Spiel P1 im Bereich von P2 ablegen?
4. Airdrop mit zwei Wahlen (`AwaitingClaims`) und Lager mit „Bestätigen & Wechseln“ am Rundenende.

Statisch offen bleibt, wo das Spiel die Ziel-Inventare und Selektorfelder einer Wirkung sammelt; das klärt `coop-inventar-zwei` vor dem ersten Hook.
