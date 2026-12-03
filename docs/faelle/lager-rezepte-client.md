# lager-rezepte-client: Host lehnt Lager-Bearbeitungen des Clients mit Werkbank-Rezepten und Aufwertungen ab

## Reproduktion

Gemeldet in zwei Live-Tests auf zwei PCs.
Am 28.11.2026 (Mod-Version 24) lehnte der Host jede Bearbeitung mit einem Rezept ohne Vorgabe der Seltenheit ab (Minigun) und der Client verwarf Edits mit mehr als 8 Aufwertungen; behoben mit Mod-Version 25, siehe [Frühere Ursachen](#frühere-ursachen-mod-version-25).
Am 01.12.2026 abends (Mod-Version 29) lehnte der Host wieder zwei Lager-Bearbeitungen ab, das Lager fiel jedes Mal ganz zurück:

- Bearbeitung 1 (24 Items, 9 Aufwertungen): Aufwertung 1 bis 8 „geprüft (Ablegen)“, Aufwertung 9 `zu ItemData_Dynamite ohne Seltenheit mit 2 Eingaben passt weder zum Ablegen noch zu einem der 20 Rezepte`.
- Bearbeitung 2, 84 s später (15 Items, 8 Ablegen-Aufwertungen): `Aufwertung 1: die Eingaben lassen sich nativ nicht zusammen aufwerten`, danach `zu ItemData_Rollerblades Rarity_2_Rare … passt weder …`.

Nachgestellt am 01.12.2026, Build `26786272`, ein PC mit zwei Instanzen, Stand main (Mod-Version 29) plus Diagnose.
Sitzung mit `Start-Session.ps1 -Mod -Godmode -Tunnel Lobby -Brief`, Run mit `Start-Run.ps1` und `run node`, Ton der Spielprozesse aus.
Items mit `!give` beim Host vor `!finish`, im Lager beim Client die Testhilfen aus [TESTING](../TESTING.md#gezielt-in-eine-karte), Bestätigen mit `!shop confirm <n>` am Panel unter `WI_BusScreen_C`.

- **Dynamit:** Feuerwerk Episch und Granate Selten im Lager, `!shop craft ItemData_Dynamite <Feuerwerk> <Granate>`, bestätigen.
  Host: dieselbe Zeile wie im Live-Test, dazu `Eingabe 1: Quelle 10 = ItemData_Firework Rarity_3_Epic, heil` und `Rezept zu dieser Ausgabe: … aus ItemData_Firework (Rarity_2_Rare) ItemData_Grenade (Rarity_2_Rare)`.
- **Ablegen nach einer Rücknahme:** Host-Reihenfolge Rollerblades Selten, Ungewöhnlich, Ungewöhnlich, Granate, Feuerwerk. Dynamit ablehnen lassen, dann `!shop upgrade 3 4` (die zwei Ungewöhnlichen beim Client), bestätigen.
  Host: `Quelle 3 = ItemData_Rollerblades Rarity_2_Rare`, `Quelle 4 = … Rarity_1_Uncommon`, `die Eingaben lassen sich nativ nicht zusammen aufwerten`, abgelehnt. Client: beide Quellen `Rarity_1_Uncommon, heil`.
- **Reparatur für das falsche Item:** Revolver heil und Revolver kaputt im Lager, nach einer Rücknahme den heilen in den Rucksack (`!shop place ItemData_Revolver`), bestätigen.
  Host: `Quelle 9 -> Platz 9: ItemData_Revolver …, kaputt`, `Handel: Reparatur für Quelle 9 …, Preis 18`, Schrott 1000 zu 982. Der Client hatte nichts repariert.

## Belege

- [Belegt, `!shop recipes`] Dynamit verlangt Feuerwerk und Granate, beide `Rarity_2_Rare`, ohne Vorgabe für die Ausgabe. Alle 20 Rezepte nennen für mindestens eine Zutat eine Seltenheit.
- [Belegt, Live-Log] Das Feuerwerk des Clients war Episch: Er hatte es um 18:26 zu Selten und um 18:29 zu Episch aufgewertet, der Host hatte beide Aufwertungen übernommen. Die Granate war Selten (Aufwertung 2 desselben Edits).
- [Belegt, Spielcode am laufenden Spiel gelesen] Die Werkbank nimmt eine Zutat, wenn die Daten stimmen, sie nicht kaputt ist und `URarity.RarityValue` des Items mindestens das der Vorgabe ist (ohne Vorgabe `MinimumItemRarity` der Daten).
  „Automatisch füllen“ probiert je Zutat steigende Abstände zur Vorgabe, das Fertigen prüft jede Zutat nur auf „mindestens“. Gemischte Abstände gehen also.
  Zusammenlegen (`CanItemsBeUpgradedTogether`) verlangt gleiche Daten, gleiche Seltenheit und beide heil.
- [Belegt, ein PC] Die Werkbank des Spiels selbst fertigt Dynamit aus Feuerwerk Episch und Granate Selten: `!shop bench <n> ItemData_Dynamite` ruft Anzeigen, automatisch Füllen und Fertigen des Panels.
  Client: `Aufwertung beim Client lokal (Aufrufer 0x5a623ae)`, `Ausgabe ItemData_Dynamite ohne Seltenheit (Spiel gab Rarity_4_Legendary)`, wie im Live-Test.
- [Belegt, Code] `IsRecipe` verlangte für eine Zutat mit Vorgabe genau diese Seltenheit. **Ursache der ersten Ablehnung.**
- [Widerlegt] Die im selben Edit reparierte und zweimal aufgewertete Granate als Ursache: Mit Feuerwerk Selten übernahm der Host denselben Ablauf („geprüft (Rezept)“).
- [Belegt, ein PC] `AddToInventory` legt ein Item vorn in `MyItems` an. Das Zurückrollen einer Bearbeitung legt entfernte Items so wieder an; der Host hat sein Array nie geändert und repliziert es nicht neu.
  Nach der Rücknahme: Host `[Rollerblades, Rollerblades, Rollerblades, Granate, Feuerwerk]`, Client `[Feuerwerk, Granate, Rollerblades, …]`. Im Live-Log dieselben Items erst als Quellen 3, 4, 7 …, nach der Rücknahme als 0 bis 16.
- [Belegt, Code] Der Host löste eine Quelle über den Platz auf, sobald dort die Daten stimmten, sonst über das erste freie Item gleicher Daten, blind für Seltenheit und Zustand. **Ursache der zweiten Ablehnung.**
- [Belegt, ein PC] Die Seltenheiten des Hosts (`0x308`) gelten je Platz. Nach der Rücknahme überschrieb der Client damit die Seltenheit vertauschter Zwillinge (`Seltenheiten: 4 Items … übernommen` direkt danach); eine Seltene zeigte er als Ungewöhnlich.
- [Belegt, ein PC, einmal gesehen] Auch ohne Rücknahme kann die Reihenfolge abweichen: In einer Bearbeitung, die mit dem Fertigen an der Werkbank begann (nach einem schon gemeldeten Bereit), nannte der Edit Granate und Feuerwerk als Quellen 0 und 1, beim Host lagen sie auf 4 und 5.
  In einem zweiten Lauf mit der Werkbank als erstem Zug stimmten die Plätze. [Vermutung] Das Bereitstellen der Zutaten legt sie beim Client vorn an, bevor die Bearbeitung ihr Ausgangsbild nimmt; Prüfidee: `MyItems` vor und nach `FillRecipePanelWithIngredients` lesen.
- [Belegt, Live-Log] Die Reparaturzahlen des Live-Tests (5 statt 2, 4 statt 2, 10 statt 5) sind kein Beleg für falsche Buchungen: Das Client-Log schrieb je Bearbeitung höchstens 200 Züge.
  Jede lange Lager-Bearbeitung des Abends hat 196 bis 203 solche Zeilen, die letzte 17 bis 60 s vor dem Bestätigen; spätere Reparaturen fehlen im Log.
- [Belegt, ein PC] Den Fehlerweg gibt es trotzdem (Reparatur für das falsche Item, oben): Der Host schloss aus „bei mir kaputt, im Edit heil“ auf eine Reparatur und bezahlte sie vom gemeinsamen Schrott.
- [Belegt, ein PC] Im pausierten Lager kommt ein Item, das der Host neu vergibt, beim Client nicht an (Host 17, Client 14 Items nach `!give`), erst nach der Reise.

## Behebung (Mod-Version 31)

- `IsIngredient` und `IsRecipe` prüfen eine Zutat wie die Werkbank: gleiche Daten, nicht kaputt, die Seltenheit des Rezepts oder eine mit höherem `RarityValue`. Die Ausgabe bleibt bei der Vorgabe des Rezepts oder ohne Seltenheit; der Host ruft `UpgradeItems` wie der Client, das Spiel wählt bei beiden gleich.
- Der Edit nennt je Item die Seltenheit und den Kaputt-Zustand zu Beginn der Bearbeitung ([Kontrollprotokoll](../CONTROL_PROTOCOL.md#ausgangszustand-im-edit-mod-kompatibilität-31)).
  `ResolveSources` ordnet damit jedes Item einer eigenen Instanz zu: erst am Platz, wenn alles stimmt, dann irgendwo, wenn alles stimmt, erst danach nur über die Daten (Warnung im Log).
- Der Client bringt `MyItems` nach dem Zurückrollen wieder in die Reihenfolge vom Beginn (`RestoredOrder`).
- Eine Reparatur bucht der Host nur, wenn der Client sie meldet (`ClaimsRepair`). Ein beim Host kaputtes Item, das der Client als von Anfang an heil meldet, bleibt kaputt und kostet nichts.
- Diagnose: Der Host nennt je Quelle Platz, Daten, Seltenheit und Zustand der Instanz, je Reparatur eine Zeile und bei einer abgelehnten Aufwertung jede Eingabe und die Rezepte mit ihren Zutaten. Der Client nennt je Quelle Daten, Seltenheit und Zustand zu Beginn und je Aufwertung die Quellen; Reparaturen stehen immer im Log, wiederholte Zeilen zählen nicht gegen die Grenze von 200.

## Nachweis

Am 01.12.2026 auf einem PC, Stand dieses Branches, dieselben Abläufe:

- Erzwungene Ablehnung (Dynamit aus Feuerwerk und kaputtem Revolver), danach Client `Reihenfolge von 8 Items auf den Ausgangsstand (vom Host abgelehnt), geschrieben=true`; Reihenfolge bei Host und Client gleich, keine Zeile „Seltenheiten … übernommen“.
- Danach zwei Rollerblades Ungewöhnlich zusammengelegt und den heilen Revolver in den Rucksack: Host `Quelle 1 -> Platz 1 … Rarity_1_Uncommon`, `Quelle 2 -> Platz 2 … Rarity_1_Uncommon`, `Quelle 3 -> Platz 3: ItemData_Revolver …, heil`, „geprüft (Ablegen)“, übernommen, keine Reparatur gebucht.
- Dynamit über die Werkbank des Spiels aus Feuerwerk Episch und Granate Selten: Host `Quelle 0 -> Platz 4 (anderer Platz als beim Client): ItemData_Grenade Rarity_2_Rare`, `Quelle 1 -> Platz 5 …: ItemData_Firework Rarity_3_Epic`, „geprüft (Rezept)“, Ausgabe `Rarity_4_Legendary` bei Host und Client, übernommen.
- Danach das Inventar des Clients bei Host und Client Platz für Platz gleich (Daten, Seltenheit, kaputt, Rucksack).
- Neue Sitzung, eine Bearbeitung mit Dynamit von der Werkbank des Spiels und einem Ablegen, Bestätigen bei Client und Host über den Testkanal (`run confirm`): übernommen, Routenkarte offen.
- Reparaturen: Revolver repariert und in den Rucksack, Granate repariert und zweimal aufgewertet. Host `Handel: Reparatur für Quelle 0 …, Preis 12`, `… Quelle 3 …, Preis 18`, „2 von 2 repariert“, Schrott 2300 zu 2270, übernommen.
  Reguläres Bestätigen, Routenkarte, Reise (`Reise umgeleitet`), danach `Get-Status.ps1 -Inventory` „vollständig, gleich“ und das Inventar des Clients Platz für Platz gleich.
- Die Kombination aus dem Live-Test in einer Bearbeitung: Granate repariert, zweimal aufgewertet (Selten), damit und mit dem Feuerwerk Episch Dynamit gefertigt. Host: eine Reparatur, „geprüft (Ablegen)“ zweimal, „geprüft (Rezept)“, Ausgabe `Rarity_4_Legendary` bei beiden, übernommen, Inventar gleich.
- `RarityValue` gelesen: Gewöhnlich 0, Ungewöhnlich 1, Selten 2, Episch 3, Legendär und Super 4, Mythisch 5, Ultimativ 6. Rang 0 ist also ein gültiger Rang; unbekannt ist in `ItemKind` negativ.

Unit-Tests in `tests/GameTests/InventoryEditTests.cpp` (`lager-rezepte-client: …`) und `tests/NetTests/RewardTests.cpp` decken Zutat, Zuordnung, Reparatur, Reihenfolge und das Format ab.

## Grenzen und offen

- **Nicht geprüft:** zwei PCs (Bestätigungstest); das Rezept-Panel von Hand; Rezepte mit Vorgabe der Ausgabe und höheren Zutaten.
- **Schaden einer Ablehnung:** Der Client verliert weiter die ganze Bearbeitung. Teilweises Übernehmen bräuchte die Abhängigkeiten zwischen Aufwertungen, Reparaturen und Schrott und ein teilweises Zurückrollen beim Client; das ist keine kleine Änderung und nicht umgesetzt.
- Die Seltenheiten des Hosts (`0x308`) gelten weiter je Platz. Weicht die Reihenfolge beim Client ab (Werkbank vor Beginn der Bearbeitung), kann er die Seltenheit von Zwillingen vertauscht anzeigen, bis das Array neu repliziert.
  Der Host ordnet dann nach der Anzeige des Clients zu, der Edit geht durch; die Ursache der abweichenden Reihenfolge ist damit nicht beseitigt.
- Im Spiel nicht ausgelöst: ein Item, das beim Host kaputt ist und das der Client als von Anfang an heil meldet (bleibt kaputt, Warnung im Log), und die Zuordnung nur über die Daten (Durchgang 3 und 4 von `ResolveSources`). Beides decken nur die Unit-Tests und der Code ab.
- Ohne Vorgabe kennt der Host die Seltenheit einer gefertigten Ausgabe erst nach `UpgradeItems`. Legt der Client im selben Edit zwei so gefertigte Ausgaben aufeinander, lehnt der Host ab; in der nächsten Bearbeitung geht es.
- Items je Edit bleiben auf 96 begrenzt (`MaxItems`).
- Nebenbeobachtung beim Testen, nicht untersucht: Eine Reise über den Testkanal (`travel`) aus dem Lager einer mit `-Map` gestarteten Sitzung ließ den Host abstürzen (Lesen von `0x100` im Inventar-Panel).

## Frühere Ursachen (Mod-Version 25)

- 14 der 20 Rezepte geben keine Seltenheit der Ausgabe vor (`OutputRarityOverride` leer, etwa Minigun und Dynamit). Die Werkbank ruft `UpgradeItems` dann ohne Seltenheit; `IsRecipe` verlangte die Seltenheit einer Eingabe und lehnte ab. Jetzt passt ein Rezept ohne Vorgabe zu einer Ausgabe ohne Seltenheit.
- `MaxUpgrades` war 8; jetzt die Summe der Grenzen für Items, Käufe und Kopien (120). Ein Edit, der nicht in eine Nachricht passt, wird lokal zurückgenommen statt endlos gesendet.
- Nachweis am 28.11.2026 auf einem PC: ein Edit mit allen 20 Rezepten und 9 Ablegen-Aufwertungen übernommen, Seltenheiten bei Host und Client gleich, Inventar gleich nach Reise und Wiedereintritt.

## Abnahme

Eingetragen als Bestätigungstest `lager-ablehnung` unter [Bestätigungstests ausstehend](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+label%3Aspieltest-offen).
Auf zwei PCs im echten Run: Der Client fertigt an der Werkbank von Hand ein Rezept mit einer Zutat über der verlangten Seltenheit (etwa Dynamit mit Feuerwerk Episch) und legt in derselben Runde mehrere gleiche Items verschiedener Seltenheit zusammen.
Der Host übernimmt vollständig, Seltenheiten und Inventar sind nach der Reise gleich, der Schrott sinkt nur um die Reparaturen, die der Client ausgelöst hat.
Lehnt der Host doch ab, nennt sein Log die Eingaben und das Rezept, und die nächste Bearbeitung derselben Runde geht durch.
