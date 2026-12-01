# lager-rezepte-client: Host lehnt Werkbank-Rezepte des Clients ab, mehr als 8 Aufwertungen verworfen

## Reproduktion

Gemeldet im Live-Test vom 28.11.2026 abends (zwei PCs, Dev-Build, Mod-Version 24):

- Der Host lehnte vier Lager-Bearbeitungen des Clients ab, jedes Mal mit
  `Aufwertung … zu ItemData_Minigun  passt weder zum Ablegen noch zu einem der 20 Rezepte`. Beim Client stand dazu
  `Aufwertung N lokal, 3 Eingaben, Ausgabe ItemData_Minigun ` ohne Seltenheit (Eingaben AK47, SMG, Magazine). Ein Werkbank-Rezept
  Dynamit im selben Edit prüfte der Host nicht mehr. Normale Aufwertungen (zwei gleiche Items) übernahm er.
- Mit 9 Aufwertungen verwarf schon der Client die Bearbeitung: `Edit … ungültig (Grenze überschritten)`.
- Jede Ablehnung setzt das ganze Lager des Clients auf den Ausgangsstand zurück, mit allen Aufwertungen und der Anordnung. Der Run war
  so nicht mehr spielbar.

Nachgestellt am 28.11.2026, Build `26786272`, ein PC mit zwei Instanzen (`Start-Session.ps1 -Mod -Godmode -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map -Brief`), Ton der Spielprozesse aus. Items mit `!give` beim Host, Rundenende mit `!finish` und dem Weiter-Knopf
der Rundenübersicht, Werkbank beim Client mit der neuen Testhilfe `!shop craft <ItemData>`, Ablegen mit `!shop upgrade`, Bestätigen mit
`!shop confirm <n>` am Panel unter `WI_BusScreen_C` ([Testweg](../TESTING.md#gezielt-in-eine-karte)).

Mit dem Stand von main (Mod-Version 24) genau wie im Live-Test:

- Minigun aus AK47 (Selten), SMG (Selten), Magazine: Host `Aufwertung 1 zu ItemData_Minigun  passt weder zum Ablegen noch zu einem der 20
  Rezepte`, Client `Ausgangsstand wiederhergestellt (vom Host abgelehnt)`.
- Dynamit allein aus Feuerwerk und Granate (beide Selten): dieselbe Ablehnung, dieselbe Ursache.
- Neun Aufwertungen (Messer aufeinander, auch verkettet): Client `Edit mit 12 Items, 9 Aufwertungen … ungültig (Grenze überschritten)`.

## Ursache

- [Belegt, Speicher, `!shop recipes`] Die Werkbank kennt genau 20 Rezepte, alle in `DT_RecipeTable` (`RecipeTableRow`, 20 Plätze,
  20 Zeilen), jeweils 2 oder 3 Zutaten. Minigun, Flammenwerfer und Megaschrotflinte stehen darin. Die Liste ist also vollständig gelesen.
  Das Zählen der Zutaten und Freischaltungen spielt keine Rolle: Der Host prüft gegen die Tabelle, nicht gegen eigene Freischaltungen.
- [Belegt] 14 der 20 Rezepte geben keine Seltenheit der Ausgabe vor (`OutputRarityOverride` leer), darunter Minigun und Dynamit. Dann
  ruft die Werkbank `UpgradeItems` ohne Seltenheit, und das Spiel wählt sie selbst (im Live-Log und nachgestellt: Seltenheit leer im Edit).
- [Belegt, Code] `IsRecipe` verlangte für Rezepte ohne Vorgabe, dass die Ausgabe die Seltenheit einer Eingabe hat. Mit leerer Seltenheit
  (0) trifft das nie zu, denn jede Eingabe hat eine. Für die 6 Rezepte mit Vorgabe (etwa Abgesägte Schrotflinte, im Test vom 06.11.2026
  geprüft) war die Regel richtig, darum fiel es bisher nicht auf. Unit-Test `lager-rezepte-client: Werkbank ohne Seltenheit…` schlug vor
  der Änderung fehl.
- [Belegt, Code] `MaxUpgrades = 8` in `InventoryEditPlan.h`. Das Spiel kennt keine solche Grenze; eine Bearbeitung mit vielen Funden
  erreicht sie leicht.

## Behebung

- `IsRecipe`: Ein Rezept ohne Vorgabe passt auch zu einer Ausgabe ohne Seltenheit. Der Host ruft `UpgradeItems` dann ebenfalls ohne
  Seltenheit, das Spiel entscheidet bei beiden. Zutaten prüft er wie bisher nach Daten und, falls vorgegeben, Seltenheit; Rezepte mit
  Vorgabe brauchen weiter genau diese Seltenheit.
- `MaxUpgrades` ist jetzt die Summe der Grenzen für Items, Käufe und Kopien (120). Ablegen braucht zwei Eingaben, jedes Rezept des
  Spiels zwei oder drei; jede Aufwertung des Spiels verbraucht also netto mindestens eine dieser Quellen, die Grenze greift nie vor den
  anderen. Neue Grenze im Format,
  darum [Mod-Version 25](../CONTROL_PROTOCOL.md#aufwerten-und-seltenheiten-mod-kompatibilität-7).
- Ein Edit, der nicht in eine Kontrollnachricht passt, geht nicht mehr endlos erneut hinaus: `SendEdit` nimmt ihn lokal zurück wie nach
  einer Ablehnung. Der größte gültige Edit (111 Aufwertungen, volle Namen, 32 Felder) passt laut Unit-Test hinein.
- Diagnose: Der Host nennt bei einer abgelehnten Aufwertung die Rezepte zu dieser Ausgabe (Vorgabe, Zahl der Zutaten); Host und Client
  nennen die Seltenheit, die das Spiel der Ausgabe gab.

## Nachweis

Am 28.11.2026 auf einem PC, Stand dieses Branches (Mod-Version 25), ein einziger Lager-Edit des Clients mit **29 Aufwertungen**: alle
**20 Rezepte** der Werkbank (darunter Minigun, Dynamit, Flammenwerfer, Megaschrotflinte) und neun Ablegen-Aufwertungen von Messern,
auch verkettet. Die Zutaten der Rezepte waren gegebene Items; der Pizzawerfer nahm die gegebene Pizza, nicht die im selben Edit gebackene. Host: 20 × „geprüft (Rezept)“, 9 × „geprüft (Ablegen)“,
`Edit … übernommen, 21 Items, 0 neue Felder, 29 Aufwertungen, … vollständig=true`.

Die Seltenheit, die das Spiel ohne Vorgabe wählte, war bei Host und Client für jede Ausgabe gleich:

| Ausgabe | Eingaben | Seltenheit (Host und Client) |
|---|---|---|
| Minigun | AK47, SMG, Magazine (Selten) | Legendär |
| Dynamit | Feuerwerk, Granate (Selten) | Legendär |
| Molotow | Feuerzeug (Selten), Glasflasche (Ungewöhnlich) | Episch |
| Megaschrotflinte, Stachelschläger, Laserschwert | höchstens Episch | Legendär |
| Pizzawerfer, Plasmahand, Häcksler | Mythisch und Legendär | Ultimativ |

Danach `Get-Status.ps1 -Inventory`: vollständig, gleich. Nach einer Reise des Hosts in eine neue Mission das Clientinventar beim Host und
beim Client als Liste aus Daten und Seltenheit: 33 Items, gleich. Wiedereintritt (`Test-Rejoin.ps1 -Rounds 1`): Karte nach 0,6 s, der
Host stellte die 33 Items samt Seltenheiten wieder her, gleich. Beitritt beim Sitzungsstart unverändert. Kein Absturz.

Gegenprobe ohne Godmode, neue Sitzung: Minigun im Lager, Bearbeitung 70 s offen, dann bestätigt. Host „geprüft (Rezept)“, Ausgabe
Legendär, übernommen, vollständig; Clientinventar gleich, auch die Seltenheiten.

**Nicht geprüft:** zwei PCs (Bestätigungstest); das Rezept-Panel von Hand. `!shop craft` ruft `UpgradeItems` mit denselben Werten, die
die Werkbank im Live-Test übergab (Seltenheit leer); für Rezepte mit Vorgabe nimmt der Helfer an, dass das Panel die Vorgabe übergibt,
der Live-Test hatte keins davon. Eine gefertigte Ausgabe im Rucksack: Die Minigun passte nicht in den Start-Rucksack.

## Nebenbefund „ABWEICHUNG HP“

Im Live-Log meldete der Desync-Melder des Clients ab 17:50:40 „ABWEICHUNG HP“, meist bei offener Lager-Bearbeitung, und noch bis zum
nächsten übernommenen Edit. Alle drei HP-Meldungen des Hosts fielen in Bearbeitungen mit Minigun. **Vermutung: nicht dieselbe Ursache**,
nicht entschieden:

- [Belegt, Live-Log] Vor der ersten Meldung legte der Client die Minigun (16 s vorher) und eine Hantel (`ItemData_Dumbell`, 8 s vorher)
  lokal in den Rucksack. Frühere lange Bearbeitungen mit bis zu vier Aufwertungen ohne Rezept (17:21, 17:29) meldeten nichts.
- [Belegt, ein PC] Mit 29 Aufwertungen samt allen 20 Rezepten, Bearbeitungen über 70 s offen, mit und ohne Godmode und mit der Hantel im
  Rucksack: keine HP-Meldung, HP und MaxHP beider Spieler auf beiden Seiten gleich (100/100). Die Ablehnung, die beseitigt ist, erklärt
  die Meldung also nicht allein.
- **Vermutung:** Eine Rucksack-Wirkung eines Items, das der Client während der Bearbeitung ablegt (Minigun oder Hantel), ändert HP oder
  MaxHP auf einer Seite. Im Test hatten beide Figuren volle HP, und die Minigun passte nicht in den Start-Rucksack; darum nicht widerlegt.
  Eigene Aufgabe `lager-hp-abweichung`: Ursache war MaxHP der fremden Figur beim Client, siehe [DARSTELLUNG](../themen/DARSTELLUNG.md#überblick).

## Wieder abgelehnt im Live-Test (01.12.2026 abends, zwei PCs, Mod-Version 29)

Der Bestätigungstest ist durchgefallen. Ausgewertet aus den Logs beider Seiten. Die zwei Ablehnungen haben verschiedene Ursachen, beide sind noch nicht nachgestellt.

- [Belegt, Client-Log] Zwei Lager-Bearbeitungen des Clients in derselben Runde, beide mit `Host hat Edit … abgelehnt: eine Aufwertung
  besteht die Prüfung des Hosts nicht`, danach `Ausgangsstand wiederhergestellt (vom Host abgelehnt), vollständig=true` und
  `Lager: Edit abgelehnt, Bereit zurückgenommen`. Die Rücknahme lief also richtig, aber alle Aufwertungen der Runde gingen verloren.
- [Belegt] Erste Bearbeitung: 24 Items, 4 neue Felder, 9 Aufwertungen. Reparatur Edelstein und Granate, dann Granate Ungewöhnlich und
  Selten, Rollerblades Selten und Episch, Abgesägte Schrotflinte Selten und Episch, SMG Selten und Episch (alle Ablegen), zuletzt Dynamit
  an der Werkbank (`ohne Seltenheit (Spiel gab Rarity_4_Legendary)`), Verkauf von Revolver und Messer (beide kaputt).
- [Belegt] Zweite Bearbeitung ohne Werkbank: 15 Items, 8 Aufwertungen, alle Ablegen. Rollerblades Selten und Episch, Reparatur Granate,
  Granate Ungewöhnlich und Selten, Reparatur Abgesägte Schrotflinte, Schrotflinte Selten und Episch, SMG Selten und Episch, Verkauf Messer.
  Das Werkbank-Rezept ist also nicht die einzige Ursache.
- [Belegt] Übernommen wurden am selben Abend: fünf Airdrop-Bearbeitungen mit je einer Ablegen-Aufwertung und eine Lager-Bearbeitung mit
  24 Items, 4 neuen Feldern, fünf Reparaturen, sieben Verkäufen und **einer** Aufwertung (Tommy Gun repariert und dann aufgewertet).
  Reparatur plus Aufwertung derselben Eingabe, Verkäufe kaputter Items und neue Felder gehen also.
- [Belegt, Host-Log] Erste Bearbeitung: Der Host prüfte die Aufwertungen 1 bis 8 als `geprüft (Ablegen)`, auch die verketteten
  (Ausgabe einer Aufwertung als Eingabe der nächsten). Abgelehnt hat er Aufwertung 9: `zu ItemData_Dynamite ohne Seltenheit mit 2
  Eingaben passt weder zum Ablegen noch zu einem der 20 Rezepte; Rezepte zu dieser Ausgabe: (Vorgabe nein, 2 Zutaten)`. Das Rezept
  gibt es also, die Zahl der Zutaten stimmt, aber Daten oder Seltenheit einer Zutat passen für `IsRecipe` nicht. Eine Zutat war die im
  selben Edit zweimal aufgewertete Granate (Selten), die andere ein Feuerwerk, dessen Seltenheit in keinem Log steht.
- [Belegt, Host-Log] Zweite Bearbeitung, 84 s später: abgelehnt schon bei Aufwertung 1, `die Eingaben lassen sich nativ nicht zusammen
  aufwerten`, danach `zu ItemData_Rollerblades Rarity_2_Rare mit 2 Eingaben passt weder zum Ablegen noch zu einem der 20 Rezepte`.
  Dieselbe Aufwertung (zwei Rollerblades zu Selten) hatte der Host in der ersten Bearbeitung als Aufwertung 3 angenommen.
  `CanItemsBeUpgradedTogether` sah beim zweiten Mal also zwei andere Instanzen oder einen anderen Zustand.
- [Belegt, Host-Log] Der Host zählt mehr Reparaturen, als der Client von Hand ausgelöst hat: 5 statt 2 in der ersten und 4 statt 2 in
  der zweiten Bearbeitung, 10 statt 5 in der später übernommenen. Als Reparatur zählt jedes Item, das beim Host kaputt ist und das der
  Client als heil meldet. Ob der Client den Kaputt-Zustand dieser Items nicht kennt oder mehrere auf einmal repariert, ist offen.
- [Widerlegt] Verkettete Doppel-Aufwertungen als Ursache: In der ersten Bearbeitung bestanden alle acht die Prüfung.
- **Vermutung zur ersten Ablehnung:** `IsRecipe` verlangt für eine Zutat genau die Seltenheit des Rezepts, die Werkbank des Spiels
  nimmt auch eine andere; oder die im selben Edit aufgewertete Granate trägt beim Host eine andere Art als erwartet. Nicht gemessen.
- **Vermutung zur zweiten Ablehnung:** Nach der Rücknahme der ersten Bearbeitung stimmt die Reihenfolge der Items beim Client nicht mehr
  mit der des Hosts überein, und der Host löst die Quellen des nächsten Edits auf andere Instanzen gleicher Art auf (etwa ein
  ungewöhnliches und ein seltenes Paar Rollerblades). Die Art-Prüfung `IsMerge` lässt das durch, die native Prüfung nicht. Nicht gemessen.
- Nächster Schritt: auf einem PC nachstellen. Für die erste: Dynamit an der Werkbank mit einer im selben Edit aufgewerteten Granate und
  mit Zutaten anderer Seltenheit als im Rezept, dazu im Log der Ablehnung die Art jeder Eingabe und die verlangten Zutaten ausgeben.
  Für die zweite: eine Bearbeitung ablehnen lassen und danach dieselben Ablegen-Aufwertungen bei mehreren gleichen Items verschiedener
  Seltenheit bestätigen; im Log je Quelle die aufgelöste Instanz mit Seltenheit und Kaputt-Zustand ausgeben.

## Grenzen und offen

- Ohne Vorgabe kennt der Host die Seltenheit der Ausgabe erst nach `UpgradeItems`. Seine Prüfung führt sie bis dahin ohne Seltenheit.
  Legt der Client im selben Edit zwei so gefertigte Ausgaben aufeinander (etwa zwei Dynamit zu einem besseren), lehnt der Host das Ablegen ab
  (keine nächste Seltenheit bekannt). Ebenso ein Rezept, das eine solche Ausgabe des selben Edits in einer vorgegebenen Seltenheit
  verlangt. Im Test nicht vorgekommen. Nach einer Reise oder in der nächsten Bearbeitung geht es, denn dann kennt der Host die Instanz.
- Items je Edit bleiben auf 96 begrenzt (`MaxItems`), ebenso eine schon vorher bestehende Grenze. Im Live-Test hatte der Client 55 Items.
