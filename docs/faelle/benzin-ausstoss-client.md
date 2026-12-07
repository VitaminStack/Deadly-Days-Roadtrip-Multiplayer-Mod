# benzin-ausstoss-client: Benzinkanister stehen beim Client auf einem Punkt und sind unsichtbar

## Reproduktion

Ein PC, zwei Instanzen: `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief`.
Beim Host `Send-SpikeCommand <host-pid> '!fx fuel 0'` (ruft `LootBlueprintFunctionLibrary.DropRequiredFuel` an der Figur, wie die Highway-Belohnung).
Orte beider Seiten mit `py tools/spike/objects.py <pid> --list FuelLoot` vergleichen.

## Belege

- [Belegt, Spiel, `26786272`, Issue #458] Nach „Räume den Highway!“ liegen beim Host neun `BP_FuelLoot_C` verstreut, beim Client alle an der Figur und nicht im Bild. Einsammeln bucht richtig.
- [Belegt, Spiel, `26786272`, Kommentar in #458] Benzin und Schrott aus Lootstellen haben auf beiden Seiten `bReplicateMovement` aus (Flagbyte `0x58` = `0x60`). Beim Host fliegen sie aus, beim Client stehen sie am Spawnort.
- [Belegt, SDK] `ABP_FuelLoot_C` erbt von `AFuelLoot` und `ALootBase`; anders als `AItemLoot` gibt es kein `SetData`, das beim Spawn über ProcessEvent läuft.

## Hypothesen

- [Vermutung] Ursache wie bei #372: Den Ausstoß bewegt nur der Host, ohne Bewegungsreplikation bleibt die Kopie am Spawnort. Prüfidee: Host schaltet `SetReplicateMovement(true)` am Kanister ein, Client-Orte vergleichen.
- [Vermutung] Unsichtbar, weil der Attraktor der Client-Figur die Kanister am Spawnort (an der Figur) sofort lokal aufnimmt und versteckt. Prüfidee: Mit replizierter Bewegung landen sie verstreut und bleiben sichtbar.
- [Vermutung] Als Spawn-Ereignis taugt `ReceiveBeginPlay` über ProcessEvent. Prüfidee: `!fx events BP_FuelLoot_C` zählen, zweimal `!fx fuel 0` (Pool).

## Nächster Schritt

ProcessEvent-Aufrufe an `BP_FuelLoot_C` beim Spawn zählen und das Flagbyte beim Host lesen.

## Abnahme

Nach `DropRequiredFuel` (Highway-Belohnung oder `!fx fuel 0`) liegen die Kanister beim Client an denselben Orten wie beim Host und sind im Bild sichtbar; Tank nach dem Einsammeln auf beiden Seiten gleich.
