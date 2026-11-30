# client-treffer-blut: Beim Client fehlt das Blut bei Treffern, Todeseffekte kommen leicht verzögert

Behoben mit Mod-Version 29. Der Host markiert in der vorhandenen Schadenszahl-Nachricht `0xA00` jeden Treffer, für den er das Treffer-Blut
eines Gegners gespawnt hat, samt Skala. Der Client spawnt es mit demselben nativen Spawner an seiner Kopie des Gegners. Die Verzögerung
der Todeseffekte ist die Netzlaufzeit des nativen `Multi_OnDie`, der Host verzögert nichts. Auf einem PC mit zwei Instanzen geprüft, der
Test zu zweit steht aus.

## Reproduktion

Ein PC, zwei Instanzen, Titanen-Karte (viele Treffer, wenige Tode), aus PowerShell:

```powershell
$env:DDCOOP_TEST_MAP_PROFILE='/Game/Map_Generation/Blueprints/MapEvents/TitanBlockage/MGP_TitanBlockage.MGP_TitanBlockage'
$env:DDCOOP_TEST_BLOOD_TIMING='1'
powershell -ExecutionPolicy Bypass -File tools/spike/Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map -Brief
```

Die ersten Gegner kommen nach rund 30 s von selbst, `Send-Command.ps1 Host '!wave'` bringt mehr. Nach den zehn Titanen endet die Zone, dann
kommen keine Treffer mehr. Mod-Log je Seite alle 10 s: „Treffer-Blut Host/Client …“ und „Schadenszahlen Host/Client … mit Treffer-Blut …“.
`DDCOOP_TEST_BLOOD_TIMING=1` schreibt je Tod und je Treffer-Blut eine Zeile „Blutzeit: <Rolle> <Ereignis> <NetGUID> <ms>“ (gleiche Uhr in
beiden Prozessen), `py tools/spike/blood_timing.py <host-log> <client-log>` paart sie. `DDCOOP_HIT_BLOOD_NATIVE=1` schaltet das
Treffer-Blut beim Client für den Gegentest ab. Mit `-NetProfile Internet` für die Latenz.

## Belege

- [Belegt, Disassembly] Treffer-Blut spawnt beim Host nur der Override von `OnDamageReceived_Server` in `AEnemyBase` (`0x5817C50`,
  VTable-Platz `+0xA08`; der Exec-Thunk ruft ihn virtuell). Er ruft zuerst die Basis (`0x58176C0`), dann den Schadenszahl-Handler
  `0x5A25B30`, rechnet die Skala aus Quelle und Verursacher nach `+0x9E4` und spawnt am Ende `0x581ED50(Gegner, HitVfx,
  &HitVfxSettings, Skala)`. Ausgelassen wird das Blut bei drei Schadens-Tags (`0x58151C0` prüft `TagMagnitudes`) und bei einem Actor-Tag.
- [Belegt, Disassembly] `0x581ED50` legt nur Partikelorte um den Gegner fest (Anzahl aus `MinParticle`/`MaxParticle` mal Skala, Streuung
  mal Wurzel der Skala) und übergibt sie einem Spawn-Subsystem. Die anderen Aufrufer sind `ActivateDeathVFX` (`BloodVfx`, `FleshVfx`),
  die der Client seit `opt-blut` ruft. `ActivateDeathVFX` skaliert mit `+0x9E4` (Befehl bei `0x57FEA24`) und setzt das Feld auf 1.
- [Belegt, Disassembly] Die Basis spielt bei Schaden über 0 nur `HitSoundEvent` (`+0x720`, über `0x5816A30`), bei geblocktem Schaden
  `HitBlockedEvent` und `ArmorBrokenEvent`, und ruft die Delegates `OnDamageReceived` (`+0x678`) und `+0x688`.
- [Belegt, Speicher, Host und Client gleich] `BP_StandardEnemy_C`: `HitVfx` = `NS_Pixel_Bloodsplash_Zombie1`, `HitSoundEvent` leer, nur
  `ArmorBrokenEvent` = `zombie_ArmorBreak`; an `OnDamageReceived` und `+0x688` ist nichts gebunden. Der Treffer-Sound `zombie_Hurt` ist
  der Einschlag des Projektils (`opt-gegner-sound`).
