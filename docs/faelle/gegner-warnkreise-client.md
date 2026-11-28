# gegner-warnkreise-client: Client zeigt nicht jede Warnanzeige der Gegner

## Reproduktion

Gemeldet im Live-Test vom 28.11.2026 (zwei PCs): Der bayrische Gegner mit der Musiknote über dem Kopf (`YodlerEnemy`) zeigte beim
Client keinen Warnkreis, beim Host schon. Im Client-Log stand `Warnanzeigen: Client zeigte bisher 26 Kreise, 40 Sprint-Striche,
0 übersprungen`.

Nachgestellt am 28.11.2026, Build `26786272`, ein PC mit zwei Instanzen (`Start-Session.ps1 -Mod -Godmode -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map`, Kartenprofil `MGP_Forest` über `DDCOOP_TEST_MAP_PROFILE`), Ton der Spielprozesse aus. Normale Gegner je Typ mit
`!load …/Definitions/<Typ>.<Typ>` und `!boss <Typ> 1300` / `1700`; Bosse mit `!bossfight <Typ> 900`, weil sie mit `!boss` nicht
angreifen. Je Typ 40 bis 120 s gezählt: vorher mit `tools/spike/enemy_telegraph.py` (aktive Niagara-Komponenten je System auf beiden
Seiten), nachher mit den Zählern je System im Mod-Log beider Seiten. Die Mission hält nach ein bis fünf Minuten mit einer
Belohnungsauswahl an; dann neu gestartet.

## Belege

- [Belegt, Speicher] Fähigkeiten je Gegnertyp aus `UEnemyType` (`AttackAbilitiesWithoutWeights` `+0x1D8`, `…WithWeights` `+0x1E8`),
  Liste unten.
- [Belegt, Log und Bytecode-Inventar `blueprint_refs.py`] Der Yodler-Kreis `Telegraph_Circle_Local` entsteht im Projektil
  `BP_MusicNote_Projectile_C` über `NiagaraFunctionLibrary.SpawnSystemAttached`, nicht über `EnemyAttackAbility.SpawnCircleTelegraph`.
  Der vorhandene Hook sah ihn darum nie; Host 7 / Client 0, im Host-Log keine Zeile `Host meldet Kreis`. Das Projektil repliziert, sein
  Graph läuft aber nur beim Host.
- [Belegt] Dieselbe Ursache bei 13 weiteren Warnanzeigen: Blueprints von Fähigkeiten oder Projektilen legen sie direkt über
  `SpawnSystemAtLocation`/`SpawnSystemAttached` an, die nativen Stampfer und Overload über das native `SpawnSystemAtLocation` mit der Welt
  als Kontext. Parameter setzen sie mit `SetVariableFloat` (auch über die vfunc `+0xA78`), `-Int`, `-LinearColor`, `-Vec3`. Liste unten.
- [Belegt] Kreise aus `SpawnCircleTelegraph` und Sprint-Striche waren schon gleich (etwa Bloater 30 / 30, Ballerina-Bomben 87 / 87,
  SpikeBoss-Raketen 24 / 24, Frankenstein-Striche 12 / 12). Die Zählung des Pollers ist bei Komponenten aus dem Pool ungenau (11 / 6 bei
  gleichen Mod-Zählern) und belegt nur „Client 0“.
- [Belegt, Disassembly] Einstiege in `docs/OFFSETS.md`, Abschnitt Warnanzeigen.

## Liste der Gegner mit Warnanzeige

„vorher“: Client ohne Anzeige (0) oder gleich. „nachher“: Zähler je System im Mod-Log, Host / Client, je Lauf.

