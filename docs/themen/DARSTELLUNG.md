# Darstellung beim Client

Gilt für Build `26786272`.

## Überblick

Vieles zeigt das Spiel nur dort, wo die Logik läuft, also beim Host. Die Mod spielt diese Darstellung beim Client lokal nach, ohne zweite Autorität:

- Lebens-, Ausdauer-, Rüstungs-, Bus- und Lootbalken aus replizierten Werten.
- Schilde über der Client-Figur beim Host: Die Schildleiste der Figur merkt sich die Zahl ihrer Schilde, erzeugt die Symbole während des
  Ladens aber nicht, und genau dann entsteht die Rüstung der Client-Figur. Der Host prüft jede Sekunde die Leisten an
  `OnMaxArmorChanged` und ruft bei einer Zahl ohne Symbole `SetNumberOfShields` (erst 0, dann die Zahl) und `SetNumberActiveShields` noch einmal
  (`HealthBarPatches.cpp`, `ArmorPolicy.h`), im Log `Rüstung: Leiste über der Figur hatte … Schilde ohne Symbole`.
- MaxHP der fremden Figur: Der Client kennt ihre GameplayEffects nicht. Das native `OnRep_MaxHealth` setzt den replizierten Wert darum ohne Items wie Faules Herz oder Pizzastück zurück (gemessen: repliziert 200, danach 100). Der Client setzt den replizierten Wert wieder ein und klemmt ihre HP in diesem OnRep nicht selbst.
- In der Pause (Lager, Routenkarte) schickt der Host einen PlayerState erst, wenn etwas ihn anstößt (gemessen: ein neuer Effekt ja, eine reine Änderung des Attributs nein). Ändern sich HP oder MaxHP eines Spielers in der Pause, ruft der Host `ForceNetUpdate`; sonst sah der Client geklemmte HP erst nach der Reise.
- Gegentest für beides: `DDCOOP_FOREIGN_HEALTH_NATIVE=1`, im Spiel noch nicht mit sichtbarem Unterschied gefahren (nach einem Neustart nur des Clients überschreibt auch das native OnRep nichts).
- Blut, Fleisch und Körperteile beim Tod eines Gegners, XP-Bälle, Schuss- und Nachladesound, Aufsammelsound.
- Blut bei Treffern: Der Host markiert in der Schadenszahl-Nachricht `0xA00` jeden Treffer, für den sein Treffer-Override das Blut des Gegners (`HitVfx`) spawnt, samt Skala; der Client spawnt es mit demselben nativen Spawner. Die Skala setzt er wie der Host auch für die Todeseffekte, außer nach dem Tod (der tödliche Treffer kommt nach `Multi_OnDie` an). Todeseffekte kommen eine Netzlaufzeit nach dem Host (`Multi_OnDie`). Gegentest `DDCOOP_HIT_BLOOD_NATIVE=1`, Messung mit `DDCOOP_TEST_BLOOD_TIMING=1` und `py tools/spike/blood_timing.py` ([Fallakte](../faelle/client-treffer-blut.md)).
- Ausstoß-Bogen der Itemsäcke aus Lootstellen und `SpawnSpecificItemLoot`: Den Bogen bewegt nur der Host, der Sack repliziert nativ ohne Bewegung. Beim Spawn ruft das Spiel `ItemLoot.SetData` (BlueprintNativeEvent über ProcessEvent); dort schaltet der Host mit `SetReplicateMovement(true)` und `ForceNetUpdate` die native Bewegungsreplikation des Sacks ein (`InventoryPatches.cpp`, `LootFlightReplicates`). Der Client zeigt Bogen und Landeort des Hosts, eine Netzlaufzeit später; Vergabe und Aufsammeln bleiben wie bisher. Log beim Host „Itemsack: Flug repliziert“.
- Ausstoß der Benzinkanister (`DropRequiredFuel`, etwa die Belohnung der Highway-Zone, und Lootstellen): gleicher Weg wie bei den Itemsäcken. Kanister haben kein `SetData`, und beim Spawn läuft an ihnen kein ProcessEvent. Der Host prüft darum je Takt die neu an die Actor-Liste des Levels angehängten Einträge auf den Klassenzeiger von `BP_FuelLoot_C` und schaltet dort die Bewegungsreplikation ein. Log beim Host „Benzin: Flug repliziert“. Schrott und Power-ups replizieren ihre Bewegung weiter nicht.
- Bruchton der Power-up-Kiste: Der Client spielt ihn beim empfangenen `ShowEffect` selbst, einmal je Kiste ([Fallakte](../faelle/opt-dash-aufprall.md)). Leichte Hindernisse zerbrechen beim Dash beider Figuren auf beiden Seiten und klingen nativ, aber nur, wenn sie im Bild sind.
- Blickrichtung und Laufanimation der Figuren, HUD-Porträt der eigenen Figur.
- Anim-Instanz der PaperZD-3D-Animation: Ruft ein Blueprint `SetDefaultPlayRate` vor `BeginPlay` der Komponente, fehlt ihr noch die PaperZD-Komponente. Die Mod lässt dann die Suche der Anim-Instanz aus, der Aufruf wirkt nicht; sonst stürzte der Client beim Wiederbeitritt ab ([Fallakte](../faelle/beitritt-absturz-0x150.md)).
- Pfeil zum Bus (gelbe Bus-Markierung je Figur) bei vollem Tank: Der Client führt die native Abfahrtsprüfung aus und verwirft nur ihre Antwort, dabei setzt das Spiel die Freigabe, an der die Markierung hängt. Nach einem Wiederbeitritt behält er den replizierten Tank, den `UFuelMeter::BeginPlay` sonst auf 0 setzte, und meldet ihn nativ an die Tankanzeige nach, sobald die HUD gebunden ist ([Fallakte](../faelle/client-buspfeil.md), `py tools/spike/bus_indicator.py`).
- Zielanzeige (`UDDObjectiveWidget`): Sie ordnet ihre Markierungen über einen Zeitgeber im nächsten Tick an und merkt sich dabei nur einen rohen Zeiger auf sich.
  In der Pause feuert er nicht, sondern erst nach dem Trennen im Hauptmenü. Die Mod lässt den Aufruf aus, wenn das Widget nicht mehr lebt; sonst stürzte der Client ab.