- [Belegt, Spiel, `!fx events BP_StandardEnemy_C`, 40 s] Host: 119 `OnDamageReceived_Server`, 296 `SetDynamicMaterialScalarParameter`,
  19 `ReceiveAnyDamage`; Client: nur `OnRep_ReplicatedMovement`, Überlappungen, `Multi_OnDie`, `ActivateDeathVFX`.
- [Belegt, Disassembly und Bytecode] `SetDynamicMaterialScalarParameter` ruft nativ `UOverlayAnimationComponent` (`OverlayParamName`,
  `UseDefaultTelegraph`; Aufrufe `0x58C28C6`, `0x58CC744`, `0x58CE79E`, `0x58D1917` über `0x56E0D40`), dazu `GCA_RedEyeVisuals_C` (keine
  Instanz im Lauf). `TriggerAnimation` der Komponente rufen die Angriffsfähigkeiten (`GA_SmallJumpAttack_C`, `GA_TackleAttack_C`,
  `GA_Farmer_Stab_C`, `GA_UmbrellaPush_C`, `GA_MusicNoteThrower_C`), `GCS_AttackAnimationTrigger_C` und der Ubergraph der
  Gegner-Blueprints. [Vermutung] Das ist das Aufleuchten vor einem Angriff, kein Treffer-Effekt; welches Ereignis im Ubergraph es auslöst,
  ist nicht gelesen. Siehe Nebenbefunde.
- [Belegt, Spiel, ein PC] Zähler je Lauf, Host-Treffer-Spawns gegen Client gespielt:

| Lauf | Host | Client | Bemerkung |
|---|---|---|---|
| Gegentest `DDCOOP_HIT_BLOOD_NATIVE=1` | 186 | 0 | 186 im Gegentest ausgelassen, Tod-Effekte 33 von 33 |
| Gegentest, zweiter Lauf | 294 | 0 | Pistole, danach Schrotflinte |
| Fix, ohne Latenz | 151 | 151 | 66 davon Treffer des Clients („fremder Controller“) |
| Fix, ohne Latenz, zweiter Lauf | 231 | 231 | 61 kamen nach `Multi_OnDie` des Ziels an |
| Fix, `-NetProfile Internet` | 219 | 219 | „Nachrichten fehlen“ 0, Tod-Effekte 38 von 38 |

  In allen Läufen „Spawn ohne gemerkten Treffer“ 0, „Ziel weg“ 0, Skala mit Pistole und Schrotflinte immer 1,00.
- [Belegt, Bildvergleich per PrintWindow, `Game-Input.ps1 <Rolle> shot`] Kennzahl je Bild: größter Fleck in der Farbe des Spritzers
  (RGB etwa 188, 223, 127) in einem Fenster von 24 × 24 Pixeln, ab 40 Pixeln zählt das Bild als „mit Spritzer“. Gegentest: Host 5 von 44
  Bildern, Client 0 von 44 (höchstens 20 Pixel). Fix: Host 5 von 40, Client 8 von 40. Im Gegentest zeigt ein Bildpaar denselben
  getroffenen Titanen beim Host mit großem grünem Spritzer (111 Pixel), beim Client mit den Schadenszahlen, aber ohne Spritzer (7 Pixel).
- [Belegt, Messung mit `blood_timing.py`] Verzögerung beim Client gegenüber dem Host:

| Lauf | Tod-Effekt (`Multi_OnDie`) | Treffer-Blut (`0xA00`) | Host: `Multi_OnDie` nach Tod-Blut |
|---|---|---|---|
| ein PC, ohne Latenz | Median 9 ms, 90 % 18 ms, höchstens 32 ms (n = 36) | Median 39 ms, 90 % 55 ms (n = 151) | 0 ms (n = 36) |
| `-NetProfile Internet` (120 ms Ping ± 30) | Median 80 ms, 90 % 85 ms, höchstens 214 ms (n = 39) | Median 99 ms, 90 % 114 ms (n = 254) | 0 ms (n = 39) |

- [Belegt, Blutzeit-Zeilen] Reihenfolge beim Tod: Beim Host kommt das Treffer-Blut des tödlichen Treffers im selben Frame direkt vor dem
  Tod-Blut, die Todeseffekte nutzen also seine Skala. Beim Client kommt der tödliche Treffer 5 bis 16 ms nach `Multi_OnDie` an.

## Ursache

1. Treffer-Blut: `opt-blut` spielte beim Client nur die Todeseffekte aus `Multi_OnDie`. Für Treffer gibt es beim Client kein natives
   Signal, der Override läuft nur beim Host.