| Gegner | Fähigkeit oder Quelle | Warnanzeige beim Host | vorher | nachher |
|---|---|---|---|---|
| `YodlerEnemy` | `BP_MusicNote_Projectile_C` (aus `GA_MusicNoteThrower_C`), angehängt | `Telegraph_Circle_Local` | 0 | 4/4, 6/6, 8/8 |
| `FarmerEnemy` | `GA_Farmer_Stab_C` | `NS_LineTelegraph_Timed` | 0 | 1/1, 1/1 |
| `JumpyEnemy` | `GA_JumpyJetpackAttack_C` | `Telegraph_Circle` | 0 | 5/5, 5/5 |
| `UmbrellaEnemy` | `GA_UmbrellaPush_C`, angehängt | `Telegraph_Circle_Projectiles_TimeThreshold` | 0 | 5/5, 19/19 |
| `FireEnemy`, `LazyBoss_SmallCleanerRobo` | `GA_ExplodeOnContact_C`, `GA_SmallRobo_ExplodeOnContact_C`, angehängt | `Telegraph_Circle_ExplosiveEnemy` | 0 | 2/2, 15/15, 43/43 |
| `LazyBoss_BigCleanerRobo` | `GA_BigRobo_FlameThrowers_C` | `NS_LineTelegraph_Timed_Local` | 0 | 16/16 |
| `BlobBallBoss`, `BlobBallSubDivision` | `GA_BlobBallJumpAttack_C` | `Telegraph_BlobBallProjectile` | 0 | 168/168, 528/528 |
| `FrankensteinBoss` | `GA_Franky_ScrewsAttack_C`, `GA_Franky_ScrewsStar_C` | `Telegraph_Circle_AdjustableRadius` | 0 | 27/27 |
| `BallerinaBoss` | `GA_BallerinaBombsAttack_C` u. a. | `NS_LineTelegraph_Timed` | 0 | 288/288 |
| `SpikeBoss` | `GA_SpikeBarrageAttack_C` | `NS_SpikeBarrageTimedLineTelegraph` | 0 | 1/1 |
| `LazyBoss` | `GA_OverloadShockwave_C` (nativ, Welt) | `Telegraph_Circle_Overload` | 0 | 1/1 |
| `LazyBoss` | Bosskampf | `NS_LineTelegraph_Timed`, `Telegraph_Circle_10x_Slow` | – | 60/60, 2/2; 36/36, 6/6 |
| `HQBoss` | `GA_StompAttack_C` (`ShockwaveAttackAbility`, nativ, Welt) | `Telegraph_Circle_Shockwave` | 0 | 10/10 |
| `HQBoss` | `BP_Coin_Projectile_C` (aus `GA_CoinGun_C`) | `Telegraph_Circle_Projectiles` | 0 | 6321/6335 (Logzeilen 0,1 s versetzt) |
| `HQBoss` | `GA_DiamondShot_C`, `GA_NewVacuumAttack_C` | `NS_LineTelegraph_Timed_DiamondGun`, `…_SwallowRing`, `…_Vacuum` | gleich (Kreis-Weg; Poller 6 / 2) | 7/7, 2/2, 2/2; 11/11, 4/4, 4/4 |
| `BloaterEnemy`, `IceBloaterEnemy` | `GA_BlobThrower_C`, `GA_BlobThrower_Ice_C` | `Telegraph_Circle_Projectiles` (`SpawnCircleTelegraph`) | gleich | 45/45 |
| `CavemanEnemy` | `GA_SmashDown_C` | `Telegraph_Circle_Projectiles_TimeThreshold` (`SpawnCircleTelegraph`) | gleich | – |
| `SpikeBoss`, `BallerinaBoss`, `LazyBoss` | Raketen, Bomben u. a. | `Telegraph_Circle_Projectiles` (`SpawnCircleTelegraph`) | gleich | 26/26, 72/72, 50/50 |
| `BigEnemy`, `FirefighterEnemy`, `Frankenstein*`, `LazyBoss` | `GA_TackleAttack_C`, `GA_LazyBoss_DashTackle_C` | Sprint-Strich | gleich, LazyBoss +3 beim Client | 5/5, 2/2, 1/1 |
| `StandardEnemy`, `ArmorEnemy`, `SneakyEnemy`, `NurseEnemy` | Sprungangriffe (`GA_*SmallJump*`) | keine | – | – |
| `ReaperEnemy`, `LootZombie` | Sense; keine | keine | – | – |
| `EndBoss_LaserDrone`, `EndBoss_LaserTurret`, `FrankensteinBoss` | Formlaser, kleine Laser, `GA_Franky_LaserAttack_C` | nicht gemessen (kein Angriff im Fenster) | – | – |
| `BallerinaBoss`, `HQBoss`, `CavemanEnemy`, `FireEnemy` | Drehangriff; Drohnen, Türme, Schild; Steine; Feuer-Trümmer | nicht gemessen | – | – |

## Fix

