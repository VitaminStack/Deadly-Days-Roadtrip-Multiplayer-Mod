# opt-takt-einmalsuchen: Teure Suchen beim ersten Abgleich

## Befund

- [Belegt] Build `26786272`, PR #445, ein PC mit Host und Client, Tag 1 auf `MGP_Burger_Boss_Nature`: `Sync-Fortschritt` 15,6 und 10,4 ms; `Boss-Leiste` 104,9 ms beim Anlegen der Anzeige. [Client-Logauszug in #384](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/384#issuecomment-7457505533).
- [Belegt] `FindInstance`, `FindObject` und `FindNamed` liefen synchron über das Objekt-Array. `LoadAsset` führte vor dem eigentlichen Laden weitere solche Suchen aus. Auch die Seltenheit einer Kartenkiste löste bei einem Fehltreffer einen vollständigen Durchlauf aus.
- [Vermutung] Die Suchen erklären einen Teil der im Client-Log gemessenen Takte; wie viel Zeit das eigentliche Laden benötigt, geht aus diesem Log nicht hervor.
- [Belegt] Im ersten Versuch mit verteilten Suchen, aber synchronem Asset-Nachladen, meldete der Client beim erstmaligen Anlegen der Boss-Leiste 18,0 ms. Der Client zeigte die XP-Anzeige und die Boss-Leiste mit 80.000 HP.
- [Belegt] Die Laufzeitreflexion für Build `26786272` bestätigt die Parameter von `KismetSystemLibrary.LoadAsset`: Weltkontext, Soft-Verweis, Delegate und `LatentActionInfo`. Die Boss-Leiste wartet nach einer asynchronen Anfrage auf das Asset in einem späteren Objektdurchlauf.
- [Belegt] Mit asynchronem Laden wurde die Leiste des SpikeBoss mit 80.000 HP und zwei Anzeigen angelegt, ohne `Boss-Leiste`-Taktmeldung. Der Sammelscope `Sync-Fortschritt` meldete noch 8,9 und 11,7 ms.
- [Belegt] Mit in 16 Frames verteilter XP-Suche: Tag 1 mit SpikeBoss vom Kartenstart bis zur Rundenübersicht, Boss-Leiste angelegt, HP gespiegelt, nach dem Tod entfernt. Keine Warnung für `XP-Widget-Suche` oder `XP-Anzeige`. Ein `Boss-Leiste`-Takt mit 14,6 ms vor dem Anlegen und ein `Airdrop-Anzeige`-Takt mit 12,2 ms bei der ersten Actor-Zuordnung bleiben. `Kartenkisten` meldete keine Überschreitung.
- [Belegt] Nach direkter Auflösung der Kistenfunktionen: Tag mit Frankenstein bis zur Rundenübersicht, Boss-Leiste zeigte beide Phasen und verschwand nach dem Tod. XP und Airdrop-Zuordnung ohne Taktwarnung. Der 14,9-ms-Takt fiel mit dem Start der Spawnpunkt-Anfrage zusammen; kein einzelner Subscope überschritt 8 ms.
- [Belegt] Auf `03dcc84` bestätigte der vollständige BlobBall-Boss-Tag beide Phasen, XP-Aktualisierungen, das Entfernen der Leiste und die Rundenübersicht.
Keiner der betroffenen Takte meldete eine Überschreitung der 8-ms-Schwelle. Die Spitzen in Warnanzeigen und Schadenszahlen stehen in [#448](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/448).
- [Belegt] Der Direktstart von Little Italy mit Karten-Seed 1 erreichte beide Instanzen, lieferte aber keine Kartenkistenfarbe im Client-Log. Der automatisierte Start aus der MetaBase blieb vor der Routenkarte hängen ([#449](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/449)).
- [Belegt] Über den Startring und den Routenknoten mit Seed `20795` erreichten Host und Client Chinatown. Der Client übernahm `Rarity_1_Uncommon` bei vier Kartenkisten ohne Warnung in `Kartenkisten`.
Die erste Actor-Zuordnung meldete rund 0,7 s zuvor 17,2 ms in `Airdrop-Anzeige`; der noch ungeklärte Zuordnungstakt steht in [#450](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/450).

## Abnahme

Auf Build `26786272` einen vollständigen Tag mit Boss im Client-Log prüfen. Kampfbeginn, angelegte und aktualisierte Leiste, Ende des Bosskampfs und Fortschrittsanzeige nachweisen. Keine Taktmeldung über 8 ms durch die betreffenden Suchen; einen Lauf mit Kartenkisten zusätzlich auf die übernommene Seltenheit prüfen.

## Nächster Schritt

Lokale Abnahme bestanden. Die Bestätigung auf zwei PCs bleibt mit `spieltest-offen` vorgemerkt.
