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

Danach `Send-Command.ps1 Host '!wave'` alle 30 s. Mod-Log je Seite: „Treffer-Blut Host/Client …“ und „Schadenszahlen Host/Client … mit
Treffer-Blut …“ alle 10 s. `DDCOOP_TEST_BLOOD_TIMING=1` schreibt je Tod und je Treffer-Blut eine Zeile „Blutzeit: <Rolle> <Ereignis>
<NetGUID> <ms>“ (gleiche Uhr in beiden Prozessen), `py tools/spike/blood_timing.py <host-log> <client-log>` paart sie.
`DDCOOP_HIT_BLOOD_NATIVE=1` schaltet das Treffer-Blut beim Client für den Gegentest ab. Mit `-NetProfile Internet` für die Latenz.

## Belege

- [Belegt, Disassembly] Treffer-Blut spawnt beim Host nur der Override von `OnDamageReceived_Server` in `AEnemyBase` (`0x5817C50`,
  VTable-Platz `+0xA08`; der Exec-Thunk ruft ihn virtuell). Er ruft zuerst die Basis (`0x58176C0`: Treffer-Sounds, Delegates
  `OnDamageReceived`), dann den Schadenszahl-Handler `0x5A25B30`, rechnet die Skala aus Quelle und Verursacher des Schadens nach
  `+0x9E4` und spawnt am Ende `0x581ED50(Gegner, HitVfx, &HitVfxSettings, Skala)`. Ausgelassen wird das Blut bei drei Schadens-Tags
  (`0x58151C0` prüft `TagMagnitudes`) und bei einem Actor-Tag des Gegners. Der Override läuft nur beim Host, Gegner-HP replizieren nicht.
- [Belegt, Disassembly] `0x581ED50` legt nur Partikelorte um den Gegner fest (Anzahl aus `MinParticle`/`MaxParticle` mal Skala,
  Streuung mal Wurzel der Skala) und übergibt sie einem Spawn-Subsystem. Seine anderen Aufrufer sind `ActivateDeathVFX`
  (`BloodVfx`, `FleshVfx`), die der Client seit `opt-blut` schon ruft. `ActivateDeathVFX` skaliert mit `+0x9E4` (Befehl bei
  `0x57FEA24`) und setzt das Feld danach auf 1; beim Client schrieb es bisher niemand.
- [Belegt, Disassembly und SDK] Ein eigenes Aufblitzen gibt es nicht: `BP_Enemy_C` hat keine Treffer-Logik, der Rückstoß ist
  Bewegung und repliziert.
- [Belegt, Spiel, 30.11.2026, `26786272`, ein PC, vorher (Gegentest `DDCOOP_HIT_BLOOD_NATIVE=1`)] Host 186 Treffer-Spawns, alle in
  `0xA00` markiert, Client 186 empfangen, **0 gespielt** (186 im Gegentest ausgelassen). Tod-Effekte 33 von 33.
- [Belegt, Spiel, nachher, ohne Latenz] Host 151 Treffer-Spawns (66 davon Treffer des Clients, „fremder Controller“), 151 markiert,
  0 Spawns ohne gemerkten Treffer; Client 151 empfangen, **151 gespielt**, 0 ausgelassen. Skala mit der Startwaffe immer 1,00.
- [Belegt, Spiel, nachher, `-NetProfile Internet`] Host 219, Client 219 gespielt, „Nachrichten fehlen“ 0. Tod-Effekte 38 von 38.
- [Belegt, Bildvergleich per PrintWindow] Bildserien beider Fenster (`Game-Input.ps1 <Rolle> shot`): Nachher zeigt das Client-Fenster
  hellgrüne Treffer-Spritzer an lebenden Gegnern wie der Host. Im Gedränge mischen sie sich mit den Todeseffekten (rosa Fleisch,
  Knochen), eine Farbzählung trennt beides nicht. Beleg sind darum die Zähler, die Bilder zeigen nur das Aussehen.
- [Belegt, Messung mit `blood_timing.py`] Verzögerung beim Client gegenüber dem Host:

