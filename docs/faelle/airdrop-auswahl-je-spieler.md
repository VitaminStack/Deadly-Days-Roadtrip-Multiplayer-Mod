# airdrop-auswahl-je-spieler: Alle Spieler bekommen im Airdrop dieselben Items zur Auswahl

## Reproduktion

Zu zweit eine Level-up-Kiste öffnen: Host und Client sehen dieselben drei Choices. Der Host schickte seine Choices als Sitzungsbild,
jeder Client wählte daraus.

## Belege

- [Belegt, Disassembly, `26786272`] Der Generator `0x5A3B5E0` bekommt `(Ergebnis, GameMode, Stufe, Reroll, BagTag, SeedModifier,
  ForPlayer, 3, 0)` und legt die Instanzen an. Aufrufer: `RewardChest::OpenAirdropWithLevelupChoices` (`0x5A4A230`, danach öffnet
  `0x5A49FF0` die Auswahl über `SetRewardItems`) und zwei Stellen in `InventoryComponent` (`0x595BC99`, `0x597C297`), die danach selbst
  `SetRewardItems` rufen.
- [Belegt, Disassembly] Der Zufall kommt aus einem Hash über einen Text, einen Wert aus dem Objekt von `0x598BD50(GameMode)` (`+0x2A0`),
  Stufe, Reroll, `SeedModifier` und einen weiteren Wert. Bei festen Werten gibt derselbe Aufruf dieselben Items.
- [Belegt, Disassembly] `ForPlayer` geht über einen Cast auf den PlayerState; daraus holt der Generator das Inventar für
  `CreateItemInstance` und ruft bei Reroll 0 eine virtuelle Funktion an `PlayerState+0x158`.

## Hypothesen

- [Vermutung] Die zwei Aufrufer in `InventoryComponent` sind der Reroll. Der Hook sitzt darum am Generator selbst.
- [Vermutung] Ein zusätzlicher Wurf ändert keinen Spielzustand: `CreateItemInstance` legt nur an, ohne ins Inventar zu legen; die
  virtuelle Funktion bei Reroll 0 ist ungeprüft. Prüfidee: zwei Airdrops zu zweit, danach Inventare und Desync-Messung gleich.
- [Vermutung] Der Run-Seed steckt im Wert `+0x2A0`; der Text und der weitere Wert sind nicht zugeordnet.

## Nächster Schritt

Umgesetzt: Der Hook am Generator merkt Argumente und Items jedes Wurfs, `SetRewardsHook` übernimmt sie, wenn genau diese Items als
Auswahl kommen. `SeatFor` würfelt je Client beim ersten Sitzungsbild mit `ClientRewardSeed` und dem `ForPlayer` des Hosts. Spieltest
offen (Nutzervorgabe 02.12.2026: keine Spieltests).

## Abnahme

Log-Zeilen „Airdrop-Auswahl: Sitzung … eigene Choices je Client true“ und „eigene Choices für Client …“ mit anderen Namen, beide Panels
zeigen verschiedene Items, die Wahl des Clients liegt danach in seinem Inventar, Inventare gleich.