- Währungsanzeigen (Meta, seltene Meta, Reroll) in HUD und Inventar: Ihr nativer Aufbau wartet beim Client, bis GameState oder PlayerState ihre Währung liefern, sonst blieben sie leer (Reroll zeigte 140000). Levelmusik der Mission über das nachgeholte Ladeende ([Fallakte](../faelle/client-ladeende.md), `py tools/spike/loading_end.py`).
- Zonenziel der Blockade-Zonen (etwa „Töte alle Titanen!“): Der Host meldet den Stand (`0xD00`), der Client zeigt ihn in der nativen Leiste. Auf einem PC geprüft für Titanen- und Highway-Zone ([opt-zonenziel-anzeige](../faelle/opt-zonenziel-anzeige.md), [opt-highway-ziel](../faelle/opt-highway-ziel.md)).
- Highway-Zone: Die Trümmer sind replizierte Lootstellen des Hosts; räumen und zählen läuft nur beim Host, auch wenn die Client-Figur räumt.

## Wie der Client nachzeichnet

- Leisten über den Figuren hängen an `OnHealthChanged`, `OnMaxHealthChanged`, `OnStaminaChanged`, `OnMaxStaminaChanged`, `OnArmorChanged` und `OnMaxArmorChanged`, die das Spiel nur beim Host auslöst. Beim Client umschließt die Mod die passenden `OnRep_*` und ruft nach dem Original jeden angemeldeten Empfänger mit dem neuen Wert auf. Die Rüstung klemmt der Client nicht selbst auf ein kurz gesunkenes `MaxArmor`: Den Aufruf von `SetNumericValueChecked` in `PostAttributeChange` lässt er für `Armor` aus, der Wert kommt vom Host (`HealthBarPatches.cpp`).
- Busbalken: Die Abfahrt gilt beim Client als gestartet, wenn der replizierte Tank voll ist und `PlayersInBusRange` alle Figuren enthält. Dann macht er das `CountDownWidget` sichtbar und treibt `UpdateBusProgress` aus der lokal gezählten Zeit; entfällt eine Bedingung, blendet er den Balken aus und setzt ihn zurück. Bus, Tank und Widget hält er als `Objects::Ref` und sucht sie neu, sobald `Objects::IsLive` sie verwirft; eine Figurenzahl über `BusBarMaxInRange` gilt als fremder Speicher. Abfahrt und Rundenende entscheidet der Host (`BusBarPatches.cpp`, `BusBarActive`).
- Lootbalken: `Progress` und `IsLooting` der Lootstelle replizieren nativ, nur der Aufruf ins Widget fehlt beim Client. Ein Beobachter merkt sich jede Stelle, deren `OnRep_IsLooting` läuft (höchstens 16), und gibt je Takt bei einer Änderung den replizierten `Progress` an das native `Update Progress Indicator` (`LootBarPatches.cpp`).
- Tod eines Gegners: Kommt beim Client der zuverlässige Multicast `Multi_OnDie` an, ruft er das native `ActivateDeathVFX` auf (Blut, Fleisch). Für die Körperteile ruft er `ExecuteGameplayCue_NonReplicated` mit dem Cue-Tag der Dying-Ability, der Cue läuft mit dem eigenen Pool des Clients. Ohne Cue-Tag der Gegnerklasse bleiben die Teile aus; ihre Flugrichtung repliziert nicht (`BloodPatches.cpp`, `BodyPartPatches.cpp`).
- Blickrichtung: Die vier Richtungs-Meshes der Figur wählen die Ansicht aus dem Gierwinkel der Hände (`Hands+0x31C`), den nativ nur der Host schreibt. Beim Client trägt die Mod je Takt den Welt-Gierwinkel des replizierten Hände-Actors für Figuren ohne Autorität ein (`FacingPatches.cpp`).
- Laufanimation der Client-Figur beim Host: Der Host übernimmt nur ihre Position, ihr CMC-Tempo bleibt fast 0. Er schaltet am `PlayerAnimationVelocityProvider` den nativen Messmodus `SetManualTrackingActive(true)` ein, und ein Hook auf `GetVelocity` liefert das Tempo über die letzten Ortswechsel (`WalkAnimationPatches.cpp`).
- XP-Bälle sind lokale Niagara-Partikel, die nur der Host erzeugt. Er zeichnet jede native Spawn-Anfrage auf, der Client spielt sie nur zur Anzeige nach. Beim Client ist `ReceiveExp` gesperrt, der XP-Stand kommt vom Host; den Sichtbereich des Handlers rechnet der Client aus seiner eigenen Kamera, denn ihm fehlt der GameMode (`ExpPatches.cpp`).
- Waffensounds: Der Client spielt den Schusssound bei jedem ankommenden `TriggerWeaponShotFX` am Ort der Waffe, mehrere Aufrufe derselben Waffe kurz hintereinander zählen als ein Schuss. Den Nachladezeitpunkt meldet der Host mit `0xB00`, der Client ruft `PlayReloadSound` an den replizierten Händen auf (`WeaponSoundPatches.cpp`).

