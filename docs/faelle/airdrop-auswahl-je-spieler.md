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
- [Belegt, Spieltest 02.12.2026, ein PC, Host und ein Client] Ein zusätzlicher Wurf ändert keinen sichtbaren Spielzustand: Nach
  einem Airdrop mit eigenen Choices meldete die Desync-Messung `OK Day, Phase, Players, HP, Enemies, Inventory`. Die virtuelle Funktion
  bei Reroll 0 ist im Einzelnen nicht untersucht.
- [Vermutung] Der Run-Seed steckt im Wert `+0x2A0`; der Text und der weitere Wert sind nicht zugeordnet.

## Spieltest 02.12.2026

Ein PC, lokale Sitzung mit Host und einem Client, `DD_OpenAirdrop 1` beim Host:

- Host-Log: „Sitzung 1 mit 3 Choices, Stufe 1, eigene Choices je Client true“ und „eigene Choices für Client (Sitzung 1,
  SeedModifier 2 statt 0): Baseball-Schläger, Revolver, Rucksack“. Das Panel des Hosts zeigte Granate, Rucksack und Baseball-Schläger.
- Der Client wählte den Revolver. Der Host nahm die Wahl an („Client wählt 1 (Revolver …), ins Inventar des Clients gelegt=true“)
  und übernahm den Edit vollständig.
- Der Host bestätigte von Hand, danach „Sitzung 1 beendet (Host hat bestätigt)“ und die Weltzeit lief weiter. Im Inventar des Clients
  lagen Revolver und Pistole, im Inventar des Hosts Baseball-Schläger und Pistole. Die Desync-Messung meldete Inventory OK.
- Kein Fehler der Mod: `!shop confirm 0` des Spikes traf beim Host das Inventar-Panel des HUD (`Inventory_C`, „Container fehlt“),
  nicht die Auswahl. Darum lief das nachgeholte Bestätigen zehnmal ins Leere.

Nicht geprüft: mehrere Clients, Reroll und Kisten mit festen Choices.

## Abnahme

Log-Zeilen „Airdrop-Auswahl: Sitzung … eigene Choices je Client true“ und „eigene Choices für Client …“ mit anderen Namen, beide Panels
zeigen verschiedene Items, die Wahl des Clients liegt danach in seinem Inventar, Inventare gleich.