`src/Game/EnemyTelegraphPatches.cpp`, Regeln in `src/Game/TelegraphPolicy.h`, Format in `src/Sync/Enemies/TelegraphState.h`
(neue Arten 5 bis 7 in `0x900`, **Mod-Version 24**, [Kontrollprotokoll](../CONTROL_PROTOCOL.md#anzeigen-aus-der-niagara-bibliothek-mod-kompatibilität-24)).

- Host: Hooks auf die Exec-Thunks von `SpawnSystemAtLocation`/`SpawnSystemAttached` (Quelle = `FFrame::Object`) und auf das native
  `SpawnSystemAtLocation` (Quelle = WorldContext, gesperrt während `SpawnCircleTelegraph`). Gemeldet werden nur Systeme `Telegraph_…`
  sowie Strich- und Laser-Anzeigen von Gegnerfähigkeiten, Gegnerprojektilen oder nativen Aufrufen mit der Welt als Kontext. Die Setter
  `SetVariableFloat`, `-Int`, `-LinearColor`, `-Position`, `-Vec3` merken die Werte verfolgter Komponenten. Je Takt: Start mit System,
  Ort oder Anhängepunkt (Actor-NetGUID, Komponente, Socket, Abstand), Quelle und Parametern; Stand bei neuen Parametern oder neuem Ort;
  Ende, sobald `IsActive` falsch wird. `bIsActive` ist ein Bitfeld, das die Reflexion nicht liefert.
- Client: legt dasselbe System über dieselbe Bibliothek an, setzt die Parameter per ProcessEvent, verschiebt freie Anzeigen mit
  `K2_SetWorldLocation` und blendet mit `DeactivateNiagaraImmediately` aus. Fehlt der Actor noch, wartet er 1,5 s. Legt er dieselbe Quelle
  selbst an, zeigt er ihre Meldungen nicht mehr (kam nie vor).
- Kreise aus `SpawnCircleTelegraph` gehen denselben Weg: Der Kreis-Hook registriert die Komponente mit den drei Startwerten. Darüber
  laufen auch Strich-Systeme (`NS_LineTelegraph_Timed` aus `GA_ElectricSlowProjectilesShot_C`, `…_DiamondGun`, `…_Local` angehängt), deren
  Drehung und weitere Parameter die alte Art 1 nicht trug. Der Host schickt Art 1 nicht mehr, der Client versteht sie weiter.
- Sprint-Strich: Nach „Strich aus“ schaltet ein später Strich-Stand den Strich beim Client nicht wieder ein.
- Zeit: Die Anzeige erscheint beim Client 50 bis 95 ms nach der Meldung des Hosts (Logzeilen auf einem PC, Yodler 57 ms).
- Endstand (alle Kreise über den neuen Weg): LazyBoss `NS_LineTelegraph_Timed` 24/24, `…_Local` 4/4, `Telegraph_Circle_10x_Slow` 2/2,
  `…_ExplosiveEnemy` 6/6, `…_Projectiles` 14/14; HQBoss `…_DiamondGun` 4/4, `…_Projectiles` 443/443, `…_Shockwave` 4/4.
- [Belegt, Bild] Gleichzeitige Bildpaare (PrintWindow, 17 ms Abstand): Stampfer-Kreis und Münz-Kreise bei Host und Client im selben
  Bild am selben Ort; Ringe und roter Warnrahmen im LazyBoss-Kampf ebenso; Yodler-Kreis am selben Ort.
- [Belegt] Gegentest mit Granate, Molotow und Dynamit beider Spieler: keine Meldung des Hosts, beim Client weder „selbst an“ noch „doppelt“.

## Hypothesen

- **[Vermutung]** Das Plus von 3 Sprint-Strichen beim Client im LazyBoss-Kampf kam von Strich-Ständen nach dem Ende. Nach der Korrektur
  gleich (2/2, 1/1), aber mit wenigen Dashes; die neue Logzeile „Host bekommt einen Strich-Stand ohne laufenden Strich“ erschien dabei nicht.

## Grenzen

- Nur ein PC mit zwei Instanzen; zwei PCs mit Latenz offen (Bestätigungstest).
- Bildbeleg nur stichprobenhaft (Yodler-Kreis bei beiden am selben Ort); Vergleich sonst über die Zähler je System.
- Laser der Endboss-Drohnen und -Türme zeigten in keinem Fenster eine Anzeige über die Bibliothek; nicht weiter geprüft.
- Erstes Auftreten eines Systems hält den Frame beim Client 30 bis 80 ms auf (Suche nach System und Funktionen), danach nicht mehr.

## Nebenbefunde, nicht behoben

- `LazyBoss_BigCleanerRobo` (`GA_PlaceWaterPuddles_C`): die blauen Wasserflächen fehlen beim Client (Bildpaar), gespawnte Actors, keine Warnanzeige.
- `NS_ShapeLaser_Laserbeam` (Formlaser der Endboss-Drohnen) Host 3 bis 4 / Client 0 im Poller. **[Vermutung]** der Strahl selbst, keine Warnanzeige.
- LazyBoss: ein heller roter Gegenstand im Warnrahmen nur beim Host. **[Vermutung]** das Projektil selbst.

- `NurseEnemy`: `NS_ScalingCircle` und `NS_HealCircle` (Heilfläche, keine Angriffswarnung) Host 2 / Client 0.
- Effekte ohne Warnfunktion fehlen beim Client weiter, etwa `NS_Pushback_Ground_Custom_Yodler_Note`, `NS_Pushback_Umbrella`,
  `NS_JumpyJetpack`, `NS_BlobExplosion`, `NS_StompImpact_Pixel`, `NS_ArmorZombie_01/02`, `FX_RunningSmokeTrail`.

## Nächster Schritt

Bestätigungstest auf zwei PCs: Yodler, Bauer, Schirm, Jumpy und ein Bosskampf (HQ oder LazyBoss); der Client zeigt dieselben Kreise und
Striche zur selben Zeit, im Log „Warnanzeigen: … je System“ auf beiden Seiten gleich.
