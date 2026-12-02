# airdrop-auswahl-je-spieler: Alle Spieler bekommen im Airdrop dieselben Items zur Auswahl

## Reproduktion

Zu zweit eine Level-up-Kiste öffnen: Host und Client sehen dieselben drei Choices. Der Host schickte seine Choices als Sitzungsbild,
jeder Client wählte daraus.

## Belege

- [Belegt, Disassembly, `26786272`] `RewardChest::OpenAirdropWithLevelupChoices` (`0x5A4A230`) ruft den Generator `0x5A3B5E0` mit
  `(Ergebnis, GameMode, Stufe, Reroll, BagTag, SeedModifier, ForPlayer, 3, 0)`, danach `OpenAirdropWithChoicesStatic` (`0x5A49FF0`).
  Erst dieser öffnet die Auswahl.
- [Belegt, Disassembly] Der Generator baut seinen Zufall aus einem Hash über Run-Seed (GameMode `+0x2A0`), Stufe, Reroll und
  `SeedModifier`. Gleiche Werte geben dieselben Items, ein zweiter Aufruf mit denselben Werten also dieselbe Auswahl.

## Hypothesen

- [Vermutung] Der Generator legt nur Instanzen an und ändert keinen Spielzustand (Item-Gewichte, Bann-Liste). Prüfidee: zwei
  Airdrops zu zweit, danach Inventare und Desync-Messung gleich, Host-Auswahl unverändert gegenüber Solo mit gleichem Seed.
- [Vermutung] Ein Reroll des Hosts läuft wieder über `OpenAirdropWithLevelupChoices`. Sonst sieht der Client nach einem Reroll die
  Choices des Hosts (Log ohne „eigene Choices für Client“).

## Nächster Schritt

Umgesetzt: Hook auf `0x5A4A230` merkt die Argumente einer Sitzung, `SeatFor` würfelt je Client beim ersten Sitzungsbild mit
`ClientRewardSeed` und dem PlayerState des Clients. Offen ist der Spieltest auf einem PC mit zwei Instanzen.

## Abnahme

Log-Zeilen „Airdrop-Auswahl: Sitzung … mit 3 Choices“ (Host) und „eigene Choices für Client …“ mit anderen Namen, beide Panels
zeigen verschiedene Items, die Wahl des Clients liegt danach in seinem Inventar, Inventare gleich.