## Code

| Datei | Aufgabe | Test |
|---|---|---|
| `src/Game/HealthBarPatches.cpp`, `src/Game/AttributeReplicationPolicy.h` | Lebensleisten nach `OnRep_Health`, MaxHP der fremden Figur, HP-Replikation in der Pause | `tests/GameTests/AttributeReplicationPolicyTests.cpp` |
| `src/Game/BusBarPatches.cpp`, `src/Game/LootBarPatches.cpp` | Bus- und Lootbalken | `tests/GameTests/PatchTests.cpp` |
| `src/Game/ClientPatches.cpp` (`CanBusTakeOffHook`, `FuelMeterBeginPlayHook`), `src/Game/PatchPolicy.h` | Buspfeil, Tank nach Wiederbeitritt | `tests/GameTests/PatchTests.cpp` |
| `src/Game/WidgetPatches.cpp` (`CurrencyConstructHook`, `ObjectiveMarkersHook`), `src/Game/LoadingEndAdapter.cpp`, `src/Game/PatchPolicy.h` | Währungsanzeigen, Zielanzeige, Ladeende beim Client (Musik) | `tests/GameTests/PatchTests.cpp` |
| `src/Game/BloodPatches.cpp`, `src/Game/BloodAdapter.h`, `src/Game/BloodPolicy.h`, `src/Game/BodyPartPatches.cpp` | Blut bei Treffern und beim Tod, Körperteile | `tests/GameTests/BloodPolicyTests.cpp`, `tests/NetTests/DamageNumberTests.cpp`, `tests/test_blood_timing.py` |
| `src/Game/ExpPatches.cpp`, `src/Game/ExpBounds.h` | XP-Bälle | `tests/GameTests/ExpBoundsTests.cpp` |
| `src/Game/WeaponSoundPatches.cpp`, `src/Game/FmodSound.cpp` | Waffensounds | `tests/NetTests/WeaponSoundTests.cpp` |
| `src/Game/CrateSoundPatches.cpp` | Bruchton der Power-up-Kiste | `tests/GameTests/PatchTests.cpp` |
| `src/Game/FacingPatches.cpp`, `src/Game/WalkAnimationPatches.cpp`, `src/Game/WalkVelocityPolicy.h` | Blickrichtung und Laufanimation, geglättetes Tempo der Client-Figur beim Host, Anim-Instanz ohne PaperZD-Komponente | `tests/GameTests/PatchTests.cpp`, `tests/GameTests/WalkVelocityPolicyTests.cpp` |
| `src/Game/ZoneGoalAdapter.cpp`, `src/Game/ZoneGoalPolicy.h`, `src/Sync/World/ZoneGoalState.h` | Zonenziel | `tests/GameTests/ZoneGoalPolicyTests.cpp`, `tests/NetTests/ZoneGoalTests.cpp` |

## Offene Fehler

Offene Fehler der Darstellung stehen als [Issues mit Label `problem`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+is%3Aopen+label%3Aproblem), etwa `opt-schuss-animation`.