| Lauf | Tod-Effekt (`Multi_OnDie`) | Treffer-Blut (`0xA00`) | Host: `Multi_OnDie` nach Tod-Blut |
|---|---|---|---|
| ein PC, ohne Latenz | Median 9 ms, 90 % 18 ms, höchstens 32 ms (n = 36) | Median 39 ms, 90 % 55 ms (n = 151) | 0 ms (n = 36) |
| `-NetProfile Internet` (120 ms Ping ± 30) | Median 80 ms, 90 % 88 ms, höchstens 214 ms (n = 38) | Median 98 ms, 90 % 114 ms (n = 233) | 0 ms (n = 38) |

## Ursache

1. Treffer-Blut: `opt-blut` spielte beim Client nur die Todeseffekte aus `Multi_OnDie`. Für Treffer gibt es beim Client kein natives
   Signal, der Override läuft nur beim Host.
2. Verzögerung der Todeseffekte: Der Host sendet `Multi_OnDie` im selben Frame, in dem er das Tod-Blut spawnt. Beim Client kommen sie
   eine einfache Netzlaufzeit plus höchstens einen Frame später an. Ein schnellerer Weg ohne Vorhersage des Todes beim Client
   existiert nicht; `0xA00` ist langsamer (Sync-Takt). [Vermutung] Der Eindruck im Live-Test kam von dieser Laufzeit.

## Prüfliste ([ARCHITECTURE.md](../ARCHITECTURE.md#verbindliches-architekturprinzip-lokal-zuerst-minimal-synchronisieren))

- **Was bleibt lokal?** Spawner, Partikelzahl, Streuung und Niagara-System laufen nativ beim Client an seiner Kopie des Gegners.
- **Was wird geteilt und warum?** Je ohnehin gemeldetem Treffer ein Bit und die Skala (4 Byte). Ob der Host Blut spawnt, hängt an
  Schadens-Tags und Quelle, die der Client nicht kennt.
- **Wer entscheidet?** Der Host: Sein Hook am Spawner markiert nur Treffer, für die sein Override wirklich Blut gespawnt hat.
- **Welcher Weg wird wiederverwendet?** `0xA00` aus `opt-schadenszahlen`, keine neue Nachricht; der Spawner des Spiels.
- **Ablehnung, Wiederholung, Neuaufbau:** Ein verlorenes Paket kostet Blut, keine Wiederholung. Ziel unbekannt, kein Gegner, tot oder
  ohne `HitVfx`: kein Spawn, gezählt. Höchstens 32 je Takt.

## Nebenbefund (nicht behoben)

[Belegt, Spiel] Zweimal stürzte der Client ab, als eine Airdrop-Auswahl aufging, einmal beim Wiederbeitritt in eine offene Auswahl, einmal beim
Levelaufstieg im Lauf mit `-NetProfile Internet` (Stufe 3). Beide Male stand vorher „SetupInventory ohne Inventar ausgelassen“
(Aufrufer `0x1527C28`), dann `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x220`, Stack `0x5966056` ← `0x5A96DEF` ← `0x5A9CA32` ←
`0x5980AEB` ← … ← `0x1527C28`. Die Panel-Methode ab `0x5A96860` liest bei `0x5A96DEA` selbst `[Panel+0x370]` (Inventar) und gibt es an
`0x5966050`. Das ist derselbe Auslöser wie in `airdrop-auswahl-absturz`, aber ein Aufrufer, den der Schutz dort nicht abdeckt. Mit
dem VFX-Pfad hängt er nicht zusammen. Eine Auswahl auf Stufe 2 lief im ersten Lauf ohne Absturz.

## Abnahme

Live auf zwei PCs: Der Client sieht Blutspritzer bei eigenen und fremden Treffern wie der Host. Mod-Log des Clients „Treffer-Blut
Client: gespielt …“ nahe an „Treffer-Blut Host: Treffer-Spawns …“ des Hosts, Todeseffekte etwa eine Netzlaufzeit nach dem Host.
