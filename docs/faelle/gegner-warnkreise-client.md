# gegner-warnkreise-client: Client zeigt nicht jede Warnanzeige der Gegner

## Reproduktion

Gemeldet im Live-Test vom 28.11.2026 (zwei PCs): Der bayrische Gegner mit der Musiknote über dem Kopf (`YodlerEnemy`) zeigte beim
Client keinen Warnkreis, beim Host schon. Im Client-Log stand `Warnanzeigen: Client zeigte bisher 26 Kreise, 40 Sprint-Striche,
0 übersprungen`.

Nachgestellt am 28.11.2026, Build `26786272`, ein PC mit zwei Instanzen (`Start-Session.ps1 -Mod -Godmode -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map`, Kartenprofil `MGP_Forest` über `DDCOOP_TEST_MAP_PROFILE`), Ton der Spielprozesse aus. Gegner je Typ mit
`!load …/Definitions/<Typ>.<Typ>` und `!boss <Typ> 1300` / `1700`, je 40 s gezählt mit `tools/spike/enemy_telegraph.py` (aktive
Niagara-Komponenten je System auf beiden Seiten). Die Mission hält nach rund 5 Minuten mit einer Belohnungsauswahl an; dann neu gestartet.

## Belege

- [Belegt, Speicher] Fähigkeiten je Gegnertyp aus `UEnemyType` (`AttackAbilitiesWithoutWeights` `+0x1D8`, `…WithWeights` `+0x1E8`, im
  SDK von `26786272` geprüft), Liste unten.
- [Belegt, Messung] `YodlerEnemy` (`GA_MusicNoteThrower_C`): Host 7 / Client 0 `Telegraph_Circle_Local`, dazu Host 7 / Client 0
  `NS_Pushback_Ground_Custom_Yodler_Note`. Im Host-Log keine Zeile `Host meldet Kreis`, der vorhandene Hook sieht den Kreis also nicht.
- [Belegt, Bytecode-Inventar `blueprint_refs.py`] Den Kreis legt das Projektil `BP_MusicNote_Projectile_C` selbst an, über
  `NiagaraFunctionLibrary.SpawnSystemAttached` und `SetNiagaraVariableFloat`, nicht über `EnemyAttackAbility.SpawnCircleTelegraph`. Das
  Projektil repliziert (beim Client vorhanden), sein Graph läuft aber nur beim Host.
- [Belegt, Messung und Bytecode] Weitere Lücken desselben Musters, jeweils Host > 0, Client 0:
  - `FarmerEnemy` (`GA_Farmer_Stab_C`): `NS_LineTelegraph_Timed`, aus `SpawnSystemAtLocation`, Setter `SetVariableFloat`, `SetVariableVec3`.
  - `JumpyEnemy` (`GA_JumpyJetpackAttack_C`): `Telegraph_Circle`, aus `SpawnSystemAtLocation`, Setter Float und LinearColor.
  - `UmbrellaEnemy` (`GA_UmbrellaPush_C`): `Telegraph_Circle_Projectiles_TimeThreshold`, aus `SpawnSystemAtLocation`/`SpawnSystemAttached`.
  - `FireEnemy` (`GA_ExplodeOnContact_C`): `Telegraph_Circle_ExplosiveEnemy`, aus `SpawnSystemAttached`.
- [Belegt] Gleich auf beiden Seiten: Sprint-Strich (`BigEnemy`, `FirefighterEnemy`; Mod-Zähler 4 / 4) und die Kreise aus
  `SpawnCircleTelegraph` (`BloaterEnemy`, `IceBloaterEnemy`, `CavemanEnemy` mit `GA_SmashDown_C`; Mod-Zähler 30 / 30). Die Zählung des
  Pollers ist bei Komponenten aus dem Pool ungenau (11 / 6 und 5 / 11 bei gleichen Mod-Zählern); sie belegt nur „Client 0“.
- [Belegt, Disassembly] Native Einstiege: `SpawnSystemAttached` mit Scale `0x4A4AB80` (aus dem Thunk `0x4A50940` und der Überladung
  `0x4A4AE80`), `SpawnSystemAtLocation` `0x4A4A6A0` (native Aufrufer); der Thunk `0x4A502E0` enthält die Implementierung selbst.
  `UNiagaraComponent::SetVariableFloat` `0x4941A90`, aus beiden Float-Thunks.

## Liste der Gegner mit Angriffsfähigkeit

| Gegner | Fähigkeiten | Warnanzeige beim Host | Client vorher |
|---|---|---|---|
| `YodlerEnemy` | `GA_MusicNoteThrower_C` | `Telegraph_Circle_Local` am Notenprojektil | fehlt |
| `FarmerEnemy` | `GA_Farmer_Stab_C` | `NS_LineTelegraph_Timed` | fehlt |
| `JumpyEnemy` | `GA_JumpyJetpackAttack_C` | `Telegraph_Circle` | fehlt |
| `UmbrellaEnemy` | `GA_UmbrellaPush_C` | `Telegraph_Circle_Projectiles_TimeThreshold` | fehlt |
| `FireEnemy` | `GA_ExplodeOnContact_C`, `GA_FireExplosionDebry_C` | `Telegraph_Circle_ExplosiveEnemy` | fehlt |
| `BigEnemy` | `GA_TackleAttack_C` | `LineTelegraph` (Sprint-Strich) | gleich |
| `FirefighterEnemy` | `GA_TackleAttack_C`, `GA_TackleReactive_FireTrail_C` | `LineTelegraph` | gleich |
| `BloaterEnemy` / `IceBloaterEnemy` | `GA_BlobThrower_C` / `GA_BlobThrower_Ice_C` | `Telegraph_Circle_Projectiles` | gleich |
| `CavemanEnemy` | `GA_SmashDown_C`, `GA_StoneDebry_C`, `GA_CavemanBonk_C` | `Telegraph_Circle_Projectiles_TimeThreshold` | gleich |
| `StandardEnemy`, `ArmorEnemy`, `SneakyEnemy`, `NurseEnemy` | Sprungangriffe (`GA_*SmallJump*`) | im Fenster keine | – |
| `ReaperEnemy` | `GA_ReaperAttack_C` | im Fenster keine | – |
| `LootZombie` | keine | – | – |

Offen: Bosse und ihre Untertypen (`SpikeBoss`, `FrankensteinBoss`, `Frankenstein_HeadlessBoss`, `BlobBallBoss`, `BlobBallSubDivision`,
`BallerinaBoss`, `LazyBoss` mit `LazyBoss_*CleanerRobo`, `HQBoss` mit `EndBoss_LaserTurret`, `EndBoss_LaserDrone`).

## Hypothesen

- **[Vermutung]** Alle Lücken haben eine Ursache: Die Anzeige entsteht im Blueprint der Fähigkeit oder des Projektils über die
  Niagara-Bibliothek, die nur beim Host läuft; der vorhandene Hook deckt nur `SpawnCircleTelegraph` und den Sprint-Strich ab.

## Nebenbefunde, nicht behoben

- `NurseEnemy`: `NS_ScalingCircle` und `NS_HealCircle` (Heilfläche, keine Angriffswarnung) Host 2 / Client 0.
- Effekte ohne Warnfunktion fehlen beim Client weiter, etwa `NS_Pushback_Ground_Custom_Yodler_Note`, `NS_Pushback_Umbrella`,
  `NS_JumpyJetpack`, `NS_BlobExplosion`, `NS_ArmorZombie_01/02`, `FX_RunningSmokeTrail`.