2. Verzögerung der Todeseffekte: Der Host sendet `Multi_OnDie` im selben Frame, in dem er das Tod-Blut spawnt. Beim Client kommt es eine
   einfache Netzlaufzeit plus höchstens einen Frame später an. Ein schnellerer Weg ohne Vorhersage des Todes beim Client existiert nicht,
   `0xA00` ist langsamer (Sync-Takt). [Vermutung] Der Eindruck im Live-Test kam von dieser Laufzeit.

## Umsetzung und Grenzen

- Host: Hook am Spawner `0x581ED50`, nur Aufrufe mit `HitVfxSettings` des Gegners; Zuordnung zum jüngsten noch unmarkierten gemerkten
  Treffer dieses Gegners (`LatestUnmarkedHit`). Eine Skala außerhalb 0 bis 100 markiert er nicht, damit das Paket gültig bleibt.
- Client: `PlayHitBlood` spawnt nur an lebenden `EnemyBase` mit `HitVfx`, höchstens 32 je Takt. Die Skala schreibt er nach `+0x9E4` wie
  der Host, außer der Gegner ist eben gestorben (der tödliche Treffer kommt nach `Multi_OnDie`, das Feld ist dann schon gelesen).
- Nicht geprüft: eine Skala ungleich 1 (in allen Läufen 1,00); damit auch, ob die Todeseffekte des Clients dann dieselbe Skala haben.
  Dort nutzt der Client die Skala des vorletzten Treffers. Gepanzerte Gegner (`ArmorBrokenEvent`) und andere Gegnerklassen als
  `BP_StandardEnemy_C` wurden nicht gesondert geprüft.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Spawner, Partikelzahl, Streuung und Niagara-System laufen nativ beim Client an seiner Kopie des Gegners.
- **Was wird geteilt und warum?** Je ohnehin gemeldetem Treffer ein Bit und die Skala (4 Byte). Ob der Host Blut spawnt, hängt an
  Schadens-Tags und Quelle, die der Client nicht kennt.
- **Wer entscheidet?** Der Host: Sein Hook am Spawner markiert nur Treffer, für die sein Override wirklich Blut gespawnt hat.
- **Welcher Weg wird wiederverwendet?** `0xA00` aus `opt-schadenszahlen`, keine neue Nachricht; der Spawner des Spiels.
- **Ablehnung, Wiederholung, Neuaufbau:** Ein verlorenes Paket kostet Blut, keine Wiederholung. Ziel unbekannt, kein Gegner, tot oder
  ohne `HitVfx`: kein Spawn, gezählt. Signaturfehler an den neuen Stellen lassen nur das Treffer-Blut aus (`TickOptional`).

## Nebenbefunde (nicht behoben)

- [Belegt, Spiel] Absturz des Clients beim Öffnen einer Airdrop-Auswahl, zweimal: beim Wiederbeitritt in eine offene Auswahl und beim
  Levelaufstieg auf Stufe 3 im Lauf mit `-NetProfile Internet`. Vorher „SetupInventory ohne Inventar ausgelassen“ (Aufrufer
  `0x1527C28`), dann `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x220`, Stack `0x5966056` ← `0x5A96DEF` ← `0x5A9CA32` ← `0x5980AEB`
  ← … ← `0x1527C28`. Die Panel-Methode ab `0x5A96860` liest bei `0x5A96DEA` selbst `[Panel+0x370]` (Inventar) und gibt es an `0x5966050`.
  Derselbe Auslöser wie in `airdrop-auswahl-absturz`, aber ein Aufrufer, den der Schutz dort nicht abdeckt. [Vermutung] Unabhängig vom
  VFX-Pfad: Im Stack liegt kein Mod-Code, eine Auswahl auf Stufe 2 lief im ersten Lauf ohne Absturz. In keiner früheren Fallakte notiert.
- [Belegt, Spiel] Das Aufleuchten der Gegner aus `UOverlayAnimationComponent` (Host 296 Material-Aufrufe in 40 s, Client 0) fehlt beim
  Client. [Vermutung] Es gehört zu den Angriffen der Gegner, nicht zu Treffern.

## Abnahme

Live auf zwei PCs: Der Client sieht Blutspritzer bei eigenen und fremden Treffern wie der Host. Mod-Log des Clients „Treffer-Blut
Client: gespielt …“ nahe an „Treffer-Blut Host: Treffer-Spawns …“ des Hosts, Todeseffekte etwa eine Netzlaufzeit nach dem Host.
