# benzin-ausstoss-client: Benzinkanister stehen beim Client auf einem Punkt und sind unsichtbar

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief`.
Beim Host `Send-Command.ps1 Host '!fx fuel 9'` (ruft `LootBlueprintFunctionLibrary.DropRequiredFuel` an der Figur, wie die Highway-Belohnung).
Die Figuren sammeln die Kanister binnen etwa einer Sekunde ein; die Orte beider Seiten liest darum ein schneller Sampler über `ULevel.Actors` (Klasse `BP_FuelLoot_C`, Wurzelort, Flag `bHidden`).

## Belege

- [Belegt, Spiel, `26786272`, Issue #458] Nach „Räume den Highway!“ liegen beim Host neun `BP_FuelLoot_C` verstreut, beim Client alle an der Figur und nicht im Bild. Einsammeln bucht richtig.
- [Belegt, Spiel, `26786272`, Kommentar in #458] Benzin und Schrott aus Lootstellen haben auf beiden Seiten `bReplicateMovement` aus (Flagbyte `0x58` = `0x60`). Beim Host fliegen sie aus, beim Client stehen sie am Spawnort.
- [Belegt, Spiel, 08.12.2026] An `BP_FuelLoot_C` laufen über ProcessEvent nur `GetLootClaimer` (128), `SetLootClaimer` (12) und `Loot` (12) (`!fx events BP_FuelLoot_C`, zwei Würfe). `ReceiveBeginPlay` kommt nicht über ProcessEvent; ein Beobachter darauf schaltete nichts ein.
- [Belegt, Spiel, 08.12.2026] Mit dem Abgleich neuer Einträge der Level-Actor-Liste loggt der Host je Kanister „Benzin: Flug repliziert“. Der Client folgt dem Bogen etwa einen Frame später (z 99, 115, 158, 184, 222 beim Host je einen Schritt vorher).
- [Belegt, Spiel, 08.12.2026] Landeorte von 21 Kanistern: Host x −1679..−1392, y 2324..2543, z 75; Client x −1679..−1393, y 2324..2542, z 76..79. Im Flug beim Client `bHidden` 0, versteckt erst beim lokalen Aufsammeln.

## Hypothesen

- [Belegt] Ursache wie bei #372: Den Ausstoß bewegt nur der Host; ohne Bewegungsreplikation bleibt die Kopie am Spawnort.
- [Vermutung] Unsichtbar waren sie, weil der Attraktor der Client-Figur sie am Spawnort sofort lokal aufnahm und versteckte. Prüfidee: im Bild des Clients nach der Highway-Belohnung.
- [Widerlegt] `ReceiveBeginPlay` als Spawn-Ereignis über ProcessEvent.

## Nächster Schritt

Spieltest im Bild: Highway-Zone räumen oder `!fx fuel 9`, Kanister im Client-Fenster verstreut wie beim Host. Achtung: Bei vollem Tank stürzt der Client derzeit im Busbalken ab (#470).

## Abnahme

Nach `DropRequiredFuel` (Highway-Belohnung oder `!fx fuel`) liegen die Kanister beim Client an denselben Orten wie beim Host und sind im Bild sichtbar; Tank nach dem Einsammeln auf beiden Seiten gleich.
