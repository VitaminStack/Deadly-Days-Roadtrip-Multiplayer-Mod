# opt-itemsack-flug: Itemsäcke fliegen beim Client nicht aus dem Container, sie erscheinen erst an der Figur

## Reproduktion

Zwei Instanzen auf einem PC (`Start-Session.ps1 -Mod -Tunnel Lobby -Godmode`), Mission, beim Host einen Itemsack erzeugen: Dev-Tab „Item“ (`Overlay.ps1 Host dev -Button Item`, ruft `SpawnSpecificItemLoot` mit Bogenhöhe 100 und Radius 150 an der Host-Figur) oder eine Lootstelle plündern.
Orte der Säcke in beiden Prozessen alle 20 ms lesen (Level-Actor-Liste, `RootComponent.RelativeLocation`).

## Belege

- [Belegt, main `08152b3`, Dev-Spawn] Beim Host fliegt der Sack einen Bogen: z 138, 179, 119, 101, 81 in rund 0,25 s, Endpunkt rund 50 Einheiten vom Spawnort. Die Kopie beim Client entsteht genau am Spawnort (Ort der Figur, z 90) und bewegt sich nicht, bis der Attraktor sie zur Figur zieht und `FinishedLoot` sie versteckt.
- [Belegt] Instanz-Flagbyte `0x58` des Sacks auf beiden Seiten `0x60`: `bReplicateMovement` (Bit 4) aus. Der Bogen ist reine Host-Bewegung ohne Replikation.
- [Belegt] Das Bit im Klassen-Defaultobjekt `Default__BP_ItemLoot_C` zu setzen wirkt nicht, neue Säcke haben wieder `0x60`.
- [Belegt] Das Bit beim Host nur per Speicherschreiben an der Instanz zu setzen (ohne `SetReplicateMovement`) ändert beim Client nichts, sein Bit bleibt `0x60`, die Kopie steht still.
- [Belegt, SDK] `AItemLoot::SetData` ist ein BlueprintNativeEvent (`Native, Event, BlueprintEvent`), das Spiel ruft es über ProcessEvent gleich nach dem Spawn.

## Hypothesen

- [Vermutung] Ruft der Host beim Spawn `SetReplicateMovement(true)` und `ForceNetUpdate` am Sack, zeigt der Client Bogen und Landeort des Hosts. Prüfung: Orte beider Seiten messen, Bild beider Fenster.
- [Vermutung] Die Netzfrequenz des Sacks reicht für einen sichtbaren Bogen (mehrere Zwischenorte in 0,25 s). Prüfung: Zahl der Ortswechsel der Client-Kopie während des Bogens.
- [Vermutung] Die lokale Aufnahme des Clients (`FinishedLoot`, opt-loot-aufnahme-client) bleibt gleich. Prüfung: Zeile „Loot beim Client: … lokal beendet …“ vor und nach dem Fix.

## Nächster Schritt

Fix-Kandidat (Beobachter auf `SetData` beim Host, `InventoryPatches.cpp`) im Spiel messen: Dev-Spawn und echte Lootstelle, Orte und Bild beider Seiten.

## Abnahme

Auf einem PC mit zwei Instanzen: Der Client sieht einen Itemsack aus einer Lootstelle wie der Host im Bogen fliegen (Bildvergleich), Vergabe weiter nur beim Host, Zähler der lokalen Aufnahme unverändert.
