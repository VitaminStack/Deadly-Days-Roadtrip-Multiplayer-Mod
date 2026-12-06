# opt-takt-einmalsuchen: Teure Suchen beim ersten Abgleich

## Befund

- [Belegt] Build `26786272`, PR #445, ein PC mit Host und Client, Tag 1 auf `MGP_Burger_Boss_Nature`: `Sync-Fortschritt` 15,6 und 10,4 ms; `Boss-Leiste` 104,9 ms beim Anlegen der Anzeige. [Client-Logauszug in #384](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues/384#issuecomment-7457505533).
- [Belegt] `FindInstance`, `FindObject` und `FindNamed` liefen synchron über das Objekt-Array. `LoadAsset` führte vor dem eigentlichen Laden weitere solche Suchen aus. Auch die Seltenheit einer Kartenkiste löste bei einem Fehltreffer einen vollständigen Durchlauf aus.
- [Vermutung] Die Suchen erklären einen Teil der im Client-Log gemessenen Takte; wie viel Zeit das eigentliche Laden benötigt, geht aus diesem Log nicht hervor.
- [Belegt] Im ersten Versuch mit verteilten Suchen, aber synchronem Asset-Nachladen, meldete der Client beim erstmaligen Anlegen der Boss-Leiste 18,0 ms. Der Client zeigte die XP-Anzeige und die Boss-Leiste mit 80.000 HP.
- [Belegt] Die Laufzeitreflexion für Build `26786272` bestätigt die Parameter von `KismetSystemLibrary.LoadAsset`: Weltkontext, Soft-Verweis, Delegate und `LatentActionInfo`. Die Boss-Leiste wartet nach einer asynchronen Anfrage auf das Asset in einem späteren Objektdurchlauf.
- [Belegt] Mit asynchronem Laden wurde die Leiste des SpikeBoss mit 80.000 HP und zwei Anzeigen angelegt, ohne `Boss-Leiste`-Taktmeldung. Der Sammelscope `Sync-Fortschritt` meldete noch 8,9 und 11,7 ms.

## Abnahme

Auf Build `26786272` einen vollständigen Tag mit Boss im Client-Log prüfen. Kampfbeginn, angelegte und aktualisierte Leiste, Ende des Bosskampfs und Fortschrittsanzeige nachweisen. Keine Taktmeldung über 8 ms durch die betreffenden Suchen; einen Lauf mit Kartenkisten zusätzlich auf die übernommene Seltenheit prüfen.

## Nächster Schritt

Den Boss-Tag mit der auf 16 Frames verteilten XP-Widget-Suche erneut messen. Die getrennten Takt-Namen für XP-Widget-Suche, XP-Anzeige, Fortschrittskontext und Airdrop-Anzeige zeigen verbleibende Zeitspitzen. Auch die Kartenkistenfarbe im Client prüfen.
