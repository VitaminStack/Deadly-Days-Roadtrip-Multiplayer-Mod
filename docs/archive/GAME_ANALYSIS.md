> **Archiv.** Historischer Stand, nicht aktuell. Gilt nur, wenn eine aktuelle Doku darauf verweist.

# Spielanalyse

Stand: 02.11.2026. Neue Erkenntnisse bitte hier ergänzen, ausführliche Notizen gehören nach `research/`.

Vertrauensgrad:

- **[Belegt]** direkt an der aktuellen Installation geprüft
- **[Hypothese]** Schlussfolgerung, noch nicht getestet

## Unterstützte Spielversion

| | |
|---|---|
| Steam-AppID | `3026450` |
| Steam-Build-ID | `26786272` (Patch 1.0.3 vom 19.11.2026, seit `spiel-update-26786272`, 21.11.2026) |
| Manifest-IDs | Depot `3026451`: `1832737755528485607`, Depot `3026452`: `4188926129224131155` |
| Exe-Kennung | TimeDateStamp `0x260774D7`, SizeOfImage `0x0B750000` |
| Engine-Version | `5.8.1-56057345+++UE5+Release-5.8` |
| Spiel-Exe | `DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe` (179 MB) |

Nutzerentscheidung vom 21.11.2026: Die Mod unterstützt immer nur den neuesten Spiel-Build. Frühere Builds, nicht mehr unterstützt:

| Steam-Build-ID | Zeitraum | Exe-Kennung | Manifest Depot `3026452` |
|---|---|---|---|
| `26669225` (Patch 1.0.2 vom 14.11.2026) | 16.11. bis 21.11.2026, parallel | TimeDateStamp `0xE9CA3AB7`, SizeOfImage `0x0B74A000` | `1284187377913424313` |
| `26495302` | 09.11. bis 21.11.2026, Referenz | TimeDateStamp `0x65BFBBFB`, SizeOfImage `0x0B748000` | `2302428105354984436` |

Gegenüber `26669225` hat `26786272` Exe, `DDSurvivors-Windows.pak`, `.ucas`, `.utoc` und `global.ucas`/`global.utoc` geändert; die
eingefrorene Kopie hat 52 Dateien. Stand der Mod: `Patches: 57 gesetzt`, auf einem PC bis in die Mission und über ein Rundenende gemessen,
Lauf über vier Tage mit Händler und Werkbank auf einem PC belegt, zwei PCs offen, siehe [Run-Ablauf](#run-ablauf-auf-build-26786272-update-26786272-run) und [Offsets](OFFSETS-ALTE-BUILDS.md#referenz-build-26786272-spiel-update-26786272).
Die Hash-Referenz steht in `tools/game_build.py`. Die Entwicklungskopien wechseln nach dem Merge (`wechsel-26786272`).

Build-ID und Manifest-IDs stehen in `steamapps/appmanifest_3026450.acf`. Die Manifest-IDs benennen die gewünschten Depotstände;
ein erneuter Download über die Steam-Konsole ist für den Vorgänger getestet (07.11.2026): `download_depot 3026450 3026452 7724756528743620812` lieferte
alle 52 Dateien von `26187885`, die Prüfsummen passten; Depot `3026451` hatte beim Update auf `26495302` denselben Stand. `26187885` war bis
`spiel-update` (09.11.2026) unterstützt, seitdem verlangen Mod, Skripte und Installer ihn nicht mehr. Bei einem Spiel-Update gilt die
[Update-Regel](../../CONTRIBUTING.md#spiel-updates): einfrieren und nur bei Bedarf nachziehen.

### Gemeinsame Build-ID (`build-id`)

Stand: 03.11.2026, ein Windows-PC. Erst lesend geprüft, danach eine getrennte Entwicklungskopie erstellt und im Spiel getestet.
Keine Steam-Bedienung oder Downloads, keine Änderung an Steam-Einstellungen, installierten Spieldateien oder echten Spielständen.

- **[Belegt, lokale Dateien]** Das installierte Steam-Manifest nennt `26187885` und die beiden oben stehenden Depot-Manifeste.
  `AutoUpdateBehavior` steht auf `0`; die Einstellung wurde nicht umgestellt und ist für die neue, getrennte Kopie nicht maßgeblich.
- **[Belegt, öffentliche Metadaten]** [api.steamcmd.net](https://api.steamcmd.net/v1/info/3026450) listet weiterhin nur den öffentlichen Zweig
  `public` mit Build `26187885`. `privatebranches=1` ist gesetzt: Private Zweige können existieren, ihre Zugänglichkeit für das Team ist unbekannt.
  Ein allgemein zugänglicher Altversions-Zweig ist in dieser Antwort nicht ausgewiesen. Die API ist ein Drittanbieter, kein Nachweis der Kontoberechtigung.
- **[Belegt, öffentliche Metadaten]** Depot `3026451` ist leer; Depot `3026452` enthält die Windows-Dateien, Größe `1886116738` Byte,
  Downloadgröße `1605871856` Byte. Die Manifest-IDs stimmen mit der lokalen Installation überein. Ein aufgelistetes Manifest ist noch kein erfolgreicher Download.
- **[Belegt, Quellcode und Exe-Header]** Der bisherige Steam-Startweg in `Assert-SupportedBuild` liest nur `buildid` aus dem Steam-Manifest.
  Die Core-Prüfung nutzt dagegen PE-`TimeDateStamp` und `SizeOfImage`; lokal passen `0x32C34474` und `0x0B742000` zu `SupportedBuilds`.
  Diese beiden Prüfungen vergleichen keine Inhaltsdateien. Der neue `PinnedGameDir`-Startweg verwendet deshalb stattdessen den vollständigen
  SHA-256-Beleg der Entwicklungskopie; die Core-Prüfung bleibt zusätzlich aktiv. Kein gefälschtes Steam-Manifest nötig.

**Dateireferenz:** SHA-256 der lokalen Exe und der fünf Container unter `DDSurvivors/Content/Paks`, rein lesend ermittelt.
Das sind Vergleichswerte der vorhandenen Testinstallation, keine unabhängig durch einen frischen Depot-Download bestätigte Steam-Referenz.
Sie belegen bei Übereinstimmung nur diese sechs Dateien, nicht alle DLLs, zusätzliche Mods oder die Startfähigkeit.

| Datei | SHA-256 |
|---|---|
| `DDSurvivors/Binaries/Win64/DDSurvivors-Win64-Shipping.exe` | `3afbf18e051fbceb1fec17a8da20165ba64e0f6c3c88cbe88cb046704a4eefb5` |
| `DDSurvivors/Content/Paks/DDSurvivors-Windows.pak` | `68e6272f63219e928667c85938663e1044c3e7d5ffa1dc279ecc3e640001e3fa` |
| `DDSurvivors/Content/Paks/DDSurvivors-Windows.ucas` | `e9d5d3d978db4e6beb34078dfded4b602059345b1084dd783a4faae8d4653ab7` |
| `DDSurvivors/Content/Paks/DDSurvivors-Windows.utoc` | `e9dfef912c120fec38c66ed2f13ed5e7e95b3342fbe0d455aab036bb5a6ec2e9` |
| `DDSurvivors/Content/Paks/global.ucas` | `22eb9df449492c0cacf5cb5e1f8584bf23ee5e655d96f01fb8b5159c45440d4e` |
| `DDSurvivors/Content/Paks/global.utoc` | `ece14ac99e2787b2cbea14444c285ae1c403750b1386bdc892fa341d3ec99e9a` |

**Lösung und Laufzeitnachweis:** `Freeze-GameBuild.ps1 -Activate` erstellt echte Dateikopien außerhalb der Steam-Bibliothek und setzt
`PinnedGameDir` in der lokalen Konfiguration. Es wurden 54 unveränderliche Dateien kopiert und vollständig gehasht; der Beleg enthält nur
relative Dateinamen, Größen und Hashes. Ein bestehendes Ziel wird nie ersetzt. Der getrennte Ordner hat keine Hardlinks, Junctions oder Symlinks
zur Steam-Installation. Steam aktualisiert weiterhin seine eigene Installation, nicht diese Entwicklungskopie.

- `Start-Session.ps1 -Build -Mod`: Host und Client starten aus der Kopie, in der `MetaBase` verbunden, Host `clients=1`, auf beiden Seiten `players=2`.
  Beide tatsächlichen Prozesspfade wurden gegen die eingefrorene Exe geprüft. Beide Mod-Logs bestätigen Build `26187885` und gesperrten Crash-Reporter.
- `Stop-Session.ps1` beendet die eigene Sitzung und entfernt die Mod aus der Kopie. `Test-Setup.ps1` prüft danach wieder alle 54 Dateien erfolgreich.
- Mit dem endgültigen Startweg ein zweites Mal verbunden; anschließend alle 54 Originaldateien der Steam-Quelle mit dem Ausgangsbeleg
  verglichen: unverändert. Release-Build, 18 C++-Tests mit 77 Assertions und nach dem Review 58 Python-Tests erfolgreich.
- Automatische Tests simulieren Änderungen an der Steam-Quelle: Die Kopie bleibt bytegleich und startseitig prüfbar. Veränderte Exe/DLL,
  fehlende Datei, zusätzliches Paket, ungültiger Beleg, falscher Build, Steam-Zielordner, Hardlinks und Änderungen während der Kopie werden abgewiesen.
  Das ist kein absichtlich ausgelöstes echtes Steam-Update; die installierten Spieldateien wurden nicht verändert.

**Grenzen:** Das Team kann nach der [Valve-Dokumentation zu Branches](https://partner.steamgames.com/doc/store/application/branches) keinen
eigenen Steam-Altversions-Zweig bereitstellen. Deshalb wird ein solcher Zweig nicht vorausgesetzt. Die technische Build-Trennung ist belegt;
jedes Teammitglied richtet sie aus seiner eigenen lizenzierten Kopie ein, siehe [Einrichtung](../SETUP.md#gleiche-build-id-im-team).
Nicht getestet: zwei PCs/Konten, Depot-Redownload oder Start nach einem künftigen Steam-/Backendwechsel. Keine DRM-Umgehung und keine Garantie
gegen Änderungen am Steam-Dienst; diese können einen eigenen Anpassungsfall ergeben, aktualisieren aber nicht automatisch die eingefrorenen Dateien.

## SDK-Erzeugung unter UE 5.8

Dumper-7 (auch der aktuelle Main-Stand vom November 2026) stürzte beim Lesen der Property-Klassennamen ab. Mit dem Fix unten ist ein
vollständiges SDK für Build `26187885` erzeugt (02.11.2026), die Dateien `Basic`, `CoreUObject_functions`, `Engine_functions` und
`DDSurvivors_functions` kompilieren mit MSVC.

- **[Belegt] Ursache:** UE 5.8 hat vor dem Namen von `FFieldClass` einen zusätzlichen Zeiger. Dumper-7 las diesen als FName,
  daher die feste Absturzadresse `0xCDB0` (`0x66D8 * 2`).
- **[Belegt] Layout:** `Name` 0x08, `ClassFlags` 0x10, `Id` 0x18, `CastFlags` 0x20, `SuperClass` 0x28, Gesamtgröße 0x50.
- **Fix in Dumper-7:** In `OffsetFinder::FixupFieldClassOffsets()` wird das Layout daran erkannt, dass die gefundenen `CastFlags`
  nicht vor dem fest hinterlegten `SuperClass`-Offset liegen. Dann werden die Offsets oben gesetzt.
- **[Belegt] Gemeinsamer Stand (03.11.2026):** Upstream-`main` `2c1eae3` stürzt weiter ab. Getestet ist eine Variante des Fixes, die die
  Offsets relativ zu `Id` und `CastFlags` berechnet und den UE-5.7-Pfad unverändert lässt. Mit ihr lief ein Dump im Host einer Mission
  (über das Menü gestartet) vollständig durch: 2.636 SDK-Dateien, `FFieldClass` wie oben, `UInViewportMovementRestrictor`,
  `UInventoryItemInstance` und `UInventoryComponent` gleich zum SDK vom 02.11. Der Host lief weiter. Diese Variante ist Commit
  `1aae006`. Sie liegt auf `main` des eigenen Forks [`VitaminStack/Dumper-7`](https://github.com/VitaminStack/Dumper-7) (Merge `2570b5b`,
  Dateistand gleich `1aae006`), eingebunden als Submodul `third_party/Dumper-7`, gebaut wird sie mit [`Build-Dumper7.ps1`](../../tools/README.md#dumper7).
  Nicht geprüft: Kompilieren dieses SDK, andere Engine-Versionen.
- **Upstream:** Der Fehler ist bei Dumper-7 als Issue #544 bekannt, offen ist dort PR #576 (nicht von uns getestet). Entschieden am
  03.11.2026: Wir reichen nichts upstream ein, der Fork bleibt dauerhaft die Quelle für die Mod. Neue Upstream-Stände werden nur bei
  Bedarf in den Fork übernommen und vor dem Umstellen des Submoduls mit einem Dump geprüft.
- **Nacharbeit nach jedem Dump:** In `Assertions.inl` sind die Prüfungen für `UEngineReplicationBridge`,
  `URepositionableTransformGizmo` und `UPolyEditPreviewMesh` abzuschalten. Sie schlagen sonst beim Kompilieren fehl.
  Die Ursache ist nicht untersucht. Bei Nutzung von `UEngineReplicationBridge` deren Layout zuerst prüfen.
- **Dump-Zeitpunkt:** Immer während einer laufenden Mission dumpen, denn Blueprint-Klassen werden nur erfasst, wenn sie geladen sind.
  Das Hauptmenü liefert 64.952 Objekte und 562 Blueprint-Klassen, eine Mission 110.688 Objekte und 925 Blueprint-Klassen plus 178 Widgets.
- **Grenze:** Auch der Mission-Dump enthält nur, was in dieser einen Mission geladen war. Für Bosse gibt es deshalb den [Boss-Dump](#boss-dump-boss-dump).
- **[Belegt] Dump in einer Testsitzung:** Dumper-7 lässt sich mit `inject.py` in den Host einer laufenden Sitzung laden, auch neben dem Spike. Die Instanz läuft danach weiter.
  Der DLL-Pfad muss absolut sein, `LoadLibraryW` sucht einen relativen Pfad im Arbeitsordner des Spiels und scheitert still. Aus Git Bash also `cygpath -wa`, nicht `cygpath -w`.
  Die Ausgabe `LoadLibrary low32 0x0` ist kein sicheres Zeichen für einen Fehler, eine DLL kann auf einer Basis mit unteren 32 Bit 0 landen.
  Mit `-Map /Game/Maps/DDDynamic_Map` kamen 77.801 Objekte zusammen, weniger als über das Spielmenü.
- **[Belegt] Funktionsadressen:** Die Adressen in `Dumpspace/FunctionsInfo.json` sind unter UE 5.8 unbrauchbar. Zur Laufzeit zeigt `UFunction::ExecFunction` (`+0xD8`) nach `!flow` auf die Stubs des Spikes.
  Verlässlich sind die statischen Tabellen `{const char* Name, FNativeFuncPtr}` in `.rdata`. Je Klasse gibt es zwei: eine mit den `Z_Construct_UFunction_*`-Funktionen, eine mit den Exec-Thunks. Der Thunk ruft am Ende die eigentliche Funktion auf.

### Boss-Dump (`boss-dump`)

Stand: 03.11.2026, Build `26187885`, Dumper-7 aus [`Build-Dumper7.ps1`](../../tools/README.md#dumper7) (Submodul `1aae006`), Testsitzung mit Spike.

**Ergebnis:** Ein SDK mit allen sechs Bossen: 2.571 Dateien, 90.209 Objekte, 973 Blueprint-Klassen. Der Dump vom 02.11. aus der direkt geladenen Mission hatte 2.353 Dateien, 77.805 Objekte und 868 Blueprint-Klassen. Neu sind 112 Pakete, darunter:

| Bereich | Neue Pakete, Auswahl |
|---|---|
| Bosse | `BP_SpikeBoss`, `BP_FrankensteinBoss`, `BP_BlobBallBoss`, `BP_BallerinaBoss`, `BP_LazyBoss`, `BP_HQ_Endboss`, Basis `BP_BossEnemy`, `BP_BossProxy`, `BP_BossAIController` |
| Spawnpunkte | `BP_<Boss>SpawnPoint` für alle sechs, Basis `BP_BossBaseSpawnPoint` |
| Fähigkeiten und Effekte | `GA_SpikesRingAttack`, `GA_GroundPoundAttack`, `GA_BlobBallJumpAttack`, `GA_DropBigRobots`, `GE_GrantBossTag`, `GE_OverrideHealth` |
| Endboss | `BP_Endboss_Drone`, `BP_Endboss_Shield`, `GA_Endboss_ShapeLaser_HalfCircle`, Sequenzen `LS_Endboss_*` |
| KI | `BTD_*`, `BTT_*`, `EQS_*`, `NavArea_BossArea` |
| UI | `WP_BaseBoss_HealthBar`, `WP_Boss_HealthBar_PhaseBased`, `WBP_BossIntroOverlay` |

Nicht geprüft: Kompilieren dieses SDK.

**Weg dorthin:** Ein echter Bosskampf ließ sich nicht erreichen, die Klassen sind deshalb gezielt geladen.

- **[Belegt]** Ein Run hat 8 Tage („Tag 1/8“). Die Routenkarte zeigt rot gestreifte Knoten am Übergang zwischen zwei Gebieten nach Tag 4 und einen Endboss-Knoten am Ende. **[Vermutung]** Die gestreiften Knoten sind Torbosse.
- **[Belegt]** Die Reise auf Tag 3 lässt den Host abstürzen, auch allein nach `disconnect` des Clients und auch mit abgeschaltetem `MapGen.cpp` und `Pcg.cpp`. Zweimal, auf zwei verschiedenen Routenkarten, je beim Laden von Tag 3:
  Ein Timer (`0x315A7D6`) ruft im Kartengenerator `0x59F0C30` und von dort `0x59D9090` auf. Diese Funktion liest beim ersten `GetWorld` (`0x25E9870`) freigegebenen Speicher, Absturz bei `0x25E9889` beziehungsweise `0x59D9139`.
  **[Vermutung]** Ein Timer des Kartengenerators überlebt den Kartenwechsel. Das ist eine andere Stelle als der Callback `0x57CC395` aus `tag3`.
- **[Belegt]** Wird `DDDynamic_Map` direkt geladen (`servertravel`), nutzt der Generator sein Standardprofil `MGP_HQ8_Boss`: das Dach des HQ mit Arena und Bühnen des Endbosses (`BP_ManagerBoss_Stage*`, `DD_HQBoss_SurviveWaves`). Der Endboss selbst erschien auch nach `!wave` und vorgestellter Missionszeit nicht.
- **[Belegt]** Die `DD_`-Befehle liegen fast alle in `UDDCheatManager`. Im Shipping-Build ist `APlayerController::CheatManager` leer, die Konsole verwirft sie still, etwa `DD_QuickFinishMission`. Der neue Spike-Befehl `!cheats` legt den Manager per `GameplayStatics.SpawnObject` an, danach wirkt etwa `DD_SetTimeSinceMissionStart`.
- **[Belegt]** `DA_BossSpawnLookup` nennt alle sechs Bosse mit `EnemyType` und Spawnpunkt. Der `EnemyType` verweist in `EnemyBlueprint` (`+0x128`) auf die Gegnerklasse. `!load <Pfad>` lädt jedes davon.
- **[Belegt]** Geladene, aber unbenutzte Klassen räumt die Garbage Collection nach etwa einer Minute wieder ab. Ein erster Dump acht Minuten nach dem Laden enthielt keine Boss-Klasse. Mit `gc.TimeBetweenPurgingPendingKillObjects 36000` vor dem Laden blieben sie erhalten.

**Ablauf zum Wiederholen:**

1. `Start-Session.ps1`, dann `servertravel /Game/Maps/DDDynamic_Map?listen` an den Host.
2. An den Host: `gc.TimeBetweenPurgingPendingKillObjects 36000`.
3. Für jeden Boss `!load` mit dem Pfad aus `DA_BossSpawnLookup`, etwa `/Game/DDSurvivors/Blueprints/Enemies/Bosses/BP_SpikeBoss.BP_SpikeBoss_C` und `.../BP_SpikeBossSpawnPoint.BP_SpikeBossSpawnPoint_C`. Der Endboss heißt `BP_HQ_Endboss`, sein Spawnpunkt `BP_HQBossSpawnPoint`.
4. Dumper-7 mit absolutem Pfad per `inject.py` in den Host laden. Der Dump dauerte rund drei Minuten, der Host lief danach weiter.

## Technische Basis

- **[Belegt]** Unreal Engine 5.8, Shipping-Build, monolithische Exe. Es gibt also keine Game-Module als einzelne DLLs.
- **[Belegt]** Keine PDB mitgeliefert. Sie steht zwar in `Manifest_DebugFiles_Win64.txt`, liegt aber nicht in der Installation.
- **[Belegt]** Paks sind **nicht verschlüsselt** (Pak-Footer und `.utoc` ohne Encryption-GUID, IoStore-Container komprimiert).
  Assets und Configs lassen sich also auslesen.
- **[Belegt]** In der Plugin-Liste steht kein Anti-Cheat.
- **[Belegt]** Plugins des Spiels: `OnlineSubsystemSteam`, `PixelSteam`, `PixelLeaderboards`, `PixelAchievements`,
  `PaperZD`, `FMODStudio`, `PoolManager`, `TwitchSDK`, `XInputDevice`, `Prismatiscape` und weitere.
- **[Belegt]** Steamworks-Laufzeit `Steamv164` (`steam_api64.dll`) ist vorhanden.
- **[Belegt]** Spielinhalte liegen unter anderem in `Content/DDSurvivors`, `Content/Map_Generation`, `Content/Characters`,
  `Content/Inventory`. Die Dateinamen enthalten keine Netzwerk-Assets.

## Netzwerk

### Technische Andockpunkte: neue statische Prüfung

Aufgabe `andockpunkte`, Build `26187885`, 02.11.2026:

- **[Belegt, statisch]** `VERSION.dll` ist regulärer Import mit
  `GetFileVersionInfoW`, `GetFileVersionInfoSizeW` und `VerQueryValueW`.
  `XINPUT1_4.dll` ist dagegen ein Delay-Import.
- **[Belegt, statisch]** Die drei Byte-Signaturen des
  [Audits](../../research/spikes/andockpunkte/audit.py) treffen in ausführbaren
  Sektionen jeweils genau die bereits bekannten RVAs für `ProcessEvent`,
  `SetClientTravel` und `SeamlessTravelToLevel`. Keine neue Semantik/ABI hergeleitet.
- **[Hypothese]** `version.dll` eignet sich als Mod-Loader im Spiel. Ein isoliertes
  Windows-Testprogramm lädt den Proxy und erhält gültige Daten über alle drei
  Exporte; das ist kein Test mit der Spiel-Exe. Fehlversuch und Grenzen stehen in
  der [Versuchsbeschreibung](../../research/spikes/andockpunkte/README.md).
- **[Belegt, nachgeholter Spieltest]** Vollständiger VERSION-Proxy mit 17 Exporten
  lädt in beiden Spielinstanzen; beide erreichen `DDDynamic_Map`. Die drei
  Signaturen treffen auch im geladenen Code eindeutig. Der temporäre
  Character-ProcessEvent-Hook leitet `K2_GetActorLocation` genau einmal weiter,
  erhält den Rückgabewert und wird danach zurückgebaut.
- **[Belegt, Testaufbau]** Die vorgefundene Installation lädt zusätzlich UE4SS und
  eine vorhandene Mod. Diese Dateien wurden nicht verändert. Ein genehmigter
  eigener VERSION-Hardlink wurde nur während des Tests benutzt und danach
  entfernt. Der Drei-Export-Proxy bestand nur isoliert, im Spiel nicht; siehe
  [End-to-End-Nachtrag](../../research/spikes/andockpunkte/README.md#nachtrag-vollstaendiger-exportproxy-und-end-to-end-test).

### Vorhandene Netzwerkbefunde

- **[Belegt]** Die Exe enthält `IpNetDriver`, `IrisCore` (`net.Iris.*`) und `OnlineSubsystemSteam` mit Lobby-Code.
- **[Belegt]** Die Strings `SteamNetDriver` und `SteamSocketsNetDriver` kommen in der Exe nicht vor. Vorhanden sind nur
  `SteamSocketsIP` und `SteamSocketsP2P`. Für Verbindungen über Steam ist also vermutlich ein eigener Tunnel nötig.
- **[Belegt]** Die Exe enthält viele `OnRep_*`-Namen für Spielwerte: `OnRep_Health`, `OnRep_Armor`, `OnRep_Exp`,
  `OnRep_Level`, `OnRep_CurrentFuel`, `OnRep_DayNum`. Das passt zu Attributen im Gameplay Ability System.
- **[Belegt]** 44 native RPCs in Spielklassen (von 3914 Funktionen im aktuellen SDK): 40 Server, 2 Client, 2 Multicast.
  - `CharacterEffectManager` (15): `AddSpec`, `ApplyItemToBackpack`, `RemoveEffectsFromItem` und weitere
  - `InventoryComponent` (11): `AddToBackpack`, `RemoveFromBackpack`, `AddToInventory`, `RepairItem` und weitere
  - `InventoryItemInstance` (5): `UpdateIsInBackpack`, `UpdateIsReward` und weitere
  - `DDCharacter` (5): `StartFiring`, `FinishFiring`, `Server_SpawnBullet`, `ProxyRotateTowards`, `ProxySetAutoFire`
  - `DDPlayerController` (2), `Hands` (2), `LootBase`, `DDAbilitySystemComponent`, `DDCharacterBase` (`Multi_OnDie`), `Weapon`
- **[Belegt]** Gegenüber dem Juli-Dump (47 RPCs) kam kein RPC hinzu. Entfernt wurden `Crate.Multi_PlayOpenCrate`,
  `LevelSystemComponent.Server_CheckExpRecipient` und `LootAttractor.Client_SetExpEmissionHandlerRadius`.
- **[Belegt]** Keine der neun Coop-Klassen hat einen RPC. Das Coop-System wurde also ohne Netzwerk gebaut.
- **[Belegt]** Rund 79 replizierte Properties, vor allem in `UDDCharacterAttributeSet` (29), `UDDEnemyAttributeSet` (15) und
  `UCommonAttributeSet` (10), dazu `UInventoryItemInstance`, `UInventoryComponent`, `UFuelMeter`, `UCharacterEffectManager`
  und `ADDMissionGameState` (`SecondsSinceMissionStart`, `DayNum`).
- **[Belegt]** Die Blueprint-Ebene ist fast ohne Netzwerkcode: In 925 geladenen Blueprint-Klassen gibt es nur 2 RPCs
  (`BP_Airdrop_Lootable.StartFallDown`, `BP_PowerUpCrate.ShowEffect`) und 2 replizierte Properties (`BP_EnvironmentObjectLootspot`).
- **[Belegt]** Gegner, Projektile, Spawner und Item-Effekte liegen als Blueprints vor, zum Beispiel `BP_Enemy`, `BP_StandardEnemy`,
  `BP_EnemySpawner`, `BP_Projectile` und viele `BP_Effect_*`. Die meisten erben `bReplicates` von ihrer nativen Basisklasse, siehe unten.
- **[Hypothese]** Der Netzwerkcode ist Altlast aus einer früheren Entwicklungsphase: Er wurde nicht ausgebaut, aber auch nicht
  weiterentwickelt, wie die fehlenden RPCs bei neuen Systemen und die entfernten RPCs zeigen. Kampf, Attribute und Inventar sind
  damit mögliche Grundlagen. Ob dieser Code noch läuft, ist offen.

### Konfiguration

Aus `DefaultEngine.ini`, `DefaultGame.ini` und `BaseEngine.ini` im Pak (Spielversion `1.0.0-main-1b2201ce`). Die Dateien im Pak sind mit
Oodle komprimiert.

- **[Belegt]** `DefaultPlatformService=Steam`. Der `GameNetDriver` ist der `IpNetDriver` aus der Engine, das Spiel überschreibt ihn nicht.
- **[Belegt]** `DefaultEngine.ini` setzt `net.MaxRPCPerNetUpdate=10`. Die Einstellung ist die einzige `net.*`-Zeile des Spiels. Sie wäre ohne
  Netzwerkspiel wirkungslos, stammt also vermutlich aus einer Phase mit aktivem Netzwerk.
- **[Belegt]** Start über `GameDefaultMap=/Game/Maps/MainMenu`, `GM_DDMissionMode`, `GI_DDMissionGameInstance` und `CoopGameViewportClient`.
  `bUseSplitscreen=False`, `bEnableDevCoopButtons=false`.
- **[Belegt]** Engine-Standardwerte: `NetServerMaxTickRate=30`, `MaxClientRate=100000`, `ConnectionTimeout=60`.
- **[Belegt]** Iris ist für den `GameNetDriver` erlaubt (`bCanUseIris=true`), `net.Iris.UseIrisReplication` steht aber in keiner dieser Dateien.
  Im Test lief die klassische Replikation mit `ActorChannel`, nicht Iris.

### Verbindungstest

Details stehen in [Spike A und B](../../research/spikes/a-connect/README.md).

- **[Belegt]** Native Verbindung funktioniert: Zwei Instanzen auf einem PC verbinden sich über den `IpNetDriver`, auch unter demselben Steam-Konto.
- **[Belegt]** `servertravel` nimmt den Client in eine andere Karte mit. Der normale Kartenwechsel über das Menü behält den Netzwerktreiber, lässt den Client aber zurück.
- **[Belegt]** Der Spawn eines Remote-Spielers stürzt beim Host ab, weil das Spiel einen `LocalPlayer` voraussetzt. Mit zwei kleinen Patches entstehen Controller, PlayerState und Character für beide Spieler.
- **[Belegt]** Beim Client fehlen Objekte, die das Spiel ungeprüft voraussetzt, etwa der `GameMode` in `AllPlayerFramingCamera`. Mit drei kleinen Patches läuft er stabil in `MetaBase` und `DDDynamic_Map`.
- **[Belegt]** Gegner replizieren in der Mission, beim Client als `SimulatedProxy`. Bewegung läuft in beide Richtungen.
- **[Belegt]** Bodenkacheln sind `Movable` und nicht repliziert. Auf ihnen sendet der Client Relativkoordinaten, die der Host nicht auflösen kann. Ohne Fix landet die Figur beim Host falsch.
- **[Belegt]** Selbst mit Weltkoordinaten bewegt der Host die Client-Figur kaum. Clientautoritative Position löst das, die Ursache ist offen.
- **[Belegt]** Client-Schüsse treffen beim Host, verursachen Schaden und töten Gegner. Gemessen über die Treffermeldung des Spiels, siehe [Treffer des Clients](#treffer-des-clients-treffer).
- **[Hypothese]** Die Replikation trägt, aber die Spiellogik rechnet weder beim Host noch beim Client mit Netzwerkspielern. Die Fehler sind bisher klein und lokal, ihre Gesamtzahl ist unbekannt.

#### Treffer des Clients (`treffer`)

Stand: Spike `Hits.cpp`, Läufe über das Spielmenü am 03.11.2026, Build `26187885`, `RunSeed=20795`, Tag 1 oben. Ohne `MapGen.cpp`, die Karte des Clients war also eine andere.

**Messweg:** Beim Host ruft das Spiel für jeden Treffer auf einen Gegner `UDDGameStatsSubsystem::OnEnemyHit(FDamageInformation)` auf, und zwar über `ProcessEvent`. Der Spike tauscht `ProcessEvent` in der VTable dieser Klasse und liest je Treffer:

- `Damage`, das getroffene Ziel (`DamagedActor`), den Auslöser (`InstigatedBy`) und den Verursacher (`DamageCauser`) aus `FDamageInformation`
- die Lebenspunkte des Ziels aus `CommonAttributeSet` (`ADDCharacterBase+0x700`, `Health` bei `+0xA0`). Die Meldung kommt nach dem Abzug, ein Wert von 0 ist also ein Kill.

- **[Belegt]** Auslöser ist der `PlayerState` des Schützen, Verursacher das Projektil (`BP_Projectile_C`). Der Spike ordnet den Treffer über die Figur des PlayerStates zu: Beim Host ist die Figur des Clients `AutonomousProxy`, die eigene nicht. Ein erster Versuch über die Besitzerkette des Auslösers fand keine Figur und zählte alles als „Sonstige“.
- **[Belegt]** Treffer des Clients ziehen beim Host Leben ab und töten. Ein `BP_StandardEnemy_C` hat 50 Leben, jeder Treffer nimmt 25, nach dem zweiten steht er bei 0.
- **[Belegt]** Die Zuordnung trennt beide Spieler. In Lauf 3 meldete sie einen Treffer des Hosts.
- **[Belegt]** In der Mission halten Tutorial-Hinweise das Spiel an, die Uhr bleibt etwa bei 00:08 stehen. Auf einen Hinweis folgt der nächste, das Sprinten löst einen weiteren aus. Der Spike-Befehl `!notutorial` an beide Instanzen schaltet sie ab (`UTutorialStateSubsystem::SetForceSkipTutorials`).

| Lauf | Tutorial | Treffer Client | Treffer Host | Kills des Clients |
|---|---|---|---|---|
| 1 | hielt das Spiel an | mindestens 5, noch als „Sonstige“ gezählt | – | – |
| 2 | hielt das Spiel an | 1 | 0 | 0 |
| 3 | hielt das Spiel an | 0 | 1 | – |
| 4 | erster Hinweis weg, der zweite hielt an | 4 | 0 | 2 |
| 5 | alle Hinweise weg, rund 2 Minuten | 50 (1.250 Schaden) | 0 | 25 |
| 6 | wie 5, danach Eingabe beim Host, Ausdauer-Hinweis hielt an | 30 (750 Schaden) | 0 | 15 |

Offen:

- Warum die Host-Figur in den Läufen 5 und 6 nicht traf, ist nicht untersucht. **[Vermutung]** Ohne Eingaben in ihrem Fenster schießt sie nicht, oder es waren keine Gegner in ihrer Reichweite.
- Nicht geprüft: XP und Loot für Kills des Clients, andere Waffen und Gegnertypen, Schadenszahlen beim Client (stehen unter den optionalen Optimierungen).

#### Kampf beim Client (`kampf`)

Stand 05.11.2026, Build `26187885`, ein PC, `Run-Route.ps1 -Start -NetProfile Internet -Days 1 -StayLast`
(gemessen 59 ms je Richtung, 2,0 bis 2,5 % Verlust), Mod mit Spike, Seed `20795`, Tag 1.

Lokal zuerst: Der Client simuliert keine Projektile und keinen Schaden. Der Host schaltet nur zwei native
Replikationen ein, siehe `ProjectilePatches.cpp`:

- **Größe:** `SetBulletSize` skaliert beim Host die Root-Komponente, `BulletSize` selbst ist kein Net-Feld.
  `RelativeScale3D` ist eins. Der Host setzt deshalb `bReplicates` der Root-Komponente, auf den Klassen-Defaultobjekten
  und als Rückfall an lebenden Actors. Ort und Drehung der Root lässt die Engine bei `bReplicateMovement` weg.
- **[Belegt]** Die Root-Komponente neuer Actors erbt `bReplicates` von der Vorlage im Defaultobjekt. `bReplicateMovement`
  am Actor erbt sie **nicht**: Alle 28 Projektil-Defaultobjekte hatten das Bit, die ersten zwei Projektile der Mission
  trotzdem nicht. Darum prüft der Host je Tick die neu ans `Level->Actors`-Array (`0xA0`) angehängten Actors.
  Danach meldete das Log nur noch „neu sofort“, der Sekunden-Abgleich fand nichts mehr.
- **[Belegt] Größe beim Client:** 40 s Abtastung je rund 30 ms. Fliegende Projektile hatten beim Host und beim Client
  dieselbe Skalierung `(0.75, 0.75, 1)`, versteckte im Pool beide `(1, 1, 1)`. Der Client ruft `SetBulletSize` nicht auf
  ([Blueprint-Probe](../../research/spikes/blueprint-logik/README.md#konkrete-befunde)), der Wechsel kommt also aus der
  Replikation. Vorher blieb der Client bei `(1, 1, 1)`.
- **[Belegt] Treffer:** Der Treffer-Zähler des Spikes (`OnEnemyHit` beim Host) zählte nach rund 4 Minuten 90 Treffer, Client 43
  (32 Kills), Host 47 (12 Kills), je 25 Schaden.
- **[Belegt] Schaden an Spielern:** `DD_DamagePlayerAtIndex 20 0` und `35 1` beim Host. Beide Seiten zeigen danach HP 80 und 65,
  in anderer Reihenfolge der `PlayerArray`. Der Desync-Melder meldete kurz „offen HP“ und nach rund 5 s wieder „OK“.
- **[Belegt] Gegnerangriffe, Mensch am Spiel:** Per Skript liefen die Figuren nicht nah genug heran, die Waffen töteten
  auch nach `!wave` alle Gegner vorher. Der Nutzer lief mit der Client-Figur in eine Gruppe: HP 65 → 5 → 0, danach mit der
  Host-Figur: 80 → 60. Host und Client zeigten jeweils dieselben Werte (Abtastung je 0,5 s), der Desync-Melder war nach
  3 bis 4 s wieder „OK“. Der Tod der Client-Figur bei lebender Host-Figur lief ohne Absturz, die Runde ging weiter.
- **Nicht geprüft:** Upgrades mit anderer Größe, andere Waffen als `BP_Projectile_C`, Treffer- und Todeseffekte
  (`opt-blut`, `vfx-sound`), echtes Internet zwischen zwei PCs (Gate G2).

#### Last (Spike D, `last`)

Stand: Spike `Load.cpp`, 03.11.2026, Build `26187885`, Host und Client auf einem PC über Loopback, Mission über das Spielmenü, `RunSeed=20795`, Tag 1 oben, mit `MapGen.cpp` und `Pcg.cpp`.

**Messweg:** `Load.cpp` tauscht die IAT-Einträge der Exe für `sendto` und `recvfrom` (WS2_32, Ordinal 20 und 17) und zählt die UDP-Nutzdaten und Pakete. Die Framerate kommt aus `KismetSystemLibrary.GetFrameCount`. Jede Sekunde schreibt der Spike eine Zeile `Last:` ins Log. Gegner sind alle `EnemyBase`-Objekte laut `objects.py`, also auch gepoolte.

| Phase | Gegner Host / Client | Host sendet | Host empfängt | Pakete je Richtung | Framerate Host / Client |
|---|---|---|---|---|---|
| A: `MetaBase`, 30 s | – | 3,0 KB/s | 5,2 KB/s | 58–59/s | 60 / 60 |
| B: Mission, 40 s | 20 / 19 | 7,2 KB/s (max 9,4) | 1,1 KB/s | 59/s | 60 / 60 |
| C: Nacht, Bedrohung 10, 60 s | 82–89 / 81–87 | **46,5 KB/s** (max 47,3) | 1,1 KB/s | 59/s | 60 / 60 (min 60) |

Phase C entstand mit `!cheats`, dann `DD_ToggleInvincible`, `DD_ToggleFreezeTime 1`, `DD_SetThreatLevel 10` und `DD_SetTimeSinceMissionStart 300`. Im Bild drängt sich eine Horde um den Bus.

- **[Belegt]** Mit rund 85 Gegnern sendet der Host knapp 47 KB/s, also etwa 370 kbit/s, an einen Client. Der Client sendet in der Mission konstant 1,1 KB/s.
- **[Belegt]** Die ausgehandelte Rate liegt auf beiden Seiten bei 100.000 B/s (`CurrentNetSpeed`, `MaxClientRate`, `MaxInternetClientRate`). Die Last nutzt davon knapp die Hälfte. Der Listen-Server sendet einmal je Frame, `bClampListenServerTickRate` ist aus, daher rund 59 Pakete je Sekunde bei 60 fps.
- **[Belegt]** Die Framerate blieb in allen Phasen bei 60 auf beiden Seiten. **[Vermutung]** Das ist die Grenze der Bildrate, die Messung sagt also nur, dass beide Instanzen zusammen auf diesem PC nicht unter 60 fallen.
- **[Vermutung]** Je zusätzlichem Gegner kommen rund 0,6 KB/s hinzu ((46,5 − 7,2) KB/s für etwa 65 Gegner mehr). Dann wäre die Grenze von 100.000 B/s bei etwa 150 Gegnern erreicht. Ob es im späten Spiel so viele gleichzeitig gibt, ist nicht gemessen.
- **Folgerung für Gate G1:** Für einen Client ist die Last tragbar, auch mit gewöhnlichem Upload. Sie spricht nicht gegen Weg A.

Fehlversuche:

- Die ersten Läufe hielten Tutorial-Hinweise an, Phase C maß dann einen stehenden Zustand. Danach `!notutorial`.
- `DD_SetTimeSinceMissionStart 480` beendete den Tag. Weitergeklickte Hinweise führten ins Lager, gemessen wurde dort mit 0,7 KB/s.
- Ein Client stürzte beim Laden der Mission in `TickPcg` ab (`spike.dll`+`0x18868`, `TickPcg`+`0xF8`). Die Schleife las den Besitzer `+0xA8` vor der Klassenprüfung an jedem Objekt. Behoben in `Pcg.cpp`, danach zwei Läufe ohne Absturz.

Offen:

- Nur ein PC über Loopback: keine Latenz, kein Paketverlust, die CPU teilen sich beide Instanzen. Eine Messung über das Internet fehlt.
- Ohne Bildratengrenze und mit einem langsameren PC ist die Framerate nicht gemessen. Spätere Tage und Bosse sind nicht gemessen.

### Replikation zur Laufzeit

Direkt aus dem Speicher einer laufenden Solo-Mission gelesen, an den Default-Objekten und den lebenden Instanzen. Die Mission lief mit nur
20 Gegnern, die Zahlen zeigen also keine Volllast.

- **[Belegt]** 274 von 843 Actor-Klassen replizieren, davon 218 von 482 Blueprint-Klassen. Von 892 lebenden Actors replizieren 476.
  Bei keiner lebenden Instanz weicht der Wert vom Default-Objekt ab.

| Repliziert | Repliziert nicht |
|---|---|
| `DDCharacter`, `EnemyBase`, `BP_StandardEnemy` (mit `bReplicateMovement`) | `EnemySpawner`, `SeekingAIController` |
| `Projectile` und alle Unterklassen | Die meisten Impact-Actors, `AreaEffectActor`, Gameplay-Cue-Actors |
| `Weapon`, `MeleeWeapon`, `Hands`, `DroneBase` | `OrbitingItemActor`, `VampireBatActor` |
| `LootBase`, `ItemLoot`, `FuelLoot`, `ScrapLoot`, `PowerUpLoot` | `Crate`, `Bus`, `RewardChest`, native `LootSpot` (aber 6 von 8 Blueprints) |
| `DDMissionGameState`, `DDPlayerState`, `DDPlayerController` | `DDMissionGameMode` (normal, läuft nur auf dem Server) |
| Alle 95 `ChaosDestructibleActor`-Blueprints (`DormantInitial`), 30 zerstörbare `StaticMeshActor` | `MapGenerator`, `MapTile`, `MapTileParcel` |

- **[Belegt]** Bewegung ist mit `NetUpdateFrequency=100` eingestellt. Bei voller Gegnerzahl ist das zu hoch und muss vermutlich gesenkt werden.
- **[Belegt]** Replizierende Komponenten: `DDAbilitySystemComponent`, `InventoryComponent`, `CharacterEffectManager`, `ThreatLevel`,
  `NightModeComponent`, `LootingTracker`. Bei `FuelMeter` sind die Objekte gemischt.
- **[Belegt]** Nicht replizierend: `LevelSystemComponent`, `ScrapWalletComponent`, `RerollCurrency`, `MetaCurrencyWallet`,
  `RareMetaCurrencyWallet`, `CoopInventoryCoordinatorComponent`. XP-Stand, Währungen und Reward-Ablauf kommen also nicht von selbst beim Client an.
- **[Hypothese]** Der Kern des Spiels ist für Replikation eingestellt: Spieler, Gegner, Projektile, Waffen und Loot. Das spricht deutlich stärker
  für Weg A als die RPC-Zahlen allein. Eigener Sync-Code wäre vor allem für die Komponenten oben und für Effekte auf Blueprint-Ebene nötig.
- **[Hypothese]** Karte und zerstörbare Objekte können sich beißen: Der `MapGenerator` repliziert nicht, die von ihm erzeugten Objekte teils schon.
  Läuft er auf beiden Seiten, könnten replizierte Objekte beim Client doppelt vorhanden sein.

### Lebensleisten beim Client (`hp-leisten`)

Stand: Spieltest am 04.11.2026, Build `26187885`, ein PC über Loopback, Route über das Spielmenü mit Seed `20795`. Schaden über `!cheats` und `DD_DamagePlayerAtIndex` beim Host.

- **[Belegt]** Die HP selbst replizieren richtig, beide Seiten hatten gleiche Werte. Die große HUD-Leiste unten zeigte beim Client seinen eigenen Wert richtig.
- **[Belegt]** Die kleinen Leisten über den Figuren (`WP_World_Player_HealthBar_C`) blieben beim Client auf ihrem Startwert stehen: die eigene auf 0 % (sie entstand vor der Replikation), die des Host-Spielers auf 100 %. Bei 70 und dann 50 HP zeigte der Host 70 % und 50 %, der Client weiter 100 %.
- **[Belegt]** Die Leisten melden sich über `ListenToHealthChange` an `UCommonAttributeSet::OnHealthChanged` (`+0xC0`) an, beim Client genauso wie beim Host (je ein Eintrag `WP_HealthBar_AutoGenFunc`). Das Spiel löst dieses Ereignis aber nur beim Host aus. Beim Client läuft für einen neuen Wert nur `OnRep_Health` (`0x57DC840`), das ist das Standard-Makro von GAS: `GetOwningAbilitySystemComponent`, dann `SetBaseAttributeValueFromReplication` an `ASC+0x8D8`, kein eigener Broadcast. Gleich gebaut ist `OnRep_MaxHealth` (`0x57DCEA0`) für `OnMaxHealthChanged` (`+0x40`).
- **Fix im Spike (`HealthBars.cpp`):** Beide OnRep-Funktionen sind umschlossen. Nach dem Original ruft der Spike jeden Empfänger des passenden Delegates mit dem neuen `CurrentValue` über `ProcessEvent` auf: schwacher Zeiger über das Objekt-Array mit Prüfung der Seriennummer, Funktion über ihren `FName` in der Klassenkette. Beim Host laufen die OnRep-Funktionen nicht, der Patch wirkt also nur beim Client.
- **[Belegt]** Mit dem Fix starteten beide Leisten beim Client bei 100 %. Nach Schaden zeigten Host und Client dieselben Werte: 40 % und 70 %, dann 50 %, nach dem Wechsel auf Tag 2 75 %. Kein Absturz.
- Nicht geprüft: Rüstung und die Überheilung. Nachtrag 18.11.2026: `OnArmorChanged` und `OnMaxArmorChanged` liegen im selben `UCommonAttributeSet`, siehe [Rüstung beim Client](#rüstung-beim-client-opt-astronaut-ruestung). Ob weitere Empfänger dieser Delegates beim Client jetzt zusätzlich laufen sollten, ist nicht geprüft, gefunden war nur die Leiste. Internet nicht geprüft.

### Ausdauerbalken beim Client (`opt-ausdauerbalken`)

Stand 10.11.2026, Build `26495302`, zwei Instanzen auf einem PC, Mod mit Spike.

- **[Belegt, Disassembly]** Gleiche Ursache wie bei den [Lebensleisten](#lebensleisten-beim-client-hp-leisten): `UDDCharacterAttributeSet` (`Stamina` `+0x50`, `OnStaminaChanged` `+0x60`, `MaxStamina` `+0x30`, `OnMaxStaminaChanged` `+0x40`) repliziert die Werte, das Spiel löst die Delegates aber nur beim Host aus. `OnRep_Stamina` (`0x57DDE40`) und `OnRep_MaxStamina` (`0x57DD080`) fanden sich über die Exec-Thunks der `FNameNativePtrPair`-Tabelle; die Kontrolle mit `OnRep_Health` ergab die bekannte `0x57DC810`. `OnRep_Stamina` liest im Rumpf `+0x50`, `OnRep_MaxStamina` `+0x30`.
- **Umsetzung:** `HealthBarPatches.cpp` umschließt beide OnRep-Funktionen wie die der Lebensleisten und ruft danach die angemeldeten Empfänger auf. Keine neue Nachricht, keine zweite Replikation.
- **[Belegt, Live-Test]** Der Host weicht aus, der Client sieht seinen Ausdauerbalken wie der Host selbst (vom Nutzer im Bild bestätigt).

### Rüstung beim Client (`opt-astronaut-ruestung`)

Stand 19.11.2026: **Erledigt.** Die Leiste über der Figur folgt beim Client dem replizierten Wert (18.11.), und die **eigene**
Rüstung des Clients wird nach dem Missionswechsel wie beim Host zurückgesetzt (19.11.), beide auf beiden Builds gemessen. Ein PC, zwei Instanzen, Mod mit Spike über die Lobby, ohne echte Eingaben (`Start-Session.ps1 -Build -Mod
-Tunnel Lobby -Map /Game/Maps/DDDynamic_Map`, ab dem zweiten Lauf mit `-Godmode` und `DDCOOP_TEST_MAP_PROFILE` auf `MGP_Forest`, auf
`26669225` mit `-PartialPatches`). Befund aus dem [Live-Test 17.11.](#live-test-auf-zwei-pcs-am-17112026-livetest-1711).

- **[Belegt, Disassembly und Reflection-Daten]** Die Rüstung liegt im selben `UCommonAttributeSet` wie das Leben (`MaxArmor` `+0x190`,
  `OnMaxArmorChanged` `+0x1A0`, `Armor` `+0x1B0`, `OnArmorChanged` `+0x1C0`, `ArmorCap` `+0x1D0`), nicht im abgeleiteten Charakter-Set.
  `OnRep_Armor` und `OnRep_MaxArmor` sind wie `OnRep_Health` gebaut: nur `SetBaseAttributeValueFromReplication`, kein Broadcast.
  Adressen beider Builds in [OFFSETS.md](../OFFSETS.md#rüstung-opt-astronaut-ruestung).
- **[Belegt, Live-Speicher]** Einziger Empfänger von `OnArmorChanged` und `OnMaxArmorChanged` ist auf beiden Seiten die Leiste über der
  Figur (`WP_World_Player_HealthBar_C`, `CREATEDELEGATE_PROXYFUNCTION`). Kein Spielablauf hört zu. Die große HUD-Leiste unten hat einen
  anderen Weg; **[Vermutung]** einen Hörer am ASC (zweiter Satz Delegates `+0x40` bis `+0x90` in einer anderen Klasse).
- **Woher die Rüstung kommt:** Der Astronaut bringt das Figuren-Item `ItemData_SpaceSuite_Character` mit (`GE_IncreaseMaxArmor`, je Anzug
  `MaxArmor` +3, `FD_SpaceSuit_Armor`). Ein Treffer kostet einen Rüstungspunkt. Während der Mission lädt nichts nach; zum Missionsbeginn
  füllt das Spiel die Rüstung beim Host wieder auf das Maximum. `DD_SetCharacterDefinition` mitten in der Mission gibt den Anzug nicht,
  der kam erst beim nächsten Start aus dem Spielstand oder per `!give`/`!equip`. `ArmorCap` ist 15.
- **Umsetzung:** `HealthBarPatches.cpp` umschließt `OnRep_Armor` und `OnRep_MaxArmor` wie die Lebensleisten und ruft danach die
  angemeldeten Empfänger auf, als eigener Patch-Eintrag „Rüstungsleisten beim Client“ (eine fehlende Signatur schaltet Leben und
  Ausdauer nicht mit ab). Keine neue Nachricht, keine Protokolländerung, der Host bleibt einzige Autorität. Log einmal je Start:
  `Rüstung: erstes OnRep_Armor beim Client, Wert …, … Empfänger: …`.
- **[Belegt, `26495302`]** `DD_SetAttribute` und `DD_DamagePlayerAtIndex` beim Host: Werte beider Seiten gleich (15 → 14); die Leiste über
  der Figur zeigt beim Client dieselben 14 hellen und 1 dunkles Feld wie beim Host. Astronaut aus dem Spielstand mit nativem Anzug:
  Start 3/3, Treffer 2/3, nach `servertravel` 3/3 auf beiden Seiten, HUD des Clients 2 von 3, danach 3 von 3.
- **[Belegt, `26669225`]** 108 Signaturen geprüft, alle Listen gesetzt, Log `Rüstung: erstes OnRep_Armor beim Client, Wert 3, 1 Empfänger`.
  Start 3/3 und Treffer 2/3 auf beiden Seiten gleich, Leiste über der Figur und HUD des Clients wie beim Host.
- **[Belegt] Rücksetzen beim Missionswechsel, Befund vor dem Fix.** Ablauf: Astronaut aus dem Spielstand, ein Treffer (2/3),
  `servertravel` beim Host. Der Host führt die Client-Figur danach mit 3/3. Beim Client stand das **eigene** Set auf Basis 3, Aktuell 0,
  Maximum 3; HUD und Leiste über der Figur zeigten 0 von 3. Die entfernte Host-Figur stimmte beim Client. Am 19.11. auf `26669225` in 4 von 4
  Reisen aus zwei Sitzungen nachgestellt, auch ohne Treffer davor. Ein späterer Treffer glich den Wert einmal an (`26495302`), weil das OnRep dann den
  replizierten Aktuellwert mitbringt.
- **[Belegt, Live-Speicher] Keine doppelten Effekte.** Die aktiven Effekte des Client-ASC als Array-Elemente gelesen (`ASC+0x8D8`,
  `GameplayEffects_Internal` `+0x130`, Element `0x328` Byte aus der Reflection): vor und nach der Reise auf beiden Seiten dieselben fünf
  (`GE_StaminaRefill`, `GE_Player_ArmorSpeedReductionEffect`, `GE_Occupy_Hands`, `GE_IncreaseMaxArmor` mit `MaxArmor` +3,
  `GE_SpaceSuiteCritChance`), keiner mit Modifikator auf `Armor`, alle ohne Vorhersage-Schlüssel. Die frühere Zählung „doppelt“ zählte
  Zeiger im Speicherblock, nicht Elemente. Mod-Code legt beim Client keine Item-Effekte an (`RefreshItemEffects` ruft die Mod nur in `ApplyClientEdit`, dem Host-Pfad
  für Inventar-Edits des Clients).
- **[Belegt, Diagnose im Hook] OnRep ist nicht schuld.** `OnRep_MaxArmor` und `OnRep_Armor` laufen beim Client direkt nach der Reise mit
  Rüstung 3/3 vorher und nachher, `MaxArmor` Basis 0, Aktuell 3. Der Wert fällt erst danach auf 0, ohne weiteres OnRep.
- **[Belegt, Disassembly beider Builds] Ursache.** `UCommonAttributeSet::PostAttributeChange` (vtable-Platz 88): Sinkt `MaxArmor`
  (ebenso `MaxHealth`) unter den aktuellen Wert, setzt es den aktuellen Wert über `FGameplayAttribute::SetNumericValueChecked` auf das neue
  Maximum, nur den Aktuellwert und ohne Autoritätsprüfung (nur ein Gameplay-Tag am ASC wird abgefragt). Beim Client rechnet GAS
  `MaxArmor` nach der Reise einmal kurz ohne den Anzug-Effekt aus (Basis 0), dann wieder mit. Die Klemmung setzte dabei die eigene
  Rüstung lokal auf 0, und da `Armor` keinen Modifikator hat, rechnet nichts sie wieder hoch; das Host-Ergebnis 3 änderte sich nicht mehr
  und kam darum nicht erneut an. Belegt durch die Logzeile des Fixes: `Rüstung: lokale Klemmung beim Client ausgelassen (Rüstung 3, neues
  Maximum 0)`, auf beiden Builds je einmal nach der ersten Reise. **[Vermutung]** Warum `MaxArmor` kurz auf die Basis fällt (Reihenfolge der
  Effekt-Replikation beim neuen PlayerState), ist nicht im Engine-Code nachvollzogen. Der Fehlversuch vom 18.11. (erneutes `OnRep_Armor` je Sekunde, nicht im Code geblieben) passt
  dazu: ohne Aggregator für `Armor` ändert ein OnRep mit unveränderter Basis den Aktuellwert nicht.
- **Umsetzung** (`HealthBarPatches.cpp`, eigener Patch-Eintrag „Rüstung beim Client nicht lokal klemmen“): Der CALL auf
  `SetNumericValueChecked` in `PostAttributeChange` bekommt ein neues Ziel. Beim Netz-Client und für das Attribut `Armor` (Vergleich mit
  dem Zeiger aus `GetArmorAttribute`) entfällt der Aufruf, sonst läuft das Original; Host, Einzelspiel und `MaxHealth` bleiben unverändert.
  Die Mod schreibt kein Attribut. Lokal bleibt alles andere (OnRep, Effekte, Anzeige); geteilt wird nichts Neues, der Host entscheidet
  weiter allein, auch über eine echte Senkung des Maximums, deren geklemmtes Ergebnis er repliziert. Keine Nachricht, keine
  Protokolländerung. Adressen in [OFFSETS.md](../OFFSETS.md#rüstung-opt-astronaut-ruestung), Zuordnung `26669225` in `RvaMap26669225.inc`
  und `AddressMapTests`.
- **[Belegt, Test 19.11.2026]** Ein PC, zwei Instanzen über die Lobby, `-Godmode`, `MGP_Forest`, je Build eine Sitzung mit drei Reisen.
  Vor jeder Reise beim Host `!cheats`, `!god off`, `DD_DamagePlayerAtIndex 5 1`, `!god on`: beide Seiten 2/2. Nach jeder Reise beide
  Seiten 3/3 (Basis und Aktuell), `MaxArmor` 3, je fünf Effekte; Client-HUD drei Rüstungsfelder wie beim Host, Leiste über der Figur
  beim Client im vergrößerten Ausschnitt mit drei vollen Rüstungsfeldern (beide Builds), Leben 100 auf beiden Seiten. `26669225` mit `-PartialPatches` (alle 113 Signaturen geprüft), `26495302` regulär. Keine
  Absturzberichte. Hinweis zum Test: Nach einer Reise braucht der Host erneut `!cheats`, sonst trifft `DD_DamagePlayerAtIndex` nicht.
- **Nebenbefunde (nicht behoben):** `servertravel` aus einer Karte mit `BP_HQ_Endboss_C` ließ den Client wie in `boss-karte-absturz`
  abstürzen (Lesen `0xD8`, `BossBarAdapter` legt beim Kartenwechsel ein Objective an). Ein viertes `servertravel` hintereinander ließ
  den Client einmal ohne DDCoop-Rahmen abstürzen (Lesen `0x50`, `+5a12141`).
- **Nicht geprüft:** ein Lauf ohne den Hook als Gegenprobe der Leiste über der Figur (der fehlende Broadcast ist aus der Disassembly und
  dem gleichen Fall bei den Lebensleisten abgeleitet), zwei PCs, der echte Run-Start mit Wahl in der MetaBase, der Tageswechsel über
  das Lager statt `servertravel`, ein echtes Ablegen des Anzugs mitten in der Mission (Senkung des Maximums durch den Host) und dieselbe
  Klemmung für `MaxHealth` beim Client (bleibt nativ, kein Fehler beobachtet).

### Busbalken beim Client (`opt-busbalken`)

Stand 10.11.2026, Build `26495302`, zwei Instanzen auf einem PC, Mod mit Spike, Tank beim Host per Speicherschreiben auf 120 von 120, Busflucht vom Nutzer.

- **[Belegt, SDK]** Der Balken ist `WP_Bus_Countdown_Display_C` (`BusProgressBar`, `Progress` `+0x348`, `UpdateBusProgress(double)`) im `CountDownWidget` (`+0x3B8`) des Kindaktors `BP_SpawnAndLeaveBus_C`. Die Abfahrt treibt das Blueprint über `OnStartBusTimerTick` und `UpdateBusProgressDisplay` (`ElapsedTime` `+0x428`, `RequiredTime` `+0x420`, `UpdateInterval` `+0x490`). Die Aktor-Felder sind nicht repliziert.
- **[Belegt, Live-Messung]** Beim Host stieg der Fortschritt auf 1,0 (`ElapsedTime` 3,05 s von `RequiredTime` 3,0 s, `tankFull` 1). Beim Client blieben Fortschritt, `ElapsedTime` und `tankFull` die ganze Abfahrt über auf 0, obwohl `PlayersInBusRange` (`+0x2D8`) auf beiden Seiten 2 zeigte und der Tank repliziert war.
- **[Belegt, früherer Befund]** Beim Client liefert `CanBusTakeOff` immer nein (`CanBusTakeOffHook`, [Busabfahrt nur beim Host](#busabfahrt-nur-beim-host-bus-ende)), weil ihm der GameMode fehlt. Ein lokaler Start über das native Blueprint ist darum kein Weg.
- **[Belegt, Live-Messung mit 20 Hz]** Beim Host schaltet das Blueprint die Sichtbarkeit des `CountDownWidget` (Komponentenflag `0x43` auf `0x63`) mit dem Start der Abfahrt ein und lässt `ElapsedTime` in 0,05-s-Schritten bis 3,05 s laufen; der Fortschritt des Widgets folgt geglättet, in rund 2,6 s von 0 auf 0,96.
- **Umsetzung** (`BusBarPatches.cpp`, `TickBusBar`, Regeln `BusBarActive` und `BusBarElapsed` in `PatchPolicy.h`, mit Tests): Beim Client gilt die Abfahrt als gestartet, wenn der Tank des Missions-GameStates voll ist (`FuelMeter`, `CurrentFuel` ≥ `MaxRequiredFuel`, repliziert) und `PlayersInBusRange` alle Figuren der `PlayerArray` enthält. Dann macht die Mod das `CountDownWidget` mit der nativen `SceneComponent.SetVisibility` sichtbar und setzt den Fortschritt mit `WP_Bus_Countdown_Display_C.UpdateBusProgress` aus der lokal gezählten Zeit (`RequiredTime` `+0x420`). Entfällt eine Bedingung vor dem Ende, blendet sie den Balken aus und setzt ihn zurück. Abfahrt und Rundenende entscheidet weiter der Host. Keine neue Nachricht, keine Änderung an `CanBusTakeOffHook`.
- **[Belegt, Live-Test 10.11.2026]** Tank beim Host auf 120 von 120 gesetzt, beide Figuren am Bus: Der Client-Balken lief im Gleichschritt mit dem des Host (0 bis 0,96 in rund 2,6 s), die Komponente wurde sichtbar, Mod-Log „Busbalken: Abfahrt beim Client abgeleitet (Tank voll, 2 von 2 Figuren im Bereich)“. Der Nutzer sah den Balken im Client-Fenster laufen.
- **Nicht geprüft:** Verlassen des Busbereichs mitten in der Abfahrt (ob der Host den Balken ebenfalls zurücksetzt), zwei PCs. Die Suche nach dem Bus-Objekt hielt den Frame zweimal 13 bis 14 ms auf (`Takt: Busbalken …`), sie läuft höchstens einmal je Sekunde, bis der Bus gefunden ist.
- **Hinweis zum Test:** Der Client stürzte in einem früheren Lauf nach rund 12 Minuten am bekannten Sensenmann-Fehler (`0x15C0407`, siehe [Wiederbelebung](#tod-des-clients-tod-client)); Läufe kurz halten.

### Lootbalken beim Client (`opt-lootbalken`)

Stand 11.11.2026, Build `26495302`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Client von Skript gesteuert, Speicher beider Seiten nur gelesen.

- **[Belegt, SDK]** `BP_EnvironmentObjectLootspot_C` repliziert `Progress` (`+0x3C0`, double) und `IsLooting` (`+0x3C8`, RepNotify). Der Balken ist `Widget` (`+0x3A8`, `WBP_LootWidget_C`), dessen `UAbstractProgressWidget.Progress` (`+0x328`) die Blueprint-Funktion `Update Progress Indicator(double)` über `SetProgress` setzt. Der Name enthält Leerzeichen.
- **[Belegt, Bytecode]** `OnRep_IsLooting` startet und stoppt nur den Sound (`FMODAudioComponent.Play`, `Stop`), für `Progress` gibt es keinen RepNotify.
- **[Belegt, Live-Messung vor der Änderung]** Client und Host zeigen `Progress` im Gleichschritt (0 bis 0,99 in rund 1 s, Abstand etwa 30 ms). Beim Host folgt das Widget, beim Client blieb es auf 0. Die frühere Vermutung, dem Client fehle die Lootdauer, trifft nicht zu: Es fehlt nur der Aufruf ins Widget.
- **Vermutung:** Dass nur ein Autoritätspfad das Widget treibt, ist nicht einzeln belegt, das Ubergraph enthält `HasAuthority`, die Sprünge wurden nicht nachvollzogen.
- **[Belegt, Live-Messung]** Ende beim Host: `IsLooting` 0, `Progress` 1,0. Beim Client bleibt der letzte Stand stehen (`IsLooting` 1, `Progress` 0,96 bis 0,99), die letzte Änderung kommt nicht mehr an. Die Stelle bleibt bis zu rund 20 s bestehen, dann wird das Objekt freigegeben und der Speicher neu benutzt. Ein Versuch, nach Stillstand kurz vor dem Ende 1,0 zu setzen, änderte das Widget nicht und wurde wieder entfernt; 0,99 und 1,0 sind im Bild nicht zu unterscheiden.
- **[Belegt, Live-Messung]** Abbruch durch Verlassen des Bereichs: `IsLooting` 0, `Progress` bleibt auf beiden Seiten stehen (gemessen 0,45, 0,75, 0,73, 0,84), kein Zurücksetzen. Beim Wiederkommen läuft der Balken ab diesem Wert weiter (0,73 bis 1,0 gemessen). Der Client zeigt dasselbe.
- **Umsetzung** (`LootBarPatches.cpp`, `TickLootBar`, Regeln `LootBarValidProgress`, `LootBarNeedsUpdate`, `LootBarDone` in `PatchPolicy.h`, mit Tests): Ein Beobachter am vorhandenen ProcessEvent-Hook merkt sich beim Client jede Stelle, deren `OnRep_IsLooting` läuft. Je Takt gibt der Client den replizierten `Progress` an das native `Update Progress Indicator`, nur bei einer Änderung über 0,001. Kein Timer, keine Nachricht, kein neuer Hook, also keine `ModVersion`-Erhöhung.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Anzeige. Geteilt wird nichts Neues, `Progress` und `IsLooting` replizieren schon nativ. Es entscheidet weiter der Host, der Client ruft nur die Anzeige auf, die keine Spielwerte schreibt. Wiederverwendet wird der bestehende Beobachter-Pfad, ersetzt wird nichts. Ablehnung gibt es nicht; bei Verlust ist der nächste replizierte Wert maßgeblich, nach Join oder Reconnect meldet die Engine das abweichende `IsLooting` erneut (Vermutung, nicht getestet).
- **Stabilität:** Jede gemerkte Stelle wird vor jedem Zugriff über ihren Platz im Objekt-Array geprüft (`Objects::At(Index) == Objekt`, dazu Klasse und Flags), freigegebener Speicher wird also nie als Lootstelle benutzt. Beim Weltwechsel vergisst die Mod Stellen und UFunctions. Die Liste ist auf 16 Einträge begrenzt, bei Überlauf weicht die am längsten unveränderte Stelle, denn fertige Stellen melden beim Client kein Ende.
- **[Belegt, Live-Test 11.11.2026]** Vollständig durchsucht auf dem endgültigen Stand: eine Tonne (Stelle 80 Einheiten neben `BP_Lootable_TrashcanBig01_C`) am ersten Tag, Fahrzeug-Lootstellen an beiden Tagen. Das Client-Widget folgte dem Host mit etwa 20 ms Abstand (0,91 bei Host 0,96). Kartenwechsel durch das Tagesende und erneutes Durchsuchen am nächsten Tag bestanden. Keine Absturzberichte, Inventare „vollständig, gleich“.
- **[Belegt, Bild]** Der sichtbare Balken ist die Füllung des Sack-Symbols über der Stelle. Während des Durchsuchens zeigen Client und Host dieselbe Teilfüllung, nach dem Ende ist das Symbol auf beiden Seiten weg. `UProgressBar.Percent` ist kein Maß dafür, er stand auf beiden Seiten durchgehend auf 0,5.
- **[Belegt, Live-Messung] Abbruch:** Ein gezielter Skript-Abbruch gelang auf dem endgültigen Stand nicht, weil das Durchsuchen nur rund 1 s dauert und die Tasteneingabe zu spät kommt. Belegt sind Abbrüche durch Weiterlaufen: Stellen blieben bei 0,73 und 0,84 stehen, Client-Widget gleich Host-Widget, eine lief von 0,73 bis 1,0 weiter.
- **[Belegt] Keine lokale Vergabe:** `Update Progress Indicator` ruft nur `GetUserWidgetObject` und `SetProgress` auf (Bytecode), die Inventare beider Seiten blieben gleich. Das Loot erzeugt weiter nur der Host.
- **Takt:** Die Suche der beiden UFunctions hielt den Frame je Mission einmal etwa 10 ms auf (`Takt: Lootbalken …`).
- **Nicht geprüft:** zwei PCs, Reconnect mitten im Durchsuchen. Eine Stelle mit eigener Kistenoptik ließ sich in den Testkarten nicht zuordnen. `BP_ChestLootSpot_C` (`Progress` nicht repliziert, kein Widget) und `BP_PowerUpCrate_C` rufen weder Widget noch Fortschrittsfunktionen auf, dort gibt es also keinen solchen Balken. Säcke wurden nicht einzeln gemessen. **Vermutung:** Sie laufen über dieselbe Klasse wie die getesteten Stellen.

### Schrott beim Aufsammeln (`opt-schrott-anzeige`)

Stand 11.11.2026, Build `26495302`. Ursache statisch aus der Exe (Disassembly, nur gelesen), Test mit zwei Instanzen auf einem PC über
die Lobby, Mod mit Spike, `-Godmode`, Seed `20795`, Client-Figur per Skript bewegt.

- **[Belegt, Disassembly]** `AScrapLoot::Loot_Implementation` (`0x59AF660`, bekommt wie `AItemLoot::Loot` das
  `ILootableInterface`-Teilobjekt bei Actor `+0x2A8`) liest `ScrapAmount` (`+0x2D0`), holt das Schrottkonto über den Owner des
  `LootAttractor` und bucht mit dem nativen `AddAmount` (`0x586B2B0`), danach springt sie in `ALootBase::Loot_Implementation`
  (`0x59AF3F0`, Klang-RPC und Delegate). Beide prüfen keine Rolle. Unter den 16 Aufrufern von `AddAmount` ist sie der einzige mit
  vtable-Eintrag.
- **[Belegt]** `ScrapLoot` repliziert, `ScrapWalletComponent` nicht. Der lokale Attraktor des Clients rief `Loot` auf den replizierten
  Haufen auf und buchte selbst. Im Test kam derselbe Haufen beim Client dreimal im selben Frame an (drei Aufrufe um 13:21:56.784, der
  Host buchte danach genau 1). **Vermutung:** Der Haufen bleibt beim Client, bis das Zerstören des Hosts ankommt, darum die
  Überzählung bis 185 statt 9 im Live-Test 10.11.
- **Umsetzung** (`InventoryPatches.cpp::ScrapLootHook`, Regel `ScrapLootMayCredit` in `PatchPolicy.h`, mit Test): Beim Client läuft
  statt des Originals nur die Basis `ALootBase::Loot_Implementation`, Klang und Delegates bleiben lokal. Host und Einzelspieler
  unverändert. Kein neuer Netzweg, keine `ModVersion`-Erhöhung.
- **Antworten zum neuen Pfad:** Lokal bleiben Anziehen, Aufsammeln, Klang und die Anzeige (nativ über `OnCurrencyChanged`). Geteilt wird
  wie bisher nur der Kontostand des Hosts über `0x309`, weil das Konto nicht repliziert. Es bucht nur der Host, also keine doppelte
  Buchung und keine Vorhersage, die zurückgenommen werden müsste. Wiederverwendet: `0x309`/`ApplyScrap`, Hook-Muster von `ItemLootHook`.
  Ablehnung gibt es nicht; nach Verlust, Join oder Kartenwechsel sendet der Host bei Änderung und spätestens alle 5 s erneut.
- **[Belegt, Live-Test 11.11.2026]** Tag 1 und nach dem Kartenwechsel Tag 2: Host-Stand 0, 1, 2, 4, 5, 6, 7; jede Übernahme beim Client
  lautet „Stand des Hosts übernommen, X statt Y“ mit Y = vorigem Host-Stand. Der Client-Stand änderte sich also nie von selbst, 6
  Übernahmen statt 764 Korrekturen. Inventare „vollständig, gleich“, keine Absturzberichte, Lagerbestätigung zwischen den Tagen lief.
- **[Belegt] Verzögerung:** Zwischen dem lokalen Aufsammeln beim Client (13:21:56.784) und der Übernahme (13:21:58.190) lagen 1,4 s, davon
  bis 0,5 s durch den Prüftakt von `SendScrap`. Die Anzeige springt nicht mehr, läuft aber nach. Der Takt bleibt unverändert;
  der Rest der Verzögerung lag vor der Buchung beim Host (nicht weiter untersucht).
- **Nicht geprüft:** zwei PCs mit echtem Ping, Verkauf/Reparatur im Lager auf diesem Stand (Pfad unverändert), ob der Host Haufen bucht,
  die nur die Client-Figur einsammelt, ohne dass die Host-Figur in der Nähe ist (im Test buchte er alle, die Figuren standen aber
  nicht weit getrennt). `FuelLoot` und `PowerUpLoot` wurden nicht untersucht.

#### Schrott-Dauersound beim Client (`opt-levelup-sound`)

Vom Nutzer am 11.11.2026 bestätigt: Der „Sound-Fehler der Level-up-Kiste im Endbildschirm“ aus dem Live-Test vom 10.11. ist dieser
Dauersound. Gemessen auf einem PC mit dem Spike-Zähler `!fx` aus `vfx-sound` (jeder FMOD-Start je Prozess mit Ereignispfad), Ton stumm,
**gezählt, nicht gehört**.

- **[Belegt] Vorher.** Ab dem ersten Haufen, den der Client aufsammelt, startet `ScrapPickup` beim Client 65- bis 170-mal je Sekunde,
  minutenlang (3886 Starts in einer Minute), beim Host nicht. Aufrufkette: Blueprint-Thunk von `Loot` (`exe+57346B0`, ruft
  `Loot_Implementation` über das Interface) → `ScrapLootHook` → `ALootBase::Loot_Implementation` → Blueprint-Ereignis (`0x572F970`) →
  FMOD-Start.
- **[Belegt, Disassembly; am 21.11.2026 korrigiert, siehe [Loot-Aufnahme](#loot-aufnahme-beim-client-opt-loot-aufnahme-client)]**
  `ALootBase::Loot_Implementation` ruft nach dem Blueprint-Ereignis die Rückgabe an den Pool. Beim Host
  verschwindet der Haufen damit, beim Client bleibt seine Kopie an der Figur hängen: Im Speicher lagen zwei `BP_ScrapLoot_C` des
  Clients fast auf der Position der Client-Figur, beim Host nicht. Der Blueprint ruft `Loot` darum jeden Takt erneut. Der Haufen fliegt
  dabei zur Figur, sein Ort ändert sich jeden Takt.
- **Fehlversuch.** Erst merkte sich der Client Haufen mit Actor und Ort. Das griff nie, weil der Ort sich beim Anziehen jeden Takt ändert
  (Schleife unverändert, 3561 Starts je Minute).
- **Umsetzung** (`ScrapLootHook`, Klasse `LootedPiles` in `PatchPolicy.h`, mit Tests): Beim Client läuft `ALootBase::Loot_Implementation`
  je Haufen einmal. Weitere Aufrufe für denselben Actor innerhalb von 2 s nach dem letzten bleiben stumm und verlängern die Ruhe, ein
  später aus dem Pool wiederverwendeter Haufen klingt wieder. Rein lokal, kein neuer Netzweg, keine `ModVersion`-Erhöhung, Host und
  Einzelspieler unverändert. Der Schrottstand kommt weiter nur vom Host über `0x309`.
- **[Belegt, ein PC, Tag 1]** Nachher: Im Fenster mit dem ersten Aufsammeln 6 Starts beim Client (Host 1), in der Minute danach 3
  (Host 2), bei 7 eingesammelten Schrott-Einheiten. Log „wiederholtes Aufsammeln desselben Haufens beim Client ausgelassen“, Stand des
  Hosts wie bisher übernommen, keine Absturzberichte.
- **Offen:** Der Host startet weniger `ScrapPickup` als der Client, vermutlich nur für Haufen, die seine eigene Kopie einsammelt. Ob die
  hängende Kopie beim Client sichtbar bleibt, wurde nicht geprüft. Zwei PCs mit echtem Ping nicht geprüft.

#### Aufsammelsound von Benzin und Items beim Client (`opt-item-sound`)

Gemeldet im [Live-Test vom 13.11.](#live-test-auf-zwei-pcs-am-13112026-livetest-1311): Sound-Fehler beim Einsammeln von Benzin. Untersucht
am 13.11.2026, Build `26495302`, ein PC, Disassembly, gemessen mit `!fx` (Ton nur der beiden Spielprozesse aus, **gezählt, nicht gehört**).
Mission direkt über den Testkanal (`Start-Session.ps1 -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map`), keine Maus- oder
Tastatureingabe. Kanister kamen über die neue Spike-Testhilfe `!fx fuel <n>` (Host ruft `LootBlueprintFunctionLibrary.DropRequiredFuel`
an der ersten Spielerfigur auf: fehlender Tank plus `n`), die Figuren standen still, ihr Attraktor sammelte.

- **[Belegt, Disassembly] Derselbe Weg wie Schrott.** `FuelLoot.Loot`, `ItemLoot.Loot` (`0x59AF200`) und `ScrapLoot.Loot` springen alle in
  `ALootBase::Loot_Implementation` (`0x59AF3F0`): Claimer setzen, Blueprint-Ereignis `Client_PlaySound` (Aufruf `0x59AF417`, NetClient-RPC),
  Rückgabe an den Pool (korrigiert unter [Loot-Aufnahme](#loot-aufnahme-beim-client-opt-loot-aufnahme-client)). Der Fix aus `opt-levelup-sound` saß nur im Schrott-Hook, Benzin und Power-ups liefen ungebremst, Itemsäcke beim
  Client gar nicht (der Vergabe-Hook kehrte vorher zurück).
- **[Belegt] Zwei Fehler beim Benzin**, Messung mit dem Einmal-Schutz an der Basis, aber noch ohne den zweiten Teil: 15 Kanister je Abwurf,
  Host 7, Client 23 `Collect_fuel`. Aufrufketten (`!fx stack Collect`): beim Client 15 über `exe+59AF41C` (lokales `Loot_Implementation`)
  und 8 über `exe+299CFFB` (vom Netz empfangener RPC). Der Host spielt nur die Kanister, die seine eigene Figur nimmt (7). Für die übrigen 8
  hat beim Host die Client-Figur den Claim, er schickt ihr `Client_PlaySound`. Der Client hat dieselben Kanister aber schon lokal gespielt
  und hört sie doppelt. Dazu kommt die Schleife aus `opt-levelup-sound`: Der Client wollte dieselben Kanister weitere 258- bis 473-mal je
  Minute aufsammeln (Zähler `Wiederholungen ausgelassen`), ohne Schutz wäre jeder davon ein neuer Klang gewesen.
- **Fehlversuch.** Ein erster Filter auf `Client_PlaySound` unterdrückte jeden Aufruf mit schon bekanntem Objekt. Er traf auch den lokalen
  Aufruf aus `Loot_Implementation`, der dasselbe Objekt kurz vorher eingetragen hatte: Client 0 `Collect_fuel` bei 72 Kanistern (Host 72).
- **Umsetzung** (`InventoryPatches.cpp`, Regel `LootSoundOncePerObject` in `PatchPolicy.h`, mit Tests):
  - Der Einmal-Schutz (`LootedPiles`, 2 s Ruhe je Actor) sitzt jetzt an `ALootBase::Loot_Implementation` selbst (eigener Hook), gilt also für
    Schrott, Benzin, Itemsack und Power-up gleich. Der Schrott-Hook ruft ihn auf statt eines eigenen Sonderfalls. Beim Itemsack läuft beim
    Client jetzt die Basis (Klang, Delegates) je Sack einmal, die Vergabe bleibt beim Host.
  - Ein vom Host **empfangenes** `LootBase.Client_PlaySound` (außerhalb des eigenen `Loot_Implementation`) teilt sich die Liste: Je Objekt
    bleibt ein Klang, gleich welcher Weg zuerst kommt. Filter im ProcessEvent-Hook (`FilterLootSoundEvent`).
  - Rein lokal, keine Nachricht, keine `ModVersion`-Erhöhung. Host und Einzelspieler unverändert. Wer bucht, bleibt gleich (Tank, Schrott,
    Items beim Host). Beim Weltwechsel wird die Liste geleert.
- **[Belegt, ein PC] Nachher**, fünf Abwürfe Host / Client: `Collect_fuel` 5 / 12, 9 / 15, 8 / 15, 10 / 15, 8 / 15. Der Client startet je
  Kanister genau einen Klang (72 bei 72), alle über das lokale Aufsammeln. Mod-Log: „28 Objekte je einmal gespielt, 473 Wiederholungen
  ausgelassen, Client_PlaySound des Hosts 13 empfangen, davon 13 doppelt ausgelassen“ (erste Minute). Keine Absturzberichte. Der Host hört
  weiter nur die Kanister seiner eigenen Figur, das ist natives Verhalten.
- **Nebenbefund, nicht behoben:** In einer Messung stürzte der Client ab, kurz nachdem die Abwürfe den Tank gefüllt hatten:
  `EXCEPTION_ACCESS_VIOLATION`, Sprung auf `0xffffffff00000000` aus `Game::Objects::ProcessEvent` (`DDCoop.dll+0xA05B6`), aufgerufen aus
  `BusBarPatches.cpp` (`UpdateBusProgress` an `WP_Bus_Countdown_Display_C`, `opt-busbalken`). **Vermutung:** Das gemerkte Countdown-Widget
  war schon abgebaut. Einmal in fünf Läufen mit vollem Tank, nicht nachgestellt. Absturzbericht nicht verschickt.
- **Nicht geprüft:** Schrott (in einer direkt gestarteten Mission fiel keiner), Itemsäcke und Power-ups im Spiel (`DD_OpenAllLootSpots` brachte
  in so einer Mission keine Objekte), zwei PCs mit echtem Ping, gehört.

#### Loot-Aufnahme beim Client (`opt-loot-aufnahme-client`)

Gemeldet im [Live-Test vom 21.11.](#live-test-auf-zwei-pcs-am-21112026-livetest-2111): Schrott und Benzin aus einem gelooteten Auto nahm
der Client scheinbar endlos auf. Untersucht am 21.11.2026, Build `26786272`: Logs beider Seiten aus dem Live-Test, Disassembly, Reflexion
und Speicher beider Instanzen zur Laufzeit (nur gelesen), zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Profil
`MGP_Mountains_Roadstops` über `DDCOOP_TEST_MAP_PROFILE`, dazu `-NetProfile Internet` (gemessen 60 ms je Richtung, 2 % Verlust). Keine
Maus- oder Tastatureingabe, Ton der Spielprozesse aus.

- **[Belegt, Log] Der Zähler allein ist nicht der Fehler.** „Wiederholungen ausgelassen“ zählt Aufrufe von `Loot`, die der Schutz aus
  `opt-item-sound` stumm hält. Auffällig ist das Verhältnis je Objekt: rund 18 auf einem PC ohne Latenz, im Live-Test im Mittel 110 und
  in zwei Minuten (Karte `MGP_Mountains_Roadstops`) über 300, also rund 200 Aufrufe je Sekunde. Der Host buchte in diesen Minuten normal
  weiter, die Pausen der Airdrop-Panels erklären die Spitzen nicht (spätere, längere Pausen haben wenige Wiederholungen).
- **[Belegt] Wer ruft auf.** Jede Spielerfigur hat einen `LootAttractor` (Radius 500), beim Client auch die Kopie der Figur des
  Mitspielers. Er zieht die replizierte Kopie eines Loot-Objekts an und ruft `Loot`, sobald sie an der Figur ist. Beim Client nimmt das
  die Kopie nicht weg; das tut erst das Wegnehmen des Hosts. Bis dahin liegt die Kopie an der Figur, ihr Ort springt jeden Takt um bis
  zu 20 Einheiten und `Loot` läuft jeden Takt erneut (gemessen 16 Kanister, 299 Wiederholungen).
- **[Belegt] Der Ort repliziert nach dem Spawn nicht.** Vermutlich ist `bReplicateMovement` aus (Actor-Flagbyte `0x60`). Der Host
  streut und bewegt sein Objekt, der Client behält den Spawn-Ort: Kanister aus `DropRequiredFuel` lagen beim Host im Umkreis von 150 um
  die Figur, beim Client alle auf dem Punkt der Figur; Schrott aus Gegnern rund 40 Einheiten versetzt; ein Power-up 110 bis 360, ein anderes
  rund 900 Einheiten. Drei weit entfernte Kanister des Hosts gab es beim Client gar nicht.
- **[Belegt] Folge: Der Client sammelt Kopien auf, die der Host noch nicht oder gar nicht hat.** Zwei Schrott-Kopien nur beim Client an
  die Figur gesetzt (`!fx pull Scrap 2`, die Objekte des Hosts lagen über 1000 Einheiten entfernt): Die Kopien blieben über zwei Minuten
  an der Figur, der Zähler stieg um 5070 und 7317 je Minute (zwei Objekte, 60 Bilder je Sekunde). Das ist das Bild aus dem Live-Test.
  Auch ohne Versatz dauert es beim Host länger: Sein Objekt muss erst zur Figur fliegen (Wegnehmen von Schrott aus Gegnern im Mittel
  0,86 s nach dem Aufsammeln beim Client, höchstens 0,94 s, Kanister 0,33 s).
- **Vermutung, nicht belegt:** Beim Auto streut der Host die Objekte um die Lootstelle (`LootSpawnRadius` 300), der Client hat alle am
  Spawn-Ort neben seiner Figur und sammelt sie sofort auf. Läuft die Figur weiter, fliegen die Objekte des Hosts hinterher oder bleiben
  liegen, und die Kopien hängen so lange an der Client-Figur. Eine Lootstelle ließ sich auf einem PC ohne Eingaben nicht auslösen.
- **[Belegt, Disassembly] Korrektur zu den Abschnitten oben.** `ALootBase::Loot_Implementation` (`0x59B2140`) enthält keine erkennbare
  Rückgabe an den Pool: virtueller Aufruf Slot `+0x4E0` mit `Looter+0xA8`, Ereignis `Client_PlaySound`, dann ein Aufruf an einem Objekt
  des GameState. Wo der Host das Objekt wegnimmt, ist offen. Belegt ist nur, dass die Kopie des Clients mit dem Objekt des Hosts
  zerstört wird.
- **Umsetzung** (`InventoryPatches.cpp`, Klasse `FinishedLoot` in `PatchPolicy.h`, mit Tests): Der Client beendet das Aufsammeln selbst,
  nur in der Darstellung. Nach dem ersten `Loot` einer Kopie (Klang und Delegates laufen wie bisher einmal) versteckt er sie im nächsten
  Takt, schaltet ihre Kollision ab und nimmt sie mit `LootAttractor.RemoveAttractedLoot` aus dem Anziehen. Nimmt der Host sein Objekt
  weg, verschwindet die Kopie wie bisher. Bleibt das 6 s laufende Weltzeit aus, hat der Host das Objekt noch: Die Kopie wird einmal wieder gezeigt, ohne
  Kollision, und nicht erneut versteckt. Gemerkt wird sie mit Platz und Serial im Objekt-Array, beim Weltwechsel wird die Liste ohne
  Aufrufe geleert.
- **Antworten zum Pfad:** Lokal bleiben Anziehen, Klang und jetzt auch das Ende des Aufsammelns. Geteilt wird nichts Neues, keine
  Nachricht, keine `ModVersion`-Erhöhung. Es bucht weiter nur der Host (Schrott über `0x309`, Tank und Items repliziert), der Client
  bucht nichts vor, also gibt es keine zweite Buchung. Das Verstecken ist die lokale Vorhersage; bestätigt wird sie durch das Wegnehmen
  des Hosts, zurückgenommen durch das Wieder-Zeigen nach 6 s. Host und Einzelspieler unverändert.
- **[Belegt, ein PC] Nachher**, mit 60 ms je Richtung. Die Vorher-Werte oben für Kanister stammen aus einer Sitzung ohne Netzprofil,
  die für hängende Kopien aus einer mit demselben Profil.
  - 18 Kanister (Stand vor der Uhr für laufende Weltzeit, sonst gleich): 18 lokal beendet, 18 Wiederholungen (eine je Objekt, der Takt
    bis zum Verstecken; vorher rund 18 je Objekt), alle 18 vom Host weggenommen, im Mittel nach 325 ms, höchstens 359 ms.
  - Endstand, ein Lauf: 10 Objekte lokal beendet (8 Schrotthaufen aus Gegnern, 2 nur beim Client an die Figur gesetzte Kopien), 21
    Wiederholungen insgesamt. Die 8 nahm der Host weg, im Mittel nach 593 ms, höchstens 906 ms. Die 2 Kopien, die der Host nicht hat:
    3 s nach dem Aufsammeln versteckt, 13 s danach wieder sichtbar, „2 nach 6000 ms wieder gezeigt“, danach keine weiteren Aufrufe;
    vorher 5070 bis 7317 Wiederholungen je Minute.
  - Pause: eine Kopie lokal beendet, 1 s später Rundenende mit angehaltener Weltzeit. Nach 20 s und beim Beenden der Sitzung (rund
    30 s nach Beginn der Pause) war sie weiter versteckt (Hidden-Flag gelesen). Eine Logzeile mit den Zählern fiel nicht mehr in
    diese Zeit. Die Frist zählt nur laufende Weltzeit (`WorldRunClock`).
  - Kein `[ERROR]` im Mod-Log des Clients, keine Absturzberichte.
- **Grenze.** Eine wieder gezeigte Kopie liegt dort, wo der Client sie aufgesammelt hat, nicht am Ort des Hosts, und der Client kann
  sie nicht noch einmal aufsammeln. Sie verschwindet, sobald beim Host eine Figur das echte Objekt nimmt. Lehnt der Host ein Objekt
  ab, das der Client lokal aufsammelt (etwa ein Power-up mit Sperrzeit), ist dessen Kopie beim Client 6 s unsichtbar. Der Zähler
  „wieder gezeigt“ im Mod-Log zeigt im nächsten Test zu zweit, ob das vorkommt. Kommt es oft vor, braucht es einen Weg beim Host (er
  sammelt für die Client-Figur ein oder der Ort repliziert); das wäre eine eigene Aufgabe.
- **Nicht geprüft:** zwei PCs, eine echte Lootstelle (Auto), Itemsäcke und Power-ups mit dem neuen Pfad (im Lauf erschien kein
  Power-up), das Bild nach Augenschein (gemessen sind Zähler, Flags und Orte). Risiko bei Power-ups: Nimmt der Host eines nicht durch
  Zerstören weg, sondern versteckt es nur (`BlockAutoDestroyOnLoot` deutet auf Sonderfälle), zeigt der Client dessen Kopie nach 6 s
  wieder.

### Blut beim Client (`opt-blut`)

Stand 11.11.2026, Build `26495302`. Statische Disassembly der Exe (`tools/spike/Disassemble.ps1`), dazu zwei Instanzen auf einem PC über
die Lobby, Mod mit Spike, `-Godmode`, Seed 20795, zwei Missionstage.

- **[Belegt, Disassembly] Tod:** Blut und Fleisch spawnt `AEnemyBase::ActivateDeathVFX` (`BloodVfx` `+0x778`, `FleshVfx` `+0x7B8`,
  letzteres begrenzt über `MaxZombieFleshSetting` `+0x9B8`). Sie bricht nur auf einem dedizierten Server ab, würde beim Client also
  laufen. Ihr einziger Aufrufer ist `UEnemyDyingAbility::ActivateAbility`, die nur beim Host läuft. Kein Cue, keine Chaos-Zerstörung in
  dieser Funktion; die Bruchstücke über `EnemyChaosDestructionProxyActor` sind `opt-koerperteile`.
- **[Belegt, Disassembly]** Der Host sendet für jeden Tod `DDCharacterBase.Multi_OnDie` (`NetMulticast | NetReliable`). Beim Client
  endet er im Blueprint-Ereignis `BPImpl_OnDieClientEffects`, das `BP_Enemy_C` nicht belegt, also ohne Wirkung.
- **[Belegt, Disassembly] Treffer:** `HitVfx` (`+0x7F8`) spawnt nur der Override von `OnDamageReceived_Server`, ohne Net-Flag. Gegner-HP
  repliziert nicht (siehe oben). Beim Client gibt es also kein natives Treffer-Signal.
- **Umsetzung** (`BloodPatches.cpp`, `TickBlood`, Regeln in `BloodPolicy.h` mit Tests): Ein Beobachter am vorhandenen ProcessEvent-Hook
  erkennt beim Client das empfangene `Multi_OnDie` eines `EnemyBase` und ruft dessen natives `ActivateDeathVFX` per ProcessEvent auf.
  Laut SDK überschreibt kein Blueprint diese Funktion. Der Host tut nichts zusätzlich. Keine Nachricht, kein neuer Hook, keine
  `ModVersion`-Erhöhung. Für weitere Tod-Anzeigen gibt es `AddEnemyDeathListener` in `PatchRuntime.h`, damit sie keinen der vier
  Beobachterplätze brauchen.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Darstellung samt Einstellung `MaxZombieFlesh` des Clients. Geteilt wird nichts
  Neues, der native zuverlässige Multicast reicht. Es entscheidet weiter der Host über Schaden, Tod und Drops; der Client ruft nur
  eine Anzeige ohne Spielwirkung. Wiederverwendet wird der bestehende Beobachter-Pfad. Verlust schließt `NetReliable` aus, verpasste
  Tode bei Join oder Reconnect werden nicht nachgeholt (kosmetisch, nicht getestet).
- **Stabilität:** Aufruf direkt im Ereignis auf dem Game Thread, nur für lebende Objekte (Platz im Objekt-Array, keine
  Garbage-Flags). Höchstens 16 je Mod-Takt. Derselbe Gegner binnen 1 s wird übersprungen, aber nicht dauerhaft: gepoolte Gegner
  sterben erneut.
- **[Belegt, Live-Test 11.11.2026]** Erster Tag: Client-Zähler 98 von 98 Toden mit Effekt (Rundenübersicht des Hosts: 98 Kills),
  0 übersprungen, 2 Gegner starben als dasselbe Objekt ein zweites Mal (Pool). `enemy_sync.py` über 60 s: Tode beim Client im Median
  0,00 s, höchstens 0,25 s nach dem Host. Bildvergleich: Beide Fenster zeigen Fleischstücke, Knochen und Blutspritzer an den
  Todesstellen. Rundenende, Lager, Reise in den zweiten Tag und dort eine dichte Welle (160 Tode insgesamt) ohne Absturzbericht,
  Inventare „vollständig, gleich“, keine Takt-Warnung.
- **Offen:** Treffereffekte (`HitVfx`, Aufblitzen) fehlen beim Client weiter. Im Bild war das unter den Todeseffekten nicht eindeutig
  zu erkennen. Sie brauchen das Treffer-Signal des Hosts, das `opt-schadenszahlen` plant; dort beim Client `HitVfx` mit abspielen statt
  eine zweite Nachricht zu bauen. Nicht geprüft: zwei PCs, Reconnect, Join mitten in der Welle.

### Blickrichtung beim Client (`opt-blickrichtung-client`)

Stand 11.11.2026, Build `26495302`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Tag 1 (Seed 20795),
Figuren per Skript gesteuert. Speicher beider Seiten mit `tools/spike/facing.py` und `facing_compare.py` gelesen (Figuren über den
Ort gepaart, 50 ms), Disassembly der Exe.

- **[Gemeldet, Live-Test 10.11.]** Die Client-Figur schaut beim Client nur nach hinten.
- **[Belegt, SDK]** Die Figur ist kein Skelett, sondern `UDirectionalCharacterMesh` (`BP_DD_Character_C+0x8F0`): vier Richtungs-Meshes,
  gewählt über `FacingRight` und `FacingDown` (`Mesh+0x7F0`, `+0x7F1`). `UseHandsDirection` (`+0x700`) ist an, das Mesh folgt den Händen
  (`AHands`, `ADDCharacter+0x7B0`, `Mesh+0x750`).
- **[Belegt, Disassembly]** Die Richtung rechnet `0x586BE20` aus dem Float `AHands+0x31C` (Gierwinkel in Grad, gemerkt in `Mesh+0x7F4`).
  Den Winkel schreibt nur `0x593FDD0` (Drehung der Hände zum Ziel, setzt auch die Actor-Drehung). Erreichbar ist sie nur über
  `ADDCharacter.ProxyRotateTowards` (Server-RPC, Implementierung `0x581A1E0` springt mit vorhandenen Händen dorthin), also nur beim Host.
- **[Belegt, Live-Messung vor der Änderung]** Beim Client stand `Hands+0x31C` bei **beiden** Figuren dauerhaft auf 0, die Ansicht auf
  `[1,0]` (rechts, Rücken). Das Mesh lief und übernahm die 0 (`Mesh+0x7F4` = 0). Beim Host wechselten Winkel und Ansicht ständig. Die
  Drehung des Hände-Actors kam beim Client nativ repliziert an. Beim Host gilt eingeschwungen `+0x31C` = Welt-Gierwinkel des Hände-Actors.
  Die gemeldete Rückenansicht betrifft also auch die Host-Figur beim Client.
- **[Belegt, Disassembly und Messung] Nebenbefund:** Beim Client sind `ADDCharacter.DirectionalMeshComponent` (`+0x7E0`) und
  `Hands.ParentCharacter` (`+0x320`) leer. Gesetzt werden sie nur im Autoritätszweig von `0x58022A0` (`cmp [this+0x168],3`), zusammen mit
  `Hands`, `SetParentCharacter` (bindet `UpdateWeapon`/`UpdateFiring`) und dem Owner der Hände. Die Tick-Funktionen von Mesh, Händen und
  `PlayerAnimationVelocityProvider` sind auf beiden Seiten gleich registriert.
- **Gescheitert:** Beim Client nur `+0x7E0` auf das Blueprint-Mesh oder nur `Hands+0x320` auf die Figur setzen (von außen geschrieben). Die
  Ansicht blieb starr. Der halbe Zustand von `+0x7E0` brachte den Client danach zum Absturz (`EXCEPTION_ACCESS_VIOLATION` beim Lesen von
  `0x348`, Stack `0x5870F52` ← `0x58025F7`). Beide Felder bleiben deshalb unberührt. **[Vermutung, Nachtrag 21.11.2026]** Dieser
  Absturz war vermutlich ebenfalls der Sensenmann (gleiche Leseadresse, Rücksprung des Aufrufs `0x5870F4D`), nicht der halbe
  Zustand, siehe [Client-Absturz am Sensenmann](#client-absturz-am-sensenmann-karte-nach-labyrinth-absturz).
- **Umsetzung** (`src/Game/FacingPatches.cpp`, `TickFacing`, Regeln `FacingYawFromQuat` und `FacingNeedsWrite` in `PatchPolicy.h`, mit
  Tests): Nur beim Client und nur für Figuren ohne Autorität trägt die Mod je Takt den Welt-Gierwinkel des replizierten Hände-Actors
  (Quaternion von `RootComponent.ComponentToWorld`) in `Hands+0x31C` ein, wenn er sich um mehr als 0,01° ändert. Das native Mesh wählt daraus
  die Ansicht wie beim Host. Kein Hook, kein Aufruf, keine Nachricht, keine `ModVersion`-Erhöhung.
- **Antworten zum neuen Pfad:** Die ganze Darstellung bleibt lokal. Geteilt wird nichts Neues, die Drehung der Hände repliziert schon.
  Zielwahl, Schüsse und Schaden entscheidet weiter der Host, der Client schreibt nur einen Anzeigewert ohne eigene Replikation.
  Wiederverwendet werden die native Replikation der Hände und die native Richtungslogik, ersetzt wird nichts. Eine Ablehnung gibt es nicht,
  bei Verlust zählt die nächste replizierte Drehung.
- **Stabilität:** Figuren (höchstens 8) und ihre Hände werden vor jedem Zugriff über ihren Platz im Objekt-Array, die Klasse und die Flags
  geprüft, neue Hände zusätzlich über `IsA("Hands")`. Die Figurenliste erneuert sich je Sekunde und beim Weltwechsel. Ein unbrauchbares
  Quaternion (nicht endlich, nicht normiert) schreibt nichts. Die clientautoritative Position aus `bewegung` bleibt unberührt.
- **[Belegt, Live-Test nach der Änderung]** Laufen beider Figuren in alle vier Richtungen, 475 gepaarte Proben: gleiche Ansicht wie beim
  Host bei der Client-Figur in 94 %, bei der Host-Figur in 90 %. Der Winkelabstand liegt im Median bei 1,4° bzw. 0,4° (90 %: 10° bzw. 19°),
  beim Client kommen alle vier Ansichten vor, der Winkel steht nie auf 0. Die Abweichungen sind Verzögerung an den Quadrantengrenzen
  (Replikation und Glättung der Hände). Im Fensterbild zeigen beide Figuren beim Client das Gesicht wie beim Host. Mod-Log „Blickrichtung:
  Client übernimmt den Winkel der Hände …“.
- **[Belegt, Live-Test]** Weltwechsel: MetaBase → Mission mit dem Fix, danach Client-Neustart samt Wiederbeitritt in die laufende Mission.
  Belohnungs-Panel (Weltpause) auf beiden Seiten, danach erneut gemessen: gleiche Ansicht 95 % (Client-Figur) und 97 % (Host-Figur),
  Median unter 1°. Ort der Client-Figur bei Host und Client gleich. Keine Absturzberichte.
- **[Belegt, Nebenbei]** Beim Host bleibt für die Client-Figur in einer Weltpause der letzte rohe Zielwinkel aus dem RPC stehen
  (`+0x31C` 172° bei einem Gierwinkel der Hände von -87°). Das ist nativ und nicht Teil dieser Änderung.
- **Vermutung:** Ein zweiter Leser von `+0x31C` (`0x5939400`, Zielwahl mit `TargetingMode`/`MaxTargetDivergenceAngle`) läuft beim Client
  nicht, weil dessen Hände kein `ParentCharacter` haben. Die Schüsse des Clients entstehen weiter beim Host. Treffer des Clients wurden
  nach der Änderung nicht gesondert gezählt, im Bild schießt er wie vorher.
- **Nicht geprüft:** zwei PCs mit echtem Ping, Tod, Wiederbelebung und erzwungene Richtungen (`FreezeLookingDirection`), Kartenwechsel
  über das Tagesende.

### Laufanimation beim Client (`opt-laufanimation-client`)

Stand 11.11.2026, Build `26495302`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Figuren per Skript
gesteuert, Speicher beider Seiten nur gelesen mit `tools/spike/walk_animation.py <host-pid> <client-pid> --seconds N`.
Gemeldet war im [Live-Test 10.11.](#live-test-auf-zwei-pcs-am-10112026-livetest-1011) nur „die Laufanimation der Client-Figur stimmt nicht“.

- **[Belegt, SDK]** Die Figur hat kein Skelett. Die Laufanimation ist das Wackeln `ADDCharacter.WobbleAnimation` (`+0x780`,
  `UWobbleAnimationComponent`, Fortschritt `Progress`). Ihr Tempo kommt vom `UPlayerAnimationVelocityProvider` der Figur
  (`BP_DD_Character_C+0x910`); `Wobble.VelocityProvider` und `DirectionalCharacterMesh.VelocityProvider` zeigen auf denselben.
- **[Belegt, Disassembly]** `GetVelocity` liefert bei gesetztem Schalter `+0xC0` ein selbst gemessenes Tempo (`+0xC8`), sonst das
  Tempo des Actors (CMC). `SetManualTrackingActive` setzt den Schalter und merkt den aktuellen Ort. Nativ lesen den Provider nur das
  Richtungs-Mesh und das Wackeln, reine Darstellung; den Schalter setzt nativ niemand außer dem Blueprint-Aufruf, und weder `GA_Dash`
  noch `BP_DD_Character_C` rufen ihn (Bytecode). Standard bei allen Figuren: aus. Offsets in [OFFSETS.md](../OFFSETS.md#laufanimation-opt-laufanimation-client).
- **[Belegt, Messung vor der Änderung, MetaBase]** 2,5 s Laufen: Client-Figur beim Client CMC-Tempo bis 630, `Progress` 0 bis 0,98;
  Host-Figur beim Host und beim Client ebenso. **Client-Figur beim Host:** CMC-Tempo höchstens 24, `Progress` nur 0,07 bis 0,11. Ursache:
  Der Host übernimmt die Client-Position (`bewegung`, `UCharacterMovementComponent+0x579`), sein CMC-Tempo für diese Figur bleibt fast 0.
- **[Belegt, Bytecode]** Die frühere Vermutung, ein abgebrochener Dodge lasse das Wackeln verstellt, trifft nicht zu: `GA_Dash` ruft
  keine Funktion des Wackelns. `BP_DD_Character_C` ruft `SetCanStretch`, `ResetStretch` und `SetOverrideVelocityToProgressFactor`
  (Vermutung: Kriechen und Wiederbelebung).
- **Umsetzung** (`WalkAnimationPatches.cpp`, `TickWalkAnimation`, Regel `WalkAnimationNeedsManualTracking` in `PatchPolicy.h`, mit Test):
  Nur der Host, jede Sekunde, für jede `BP_DD_Character_C` der aktuellen Welt, deren Controller auf der Gegenseite autonom ist und deren
  Provider noch nicht manuell misst: natives `SetManualTrackingActive(true)`. Keine gemerkten Zeiger, also nichts bei Kartenwechsel oder
  freigegebenen Figuren zu tun. Keine Nachricht, kein Hook, keine `ModVersion`-Erhöhung; Ort, CMC und Dodge bleiben unberührt.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Animation, jede Seite rechnet sie aus dem Ort, den sie ohnehin hat. Geteilt wird
  nichts Neues. Es entscheidet niemand etwas Spielrelevantes, der Schalter ändert nur, woher die Darstellung ihr Tempo nimmt. Wiederverwendet
  wird der native Messmodus des Providers, ersetzt wird nichts. Ablehnung gibt es nicht; nach Join, Travel oder neuer Figur setzt der
  nächste Takt den Schalter erneut.
- **[Belegt, Messung nach der Änderung]** Mod-Log des Hosts „Laufanimation: Tempo der Client-Figur misst der Host aus ihrem Ort“ je Welt.
  MetaBase: Schalter beim Host 1, gemessenes Tempo bis 1174 (Mittel 250), `Progress` der Client-Figur beim Host 0,10 bis 1,0 (28 Werte) bei
  0 bis 0,96 (27) beim Client. Mission Tag 1 nach `Travel-Day`: Schalter an der neuen Figur wieder 1; Laufen mit Dodge-Kette (12 Dodges)
  `Progress` beim Host 0 bis 0,95, beim Client 0,01 bis 0,99, danach `OverrideFactor` 0 und `CanStretch` 1 auf beiden Seiten; nach
  Pausemenü des Hosts ebenso. Weg der Client-Figur auf beiden Seiten gleich (netto 1513, 482, 1437 zu 1433), die Client-Position bleibt
  also unbeschädigt. Client-Figur beim Client und Host-Figur auf beiden Seiten unverändert, Schalter dort 0.
- **[Belegt, `-NetProfile Internet`]** 120 ms, ±30 ms, 2 % Verlust, MetaBase: `Progress` der Client-Figur beim Host 0 bis 0,99
  (32 Werte), beim Client 0,02 bis 0,97 (32), Weg auf beiden Seiten 1830. Das gemessene Tempo springt mit den Netz-Updates (Spitzen bis
  2407), das Wackeln begrenzt es selbst (`MaxInputVelocity` 1200). Keine Absturzberichte.
- **Nebenwirkung:** Die Blickrichtung der Client-Figur beim Host folgt jetzt ebenfalls dem gemessenen Tempo (gleicher Provider). Die
  gemeldete Rückenansicht der Client-Figur **beim Client** (`opt-blickrichtung-client`) erklärt diese Ursache nicht, dort ist das Tempo normal.
- **Nicht geprüft:** zwei PCs, Kriechen nach dem Tod (mit `-Godmode` nicht erreichbar), Item-Auswahl als Pause.

### Schuss-Animation und Geisterwaffen (`opt-schuss-animation`)

Stand 13.11.2026, Build `26495302`, `main` `1d41240`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Seed 20795,
Tag 1 bis 4. Speicher beider Seiten nur gelesen mit `tools/spike/hands.py` (Momentaufnahme) und `hands_compare.py` (Zeitreihe, 50 ms,
Figuren über ihre Waffenklassen gepaart). Gemeldet im [Live-Test 13.11.](#live-test-auf-zwei-pcs-am-13112026-livetest-1311): In höheren
Leveln liegen bei der Client-Figur mehrere Waffen übereinander, die Figur gleitet.

- **[Belegt, SDK und Messung] Aufbau:** Je ausgerüsteter Waffe legt `AHands` beim Host eine `UChildActorComponent` am
  `InnerRotationContainer` an (`CreateWeaponRanged`/`CreateWeaponMelee`, Liste `ChildActorComponents`), der Child Actor ist die Waffe
  (`AWeapon`, etwa `BP_Pistol_C`, `BP_MeleeWeapon_Stab_Base_C`). Komponente und Waffen-Actor replizieren nativ, samt relativer Lage
  und Drehung der Komponente. Beim Client sind `ChildActorComponents`, `CurrentRangedWeapons`, `CurrentMeleeWeapons` und
  `EquippedWeapons` leer, die Komponenten hängen trotzdem am Container. Offsets in [OFFSETS.md](../OFFSETS.md#schuss-animation-opt-schuss-animation).
- **[Belegt, Messung] Die Darstellung selbst ist beim Client in Ordnung.** Mit 1 bis 4 Waffen je Figur (Pistole, Revolver,
  Schrotflinte, MP, zwei Messer) stimmen relative Lage, Weltort und Drehung jeder Waffe bei Host und Client überein: Abweichung im
  Median 0, im Stehen, beim Laufen in vier Richtungen und im Kampf; Ausreißer (bis 200 Einheiten, 160°) nur kurz, wenn eine Waffe um
  die Figur zum nächsten Ziel schwenkt. Der Rückstoß (Abstand Waffen-Actor zur Komponente bis 14,7) kommt beim Client ebenso an.
  Geprüft auch: Waffentausch in der Airdrop-Auswahl (die alte Waffe ist beim Client nach dem Einsammeln weg, kein verwaister Actor),
  Kartenwechsel mit 3 und 4 Waffen, Tod (alle Darstellungen weg, Kriechen mit Wackeln auf beiden Seiten), Wiederbelebung durch den
  Host, Kartenwechsel im toten Zustand. Die Fixes aus `opt-blickrichtung-client` und `opt-laufanimation-client` griffen in allen Fällen
  (Hände-Gier im Median gleich, `Progress` läuft auf beiden Seiten).
- **[Belegt, eine Messung] Geisterwaffen beim Host nach einer Aufwertung im Client-Edit.** Der Client legte im Lager zwei
  ausgerüstete Messer aufeinander (Host-Log „Aufwertung 1 des Edits … beim Host, Ausgabe true“, „vollständig=true“). Nach dem
  nächsten Kartenwechsel beim Host, Client-Figur: `EquippedWeapons` Messer (neu), Pistole, Revolver; das neue Messer ohne
  `WeaponActor`. `Hands.CurrentMeleeWeapons` führte dagegen die **zwei verbrauchten** Messer samt Waffen-Actor, deren Items nicht mehr
  im Inventar stehen. Die Geisterwaffen replizieren, beide Seiten sehen sie an der Client-Figur. Die Host-Figur war sauber.
  **Einschränkung:** Das ist eine einzige Messung, erst nach einem Kartenwechsel und unter der Hände-Testhilfe, die der Kartenwechsel
  zurückgesetzt hatte (siehe Grenzen). Dass die Aufwertung die Ursache ist und nicht die Testhilfe oder der Kartenwechsel, ist damit
  eine gut gestützte **Vermutung**, kein Beweis. `InventoryComponent.WeaponLookup` taugt nicht als Beleg: Es behielt auch bei sauberen
  Händen alte Einträge (Host-Figur 5 Einträge bei 3 Waffen, nachdem ein Item nur über den Rucksack gezogen wurde).
- **[Belegt, Disassembly; Zuordnung der Aufrufziele unsicher]** Das native Ablegen (`InventoryPanel.UpgradeDroppedItem`, `0x5A9D370`)
  ruft vor `UpgradeItems` kein `RemoveFromBackpack`; nach `UpgradeItems` folgen `SetTurns` und `ForceEquipItemInBackpack`. Nativ hat
  das Ziehen die gezogene Eingabe aber schon aus dem Rucksack genommen. Der Client zieht nur lokal, beim Host lagen beide Eingaben
  noch im Rucksack. **Vermutung:** `UpgradeItems` löscht die Instanzen, ohne die Wirkung einer noch ausgerüsteten Eingabe zu beenden.
- **Vermutung zum Live-Test:** Dort wertete der Client 20-mal auf. Bleiben je Aufwertung im Rucksack bis zu zwei Geisterwaffen, liegen
  mehr Darstellungen an der Figur, als die Hände Plätze haben; das passt zum Bild „Waffen übereinander“ und zu „in höheren Leveln“.
  Das Bild lag bei der Auswertung nicht vor. Ob das **Gleiten** dieselbe Ursache hat (`WeaponMovementSpeedEffects` je Waffe, im Log
  105-mal „Tempo der eigenen Figur aus dem Attribut übernommen“), ist nicht belegt; auf einem PC ließ es sich nicht nachstellen.
- **Umsetzung, als Hypothese** (`RewardPatches.cpp`, `ApplyClientEdit`): Vor den Aufwertungen eines Edits nimmt der Host jede Eingabe, die bei ihm noch
  im Rucksack liegt, nativ heraus (`UnoccupyBackpackSlots`, `RemoveFromBackpack` mit `ForceRemoveAllEffects`, derselbe Planschritt wie
  bei jedem Item, das den Rucksack verlässt). Danach läuft `UpgradeItems` wie bisher, die Ausgabe bekommt ihren Platz über den Plan.
  Log „… Eingabe(n) der Aufwertungen des Edits … vorher aus dem Rucksack genommen“.
- **Antworten zum neuen Pfad:** Kein neuer Sync- oder Hook-Pfad. Lokal bleibt die Bearbeitung des Clients, geteilt wird derselbe Edit
  wie bisher, es entscheidet weiter der Host. Wiederverwendet werden der bestehende Edit, der Planschritt `Unplace` und die native
  Replikation der Hände. Keine neue Nachricht, `ModVersion` bleibt 12. Ablehnung und Wiederholung laufen wie bei jedem Edit.
- **Nicht bestätigt: die Korrektur im Spiel.** Build und Tests bestehen (`Build-Mod.ps1 -Configuration Release -Test`, Python-Tests).
  Der Prüfablauf braucht Ziehen im Inventar-Panel und Klicks auf der Routenkarte, also echte Maus- und Tastatureingaben, die seit dem
  13.11.2026 nur nach Rückfrage beim Nutzer laufen. Offen, einmal ohne und einmal mit der Korrektur: `!give ItemData_Knife` zweimal,
  nach jedem Kartenstart `py tools/spike/extra_hands.py <host-pid> <client-pid> --hands 5`, die Messer im Lager nach dem Rundenende
  in den Rucksack des Clients legen, auf der nächsten Karte im Rucksack zusammenlegen und bestätigen, dann
  `py tools/spike/hands.py <host-pid> <client-pid>` direkt danach und nach einem Kartenwechsel. Erwartet mit der Korrektur:
  Exitcode 0, „Geisterwaffen keine“, „ausgeruestet ohne Darstellung keine“; ohne sie Exitcode 1. Der Exitcode hängt nur an den
  Listen der Hände, nicht am `WeaponLookup`.
- **Gescheitert: Bestätigungslauf am 13.11.2026 abends** (mit Freigabe des Nutzers für echte Eingaben, Gegenprobe ohne die
  Korrektur, drei Anläufe). Die Aufwertung kam nicht zustande, die Korrektur ist weiter **weder bestätigt noch widerlegt**:
  - Lager-Items sind in der Airdrop-Auswahl ausgegraut und lassen sich dort nicht ausrüsten, auch nicht nach der Wahl der Belohnung.
    Ausrüsten aus dem Lager geht nur im Lager nach dem Rundenende. Das läuft nicht als lokaler Edit, sondern nativ; der Host hatte
    danach beide Messer im Rucksack (`weapons.py`) und nach dem Kartenwechsel sauber an den Händen (`hands.py` Exitcode 0).
  - Auf der nächsten Karte zeigte das Panel des Clients die so ausgerüsteten Messer nicht an, weder in der Airdrop-Auswahl noch im
    Lager, obwohl `MyItems` des Clients sie im Rucksack führte und der Hände-Balken drei belegte Hände zeigte. Unsichtbare Items lassen
    sich nicht zusammenlegen. Im Lauf vom Mittag waren im Lager ausgerüstete Items am Folgetag sichtbar; der Unterschied ist offen.
  - Im ersten Anlauf stürzte der Client auf Tag 2 beim Öffnen einer Airdrop-Auswahl ab (`EXCEPTION_ACCESS_VIOLATION` beim Lesen von
    `0x108`, Stack `0x59694FF` ← `0x5963BF5` ← `0x5A6CD2C` ← … ← `0x597DE3B` ← … ← `0x571B51D`), direkt nach „SetupInventory ohne Inventar
    ausgelassen“; die Hände-Testhilfe war nach dem Kartenwechsel noch nicht neu gesetzt (belegt 3 bei Maximum 1). Derselbe Absturz kam
    beim Wiederbeitritt in die offene Auswahl. Ein neu gestarteter Client ist ein neuer Spieler mit leerem Inventar, die Sitzung war
    damit verbraucht.
  - Empfehlung: den Lauf wiederholen, wenn die Anzeige- und Edit-Korrekturen aus `opt-rucksack-ueberlappung` und
    `opt-airdrop-edit-ungueltig` auf `main` sind, oder von zwei Menschen spielen lassen (zwei gleiche Waffen aus Airdrops wählen und
    im Rucksack zusammenlegen, danach `hands.py` beim Host).
- **Gescheitert und Grenzen des Tests:**
  - Gegenprobe mit einer nativen Aufwertung des Hosts im eigenen Rucksack: Das Ziehen aus dem Lager griff in der Airdrop-Auswahl nicht.
    Per `!give` vergebene Items ließen sich dort auf derselben Karte nie aus dem Lager ziehen, erst im Lager nach dem Rundenende.
  - Eine Figur hat anfangs eine Waffenhand, mehr Waffen lehnt das Panel ab („Nicht genügend Hände frei“). Testhilfe: `ExtraHands`
    (`UDDCharacterAttributeSet+0x100`, Basis und aktueller Wert) in beiden Prozessen von außen gesetzt, jetzt als schreibende
    Testhilfe `tools/spike/extra_hands.py`. Der Wert repliziert so nicht und
    hält nur bis zum nächsten Kartenwechsel; danach trug der Host vier Hände bei Maximum eins. Der Roboterarm ließ sich nicht ablegen.
  - Im Fensterbild (800 × 450) sind die Waffen zu klein, verglichen wurden nur Speicherwerte.
- **[Belegt] Nebenbefunde, nicht Teil dieser Aufgabe:**
  - **Client-Absturz** nach derselben Aufwertung beim Öffnen der nächsten Airdrop-Auswahl: `EXCEPTION_ACCESS_VIOLATION` beim Lesen von
    `0x182`, Stack `0x595CF93` ← `0x597DC37` ← … ← `0x571B51D`, direkt nach „Bearbeitung beginnt … Hände belegt 3, Rucksack braucht 2“.
    In `MyItems` des Clients stand an der Stelle des ausgerüsteten Revolvers ein Eintrag ohne Item, `inventory.py` meldete „Slot verweist
    auf ein Item ausserhalb von MyItems“. Passt zu `opt-rucksack-ueberlappung`.
  - Eine Aufwertung zweier MPs **im Lager** legte beim Client die ausgerüsteten Items Revolver und Messer zurück ins Lager, danach
    „Inventar UNGLEICH“.
- **Nicht geprüft:** zwei PCs mit echtem Ping und `-NetProfile`, Aufwertung an der Werkbank, mehr als eine Aufwertung je Edit,
  Geisterwaffen direkt nach dem Edit ohne Kartenwechsel.

### Warnanzeigen der Gegner beim Client (`opt-gegner-indikatoren`)

Stand 11.11.2026, Build `26495302`. Gemeldet im [Live-Test vom 10.11.](#live-test-auf-zwei-pcs-am-10112026-livetest-1011): Beim Client
fehlen die Warnanzeigen sprintender und spuckender Zombies.

- **[Belegt, SDK und Speicher]** Wer sprintet und spuckt: `BigEnemy` und `FirefighterEnemy` haben `GA_TackleAttack_C`, `BloaterEnemy`
  und `IceBloaterEnemy` `GA_BlobThrower_C` / `GA_BlobThrower_Ice_C` (`UEnemyType.AttackAbilitiesWithoutWeights` `+0x1D8`). **Vermutung:** Weitere
  Kreise zeigen Sprungangriffe (`GA_SmallJumpAttack_C` bei `StandardEnemy`, `NurseEnemy`) und Bosse, im Test kam keiner davon vor.
- **[Belegt, SDK]** Beide Anzeigen sind lokale Niagara-Komponenten der Angriffsfähigkeit, ohne Net-Feld und ohne RPC:
  - **Kreis:** `UEnemyAttackAbility::SpawnCircleTelegraph(System, Ort, Delay, Lifetime, Size, AutoDestroy, Pool, Attached)` (`Final, Native`),
    beim Projektil gemerkt in `AProjectile::OptionalProjectileTelegraph` (`+0x378`, kein Net-Feld). Auch das Projektil trägt kein
    repliziertes Ziel, der Client kann den Landepunkt also nicht ableiten.
  - **Strich:** `UTackleAbilityExecution` am Gegner (`LineTelegraph` `+0x238`), `ActivateLineTelegraph()` und
    `CalculateLineTelegraphEndPoint(Ziel, Anteil)` (`Final, Native, Private`). Delegates wie `OnTackleMovementStarted` sind lokal.
- **[Belegt, Disassembly]** `SpawnCircleTelegraph` (`0x58908C0`) spawnt das System über die Niagara-Bibliothek am Ort (oder angehängt)
  und setzt danach drei Float-Parameter, deren Namen in der Fähigkeit stehen (`SizeVariableName` `+0x440`, `LifetimeVariableName`
  `+0x448`, `DelayVariableName` `+0x450`). Direkt aufgerufen von drei nativen Stellen und über den Thunk aus Blueprints.
- **[Belegt, Disassembly]** `ActivateLineTelegraph` (`0x58A3DB0`) aktiviert nur die vorhandene `LineTelegraph`-Komponente und setzt Breite
  (aus den Grenzen des Besitzers, `OwnerPrivate` `+0xA8`), Startfarbe und Startpunkt als Niagara-Parameter. `CalculateLineTelegraphEndPoint`
  (`0x58A9D30`) setzt den Endpunkt aus Ziel und Anteil und wechselt ab `SwitchTelegraphColorPercentage` einmal auf `LockTelegraphColor`.
  Beide schreiben nur in die Komponente selbst, keine Spielwerte. `ExecuteTackle` (`0x58B1F40`) blendet den Strich zuerst aus.
  `ActivateLineTelegraph` hat keine direkten Aufrufer, es läuft nur aus dem Blueprint der Fähigkeit.
- **Folgerung:** Die Fähigkeiten laufen nur beim Host (KI nur dort, siehe [Bosse](../../src/Sync/Enemies/README.md)), also entstehen die
  Anzeigen nur dort. Eine native Replikation des Auslösers gibt es nicht, darum eine kleine Nachricht (nachgewiesene Lücke).
- **Umsetzung** (`EnemyTelegraphPatches.cpp`, Format `Sync/Enemies/TelegraphState.h`, Nachricht `0x900`, Mod-Version 11, siehe
  [Kontrollkanal](../CONTROL_PROTOCOL.md#warnanzeigen-der-gegner-mod-kompatibilität-11)): Hooks auf die fünf nativen Funktionen melden nur
  beim Host. Kreis: Systempfad, Ort, Zeiten, Parameternamen; der Client spawnt dasselbe System über `SpawnSystemAtLocation` und setzt die
  Parameter mit `SetVariableFloat`. Strich: NetGUID des Gegners, an, Stand (höchstens alle 50 ms) und aus; der Client ruft an seiner
  eigenen `UTackleAbilityExecution` des Gegners dieselben nativen Funktionen und blendet wie `ExecuteTackle` über die
  virtuelle Funktion `+0xAD0` der Niagara-Komponente aus.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Darstellung (Niagara-System, Länge, Farbwechsel, Ende). Geteilt wird nur der
  Auslöser je Anzeige, weil die Fähigkeit nur beim Host läuft. Es entscheidet der Host, beim Client entsteht weder Schaden noch Sprint.
  Wiederverwendet werden der Kontrollkanal und die nativen Anzeigefunktionen, ersetzt wird nichts. Ablehnung gibt es nicht; Verlust kostet
  eine Anzeige, ein Strich ohne Nachricht geht nach 3 s aus, ein Kreis nach Delay + Lifetime + 1 s. Join, Travel und Reconnect holen
  nichts nach, der Weltwechsel vergisst alle Einträge.
- **Stabilität:** Gemerkte Systeme, Komponenten und `UTackleAbilityExecution` werden vor jedem Zugriff über ihren Platz im Objekt-Array,
  Klasse und Flags geprüft. Gegner kommen nur über ihre NetGUID, nie über Zeiger des Hosts. Der Client ruft die nativen Strich-Funktionen
  nur bei gesetzter `LineTelegraph` und gesetztem Besitzer. Beim Host und allein zeigt nur das Spiel selbst an, eine doppelte Anzeige
  gibt es also nicht: Die Hooks melden beim Client nichts, auch nicht für die eigenen Aufrufe der Mod.
- **[Belegt, Spieltest 11.11.2026]** Ein PC, zwei Instanzen über die Lobby, Mod mit Spike, `-Godmode`, `DDDynamic_Map`. Gegner gezielt mit
  `!load …/Definitions/<Typ>.<Typ>` und `!boss BigEnemy 1500` bzw. `!boss BloaterEnemy 1500` (der Befehl findet seitdem auch normale
  Gegnertypen). Gelesen mit `tools/spike/enemy_telegraph.py` (Speicher beider Seiten) und den Zählern im Mod-Log.
  - **Vor der Änderung bestätigt:** Die Fähigkeiten `GA_TackleAttack_C` und `GA_BlobThrower_C` gibt es nur beim Host (31 bzw. 18
    Instanzen, Client 0), `OptionalProjectileTelegraph` der Spuck-Projektile wurde beim Host 10-mal gesetzt, beim Client nie.
  - **Strich beim Client vorbereitet:** `LineTelegraph` war an allen drei `UTackleAbilityExecution` des Clients gesetzt (wie beim Host),
    die nativen Funktionen laufen dort also auf einer fertigen Komponente.
  - **Zähler:** Host meldete 27 Kreise und 7 Striche, der Client zeigte 27 und 7. Nach einem `servertravel` mitten in Angriffen und
    neuen Gegnern: Host 63 / 17, Client 63 / 17, keine Absturzberichte. Ein erster Strich-Start fand die Komponente noch nicht
    („übersprungen“ 1), der nächste Strich-Stand 120 ms später zeigte ihn.
  - **Zwei weitere Läufe mit dem endgültigen Stand** (Suche gecacht, Zeiten beim Host auf 0 bis 600 s geklemmt, verworfene Nachrichten
    im Log): Host 52 Kreise / 6 Striche, Client 51 / 6; danach mit Kartenwechsel Host 39 / 4, Client 38 / 4, keine Absturzberichte.
    In beiden Läufen fehlte genau ein Kreis, ohne „verworfen“ beim Senden oder Empfangen, der Transport meldete 0 verworfene Pakete.
    **[Belegt, Code]** Ursache: `Sync::Start` holt `0x900` jeden Takt gezielt ab, alle 250 ms nimmt der gebündelte Abruf aber alle übrigen
    Nachrichten, und keine Familie kannte `0x900`. Kam eine Anzeige zwischen beiden Abrufen an, war sie weg. Seitdem gibt der Client auch
    `0x900` aus dem gebündelten Abruf weiter. Dieselbe Lücke betrifft vermutlich `0x500` (Dodge-Richtung) beim Host.
  - **Letzter Lauf mit dem endgültigen Stand** (Abrufkorrektur, Ausblenden über `+0xAD0`): Host 49 Kreise / 6 Striche, Client 49 / 6,
    keine Absturzberichte. Ein erster Strich-Start fand die Komponente noch nicht und wurde mit dem nächsten Stand gezeigt.
  - **[Belegt, Bild]** Gleichzeitige Bildpaare (beide Fenster im Abstand weniger Millisekunden): Host und Client zeigen denselben weißen
    Sprint-Strich vom `BigEnemy` zur Figur; nach dem Sprint ist er auf beiden Seiten weg.
  - **[Belegt, Bild]** Host und Client zeigen im selben Moment den roten Warnkreis unter der getroffenen Figur, ein Bild vorher beide keinen.
  - **Takt:** Das erste Auflösen des Systempfads je Welt hielt den Frame einmal 14 bis 25 ms auf, eine Suche der Strich-Komponente über das
    Objekt-Array etwa 14 ms. Die Suche ist seitdem gecacht und auf vier je Sekunde begrenzt.
- **Nebenbefund, nicht Teil dieser Aufgabe:** Der Aufprall der Spucke (`NS_BlobExplosion`) erschien beim Host 13-mal, beim Client nie,
  ebenso Blut und Fleisch (`NS_ZombieBlood`, `NS_Zombieflesh`). Das gehört zu `opt-blut` und `vfx-sound`.
- **Nicht geprüft:** zwei PCs mit echter Latenz, Bosse (`SpikeBoss`, `FrankensteinBoss` nutzen dieselben Funktionen), angehängte Kreise
  (`Attached`, der Client zeigt sie am Weltort), Reconnect mitten im Angriff.

### Schadenszahlen beim Client (`opt-schadenszahlen`)

Stand 11.11.2026, Build `26495302`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Gegner per `!wave`, Speicher nur gelesen. Offsets in [OFFSETS.md](../OFFSETS.md#schadenszahlen-opt-schadenszahlen), Nachricht in [CONTROL_PROTOCOL.md](../CONTROL_PROTOCOL.md#schadenszahlen-mod-kompatibilität-12).

- **[Belegt, Live-Messung vor der Änderung]** Normale Gegner haben beim Client `CommonAttributeSet` Health und MaxHealth 0/0 (19 von 19), beim Host 50/50. Beim Client gab es keinen `DamageNumberActor`, beim Host einen. Ohne HP gibt es beim Client kein natives Signal für einen Treffer. Boss-HP replizieren dagegen (siehe `gegner-alle`).
- **[Belegt, Disassembly]** Der Schadenspfad ruft beim Host den Handler `0x5A22DB0(Controller, FDamageInformation*)` des `ADDPlayerController` auf, an zwei Stellen: `0x5816538` mit dem Controller des Pawns des Verursachers, `0x5816C42` in einer anderen Funktion mit dem Controller des Pawns oder ersatzweise dem ersten Player-Controller. Der Handler prüft, ob der Controller lokal ist, die Einstellung `EnableDamageNumbers` (`+0x950`), ob das Ziel lebt, und Tags. Dann setzt er einen Timer, der `BP_FloatingText_C` (`DamageNumberClass` `+0x940`) aus dem `PoolManager` holt und `ShowDamageText` aufruft.
- **[Belegt, Live-Messung]** 51 von 108 Handler-Aufrufen beim Host gingen an den Controller des Clients, das sind die Treffer des Clients. Der Handler zeigt sie beim Host nicht an, weil dieser Controller dort nicht lokal ist. Der Host sieht also weiter nur eigene Zahlen, wie im Spiel ohne Mod (**Vermutung**, ohne Mod nicht gegengemessen).
- **Umsetzung** (`DamageNumberPatches.cpp`, `Sync/Enemies/DamageNumberState.h`, Tick `TickDamageNumbers`): Ein Hook am Handler ruft zuerst das Original auf und merkt sich beim Host jeden Aufruf: Ziel als NetGUID, Schaden, Flags, Ort. Je Takt geht die Liste als `0xA00` an den Client. Der Client baut daraus mit dem nativen Konstruktor ein `FDamageInformation` und ruft denselben Handler seines lokalen Controllers. Einstellung, Filter, Ort, Timer, Pool und Anzeige laufen also nativ beim Client. Mod-Version 12.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Anzeige. Geteilt wird nur der Treffer, weil die Gegner-HP nicht replizieren und es sonst kein Signal gibt. Es entscheidet der Host, der Client bucht keinen Schaden, der Handler schreibt keine Spielwerte. Eigene Logik wird nicht ersetzt. Ungültige Pakete und Ziele, die beim Client unbekannt sind oder gerade zerstört werden, verwirft der Client. Es gibt keine Wiederholung, ein Verlust heißt nur fehlende Zahlen.
- **[Belegt, Live-Test 11.11.2026]** Tag 1 und Tag 2 nach einem Kartenwechsel mitten im Kampf: Host 174 Handler-Aufrufe, alle gemerkt und gesendet, keine ohne NetGUID, kein Pufferüberlauf. Client 175 empfangen (Zählerstände um eine Sekunde versetzt), alle an den Handler, 0 unbekannte Ziele, 0 sterbende Ziele, immer ein Controller da. Im Client-Fenster stehen rote Zahlen („35“ an Tag 1, „25“ an Tag 2) über den Gegnern. Beim Client gibt es jetzt Zahl-Actoren im Pool (4), vorher 0. Keine Absturzberichte, Inventare „vollständig, gleich“, Desync-Melder ohne Abweichung. Der Test lief noch mit Typ `0x900` und Mod-Version 11; danach wurden nur die beiden Konstanten geändert, weil `opt-gegner-indikatoren` sie belegt.
- **[Belegt, Live-Messung] Keine doppelten Zahlen:** Der Client ruft den Handler nur aus `0xA00` auf, nativ lief er dort nie (0 Zahl-Actoren vor der Änderung). Beim Host liefen nur 7 von 174 Aufrufen für dasselbe Ziel mit demselben Schaden im selben Takt. Würden beide Aufrufstellen für jeden Treffer laufen, wäre es etwa jeder zweite. Die Rundenübersicht des Hosts zeigt für Tag 1 54 Kills und 2.700 Schaden bei 108 Aufrufen. Das passt zu einem Aufruf je Treffer bei 50 HP je Gegner.
- **[Belegt] Keine Zahl ohne Treffer:** Jede Zahl beim Client geht auf einen Handler-Aufruf des Hosts zurück, Zähler gesendet gleich empfangen.
- **Stabilität:** Ziele werden beim Host über den schwachen Zeiger (Index und Seriennummer im Objekt-Array) aufgelöst und beim Client über NetGUID, Platz im Objekt-Array, Garbage-Flag und `bActorIsBeingDestroyed` geprüft. Der Host leert seinen Puffer beim Weltwechsel. Höchstens 64 Treffer je Takt.
- **Nicht geprüft:** zwei PCs mit echter Latenz, ob Zahlen tödlicher Treffer bei höherer Latenz als „Ziel stirbt“ verfallen (der Ort steht für einen späteren Ersatz schon im Paket), Reconnect. Die Rundenübersicht des Clients zeigt 0 Kills und 0 Schaden, das ist ein anderes Thema.

### Verlorene Schadenszahlen (`opt-schadenszahlen-verlust`)

Stand 13.11.2026, Build `26495302`, Mod-Version 12 (unverändert). Ausgangslage: Rund 0,5 bis 1 % der Schadenszahlen kamen beim Client
nicht an (`testlauf-1111`: 1643 gesendet, 1624 empfangen; `livetest-1311`: 10407 zu 10358), die Lücke wuchs über den Run und sprang in
dichten Kampfphasen.

- **[Belegt, Code] Ursache:** Der Client holt `0xA00` jeden Takt einzeln ab (`TakeControlMessages(0xA00)`). Alle 250 ms holt derselbe
  Takt danach im Sammelabruf alle übrigen Nachrichten ab (`TakeControlMessages()`). Kam eine `0xA00` zwischen beiden Abrufen an (der
  Netzwerkthread läuft parallel), nahm der Sammelabruf sie mit. Dort gab es keinen Empfänger für `0xA00`, die Nachricht verfiel ohne
  Zähler. Das erklärt, warum die Lücke mit der Trefferdichte wächst. Die Warnanzeigen (`0x900`) hatten dasselbe Problem schon gelöst.
- **Behebung:** `ReceiveDamageNumbers` wertet `0xA00` in beiden Abrufen aus (`src/Sync/Sync.cpp`), Format, Bedeutung und Mod-Version
  bleiben gleich. Der Client zeigt weiter nur an, was der Host gemeldet hat; Schaden bucht er nicht.
- **Neue Zähler** (Mod-Log alle 10 s): Host „übergeben“, „gesendet“ (nur von `SendControl` angenommene Treffer, vorher wurde vor dem
  Senden gezählt), „Senden abgelehnt“, „ohne Mitspieler“, „Paket ungültig“, „ohne Ziel“. Client „im Sammelabruf“, „Nachricht unlesbar“,
  „Nachrichten fehlen“ (Lücken in der Revision, die der Host je angenommener Nachricht um 1 erhöht), „falsche Rolle“. Die Transport-Zeile
  nennt den höchsten Füllstand beider Warteschlangen des Kontrollkanals (Grenze 128) und abgelehnte Nachrichten. Der Client schreibt seine
  Zeile jetzt auch ohne neue Treffer, damit der Endstand im Log steht.
- **[Belegt, Messung] Zwei Läufe auf einem PC**, `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode`, danach ohne Eingaben nur über
  Spike-Befehle: `servertravel /Game/Maps/DDDynamic_Map?listen`, `!wave` jede Minute, am Ende `servertravel` zurück in die MetaBase.
  `Run-Route.ps1` wurde nicht benutzt, weil es echte Mausklicks sendet.

| Lauf | Dauer | Host gesendet | Client empfangen | davon im Sammelabruf | Sonstige Verluste | Füllstand Kontrollkanal |
|---|---|---|---|---|---|---|
| 1 (Zwischenstand vor dem letzten Log-Fix) | rund 10 min | 742 (16:04:21) | 741 (16:04:17) | 12 (1,6 %) | alle Zähler 0 | Host höchstens 8 zum Senden, Client höchstens 10 zum Abholen, 0 abgelehnt |
| 2 | rund 7 min | 438 | 438 | 5 (1,1 %) | alle Zähler 0 | Host höchstens 7, Client höchstens 9, 0 abgelehnt |

  Ohne die Behebung wären genau die Treffer „im Sammelabruf“ verloren gegangen, das passt in der Größe zu den früheren 0,5 bis 1 %.
  Senden, Dekodieren und die Warteschlangen verloren nichts; die Grenze von 128 wurde nie annähernd erreicht. Lauf 1 hatte noch keine
  Endzeile des Clients (sie entstand nur bei neuen Treffern), darum steht dort ein zeitgleicher Zwischenstand.
- **Nicht geprüft:** zwei PCs mit echtem Ping und `-NetProfile Internet`. Die Ursache hängt nicht am Ping, sondern an der Ankunftszeit
  relativ zum Takt; mit Latenz sollten die Zähler gleich aussehen (**Vermutung**). Bei der nächsten Live-Sitzung „gesendet“ gegen
  „empfangen“ und „Nachrichten fehlen“ vergleichen.

### XP-Bälle beim Client (`xp-baelle`)

Stand 04.11.2026, Build `26187885`. Beim Spieltest fiel auf: Der Client sieht die XP-Bälle nicht. Ursache bisher nur aus dem lokalen SDK abgeleitet, im Spiel nicht gemessen.

- **[Belegt, SDK]** Die XP-Bälle sind keine replizierten Actors.
  - Angezeigt werden sie von `AExpEmissionHandler`, einem Niagara-Partikelsystem.
  - Position, Ziel, Wert und Farbe jedes Balls stehen in Listen des Handlers (`ExpData`, `SpawnLocationsInNiagara`, `OrbValuesInNiagara`, `OrbColorsInNiagara`).
  - Die Klasse `BP_EXPOrb_C` (`AOrb`, Feld `OrbExpValue`) gibt es zusätzlich.
- **[Belegt, SDK]** Bälle entstehen über `UExpSubsystem::RequestExpSpawning(ExpAmount, Location)`, das Aufsammeln läuft über `ReceiveExp(ExpAmount, Recipient)`. Beides ist kein RPC.
- **Vermutung:**
  - Gegner sterben beim Host, also ruft nur er `RequestExpSpawning` auf. Der Handler des Clients bekommt nie Daten.
  - Die XP selbst zählen trotzdem: Der Host sammelt auch mit der Figur des Clients ein, und die XP sind gemeinsam. Der Client sieht nur nicht, wo die Bälle liegen.
- **Möglicher Weg:**
  - Der Host meldet jeden Aufruf von `RequestExpSpawning` (Menge, Ort) über den Kontrollkanal.
  - Der Client erzeugt damit nur die Anzeige.
  - Beim Client wird `ReceiveExp` gesperrt, damit nichts doppelt zählt.
- **Offen:** Das alles im Spiel belegen. Dazu prüfen, ob die Partikel des Clients beim Aufsammeln mit denen des Hosts gleich verschwinden.

**Nachprüfung des Entfernungsfehlers (05.11.2026, Build `26187885`).** Die Spawn-Übertragung aus
`client-visuell` enthält keinen Radiusfilter. In einer geschützten Lobby-/Tag-1-Sitzung waren die
nativen Sicht-Halbausdehnungen des Handlers beim Host `(4370.42, 4851.49)`, beim Client dagegen
`(1050, 5750)`, trotz nahezu gleichem Spielerzentrum. Das begrenzt insbesondere die Breite der Anzeige.
SDK und gezielte Disassembly mit dem vorhandenen MSVC-Dumpbin zeigen: Die Bounds-Berechnung geht
über `GameMode.SpawnedPlayers`; der Netzwerkclient hat keinen GameMode und fällt auf Ersatzecken
zurück. Ghidra über REA war wegen eines nicht mehr vorhandenen konfigurierten JDK-Pfads nicht verfügbar;
die Serverkonfiguration wurde nicht geändert.

`ExpPatches.cpp` korrigiert jetzt ausschließlich beim Client den nativen Bounds-Update:
Der vorhandene Einzelcontroller-Helper bekommt den lokalen PlayerController und die aktuelle
CameraComponent aus dem PlayerCameraWorldSubsystem. Aus den vier Bodenecken und dem originalen
`ExpBoundsBuffer` entstehen CPU-Grenze und dieselbe Niagara-Variable. Host, Solo, Sammelradius und
XP-Vergabe bleiben unverändert. Bei neuen Spawn-Nachrichten wird eine zu früh fehlende Kamera
erneut geprüft. Ungültige/degenerierte Projektionen werden nicht übernommen.

**Testgrenze:** Geometrie-Regressionstests und Build prüfen die Umsetzung; ein sichtbarer
Host-/Client-Vergleich mit diesem neuen Hook sowie die vollständige Einsammel-Abnahme stehen noch aus.
Die laufende Sitzung des Nutzers wurde dafür nicht neu gestartet. `xp-baelle` bleibt offen.

**Gegenprobe im Spiel (`xp-baelle-live`, 06.11.2026, Build `26187885`).** `Start-Session.ps1 -Restart -Mod -Tunnel Lobby
-Godmode -Brief`, `Run-Route.ps1 -Days 1 -StayLast`, Messung mit einer lesenden Probe (Scratchpad, nicht im Repo) und Bildern
beider Fenster. Code unverändert, keine Korrektur nötig, `ModVersion` bleibt 6.

- **[Belegt]** Die Sicht-Halbausdehnung des Handlers (`+0x320`) ist beim Client jetzt gleich der des Hosts: `(4370.4, 4851.5)`,
  vorher `(1050, 5750)`. Das Spielerzentrum (`+0x338`) ist auf beiden Seiten der Mittelpunkt beider Figuren, auch bei
  rund 3200 Einheiten Abstand zwischen Host- und Client-Figur.
- **[Belegt]** Bälle am Bildschirmrand: Bei auseinanderstehenden Figuren lagen die gelben XP-Bälle am linken und am rechten
  Rand (x ≈ 65 bzw. 700–770 von 800) im Client-Bild an denselben Stellen wie beim Host. Client-Log: „XP-Baelle: 1 Host-Ausstoss(e) angezeigt“.
- **[Belegt]** Aufsammeln: Die Client-Figur lief durch eine Gruppe Bälle. Danach fehlten sie auf beiden Bildern, die übrigen
  Bälle lagen weiter an denselben Stellen.
- **[Belegt]** Keine doppelte XP: Level und XP-Wert im `LevelSystemComponent` (`+0xF0` Level, `+0xF8` XP, Bedeutung aus dem
  Verlauf abgeleitet) waren auf beiden Seiten gleich, etwa Level 3/119, 4/166, 5/340. Die kleinen Abweichungen von 10 bis 30 XP
  passen dazu, dass die Probe die beiden Prozesse nacheinander liest. Die HUD-Leiste zeigte auf beiden Seiten denselben Anteil.
  Die Log-Zeile „Aufnahme beim Client nur angezeigt“ kam nicht vor. Der Client hat `ReceiveExp` in diesem Test also nicht aufgerufen.
- Gegenproben: Bewegung und Dodge (Richtungstaste mit Leertaste) wirkten je Seite nur auf die eigene Figur. Zwei Level-up-Airdrops
  hatten auf beiden Seiten dieselbe Auswahl, es wurde zuerst beim Client und dann beim Host gewählt, danach lag derselbe Gegenstand
  in beiden Rucksäcken. Lager am Ende von Tag 1 über `Complete-RoundEnd` bei beiden bestätigt, beide auf der Routenkarte. Kein Absturz.
- Nebenbefunde, nicht behoben: Kurze `Desync`-Warnungen (Gegner 43/42, Inventar während der Airdrop-Wahl), die vor dem Tagesende
  aufhörten. Den weißen Gegnerschutt (Knochen, Blüten) zeigt nur der Host. Das Client-HUD zeigt oben eine Schrottanzeige (etwa
  „9.339“), der Host an derselben Stelle „9“. Beides gehört nicht zu den XP-Bällen.
- Nicht geprüft: Latenzprofil `-NetProfile Internet`, ein Wiederbeitritt mitten am Tag und zwei PCs.

### Ergaenzung: SDK-Schnittstellen fuer eigenen Sync

Aufgabe `sync-bedarf`, lokales Mission-SDK von Build `26187885`:

- **[Belegt, SDK]** `LevelSystemComponent` bietet XP-/Level-Delegates, Level-Getter
  und Prozentanzeige, aber keinen reflektierten rohen XP-Wert. Die Bedeutung des
  Delegate-XP-Werts wurde hier nicht dynamisch getestet.
- **[Belegt, SDK]** `AbstractCurrency` besitzt `GetAmount`, `AddAmount`,
  `OnCurrencyChanged`, SaveManager und SaveGame-Felder. Schrott und Reroll erben
  zusaetzlich Run-/Travel-Persistenz, Meta- und RareMeta-Wallet die Save-Basis.
- **[Belegt, SDK]** Reroll fuehrt Kontextzaehler. Der Coordinator hat Claim-,
  Transfer-, Reroll- und UI-Closed-Funktionen sowie einen strukturierten Reward-Zustand
  mit Auswahl, Quoten, Teilnehmern, Reroll-Lock und Queue-Zustand.
- **[Hypothese]** Die ueber GameState und PlayerState erreichbaren Run-Konten sind
  gemeinsam. Getter und Shared-Kontexthelfer reichen nicht als Identitaetsbeweis.
- Vorgeschlagene Sync-Wege und verbleibende Fragen stehen in
  [SYNC_REQUIREMENTS.md](../SYNC_REQUIREMENTS.md). Kein neuer Laufzeit-Sync-Nachweis.

### Karte und Seed

- **[Belegt]** Der Seed liegt in `AMapGenerator::MapSeed` und `UMapGenerationState::Seed` und `BaseSeed`. Jeder Sub-Generator hat einen eigenen
  `FRandomStream` (`RandomGeneratorLookup`).
- **[Belegt]** `UDDMissionGameInstance` bietet `DD_ForceStartRunSeed`, `DD_SetCurrentRunSeed` und `GetCurrentMissionSeed`.
- **[Belegt]** `GenerateOnStart` ist in der Mission aus. Die Generierung wird also von außen gestartet. Sie arbeitet mit Zeitbudget je Zyklus
  (`CycleTimeBudget`) und kann neu versuchen (`RetryAttemptsRemaining`).
- ~~**[Hypothese]** Derselbe Seed ergibt dieselbe Karte.~~ Belegt, siehe unten.

**Wer die Erzeugung startet** (Disassembly und Laufzeit, Build `26187885`, RVAs in [Offsets](../OFFSETS.md#karte))

- **[Belegt]** Der Starter ist die Komponente `MapGenProfileInjectorAndBuildTrigger` am `BP_MapGenerator_C` der Karte. Ihre virtuelle Funktion in VTable-Slot 125, vermutlich `BeginPlay`, ruft den Aufbau `0x58F7710` auf.
  Weder Komponente noch Generator replizieren. Sie laufen also auf jeder Seite für sich, auch beim Client.
- **[Belegt]** Der Aufbau liest die aktuelle Mission aus der GameInstance, lädt das passende `MapGenerationProfile` und setzt es in `MapGenProfile`. Danach setzt er
  `MapSeed = GetCurrentMissionSeed() * 0x0BB38435 + 0x3619636B` (32 Bit), außerdem `MaxTilePosition` und `GenerationTags`.
  Dann meldet er Seed und Profil an den Bug-Report (`SetDDMissionSeed`, `SetDDMapProfileName`) und ruft `StartMapGeneration` auf.
  Lässt sich das Profil nicht laden, überspringt er Seed und Profil und startet den Generator mit dessen Standardwerten.
- **[Belegt]** `GetCurrentMissionSeed` ist eine reine Hash-Funktion (`HashCombine`) aus dem Run-Seed (`GameInstance+0x2A0`) und einem 64-Bit-Wert der aktuellen Mission. Es gibt keinen Zufall.
- **[Belegt]** `StartMapGeneration` nimmt `MapSeed`. Nur wenn dieser 0 ist, würfelt es mit `FMath::RandRange(0, 1000000)` einen Seed, also nicht reproduzierbar. Danach ruft es `StartMapGenerationWithRetryAttempts(Seed, MaxAttempts)` auf.
  `TryToRegenerate` startet ebenfalls diesen Weg. Jeder Sub-Generator zieht aus seinem eigenen `FRandomStream` in `RandomGeneratorLookup`.
- **[Belegt]** `DD_SetCurrentRunSeed <n>` (Exec-Befehl der GameInstance) setzt den Run-Seed und verwirft die gecachte Missionsstruktur. Die Routenkarte entsteht danach neu aus diesem Seed.
  `DD_ForceStartRunSeed 4242` vor Run-Start ergab dagegen zweimal verschiedene Routen. Was der Befehl tut, ist nicht geklärt.

**Derselbe Seed ergibt dieselbe Karte**

Test über das Spielmenü mit dem Spike, Mission „Tag 1, oberer Knoten“, zwei getrennte Sitzungen, beide Male mit `RunSeed=20795`. In Lauf 2 wurde er über `DD_SetCurrentRunSeed` gesetzt:

| | Lauf 1 Host | Lauf 2 Host | Client (beide Läufe) |
|---|---|---|---|
| Profil | `MGP_City_Chinatown` | `MGP_City_Chinatown` | `MGP_HQ8_Boss` (Standard) |
| `MapSeed` | `-1868504954` | `-1868504954` | `1` |
| `MapGenerationState` | Seed `MapSeed+25`, 102 Actors, nicht gescheitert | gleich | Seed 1, 19 Actors, gescheitert |
| `MapTile` | 101 | 101, gleiche Klassen, Positionen und Drehungen | 17 unsichtbare Kacheln |

- **[Belegt]** Gleicher Run-Seed und gleiche Mission ergeben über Prozessgrenzen hinweg dieselbe Routenkarte und dieselbe Karte. Zeitbudget (`CycleTimeBudget=0.006`) und Wiederholungen haben das Ergebnis nicht verändert.
  Verglichen wurden die Klassen, Positionen und Drehungen aller `MapTile` sowie die Zahl der erzeugten Actors, nicht jedes einzelne Objekt auf der Karte.
- **[Belegt]** Beim Client läuft die Erzeugung ebenfalls, aber ohne Missionsdaten: Er hat einen eigenen, zufälligen Run-Seed, kein Profil und `MapSeed=1`.
  Die Erzeugung scheitert, übrig bleiben 17 Kacheln. Bei einer direkt geladenen `DDDynamic_Map` (`-Map`) gilt das auf beiden Seiten, daher die gleichen 17 Kacheln aus Spike C.
- **[Hypothese]** Für dieselbe Karte beim Client reicht es, ihm vor dem Kartenwechsel Run-Seed und aktuelle Mission zu geben, oder direkt `MapSeed` und `MapGenProfile` vor `StartMapGeneration` zu setzen.
  Wie sich das mit den replizierten Kartenobjekten verträgt, steht im nächsten Abschnitt.

### Karte und replizierte Kartenobjekte

Bestandsaufnahme aller Actors im `PersistentLevel`, Mission über das Spielmenü (`RunSeed=20795`, Tag 1 oben, `MGP_City_Chinatown`), Host und Client mit dem Spike, rund 25 Sekunden nach dem Start.
Beim Client zählt `Role=Authority` als lokal erzeugt, `SimulatedProxy` und `AutonomousProxy` als übers Netz gekommen.

| Gruppe | Host | Client lokal | Client übers Netz |
|---|---|---|---|
| Kacheln, Parzellen, Straßen, Nebel (`MapGenerationState.SpawnedActors`) | 102, nicht repliziert | 19 (eigene, gescheiterte Karte) | 0 |
| `BP_EnvironmentObjectLootspot_C` | 36 | 0 | 25 |
| Zerstörbare Objekte (`BPC_*Destructable*`, `BP_DEST_*`, `BPC_Explosive_*` und andere) | rund 190 | 0 | rund 120 |
| `BP_PowerUpCrate_C` | 14 | 0 | 7 |
| `BP_ChaosDestructable_PowerUp_C` | 14 | **7** | 7 |
| Gegner, Figuren, Loot, `GameState` | wie gewohnt | 0 | relevante Teilmenge |

- **[Belegt]** Der Generator erzeugt selbst nur nicht replizierte Actors: Kacheln, Parzellen, Straßen, Nebel und ein `BP_PCGVolume_C`.
  Die replizierten Kartenobjekte stehen nicht in `SpawnedActors`. Sie heißen `…_GEN_VARIABLE_…_CAT`, sind also Child Actors von `ChildActorComponent`s an den erzeugten Parzellen und Fahrzeugen, etwa `CarLootspot`.
  Alle diese Klassen replizieren schon im Default-Objekt (`bReplicates=1`).
- **[Belegt]** Beim Client kommen diese Objekte heute nur übers Netz an, als eigenständige Actors ohne Eltern-Parzelle. Die Parzelle repliziert nicht und fehlt beim Client.
  Weniger als beim Host kommen an, weil nur relevante Objekte innerhalb der Netz-Reichweite übertragen werden. Doppelte Objekte gibt es dabei nicht, weil die Karte des Clients scheitert und keine Child Actors erzeugt.
- **[Belegt]** Es gibt schon heute Duplikate: Jede `BP_PowerUpCrate_C` erzeugt ihre `BP_ChaosDestructable_PowerUp_C` selbst (normaler Spawn, kein Child Actor). Beim Client tut das jede angekommene Kiste lokal, dazu kommt die replizierte vom Host.
  Das ergibt 7 lokale plus 7 replizierte Exemplare. Ursache und Spike-Patch stehen unter [Doppelte PowerUp-Objekte](#doppelte-powerup-objekte-powerup-duplikat).
  Möglicherweise hängt auch die Abweichung der Gegner-Zähler an solchen Spawns.
- **[Belegt]** Erzeugt der Client dieselbe Karte selbst, entstehen die replizierten Child Actors doppelt, siehe [Client erzeugt die Host-Karte](#client-erzeugt-die-host-karte-karte-client).
  Die Parzellen sind beim Client lokal erzeugt und haben dort `Role=Authority`. Die Sperre der Engine für replizierte Child Actors auf Clients greift nur, wenn der Besitzer keine Autorität hat.

**Optionen** (Entscheidung offen)

| Weg | Vorteile | Nachteile |
|---|---|---|
| A: Client erzeugt dieselbe Karte, lokale Child Actors und Spawns replizierter Klassen werden beim Client unterdrückt | Boden, Kollision und Navigation lokal und deckungsgleich, wenig Netzlast. Die Bodenkacheln passen zur Host-Position | Braucht Seed und Profil beim Client sowie einen Hook auf das Erzeugen von Child Actors und Spawns. Server-Kopien hängen nicht an einer Parzelle |
| B: Host repliziert auch Kacheln und Parzellen | Kein Generator beim Client | Viele große Actors ohne stabile Namen. Die Kacheln sind `Movable`, das bricht heute schon die Bewegung. Hohe Last |
| C: Wie heute, Client ohne Karte | Kein Aufwand | Falscher Boden, keine Kollision, Figur beim Client weit weg vom Bus |

Empfehlung: Weg A. Nächster Schritt ist ein Spike, der beim Client vor `StartMapGeneration` `MapSeed` und `MapGenProfile` des Hosts setzt.
Er zählt danach die Duplikate wie oben und unterdrückt im Erfolgsfall replizierte Klassen beim lokalen Erzeugen. Für `BP_PowerUpCrate_C` gilt dieselbe Sperre.

#### Client erzeugt die Host-Karte (`karte-client`)

Stand: Spike `MapGen.cpp`, mehrere Läufe über das Spielmenü am 03.11.2026, Build `26187885`, `RunSeed=20795`, Tag 1 oben.

**Was der Client vom Host braucht** (alles, was der Starter `0x58F7710` beim Host setzt):

| Wert | Feld | Beim Client ohne Patch |
|---|---|---|
| Seed | `MapSeed` (`+0x2D8`) | `1` |
| Profil | `MapGenProfile` (`+0x2B8`) | `MGP_HQ8_Boss`, oft ist das Profil der Mission gar nicht geladen |
| Kartengröße | `MaxTilePosition` (`+0x2E8`) | `(3, 3)` statt zum Beispiel `(5, 5)` |
| Tags | `GenerationTags` (`+0x300`) | leer, der Host hat etwa `Rain` und erzeugt damit `BP_Rain_C` |

- **[Belegt]** Das Profil einer Mission folgt nicht allein aus dem Seed: Derselbe `MapSeed` ergab je nach Lauf `MGP_City_LittleIndia`, `MGP_GolfCourse` oder `MGP_Forest`. Es muss also mit übertragen werden.
- **[Belegt]** Ist das Profil beim Client nicht geladen, lädt der Spike es wie der Starter des Spiels über einen Soft-Verweis: `MakeSoftObjectPath`, `Conv_SoftObjPathToSoftObjRef` und `LoadAsset_Blocking` der `KismetSystemLibrary`.
- **[Belegt]** Tags gehen als Namen über, der FName-Index gilt nur je Prozess. Beim Client entsteht der Tag über `Conv_StringToName` und `BlueprintGameplayTagLibrary.AddGameplayTag`, so legt das Spiel den Speicher selbst an.
- **Spike-Ersatz für den Kontrollkanal:** Der Host schreibt die Werte in `mapgen.txt` im Befehlsordner des Spikes, der Client auf demselben PC liest sie. Kommt der Client vorher an, wartet seine Erzeugung und startet aus dem Sekunden-Tick.
- **Über das Netz (`karte-tunnel`):** Mit dem Steam-Tunnel schickt der Host-Tunnel jede neue Fassung von `mapgen.txt` zuverlässig an den Client-Tunnel, der sie bei sich ablegt, siehe [Steam-Tunnel](../../research/spikes/a-connect/README.md#spike-e-steam-tunnel-tunnel).
  - **[Belegt]** Ohne das blieb der Client beim Test auf zwei PCs (04.11.2026) bei `MapGen: Client wartet auf die Host-Karte` stehen. Er erzeugte keine Karte, und die Figuren fielen in der Mission durch den Boden. Der Tunnel-Bericht war trotzdem grün, weil er nur Verbindung, Ping und Absturzfreiheit prüft.
  - **[Belegt]** Auf einem PC mit `-Tunnel Ip` kam die Karte über den Tunnel an (`Tunnel: Host-Karte empfangen`), der Client übernahm Seed und Profil, Inventare an Tag 1 gleich, 0 verworfene Pakete.
  - Ohne Tunnel, also bei direkter Verbindung über `-Peer <Adresse>:7777`, geht die Karte weiterhin nur auf einem PC. Das löst der Kontrollkanal (`protokoll`).

**Duplikate:** `UChildActorComponent::CreateChildActor` (`0x288B510`) lässt replizierte Child Actors nur aus, wenn der Besitzer keine Autorität hat (Prüfung mit `0x289DB60`). Beim Client sind die erzeugten Parzellen lokal und `Authority`.
Der Spike setzt deshalb für genau diesen Aufruf die Rolle des Besitzers auf `SimulatedProxy`, wenn alles zutrifft: Client, die eigene Erzeugung läuft noch (`MapGenerationState` hat einen aktiven oder wartenden Sub-Generator), Besitzer nicht repliziert, Child-Klasse repliziert. Die Engine nimmt dann ihren eigenen Ausstieg.
Ein erster Versuch ohne die Bedingung „Erzeugung läuft“ unterdrückte auch rund 300 Child Actors der fest gebauten `MetaBase`. Für die ist die lokale Erzeugung richtig, und danach kam der Host über das Menü nicht mehr in die Mission.

| Lauf | Profil | Kacheln Host / Client | Erzeugte Actors Host / Client | Lokale Kopien replizierter Kartenobjekte beim Client |
|---|---|---|---|---|
| Ohne Patch | `MGP_Forest` (Host) | 46 / 17 | 47 / 19, Client gescheitert | – |
| Seed und Profil, Profil beim Client nicht geladen | `MGP_City_LittleIndia` | 150 / 0, Client wartete | – | – |
| Seed, Profil (nachgeladen), Größe | `MGP_GolfCourse` | 88 / 88, gleicher Fingerabdruck | 90 / 89, nur `BP_Rain_C` fehlt | – |
| Dazu Tags | `MGP_GolfCourse` | 100 / 100, gleicher Fingerabdruck | 102 / 102 | Loot-Spots 51 lokal plus 31 übers Netz, Zerstörbares ebenso doppelt |
| Dazu Sperre für Child Actors | `MGP_Forest` | 121 / 121, gleicher Fingerabdruck | 123 / 123 | **0**, außer 6 `BP_ChaosDestructable_PowerUp_C` aus den Kisten (Patch in `MapObjects.cpp`, PR #33) |

Verglichen wurden Klasse, Position und Drehung aller `MapTile` und die Klassen aller vom Generator erzeugten Actors. Beim Client stehen Straße, Gehwege, Laternen und Fahrzeuge an denselben Stellen wie beim Host. Die Figur des Clients läuft darauf, der Host sieht dieselbe Position.

Offen:

- Bäume und Pflanzen aus PCG fehlten beim Client, gelöst in [PCG-Vegetation beim Client](#pcg-vegetation-beim-client-pcg).
- ~~Die Werte müssen über einen echten Kanal zum Client.~~ Erledigt, siehe [Gleiche Karte in der Mod](#gleiche-karte-in-der-mod-missionsstart).
- Die Sperre zählte rund 1.400 unterdrückte Child Actors, der Host repliziert weniger Objekte. **[Vermutung]** Ein Teil der Komponenten wird mehrfach erzeugt oder per Zufall ersetzt (`RandomChildActorSwapWrapper`). Fehlende Objekte waren im Bestand nicht zu sehen. Was außer Reichweite liegt, kommt erst bei Annäherung übers Netz.
- Nicht getestet: Tag 2 und spätere Karten, Bosskarten, ein Kartenwechsel per `servertravel` mit neuer Karte, Verbindungen über das Internet.

#### Doppelte PowerUp-Objekte (`powerup-duplikat`)

Stand: Blueprint-Referenzen, Disassembly und drei Spieltests am 03.11.2026, Build `26187885`.

- **[Belegt]** `ExecuteUbergraph_BP_PowerUpCrate` ruft `GameplayStatics.BeginDeferredActorSpawnFromClass`, `FinishSpawningActor` und `Actor.K2_AttachToActor` auf und legt das Ergebnis in `DestructablePowerUp` (`+0x390`) ab. Das ist der Spawn aus `ReceiveBeginPlay`.
- **[Belegt]** Die Kiste wird auf beiden Seiten gespawnt und hängt die neue `BP_ChaosDestructable_PowerUp_C` an sich. Beim Host repliziert das neue Objekt (`bReplicates=1`) zum Client. Beim Client spawnt die angekommene Kiste ein zweites, lokales Exemplar mit `Role=Authority`, das an keine Netzverbindung gebunden ist.
- **[Belegt]** Ohne Patch lag beim Client ein lokales PowerUp ohne zugehörige Kiste in der Welt. **[Vermutung]** Seine Kiste hatte die Netz-Reichweite verlassen und wurde beim Client gelöscht, das lokale PowerUp blieb übrig.
- **[Belegt]** Der Spike-Patch in `MapObjects.cpp` hängt sich in `UGameplayStatics::BeginDeferredActorSpawnFromClass` (`0x2A678F0`) ein. Beim Client gibt er für `BP_ChaosDestructable_PowerUp_C` aus einer `BP_PowerUpCrate_C` `null` zurück. `FinishSpawningActor` und `K2_AttachToActor` laufen dann ins Leere, `DestructablePowerUp` der Client-Kiste bleibt leer. Beim Host greift der Patch nie.

| Lauf | Host | Client |
|---|---|---|
| Ohne Patch, Mission über das Menü | 11 Kisten, 11 PowerUps | 3 Kisten, 4 lokale plus 4 replizierte PowerUps, eins davon ohne Kiste |
| Mit Patch, Mission über das Menü, danach Bewegung | 14 Kisten, 14 PowerUps, nichts unterdrückt | 1 Kiste, 1 repliziertes PowerUp, 1 lokale Kopie unterdrückt |
| Mit Patch, zweiter Lauf mit Bewegung und `servertravel` | 4 Kisten, 4 PowerUps, nichts unterdrückt | 3 Kisten, 4 replizierte PowerUps, 7 lokale Kopien unterdrückt, kein lokales Exemplar |

Im ersten Lauf mit Patch stürzte beim `servertravel` erst der Host bei `0x57CC398` und dann der Client bei `0x57D080C` ab. Das sind die bekannten Abstürze der Weiterreise, siehe [Inventar](../../research/spikes/a-connect/README.md#inventar-ursache-teilfix-und-verbleibende-grenze). Im zweiten Lauf mit gleichem Ablauf trat kein Absturz auf. Ein Zusammenhang mit dem Patch ist deshalb nicht erkennbar, aber auch nicht ausgeschlossen.

Nicht getestet: Zerbrechen einer Kiste und was der Client dabei sieht, das Einsammeln des PowerUps durch den Client, Kisten aus anderen Quellen (`BP_PowerUpCrateSpawner_C`, Airdrops). Ob die Client-Kiste ohne `DestructablePowerUp` etwas anders darstellt, ist offen (**[Vermutung]**: nein, Schaden und Zerbrechen laufen nur beim Host).

#### PCG-Vegetation beim Client (`pcg`)

Stand: Spike `Pcg.cpp` zusammen mit `MapGen.cpp`, Läufe über das Spielmenü am 03.11.2026, Build `26187885`, `RunSeed=20795`, Tag 1 oben.

**Ablauf beim Host:** Bäume, Büsche und Pflanzen einer Waldkarte kommen aus PCG. Der Sub-Generator `BP_Foliage_PCGVolumeSubGenerator_C` (native Klasse `UPCGVolumeGenerator`, Vtable `0x95626D8`) arbeitet in zwei Schritten:

1. Slot 85 (`0x59EE6A0`) spawnt `BP_PCGVolume_C` und wählt den Graphen. Er legt ihn als Soft-Verweis in `BiomeGraphToGenerate` (`+0x50`) ab.
2. Slot 86 (`0x59D95E0`) lädt den Graphen asynchron, startet PCG und meldet sich danach per Callback beim Kartengenerator.

- **[Belegt]** Mit `bUseGraphFromBiome` (`+0x28`) kommt der Graph aus dem Biom der aktuellen Route in der GameInstance. Die Route liegt ab `+0x2B0` (Einträge zu je `0x290` Bytes, Anzahl `+0x2B8`, Index `+0x2C0`), das Biom steht im Eintrag bei `+0x1A8`. Von dort nimmt der Generator `UBiomeDefinition::GraphToGenerate` (`+0x118`), Überschreibungen aus dem Generierungszustand und aus `BiomeMapGenerationOverrideProvider` haben Vorrang.
  Beim Host war das `Biome_Woods` mit `PCG_ForestSpawner_v2`.
- **[Belegt]** Beim Client ist die Route der GameInstance leer (Anzahl 0, Index −1). Slot 85 findet kein Biom, der Verweis bleibt leer, Slot 86 lädt nichts und PCG läuft nicht. Das Volume steht, aber ohne Instanzen.
- **[Belegt]** Mit übertragenem Graphen stimmten Anzahl, Mesh und Position aller Instanzen überein, die Baumart an derselben Stelle aber nicht immer. Jede ISM-Komponente würfelt `InstancingRandomSeed` (`+0x734`) beim Erzeugen, auch zwei Läufe des Hosts unterscheiden sich darin. Das Material wählt damit die Art je Instanz.

**Spike-Ersatz:**

- **Graph:** Der Host schreibt nach Slot 85 Kartenseed und Graph in `pcg.txt` im Befehlsordner des Spikes. Der Client setzt nach Slot 85 denselben Verweis, wenn seiner leer ist und der Seed passt. In zwei Läufen kam der Client 390 und 516 ms vor dem Host an diese Stelle. Er wartet dann im Spielthread, höchstens 15 s.
- **Seeds:** Nach der PCG-Erzeugung setzen beide Seiten den Seed jeder ISM-Komponente aus Mesh-Name, Instanzzahl und Summe der Positionen, unabhängig von der Reihenfolge der Instanzen. Danach `SetStaticMesh(nullptr)` und wieder `SetStaticMesh(Mesh)`, damit der Render-Zustand mit dem neuen Seed entsteht. Der Host sieht dadurch eine andere zufällige Verteilung der Arten als ohne Mod.

| Lauf | Profil | PCG-Instanzen Host / Client | Baumarten an derselben Stelle |
|---|---|---|---|
| Ohne Patch | `MGP_Forest_Roadstops` | 50.701 / 0 | – |
| Ohne Patch | `MGP_Forest_Campgrounds` | 90.414 / 0 | – |
| Graph übertragen | `MGP_Forest_Roadstops` | 80.399 / 80.399, 7 Komponenten mit gleichem Mesh und gleichen Positionen | teils verschieden, Seeds verschieden |
| Dazu Seeds | `MGP_Forest_Roadstops` | 77.590 / 77.590, gleiche Positionen | gleich, Seeds aller 7 Komponenten gleich |

Die Instanzzahl schwankt zwischen den Läufen, weil der Host je Lauf eine andere Karte erzeugte. Die feste Vegetation der `MetaBase` (`PCGVolume`) war schon ohne Patch auf beiden Seiten gleich, je 39.502 Instanzen.

Offen:

- **[Vermutung]** Die leere Route betrifft beim Client auch andere Werte aus dem Biom, etwa den Texturtausch (`BiomeTextureSwappingGenerator`), Gegnermaterialien und Wetter-Tags. Geprüft ist nur PCG. Die Route selbst auf den Client zu bringen gehört zu `rundenende`.
- Die Seeds wirken erst mit dem nächsten Sekunden-Tick, bis dahin können die Arten kurz abweichen. Die Kosten des neuen Render-Zustands sind nicht gemessen.
- **[Belegt]** Die erste Fassung von `TickPcg` las den Besitzer jedes Objekts vor der Klassenprüfung und ließ einmal einen Client abstürzen. Behoben in `last`, siehe [Last](#last-spike-d-last).
- Nicht getestet: andere Biome, Tag 2 und später, Bosskarten, Internet.

#### Gleiche Karte in der Mod (`missionsstart`)

Stand 05.11.2026, Build `26187885`, ein PC, zwei Instanzen, Lobby und Tunnel der Mod (`Run-Route.ps1 -Start`). Die Eingriffe aus
`MapGen.cpp` und `Pcg.cpp` stehen jetzt in `src/Game/MapPatches.cpp`. Die Werte gehen über den Kontrollkanal statt über Dateien
(`src/Sync/World/MapSync.cpp`, Typ `0x400`).

- **Host:** Nach `StartMapGeneration` liest er Seed, Profil (Paket und Name), Größe und Tags und vergibt eine zufällige Kennung. Nach
  Slot 85 des PCG-Generators kommt der Graph dazu oder „kein Graph“. Der Kontrollkanal schickt den Stand bei jeder Änderung und jede
  Sekunde; nach einem Kartenwechsel ohne neue Erzeugung schickt er „keine Karte“.
- **Client:** `StartMapGeneration` wartet, bis Werte mit einer noch nicht übernommenen Kennung da sind, und höchstens 5 s länger auf den
  Graphen. Jede Kennung gilt nur einmal, alte Werte passen so nie zur nächsten Karte. Ausnahme: Versucht das Spiel die Erzeugung in derselben Welt mit demselben Generator neu (`StartMapGenerationWithRetryAttempts`, `TryToRegenerate`), nimmt der Client dieselben Werte noch einmal. Kommen 60 s lang keine Werte, erzeugt der Client
  eine eigene Karte (Log `Karte: nach 60 s keine Werte vom Host`), statt ewig zu laden.
- **Child Actors und PCG-Seeds** wie im Spike. Die Seeds setzt die Mod nur zu zweit, allein bleibt die Vegetation wie ohne Mod.

| Lauf | Profil | Warten beim Client | Kacheln Host / Client | Ergebnis |
|---|---|---|---|---|
| Netzprofil Internet (120 ms ±30, 2 % Verlust), Tag 1 | `MGP_City_LittleItaly`, Tag `Rain` | 1.610 ms, davon die meiste Zeit auf den Graphen | 159 / 159 | `check_round` sauber, Inventare gleich, PCG-Graph und 7 Seeds übernommen |
| Ohne Netzprofil, Tag 1 | dasselbe | 2.015 ms | 159 / 159 | sauber |
| Netzprofil Internet, Tag 1 und 2 | Tag 2 `MGP_City` | 1.485 und 438 ms | 159 / 159, 63 / 63 | sauber, die zweite Karte mit neuer Kennung |
| Nur Spike zum Vergleich | `MGP_City_LittleItaly` | – | 159 / 159 | sauber |
| Nur Mod, ohne `spike.dll` (`-NoSpike`), Zufalls-Seed | `MGP_GolfCourse`, Profil beim Client nachgeladen | 1.109 ms | 96 / 96 | sauber, Wald und Baumarten im Spielbild gleich |

- **[Belegt]** Nicht replizierte Actors gleich bis auf Host-Logik (`BP_ChestLootSpot_C`, Loot-Kisten, `SeekingAIController`) und
  Laternen. Die Laternen fehlten im Abgleich teils beim Client, eine Minute später gab es auf keiner Seite mehr Laternen-Instanzen. Der
  Abgleich ist also ein Schnappschuss laufender Objekte, kein Unterschied der Erzeugung. Replizierte Objekte unterscheiden sich nur
  nach Netz-Reichweite.
- **[Belegt]** Im Spielbild stimmen Straßen, Gebäude, Fahrzeuge und Bus überein. Kleine Abweichungen blieben: ein Baum in anderer Art,
  ein anderes Dach, ein Pickup nur beim Client. **[Vermutung]** Zufällige Varianten einzelner Child Actors (`RandomChildActorSwapWrapper`)
  oder ein Objekt, das beim Host schon zerstört war. Kleine Fehler, siehe `opt-karte-details`.
- **Nicht geprüft:** zwei PCs, Bosskarten, Biome außer Stadt und Wald.
- Mit `-Mod` und dem Tunnel des Spikes (`-Tunnel Ip`, `P2p`, `None`) fehlt der Kontrollkanal, der Client erzeugt dann nach 60 s eine
  eigene Karte. `Start-Session.ps1` warnt davor, `Test-TwoPc.ps1 -Mod` bricht ab.

### Gegner und Pausen

- **[Belegt]** `AEnemySpawner` ist reine Host-Logik: Er repliziert nicht und nutzt Gegner über `RecycleArray` wieder. In der Testmission galt
  `EnemyCap=300`. `MaxSpawnedEnemies` lag beim aktiven Spawner bei 20.
- **[Belegt]** Pausen laufen über `UTimescaleManager` (ein Subsystem der GameInstance), `UPauseScreenManager` und
  `ADDMissionGameState::SetFreezeTime`. Coop-UI-Sitzungen tragen dazu `bBlocksGameplay`.
- **[Hypothese, durch neue Messung eingeschränkt]** Die Requestverwaltung des TimescaleManagers ist lokal; daraus folgt nicht, dass ihre Weltwirkung lokal bleibt. `TimeDilation`, `CinematicTimeDilation` und `PauserPlayerState` sind im Engine-SDK als Netzwerk-Properties markiert.
- **[Belegt, SDK und Laufzeit]** Aufgabe `pausen`: In einer direkt geladenen Mission mit aktivem Tutorialdialog hatte nur der Host einen `DialogComponent`-Zeitrequest und eine blockierende Coop-UI-Sitzung. Auf beiden Seiten waren aber `TimeDilation` etwa `0.0001` und ein `PauserPlayerState` vorhanden. Client-UI-Sitzung und Weltpause sind daher getrennt zu betrachten; die genaue Aufrufkette wurde nicht nachgewiesen.
- **[Belegt, Default-Objekte]** Das native und Blueprint-Inventarpanel haben `bCoopBlocksGameplay=true`, aber `PauseGameWhileOpen=false`. Der eine Schalter ersetzt nicht den anderen. Der Inventar-Methodentest fand keinen Animationscontainer; `RequestLevelUp` kehrte ohne neue nachweisbare Sitzung zurück. Normaler Level-up und Inventarablauf bleiben offen, siehe [Versuche](../../research/spikes/pausen/README.md).

**Nachtrag `pausen`, 03.11.2026 (Build `26187885`):**

- **[Belegt, isolierter Eingabeablauf]** Pausemenue → Inventar ansehen → Zurueck → Fortsetzen: Sitzungszahl auf der oeffnenden Seite `0 → 1 → 2 → 1 → 0`, Inventar ist Kind der Pausemenue-Sitzung. Auf Host und Client getrennt gemessen. Aktiver Zeitrequest bleibt beim `PauseScreenManager`; kein zweiter Inventar-Zeitrequest behauptet.
- **[Belegt]** Host-Pause: Faktor etwa `0.0001` und Pauser auf beiden Seiten. Client-Pause: nur Client-Faktor etwa `0.0001`, kein Pauser, Host bleibt bei Faktor 1. UI-Sitzungen werden in keinem der beiden Wege auf die Gegenseite uebertragen.
- **[Belegt]** Bei gleichzeitig offenen Pausemenues stellt Host-Fortsetzen den Client-Weltfaktor auf 1, obwohl dessen lokale blockierende Sitzung noch offen ist. Replizierte Weltpause ersetzt daher keine abgestimmte Verwaltung von Pausengruenden.
- **[Belegt, kontrollierter Aufnahmeweg]** 200 testweise am Host-Pawn erzeugte XP werden aufgenommen: Host Level 1 / 0.10 → Level 2 / 0.547264; Client bleibt Level 1 / 0. Vorher/nachher kein Request, keine UI-Sitzung, Faktor 1 und kein Pauser auf beiden Seiten. Keine anhaltende Level-up-Pause oder Upgradeauswahl in diesem Ablauf; kurze Effekte zwischen Snapshots nicht ausgeschlossen. Kein Nachweis eines bestimmten Gegnertods.
- **[Folgerung fuer die Umsetzung]** Client meldet Pausen-/UI-Wuensche an den Host; Host bestaetigt Gruende und gemeinsamen Weltzustand. Session-/Parent-IDs und blockierende Gruende getrennt von Weltzeit und XP/Level uebertragen. Disconnect-/Travel-Bereinigung bleibt Implementierungsarbeit. Details und abgegrenzte Fehlversuche im [Nachtrag](../../research/spikes/pausen/README.md#nachtrag-03112026-isolierte-ablaeufe).

### Gegner-Spawning und Pooling

Stand: Disassembly und Laufzeit-Messung, Build `26187885`. Mission über das Spielmenü, Host und Client mit dem Spike, Gegner aller 15 bis 18 Sekunden aus dem Speicher beider Seiten gezählt. RVAs in [Offsets](../OFFSETS.md#gegner).

**Zwei getrennte Mechanismen**

- **[Belegt]** Gegner laufen nicht über den `PoolManager`, sondern über den `AEnemySpawner` selbst.
  Die Spawn-Schleife `0x58CECE0` wählt per `FMath::RandRange` einen Spieler aus `SpawnedPlayers`. Dort liegt der bekannte `null`-Absturz bei `0x58CEDC7`.
  Danach räumt sie ungültige und gerade zerstörte Einträge aus `RecycleArray` (`+0x478`) und bestimmt je Gegner einen Spawnort.
  Ist `RecycleArray` nicht leer und der letzte Eintrag weiter vom Spieler entfernt als der neue Ort, nimmt sie diesen **lebenden** Gegner und versetzt ihn mit `PlaceCharacterOnGroundAtPosition` an den neuen Ort. Danach stößt sie seinen Controller neu an.
  Sonst spawnt sie mit `TrySpawnFreshEnemy` einen neuen Gegner.
- **[Belegt]** `RecycleArray` ist also kein Pool toter Gegner, sondern eine Liste zu weit entfernter Gegner, die nach vorn geholt werden. Wer Gegner einträgt, ist nicht gefunden: In `0x58A0000` bis `0x58D4000` schreibt nur die Initialisierung (`0x58A58E0`, VTable-Slot 213) in das Array, und die leert es.
- **[Belegt]** Getötete Gegner werden zerstört. In der Messung verschwanden beim Host 10 Gegner-Objekte und 10 neue entstanden, ohne Wiederverwendung. `RecycleArray` blieb in zwei Messungen leer, obwohl die Host-Figur umherlief. Zusammen waren das gut 5 Minuten, teils durch Tutorial-Hinweise pausiert, in einer Mission mit `MaxSpawnedEnemies=20`.
- **[Belegt]** Der `PoolManager` (World-Subsystem, auf beiden Seiten vorhanden) verwaltet Projektile, Schadenszahlen, Flächeneffekte, Drohnen und `EnemyChaosDestructionProxyActor`.
  Beim Host bleiben Projektile nach dem Einsatz als versteckte Objekte (`bHidden`) bestehen und werden wiederverwendet. Beim Client hat der Pool keine Einträge.

**Verhalten beim Client**

| Messung | Host | Client |
|---|---|---|
| Gegner vor dem Tod von 10 Gegnern | 20 | 20 |
| Rund 18 Sekunden danach | 20 (10 neu) | 30, davon 10 mit `bActorIsBeingDestroyed` |
| Rund 34 Sekunden danach | 20 | 20 |
| Projektile | 2, versteckt und wiederverwendet | 3 bis 4 Proxies, versteckt, 2 bleiben mit `bActorIsBeingDestroyed` über 9 Sekunden stehen |
| `EnemyChaosDestructionProxyActor`, `DamageNumberActor` | Vorhanden, gepoolt | Fehlen |

- **[Belegt]** Tote Gegner bleiben beim Client noch rund 15 Sekunden als Objekte stehen, markiert als „wird zerstört“. Das erklärt die abweichenden Gegner-Zähler (30 gegen 48) aus dem Spike.
- **[Belegt]** Gepoolte Projektile kommen beim Client als `SimulatedProxy` an, ihr verstecktes Zurücklegen in den Pool repliziert über `bHidden`. Ein Projektil des Hosts bleibt also ein langlebiger Actor-Kanal und wird nicht für jeden Schuss neu angelegt.
- **[Belegt]** Effekte beim Gegnertod und Schadenszahlen sind gepoolte, nicht replizierte Actors des Hosts. Darum sieht der Client sie nicht. Das ist die Ursache für „Blut- und Treffereffekte nur beim Host“.
- **[Hypothese]** Das Versetzen lebender Gegner aus `RecycleArray` ist für die Replikation unkritisch: Es ist ein normaler Positionssprung eines replizierten Pawns, der Client sieht einen Teleport.
  Kritisch wäre es nur, wenn das Spiel dabei Zustand zurücksetzt, der nicht repliziert. Das trat in der Messung nicht auf.
- **[Hypothese]** Mit zwei Spielern ist der Abstand zum Spieler beim Recycling nur gegen den zufällig gewählten Spieler geprüft. Gegner nahe dem anderen Spieler könnten also weggeholt werden. Das ist für die Spielbarkeit vermutlich nebensächlich.

### Ein Gegnertyp synchron (`gegnertyp`)

Stand 06.11.2026, Build `26187885`, eine Sitzung `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode` und `Run-Route.ps1 -Days 1 -StayLast`,
Tag 1 mit `BP_StandardEnemy_C` als einzigem Gegnertyp. Gemessen lesend mit `tools/spike/enemy_sync.py` (je Viertelsekunde,
Objektliste je Sekunde neu) und dem Desync-Melder.

- **[Belegt]** Spawn und Tod laufen über die native Actor-Replikation, ohne eigenen Code. Der Host entscheidet allein
  (`AEnemySpawner`, Schaden, Tod), der Client sieht die Gegner als `SimulatedProxy`. Bildpaar Host/Client: dieselben Gegner an
  denselben Orten; beim Client fehlen nur die gepoolten Tod-Effekte (`opt-blut`, `vfx-sound`).
- **[Belegt]** Tod: In fünf Messungen von 90 bis 360 s starben beim Host 48, 155, 111, 139 und 186 Gegner, beim Client 48, 150,
  111, 139 und 178. Zugeordnete Tode kommen beim Client im Median ohne messbare Verzögerung an (unter 0,25 s), höchstens 2,9 s später.
- **[Belegt]** Spawn: Ohne Welle kommen neue Gegner im selben Messschritt an (70 von 70 zugeordnet, keiner über 2 s). Unter
  `!wave`-Last erscheinen einzelne neue Gegner beim Client bis rund 8 s später, sie spawnen am Rand des Bildes. Das steht als
  `opt-gegner-spawnverzug`. Fehlende Zuordnungen und Tode in der Zählung des Werkzeugs sind vor allem Gegner, die zwischen zwei
  Neuaufnahmen der Objektliste entstehen und sterben; die Proben beider Seiten liegen nicht im selben Frame.
- **[Belegt]** Gegner-HP repliziert beim Client nicht: `CommonAttributeSet` (`Actor+0x700`) steht dort auf 0/0, beim Host auf 50/50.
  `OnRep_Health` läuft für Gegner also nie, ein lokaler Auslöser „HP 0“ wäre falsch. Lebensleisten, Treffer und Tod brauchen den
  Wert beim Client bisher nicht.
- **[Belegt] Ursache von `opt-gegnerzahl`:** Getötete Gegner tragen auf **beiden** Seiten bis zur Garbage Collection noch
  `bActorIsBeingDestroyed` (Host zum Beispiel 11, Client 12 gleichzeitig). Sie sind schon aus `Level->Actors` entfernt und
  unsichtbar. Zählungen über das Objekt-Array (`objects.py`) schließen sie ein und schwanken mit dem GC-Zeitpunkt. Die Zählung
  des Desync-Melders über `Level->Actors` war in 24 von 40 Halbsekunden-Proben gleich, in ruhigen Phasen durchgehend (25/25).
  Ausblenden toter Gegner ist darum nicht nötig.
- **[Belegt] Desync-Melder mit Gegnerzahl:** Im Lauf mit `desync_ignore_enemies=false` (rund 6 min, eine Welle) kein Alarm,
  „offen Gegner“ jeweils wenige Sekunden. Ein zweiter Lauf (rund 6 min, eine Welle) bestätigte einmal 31 zu 30 Gegner für etwa
  2 s, dann wieder OK: ein spät replizierter Spawn. Seitdem ist die Gegnerzahl standardmäßig im Abgleich und braucht 8 statt
  3 Bestätigungen (rund 16 s). Abnahmelauf damit: rund 7 min, zwei Wellen, 221 Spawns und 186 Tode beim Host, kein Alarm, kein
  Absturz, auf beiden Seiten 25-mal „OK … Gegner“ im Log.
- Nicht geprüft: andere Gegnertypen, Bosse und Boss-Phasen (`gegner-alle`), Latenz über das Internet, Reconnect. Eigene
  Nachrichten oder Dateien in `src/Sync/Enemies` gibt es nicht, die Entscheidung steht in dessen README.

## Kamera und Sichtbereich

Stand: Disassembly und Laufzeit, Build `26187885`. Mission über das Spielmenü mit dem Spike, Werte aus dem Speicher beider Instanzen. RVAs in [Offsets](../OFFSETS.md#kamera).

**Was `AllPlayerFramingCamera` macht**

- **[Belegt]** `BP_PlayerCameraActor_C` (Basis `AAllPlayerFramingCamera`) ist eine Kamera für alle Spieler. Sie holt die Figuren aus `GameMode->SpawnedPlayers` und rahmt sie gemeinsam ein.
  Werte der Mission: `MaxMovementDistance=250`, `UseZoomOutAtEdge=1`, `ZoomOutDistance=750`, Spring-Arm 8750, FOV 40, geglättete Position.
- **[Belegt]** Am Kamera-Actor hängt `UInViewportMovementRestrictor`. Er bremst Spieler ab 60 % des Weges vom Bildmittelpunkt zum Rand und stoppt sie bei 90 %, in alle vier Richtungen. Die Spieler können sich also nicht weiter trennen, als ein Bild zeigt. Das ist der Kern des lokalen Coop.
- **[Belegt]** Beim Host ist die gemeinsame Kamera das ViewTarget beider Controller. Der `PlayerCameraManager` des Remote-Controllers wird beim Host aber nicht berechnet (`POV` bleibt `(0, 0, 0)`).
- **[Belegt]** Beim Client läuft eine eigene Instanz derselben Kamera auf den replizierten Figuren, mit dem Spike-Patch für den fehlenden `GameMode`. Sie stand im Test rund 490 Einheiten neben der des Hosts. Bei etwa 6000 Einheiten Bildhöhe sind das unter 10 % des Bildes, durch Glättung und Verzögerung der replizierten Positionen.

**Spawnen an den Viewport-Rändern**

- **[Belegt]** Beide `AEnemySpawner` der Mission haben `UseViewportEdgesForSpawningPositions=1` und keine Einschränkung der Ränder. Die Ränder kommen aus `CalculateViewportEdgesInWorldSpace` (`0x5B02DD0`).
- **[Belegt]** Diese Funktion läuft über alle Controller in `SpawnedPlayers`, nimmt jeweils deren Kamera-Komponente und projiziert die vier Bildecken auf den Boden (`0x5B028D0`: `GetViewportSize` und viermal `DeprojectScreenPositionToWorld`).
  Je Ecke behält sie die am weitesten außen liegende. Das Ergebnis ist also ungefähr die Vereinigung aller Spieler-Ansichten.
- **[Belegt]** Die Projektion prüft nicht, ob es einen Viewport gibt. Für einen Remote-Controller ohne `LocalPlayer` liefert `GetViewportSize` nichts, und die Projektion scheitert.
- **[Hypothese]** Für einen Remote-Controller entsteht deshalb kein sinnvoller Beitrag, und es zählt nur die Ansicht des Hosts. Bei gemeinsamer Kamera ist das egal, weil beide dasselbe Bild haben.
  Bei getrennten Kameras spawnen Gegner nur an den Rändern des Host-Bildes. Beim Client können sie dann mitten im Bild erscheinen, oder er bekommt in seiner Gegend gar keine.
- **[Belegt]** Die Spawn-Schleife wählt den Zielspieler zufällig aus `SpawnedPlayers` (siehe [Gegner-Spawning](#gegner-spawning-und-pooling)). Die Gegnerzahl (`MaxSpawnedEnemies`) gilt für beide Spieler zusammen.

**Entscheidung vom 03.11.2026:** Auf ausdrückliche Vorgabe des Projektverantwortlichen gilt vorerst **Option A: gemeinsame Kamera** für den ersten spielbaren Stand. Ursprünglicher Zoom und Bewegungsbegrenzung bleiben erhalten. Umgesetzt und geprüft mit `kamera-code`, siehe [Gemeinsame Kamera in der Mod](#gemeinsame-kamera-in-der-mod-kamera-code). Getrennte Kameras (Option B) sind als optionales Zukunfts-TODO erfasst und keine Voraussetzung für diesen Stand.

**Bewertete Optionen**

| Option | Vorteile | Nachteile |
|---|---|---|
| A: Gemeinsame Kamera wie im lokalen Coop | Entspricht dem Spieldesign: Zoom, Bewegungsgrenze und Spawnen an den Rändern passen ohne Änderung. Läuft heute schon mit dem Spike-Patch. Kein zusätzlicher Netzwerkverkehr | Beide Spieler sind aneinander gebunden wie am selben Bildschirm. Die Client-Kamera ist eine eigene Berechnung und kann leicht abweichen. Wegen der Latenz sieht der Client den Rand anders als der Host |
| B: Getrennte Kameras je Spieler | Volle Freiheit, jeder sieht seine Umgebung, mehr Platz auf der Karte | Bewegungsgrenze abschalten, Kamera beim Client und beim Host je Spieler neu bauen. Spawnen an den Rändern kennt nur den Host-Viewport, der Client müsste seine Ansicht melden (eigener Sync), oder das Spawnen bekommt einen eigenen Ersatz. Gegnerzahl und Schwierigkeit sind für einen gemeinsamen Bereich ausgelegt |
| C: Gemeinsame Kamera mit gelockerter Grenze | Wenig Aufwand: Restrictor-Zonen und `ZoomOutDistance` anpassen, mehr Abstand möglich | Bleibt ein gemeinsames Bild. Stärkeres Herauszoomen macht alles kleiner, Spawnen und Sichtbarkeit bleiben an das gemeinsame Bild gebunden |

**Empfehlung:** Option A für den ersten spielbaren Stand. Sie ist schon lauffähig, braucht keine neuen Systeme und passt zu Spawnen, Zoom und Bewegungsgrenze des Spiels.
Den Abgleich der Client-Kamera mit der des Hosts nur angehen, falls die Abweichung im Spiel stört. Option C kann danach als Feinschliff kommen. Option B erst, wenn das Team ausdrücklich freie Bewegung will, denn sie zieht einen eigenen Sync der Viewports nach sich.

### Gemeinsame Kamera in der Mod (`kamera-code`)

Stand 05.11.2026, Build `26187885`, ein PC, Lobby und Tunnel der Mod, Tag 1, nur Mod-Patches (`CameraPatches.cpp`: Kamera-Spieler aus der
`PlayerArray`, gemeinsame Kamera als ViewTarget, Restrictor mit nachgetragenem GameState). Gemessen alle 0,25 s auf beiden Seiten:
Figuren, `BP_PlayerCameraActor_C`, Spring-Arm-Länge und Sichtfeld. Die Figuren liefen per Tastendruck auseinander, jeweils eine Seite
nach der anderen.

| Lauf | Kamera Host / Client | Bewegungsgrenze | Zoom |
|---|---|---|---|
| Ohne Netzprofil | höchstens 21 Einheiten auseinander | Client-Figur hielt 1.620 Einheiten neben der Kameramitte, Host-Figur 1.621 in der Gegenrichtung | Arm 8000, Sichtfeld 40 auf beiden Seiten |
| Netzprofil Internet (120 ms ±30, 2 % Verlust) | höchstens 28 Einheiten auseinander | quer wieder ±1.620, hoch und runter beide bei ±850; Abstand der Figuren auf beiden Seiten bis auf 21 Einheiten gleich | unverändert, auf beiden Seiten gleich |

- **[Belegt]** Der Restrictor stoppt die Figur des Clients beim Client und die des Hosts beim Host, symmetrisch zur gemeinsamen
  Kameramitte. Keiner kann aus dem gemeinsamen Bild laufen. Im Spielbild zeigen beide Seiten denselben Ausschnitt.
- **[Belegt]** Ein eigener Abgleich der Client-Kamera mit dem Host ist nicht nötig: Die Abweichung bleibt auch mit Latenz unter 30 Einheiten
  bei rund 3.300 Einheiten Abstand der Figuren.
- Nicht gesondert beobachtet: das Herauszoomen am Rand (`UseZoomOutAtEdge`), der Arm blieb in beiden Läufen bei 8000. Nicht geprüft: zwei
  PCs, spätere Tage. Kleine Bildunterschiede sind Kartendetails (`opt-karte-details`) und Host-Effekte (`opt-blut`).

### ViewTarget beim Client (`kamera-viewtarget`)

Stand: Spieltest am 04.11.2026, Build `26187885`, ein PC über Loopback, Route über das Spielmenü mit Seed `20795`.

- **[Belegt]** Vorher schaute der Client in der Mission nicht durch die gemeinsame Kamera, sondern aus der eigenen Figur: ViewTarget des lokalen Controllers war `BP_DD_Character_C`, die Blickposition lag 64 Einheiten über der Figur. Im Bild sah man nur Boden aus der Nähe. Der Host schaute die ganze Zeit korrekt durch `BP_PlayerCameraActor_C`.
- **[Belegt]** Ursache im Spike: `ViewThroughSharedCamera` nahm den ersten `BP_DDPlayerController_C` im Objekt-Array. Kurz nach einem Kartenwechsel lebt der alte Controller ohne `LocalPlayer` noch und steht davor. Die 15 Wiederholungen landeten an ihm, das Log meldete trotzdem „Kamera: gesetzt“. Danach griff auch `!cam` nicht mehr, weil nur eine neue Kamera die Wiederholungen neu startete.
- **Fix in `Camera.cpp`:** nur Controller mit `LocalPlayer` (`+0x348`) und die Kamera aus `PersistentLevel` der aktuellen Welt. Jede Sekunde prüft der Spike das ViewTarget (`PlayerCameraManager+0x340`) und setzt es nur, wenn es nicht die Kamera ist. Das Log nennt das vorherige Ziel.
- **[Belegt]** Mit dem Fix: Je Weltwechsel genau ein „Kamera: gesetzt, vorher BP_DD_Character_C“, also beim Betreten von MetaBase, Tag 1 und Tag 2. Danach blieb das ViewTarget die Kamera. Die Blickposition des Clients war gleich der des Hosts, die Bilder fast gleich. Lief die Client-Figur 2,5 s, folgte die Client-Kamera ruhig und lag höchstens rund 10 Einheiten neben der des Hosts.
- Nicht geprüft: weitere Tage, Internet, Mission → MetaBase.

### Dodge beim Client (`bewegung`)

Stand 05.11.2026, Build `26187885`, ein PC, Mod über die Lobby, Netzprofil Internet (120 ms, 2 % Verlust), Tag 1. Gemessen mit
lokalen, nur lesenden Testskripten alle 20 ms, die Dodges hat ein Mensch in beiden Fenstern ausgelöst.

- **[Belegt]** Der Dodge ist `GA_Dash_C` (`LocalPredicted`, eine Instanz je Ausführung). Für etwa 0,12 bis 0,16 s setzt er an der
  Bewegungskomponente `GroundFriction` 0 und `GravityScale` 20, schiebt die Figur mit Tempo 6500 an
  (`UAbilityTask_ApplyRootMotionConstantForce`) und stellt beides danach zurück (`RestoreBeforeDashSettings`).
- **[Belegt] Client ohne Trägheit:** Beim Host kamen die Werte nach jedem Dodge zurück. Beim Client nach drei Dodges nicht mehr: Reibung 0
  und Schwerkraft 20 blieben stehen, jeder weitere Dodge rutschte bis zu 2,3 s mit sinkendem Tempo weiter. In einer zweiten Messung trat
  das nicht auf. Beim Host lief der Dodge des Clients jeweils mit (Spec-ActiveCount 0/1), seine Kopie der Client-Figur änderte die
  Werte aber nie. **Vermutung:** Endet die vorhergesagte Fähigkeit beim Client über eine Bestätigung oder Ablehnung des Hosts statt über
  ihre Aufgabe, fehlt das Zurückstellen; mit Ping häufiger.
- **[Belegt] Host-Figur friert beim Client ein:** Nach einem Dodge des Hosts stand seine Kopie beim Client in `MOVE_None` oder
  `MOVE_Falling` mit Tempo 6500 und bewegte sich nicht mehr, obwohl `ReplicatedMovement.Location` den richtigen Host-Ort trug. Ursache: Der
  Host stand danach auf `BP_Fog_Edge_BASE_C`, einer beweglichen, nicht replizierten Unterlage. Die Engine repliziert den Ort dann relativ
  zur Unterlage (`ReplicatedBasedMovement`, `bServerHasBaseComponent`=1); beim Client ist `MovementBase` leer, und die Kopie wartet ohne
  Ende darauf. Zeitlich fiel das zweimal mit einer Weltpause durch ein Item-Panel zusammen; **Vermutung:** Der Dodge schob den Host an
  den Rand, die Pause selbst ist nicht die Ursache.
- **[Belegt] Nebenbei:** Beim Client stehen `MaxWalkSpeed` und `MaxAcceleration` beider Figuren auf 600 und 2048, beim Host auf 630 und
  2205 (`opt-tempo-upgrades`). Beim Host hatte die Kopie der Client-Figur zeitweise nur ein Zehntel davon.

**In der Mod** (`src/Game/MovementPatches.cpp`, nur Client, jeder Frame, Figurenliste je Sekunde):

| Fall | Reparatur |
|---|---|
| Eigene Figur länger als 0,75 s auf Reibung 0 und Schwerkraft 20 | Werte aus dem Klassen-Defaultobjekt der Bewegungskomponente zurück |
| Fremde Figur steht auf einer Unterlage, die der Client nicht kennt | Jeden Frame weich zum replizierten Ort, mit dem replizierten Tempo höchstens 150 ms vorausgerechnet; Tempo und Modus übernommen, ab 6 m Abstand Sprung |
| Fremde Figur 0,5 s in `MOVE_None` oder mehr als 3 m neben dem replizierten Ort | Ort, Tempo und Modus aus der Replikation |

Im Spiel danach: Der Host dodgte an den Rand und in Items, seine Figur folgte beim Client (Log „folge dem Host-Ort“, „Engine übernimmt“,
wenn die Unterlage wieder bekannt ist). Mit Vorausberechnung bestätigt der Mensch „passt“, vorher „etwas laggy“. Kein Absturz, Inventare
gleich. **Nicht geprüft:** zwei PCs, Blickrichtung gesondert (nur im Spielbild mitgesehen). Sauberer wäre, wenn der Host bei einer nicht
replizierten Unterlage gleich absolut repliziert; dann übernähme die Glättung der Engine. Das braucht einen Eingriff in die Replikation
des Characters und ist nicht umgesetzt.

### Dodge des Clients beim Host (`ausweichen-client`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod über die Lobby, Netzprofil Internet (120 ms, 2 % Verlust), Tag 1. Gemessen mit
lokalen, nur lesenden Testskripten und einem vorübergehenden Protokoll in der Mod, die Dodges hat ein Mensch ausgelöst.

- **[Belegt] Symptom:** Ein kurzer Druck auf die Leertaste lief beim Client wie beim Host. Bei gehaltener Leertaste rutschte die Figur
  weit wie auf Eis, und der Client konnte ohne Grenze ausweichen, obwohl jeder Spieler nur zwei Ladungen Ausdauer hat, die sich langsam
  wieder füllen. Die Anzeige sprang kurz nach unten und sofort wieder voll.
- **[Belegt] Ursache:** `GA_Dash_C` liest die Laufrichtung über `DDPlayerController.GetLastNormalizedMovementInput`
  (`+0x910`). Die setzt nur die lokale Eingabe. Beim Host steht sie für den Controller des Clients immer auf (0, 0), sein eigener
  Controller-Code überschreibt sie jeden Frame. Der Dodge bricht beim Host darum vor Kosten (`GE_DashCost`) und Schub ab. Beim Client
  rollt die Vorhersage die Kosten zurück: unbegrenzte Ausdauer. Gehaltene Leertaste kettet vorhergesagte Dodges, deren
  „Vorher“-Werte schon die Dodge-Werte (Reibung 0, Schwerkraft 20) sind, daher das Rutschen.
- **[Belegt]** Beim Host sind Tempo und Beschleunigung der Client-Figur fast immer 0. Verlässlich ist nur ihr replizierter Ort.
- **[Belegt]** Ein Dodge aus dem Stand bricht auch beim Host ab (Eingabe 0). Das ist das normale Verhalten und bleibt so.
- **Gescheitert:** Die Laufrichtung jeden Frame in `+0x910` schreiben. Der Host überschrieb sie im selben Frame wieder mit (0, 0), der
  Dodge des Clients brach weiter ab (Protokoll „activate … task=false input=(0.00,0.00)“).

**In der Mod** (`src/Game/MovementPatches.cpp`, nur Host): Je Tick misst die Mod alle 50 ms die Ortsänderung jeder Figur, die ein
Client steuert. Startet `GA_Dash_C.K2_ActivateAbility` für diese Figur, trägt der ProcessEvent-Hook direkt vorher die daraus
geschätzte, normierte Laufrichtung in `+0x910` ein (Eingabe (X, Y) läuft in Weltrichtung (Y, X)). Das Tempo muss über 50 Einheiten
je Sekunde liegen und gilt noch 200 ms, weil der Ort in Schüben ankommt. Danach führt der Host den Dodge nativ aus: Kosten, Schub, Ende.
Die Ausdauer des Clients repliziert wie gewohnt, eine eigene Nachricht gibt es nicht. Die Figur der Fähigkeit erkennt die Mod am
Outer der Instanz (Figur oder ihr PlayerState).

Im Spiel danach: Protokoll beim Host 5 von 5 Client-Dodges mit Aufgabe und Richtung. Der Mensch bestätigt: Weite und Abbremsen wie
beim Host, Ausdauer wird verbraucht und lädt nach, gehaltene Leertaste rutscht nicht mehr. **Nicht geprüft:** zwei PCs, mehr als
ein Client.

- **[Beobachtet] Nebenbei:** Der Tod einzelner Spieler funktioniert, die Runde endet erst, wenn alle Spieler tot sind.
- **[Beobachtet] Nebenbei:** Dodgt der Client in einen Airdrop, stürzt er manchmal in `InventoryPanel.SetupInventory` ab
  (`InventoryComponent` an `+0x370` leer), nicht reproduzierbar. Steht als `airdrop-dodge-absturz`.
  **[Belegt, Disassembly]** `SetupInventory` (`0x5A8BAB0`) reicht `+0x370` ohne Prüfung an `0x59635B0` weiter. Keiner der acht
  direkten Aufrufer prüft es vorher, mehrere sind Ereignis-Handler des Panels. **[Vermutung]** Ein solches Ereignis feuert beim Client,
  bevor das Panel sein Inventar hat. Seit `airdrop-dodge-absturz` lässt die Mod `SetupInventory` ohne Inventar aus und schreibt
  „SetupInventory ohne Inventar ausgelassen“ mit der RVA des Aufrufers ins Log, damit der Weg beim nächsten Auftreten belegt ist.

### Dodge im Zwei-PC-Test (`dodge-client-live`)

Stand 06.11.2026, Auswertung der archivierten Mod-Logs aus den beiden oben
beschriebenen Live-Sitzungen, ohne neuen Spielstart:

- **[Belegt, Client, zweite Sitzung]** 29 Meldungen ueber zurueckgesetzte
  Dodge-Werte zwischen 18:58:34 und 19:13:58 UTC. Im Kampf ab 19:10 treten sie
  wiederholt auf, einmal schon nach 801 ms erneut. Der lokale Rueckfall-Fix
  fehlt also nicht; wiederholtes Ruecksetzen ersetzt aber kein korrektes
  natives Ende und beweist keinen Ausdauerverbrauch.
- **[Belegt, Code]** Die bisherige Host-Meldung erscheint nach erfolgreichem
  Schreiben der Richtung nur einmal je Figur. Auch der Nullvektor wird
  erfolgreich geschrieben: Fehlt eine gemessene Bewegung oder ist sie aelter
  als 200 ms, bleibt die Richtung (0, 0). Diese Meldung belegt weder eine
  gueltige Richtung fuer jeden Dodge noch Ausdauerkosten oder Ability-Abschluss.
- **[Grenze]** Host-Log der ersten und Client-Log der zweiten Sitzung sind
  kein zeitgleiches Paar. Aus ihnen laesst sich nicht entscheiden, ob der
  jeweilige Host eine veraltete Richtung liefert, der native Dodge anders
  abbricht oder das Wiederherstellen beim Client fehlschlaegt. Eine Aenderung
  von Richtungshaltezeit, Ausdauer oder Dodge-Ende waere noch unbegruendet.

**Diagnose im Arbeitsstand:** `MovementPatches.cpp` meldet jetzt jede erkannte
Client-Aktivierung beim Host mit laufender Nummer, tatsaechlich geschriebener
Richtung, Bewegungs-/Probenalter, Grund fuer eine Nullrichtung und
Schreibergebnis. Eine nicht zugeordnete Figur wird separat gemeldet, die
gefundene `GA_Dash`-UFunction einmal je Welt. Der Client zaehlt erfolgreiche
Ruecksetzungen mit Dauer und den alten Reibungs-/Schwerkraftwerten. Keine neue
Nachricht, kein neuer Hook, keine neuen Offsets; native Vorhersage, Kosten und
die bisherige Richtungsregel bleiben unveraendert. Die Meldung
`Client-Dodge beim Host vorbereitet` bedeutet ausdruecklich **nicht erfolgreich
ausgefuehrt**.

**Ohne Spiel geprueft:** Release-Build mit `Build-Mod.ps1 -Test`: 192 C++-Tests
(davon 59 Game-Tests) und 140 Python-Tests bestanden. Die neue reine Diagnose-
Regel prueft insbesondere gueltige Richtung bei 200 ms, veraltete Richtung ab
201 ms, fehlende Bewegung und Uebereinstimmung mit dem geschriebenen Vektor.
`task_status.py check` und `git diff --check` bestehen. Der erste Gesamtaufruf
wurde nach erfolgreichem Build am 120-s-Werkzeuglimit abgebrochen; der erneute
vollstaendige Lauf mit groesserem Zeitbudget bestand. Keine neue Spielabnahme.

**Naechste Abnahme auf zwei PCs:** identischen Arbeitsstand verwenden und beide
Logs derselben Sitzung sichern. Zuerst zehn getrennte Dodges beim Client mit
vorheriger Bewegung, dazwischen Ausdauer nachladen lassen; danach Gegenprobe
mit gehaltener Leertaste, Richtungswechsel unmittelbar vor dem Dodge und ein
Dodge aus dem Stand (natives Abbrechen bleibt erlaubt). Je Versuch Richtung,
Ausdauerverbrauch und -regeneration, Weite und Abbremsen beobachten und mit
dem Host vergleichen. Nullrichtungen/Schreibfehler und Client-Ruecksetzungen
zeitlich zuordnen. Nach Rundenwechsel wiederholen, um Welt-Neuzuordnung zu
pruefen. Erst mit erklaerter Ursache und zehn Dodges ohne Rutschen und mit
Ausdauer wie beim Host ist `dodge-client-live` erledigt.

**Ursache und Fix, 07.11.2026** (`dodge-client-fix`, Build `26187885`, ein PC, Mod über die Lobby, Netzprofil
Internet, Tag 1). Gemessen mit einem vorübergehenden Protokoll jedes `GA_Dash`-Ereignisses auf beiden Seiten
(`K2_ActivateAbility`, `K2_CommitExecute`, Rückruf der Aufgabe, `K2_OnEndAbility`) und lesend beim Host; die Dodges
löste ein Testskript aus (Richtungstaste halten, dann Leertaste).

- **[Belegt] Ursache:** Die Richtung, die der Host aus der Ortsänderung schätzt, weicht in beide Richtungen vom
  echten Dodge des Clients ab. (1) Der Client dodgt, die Schätzung ist veraltet (`Bewegungsalter=219 ms`): Der Host
  schreibt (0, 0), seine Instanz endet ohne `K2_CommitExecute`, der Client bucht die Kosten nur vorhergesagt und bekommt
  sie zurück; seine Dodge-Werte blieben dabei länger stehen (333 statt 135 ms). (2) Der Client bricht ab (sechs
  Aktivierungen ohne Commit, Eingabe (0, 0)), der Host schätzt „in Bewegung“, bucht Ausdauer und schiebt die Figur.
  In den Sitzungen vom 06.11. hing so schon der erste Client-Dodge genau 750 ms nach der Host-Meldung.
- **[Belegt]** Die Engine liefert die Eingabe des Clients beim Host nicht: Beschleunigung (`+0x338`) und Tempo der
  Client-Figur standen beim Host während Laufen und Dodge des Clients auf 0, die Laufrichtung im Controller ebenso.
  Eine native Quelle gibt es also nicht.
- **[Belegt]** Der Vorhersageschlüssel der Aktivierung (`CurrentActivationInfo.PredictionKeyWhenActivated.Current`)
  ist bei Client und Host gleich, er zählt je Sitzung hoch (1, 2, 3 …).
- **[Belegt] Abgebrochener Dodge:** Endet `GA_Dash` nicht über seine Aufgabe (der Host lehnt eine verkettete
  Aktivierung bei gehaltener Leertaste ab, oder die Aktivierung kommt beim Host erst nach dem Ende beim Client an,
  einmal 214 ms Verzug), stellt es Reibung und Schwerkraft nicht zurück. Der nächste Dodge übernimmt dann 0 und 20 als
  „vorher“. Das betrifft beim Client die eigene Figur und beim Host seine Kopie der Client-Figur.

**Fix (lokal zuerst, minimal geteilt):** Der Client meldet je eigener Aktivierung genau die Eingabe, die sein `GA_Dash`
liest, mit dem Vorhersageschlüssel (`0x500`, [Protokoll](../CONTROL_PROTOCOL.md#dodge-richtung-mod-kompatibilität-8)). Der
Host trägt sie vor dem nativen Start ein; ist die Meldung noch unterwegs, hält er die Aktivierung höchstens 250 ms an.
Die Schätzung bleibt nur Rückfall. Kosten, Schub, Ende und Ausdauer bleiben nativ beim Host. Der Client setzt die
Dodge-Werte sofort zurück, sobald kein eigener Dodge mehr läuft, und vor jedem neuen Dodge; der Host seine Kopie der
Client-Figur nach 750 ms. Die alte Zeitgrenze von 750 ms bleibt beim Client als Rückfall.

**Im Spiel danach (ein PC, Internet-Profil):** 10 von 10 getrennten Client-Dodges kamen beim Host mit der Richtung des
Clients an (Schlüssel 1 bis 10), meist nach 15 bis 47 ms Halt, weil das Spielpaket die Meldung überholte. Kein
Rückfall auf die Schätzung, keine Rücksetzung beim Client. Nach zwei schnellen Dodges startete der Client keinen
dritten, die Ausdauer lud langsam nach, ohne zurückzuspringen. Richtung und Leertaste gleichzeitig: richtige Richtung.
Aus dem Stand: elf Aktivierungen mit (0, 0) auf beiden Seiten, kein Commit. Gehaltene Leertaste: eine vom Host
abgelehnte Aktivierung, Werte beim Client nach 164 ms statt 750 ms zurückgesetzt. Nebenbei stürzte der Client einmal
beim Öffnen einer Airdrop-Auswahl in `InventoryPanel.SetupInventory` ab (`0x5A8BB36`), das ist
`airdrop-dodge-absturz` und nicht dieser Weg. **Nicht geprüft:** zwei PCs über echtes Internet, Gefühl von Weite und
Abbremsen durch einen Menschen, mehr als ein Client.

### Tod des Clients (`tod-client`)

Gemeldet aus dem Live-Spiel auf zwei PCs am 07.11.2026: Beim Host blieb eine tote Client-Figur liegen, beim Client ließ sie
sich weiter steuern. Untersucht am selben Tag, Build `26495302`, ein PC, nur die Mod (`-NoSpike`, auf diesem Build gibt es
keinen Spike und keine Cheats), Tag 1. Ein Mensch spielte die Tode, eine lesende Probe las alle 0,5 s beide Figuren in beiden
Instanzen über die Reflexion (HP, Tempo-Attribut, `MaxWalkSpeed`, Ort, Tempo).

- **[Belegt] Tod heißt im Spiel niedergestreckt, nicht gesperrt.** Der Host setzt beim Tod das replizierte Attribut
  `UCommonAttributeSet.MovementSpeed` von 630 auf ein Zehntel (35 bis 63), die Figur kriecht. An der Todesstelle legt er den
  replizierten Lootspot `BP_EnvironmentObjectLootspot_ReviveVariant_C` an, dazu `BP_Revive_Player_Interactable_C` (nicht
  repliziert). Steht der andere Spieler lange genug dort, füllt sich ein Balken, die Figur steht mit halben HP wieder auf.
  Stirbt der letzte Spieler (`LastOneToDie`), folgt die Niederlage wie unter [Niederlage](#niederlage-niederlage).
- **[Belegt] Ursache des Bugs:** `MaxWalkSpeed` folgt dem Attribut nur beim Host (`OnMovementSpeedChanged_Server`). Beim
  Client kam 630/63 richtig an, seine Bewegungskomponente blieb aber auf dem Startwert 600. Er lief tot mit voller Geschwindigkeit
  weiter, und weil der Host die Position des Clients annimmt (`bServerAcceptClientAuthoritativePosition`), wanderte die
  kriechende Kopie beim Host mit (rund 500 Einheiten in wenigen Sekunden).
- **[Belegt] Dodge im Tod:** Der Host lehnt `GA_Dash` eines toten Spielers nativ ab (keiner der Dodges kam beim Host an).
  Die Vorhersage des Clients lief trotzdem: sieben Dodges in 0,1 s trugen die tote Figur rund 2500 Einheiten weit.
- **[Belegt] Nebenbei:** Auch lebend zeigte der Client 600 statt 630. Dieselbe Ursache gilt vermutlich für die Tempo-Unterschiede
  aus `opt-tempo-upgrades`; nach dem Fix trägt der Client auch die Trefferbremse (504, 353) mit.
- `IsDowned` (`BP_DD_Character_C`) stand auch bei lebenden Figuren auf 1 und taugt nicht als Merkmal; verlässlich sind die HP.

**In der Mod** (`src/Game/MovementPatches.cpp`, nur Client, eigene Figur), keine neue Nachricht, der Host entscheidet allein über
Tod und Wiederbelebung:

| Fall | Verhalten |
|---|---|
| Replizierter Wert von `MovementSpeed` ändert sich | `MaxWalkSpeed` der eigenen Figur auf diesen Wert, wie der native Delegate beim Host; nur bei Änderung, ungültige oder nicht initialisierte Werte bleiben unberührt |
| `GA_Dash.K2_ActivateAbility` der eigenen Figur bei replizierten HP 0 | Aktivierung nicht ausführen und nicht melden; die native Ablehnung des Hosts beendet sie |

Die Position des Clients nimmt der Host weiter an, auch im Tod: Das Kriechen ist natives Verhalten, und beide Seiten nutzen jetzt
dasselbe Tempo. Eine volle Sperre wäre eine Abweichung vom Spiel.

**Im Spiel danach** (drei Sitzungen, Mensch am Spiel):

| Prüfung | Ergebnis |
|---|---|
| Toter Client beim Client | kriecht mit 31 bis 63, in 22 s rund 80 Einheiten |
| Toter Client beim Host | Kopie am selben Ort, kein Mitwandern |
| Dodge im Tod | über 20 Aktivierungen zurückgehalten, keine Bewegung, keine beim Host |
| Einsammeln oder Auslösen im Tod | nichts eingesammelt (Mensch) |
| Wiederbelebung durch den Host | HP 50, Tempo 630, Laufen und Dodge normal, Host führte die Dodges aus |
| Niederlage (beide tot) | Wertung, „Zurück zur Basis“, beide verbunden in der `MetaBase`, kein Absturz |
| Gegenprobe | Airdrop des Clients, Dodges, Kanister, Rundenende, Lager mit Bestätigen bei beiden, Routenkarte Tag 2 |

- **[Belegt] Eigener Fehler, nicht von diesem Fix:** Rund 12 Minuten nach Missionsstart stürzte der Client ab
  (`EXCEPTION_ACCESS_VIOLATION reading 0x348`, Build `26495302` bei `0x15C0407`, Aufrufer `0x5870F4D`). `UReaperComponent`
  liest beim Start `ADDMissionGameMode` (`+0x188`) und bindet ohne Nullprüfung `OnNewPlayerSpawned` (`+0x340`); den GameMode gibt
  es beim Client nicht. Der Host stürzte 22 s später ab, nachdem der Client weg war. **Vermutung:** Der Sensenmann erscheint nach
  einer festen Zeit (`MinutesUntilReaper`), jeder Client stürzt dann ab. Das ist eine eigene Aufgabe.
  **Nachtrag 21.11.2026:** belegt und behoben in
  [Client-Absturz am Sensenmann](#client-absturz-am-sensenmann-karte-nach-labyrinth-absturz); die feste Zeit ist
  `SpawnAfterMinutes` 12 des `AReaperSpawner`.
- **Nicht geprüft:** zwei PCs über das Internet, Tod in Bosskämpfen, Wiederbelebung über Items (`ItemEffectReviveAndDestroy`),
  Tod des Hosts bei lebendem Client mit Wiederbelebung durch den Client, mehr als ein Client.

### Client-Absturz im Restrictor (`tick-absturz`)

Stand: Disassembly und Spieltest am 02.11.2026, Build `26187885`.

- **[Belegt]** `0x5A17ACC` liegt in `UInViewportMovementRestrictor::PreProcessMovementInput` (`0x5A17AB0`), der Implementierung von `IMovementPreProcessorInterface` (Interface bei `+0xC0`). Die Funktion liest `this+0x50` über die Interface-Basis, das ist `MissionGameState` (`+0x110`). Danach vergleicht sie `PlayerArray.Num` (`GameState+0x2C8`) mit 1 und bremst nur bei mehr als einem Spieler. Eine Null-Prüfung fehlt. Ist `MissionGameState` null, gibt das genau den gemeldeten Lesefehler an `0x2C8`.
- **[Belegt]** Der Restrictor setzt `MissionGameState` nur einmal, in `BeginPlay` (`0x5A03C20`, Vtable-Slot 129): Er castet `World->GameState` auf `ADDMissionGameState`, und ist der GameState leer oder hat eine andere Klasse, bleibt das Feld null. Vorher hat er sich schon beim `MovementInputPreprocessorSubsystem` angemeldet. Danach wird das Feld nie wieder aktualisiert.
- **[Belegt]** Die Funktion läuft nur bei einer Bewegungseingabe des lokalen Spielers, nicht im Tick. Aufrufkette laut Absturzbericht: Eingabe der Figur (`0x5A0B530`) → Subsystem (`0x5A178C4`) → `ProcessEvent` → `execPreProcessMovementInput` (`0x57525C0`) → `0x5A17AB0`.
- **[Belegt]** Die Kamera mit dem Restrictor (`BP_PlayerCameraActor_C`) ist auf beiden Seiten ein lokales Actor-Objekt in `PersistentLevel`, nicht repliziert (`Role` `Authority`). Der Client baut seinen Restrictor also selbst und braucht dafür seinen eigenen, replizierten GameState.
- **[Vermutung]** Ursache des einmaligen Absturzes: Auf dem Client lief `BeginPlay` des Restrictors einmal, bevor der GameState repliziert war. Dass Spiellogik beim Client vor dem GameState loslaufen kann, ist schon belegt: Beim zweiten Kartenwechsel entsteht die HUD vor ihm, deshalb hält der Spike sie zurück (`Widgets.cpp`). Der Absturz kommt dann erst mit der ersten Bewegungseingabe des Clients. In den Tests bekommt der Client selten Eingaben, das passt zum seltenen Auftreten.
- **[Vermutung]** Ein zweiter Weg zu null: Zerstört der Client seinen GameState, während die Mission weiterläuft, setzt die Garbage Collection den `TObjectPtr` auf null. Beobachtet ist das nicht.

| Test | Ergebnis |
|---|---|
| `MissionGameState` beim Client nach dem Start der `MetaBase`, nach der Reise über das Menü und nach vier weiteren `servertravel` in die Mission | Fünfmal gleich dem aktuellen GameState, kein Absturz. Ein später GameState trat dabei nicht auf (keine zurückgehaltene HUD im Log) |
| Feld beim Client testweise auf null gesetzt, 15 s ohne Eingabe | Kein Absturz |
| Danach eine Bewegungseingabe (`D`) im Client-Fenster | Absturz `EXCEPTION_ACCESS_VIOLATION reading address 0x2C8` bei `0x5A17ACC`, genau wie gemeldet |

**In der Mod (`restrictor`, 05.11.2026):** Beides umgesetzt in `src/Game/CameraPatches.cpp`. Ein Null-Schutz an `0x5A17ACC` behandelt
einen fehlenden GameState wie einen Spieler (keine Bremse, Sprung nach `0x5A17B88`), und der Client trägt jede Sekunde den aktuellen
`ADDMissionGameState` in jeden Restrictor der aktuellen Welt nach („Restrictor: MissionGameState nachgetragen“).

| Test (ein PC, Mod mit Lobby, Netzprofil Internet, Tag 1) | Ergebnis |
|---|---|
| Feld beim Client dreimal auf null, sofort `D` für 1 s | Kein Absturz, Feld jeweils binnen 1 s nachgetragen |
| Feld 5 s lang immer wieder auf null (7-mal), dabei `D` 4 s gehalten | Kein Absturz, beide Instanzen laufen weiter |

Folgerung für die Mod: Den Absturz verhindert, wer beim Client `MissionGameState` des Restrictors nachträgt, sobald der GameState ankommt, ähnlich wie der Spike die HUD zurückhält. Ein Null-Schutz direkt in `0x5A17AB0` ginge auch, dann bremst der Restrictor aber bis zum Nachtragen nicht. Den späten GameState gezielt zu erzeugen, ist nicht gelungen; Netzwerk-Emulation ist im Shipping-Build nicht vorhanden (Vermutung, nicht geprüft).

## Lokales Coop

### Blueprint-Stichprobe (`blueprint-logik`)

**Nachtrag `blueprint-logik`, 03.11.2026:**

- **[Belegt, begrenzter Bytecode-Audit]** Alle 42 ausgewaehlten Funktionen auf Host und Client vollstaendig als Ausdruecke gelesen; absolute statische Sprungziele und 25 konstante Ubergraph-Einspruenge gueltig, identische Ergebnisse. Kein exportierter Funktionskoerper, keine vollstaendige Semantik aller Zweige.
- **[Belegt, kontrollierter Ereignistest]** Host-Kistenschaden erreicht Authority=true, `SpawnLoot` und FMOD-Aufruf. Client empfaengt `ShowEffect`, erzeugt im Test kein Loot. Client-ApplyDamage liefert 0 vor dem Schadensevent; kein erfundenes gemessenes Authority=false.
- **[Belegt]** Host-Airdrop zur Laufzeit nicht repliziert, kein zugehoeriger Client-Actor. Fall-Callback erreicht latente Fortsetzung/Sound; Oeffnungs-Callback erreicht Authority=true und einmal `OpenAirdropChoices`. Kein erfolgreicher Reward-Claim damit bewiesen.
- **[Belegt]** Frischer Explosions-Testeffekt: ApplyToSelf=false ohne native Eigenaenderung; true erreicht Add-/RemoveImpactActor. Fremditempfad erreicht dieselben Itemaenderungen. Beim Host und bei explizitem lokalem Client-Aufruf belegt, also keine reine kosmetische Wirkung.
- **[Belegt, kontrollierter Projektiltest]** Lokales SetBulletSize(2) aendert Skala 1/1/1 zu 1.5/1.5/1. Nur Host SetBulletSize(3): Host 2.25/2.25/1, Client weiterhin 1/1/1 ohne entsprechenden Callback. Nicht-Net-BulletSize und Actor-Replikation ersetzen keinen geprueften Groessensync.
- **[Belegt, lokale Ereignisse]** HUD-OnSecondChanged tritt auf beiden Seiten auf. Das Feld intseconds blieb bei explizitem Callback unveraendert; kein nachgewiesener visueller Setter. Alle Beobachtungen und Grenzen im [Ereignis-Nachtrag](../../research/spikes/blueprint-logik/README.md#nachtrag-03112026-grenzpruefung-und-ereignistests). Die folgende Tabelle beschreibt den frueheren Referenzscan.

Mission-SDK und lesende Pruefung geladener Klassen/Scriptreferenzen, Build `26187885`:

- **[Belegt, SDK/Default]** `BP_EnemySpawner_C` hat keine eigenen Blueprint-
  Funktionen, erbt native Spawner-Logik und repliziert im Default nicht.
  `BP_Enemy_C` und `BP_Projectile_C` replizieren im Default.
- **[Belegt, Default/Flags]** `BP_PowerUpCrate_C` repliziert und hat einen
  verlaesslichen Multicast `ShowEffect`. `BP_Airdrop_Lootable_C` repliziert im
  Default nicht, obwohl `StartFallDown` als nicht verlaesslicher Multicast
  deklariert ist. Deklaration ist kein Zustellungsnachweis.
- **[Belegt, SDK/Default]** Explosivschaden- und Giftwolken-Itemeffekte teilen den
  Blueprint-Parent `BP_Effect_Add_ImpactEffect_Template_C`; die Default-Impact-
  Klassen unterscheiden sich. Explosion: `RadialDamageImpactActor`, nicht
  replizierend. Giftwolke: `AreaGameplayEffectImpactActor`, replizierend.
- **[Belegt, begrenzter Referenzscan]** Der gemeinsame Itemeffekt-Graph referenziert
  Add/RemoveImpactActor. Kisten-/Airdrop-Graphen referenzieren sowohl Spielwirkungen
  als auch Sound/Animation/Effekte. Das ist noch kein Kontrollflussbeweis.
- Eigene Verhaltensbeschreibungen, Sync-Folgerungen, Fehlansaetze und Grenzen:
  [Blueprint-Untersuchung](../../research/spikes/blueprint-logik/README.md).
  Kein vollstaendiger Audit, keine neuen Treffer-/Event-Laufzeittests.

### Lokale Coop-Schnittstellen

- **[Belegt]** Zentrale Klassen laut Exe-Strings: `LocalCoopSubsystem`, `CoopInputRouterSubsystem`, `CoopInputPreProcessor`,
  `CoopGameViewportClient`, `CoopUISessionHost`, `CoopInventoryCoordinatorComponent`, `CoopPlayerPresentationComponent`,
  `CoopSpeakerAssignment`, `LocalCoopRunPersistData`.
- **[Belegt]** Die Coop-Logik ist fest auf zwei Spieler ausgelegt: `ECoopInventoryLocationType::P1Backpack` und `P2Backpack`,
  `CoopP1Field`, `CoopP2Field`.
- **[Belegt]** Inventar-Aktionen laufen als Anfragen über `CoopInventoryTransferRequest` und melden Fehler wie `NotAuthoritative`.
  Rewards haben eine Warteschlange mit `AwaitingClaims`.
- **[Belegt]** Es gibt Coop-Konsolenvariablen: `dd.Coop.UIAuthorityMode`, `dd.Coop.UIHandoffMode`, `dd.Coop.SplitBackpackView`.
- **[Belegt]** Auch in Exe-Strings: `CoopDiagnostics.json`, `bEnableDevCoopButtons`, `OnCoopReconnectRequiredChanged`,
  `bCoopBlocksGameplay`. Was sie genau tun, ist noch offen.
- **[Belegt]** „Authority“ meint die UI-Bedienung, nicht die Netzwerk-Autorität: `UCoopInputRouterSubsystem` hat
  `RequestUIAuthorityTransfer(PlayerIndex)` und `PushUISession(HostPanel, AuthorityPlayerIndex, bBlocksGameplay, ...)`.
- **[Belegt]** `ULocalCoopSubsystem` führt die Spieler in `ActivePlayers` als Zuordnung von Index zu `APlayerController`.
  Solo gilt `bCoopEnabled=0` und `MaxLocalPlayers=1`. Steuerbar über `SetCoopEnabled`, `SetMaxLocalPlayers` und `SpawnLocalPlayer`.
- **[Belegt]** `UCoopInventoryCoordinatorComponent` hängt am `ADDMissionGameState` und repliziert nicht.
- **[Belegt]** Die Coop-Aktionen sind schmale, aufrufbare Funktionen: `UCoopInventoryCoordinatorComponent::TransferItem(Request)`,
  `ClaimReward(PlayerIndex, Choice)`, `RerollRewardSession()`.
- **[Hypothese]** Diese Funktionen eignen sich gut als Andockpunkt: Der Client schickt eine Anfrage, die Mod ruft sie beim Host auf.
- **[Hypothese]** Weil `ActivePlayers` nur Controller speichert, könnte dort auch ein Remote-Controller stehen. Das ist in Phase 1 zu prüfen.

### Remote-P2: geprüfte Anbindung und Grenze der lokalen UI

Stand 04.11.2026, Build `26187885`, nur Spike und Loopback. Die frühere Hypothese ist für den Host bestätigt: `ActivePlayers[0/1]` kann die aktuellen lokalen/Remote-Controller als schwache Verweise führen, `SetCoopEnabled(true)` liefert danach P2 und zwei aktive Spieler, ohne zweiten `ULocalPlayer`.

**Zusätzlich nötig und beobachtet:** Die native Prüfung eines lokalen P2-Geräts öffnet sonst ein blockierendes Controller-Beitrittsfenster. Ein auf den vollständigen aktuellen Listen-Host-Roster begrenzter Guard bei `0x59072AA` umgeht nur diese lokale P2-Gerätepflicht; P1-Geräteprüfung und Solo-Verlustpfad bleiben erhalten. Eine getrennt gesendete native `OnPlayerJoined`-Meldung aktualisiert die P2-Darstellung. Ein eigener veralteter Map-Eintrag wird bei fehlendem Remote-Roster mit dem nativen SparseArray-Entferner aufgeräumt und beim erneuten Beitritt ersetzt.

**Keine vollständige Coop-UI:** Rundenstatistik und Lager zeigen beim Host beide Spieler, die lokale Kontrollübergabe im Lager blockiert aber weiterhin. Der Client bleibt lokal Index 0; Host-Coop-Zustand/Router werden nicht repliziert. Netzwerk-P2 muss deshalb von lokaler Geräteidentität getrennt werden; UI-Anfragen und Ergebnisse brauchen den geplanten Kontrollkanal. Die Aufgaben `remote-spieler`, `eingaben`, `inventar-sync` und `inventar-ui` bleiben offen. Die Phase-1-Frage nach Tragfähigkeit und nötigen Patches ist beantwortet; kein neuer Vollrun-/Internet-Nachweis. [Probe, Gegenversuche, Tests und Übernahmegrenzen](../../research/spikes/a-connect/RemoteP2.md).

**In der Mod (`remote-spieler`, 05.11.2026):** Die Bindung läuft jetzt ohne Befehl in `src/Game/RemoteP2Patches.cpp`, siehe
[Remote-Spieler als P2](../../src/Game/README.md#remote-spieler-als-p2).

- **[Belegt]** Ohne `bCoopEnabled` genügen die `ActivePlayers`-Einträge: `GetPlayerController(1)` liefert den Remote-Controller,
  `GetActivePlayerCount()` 2. Lager, Routenkarte und ein Level-up-Airdrop laufen dabei wie ohne Mod.
- **[Belegt]** Mit `bCoopEnabled` hängt das Lager am Tagesende: beide Rucksäcke, „Bestätigen & Wechseln“, die Kontrolle geht nicht an P2.
  Mit dem Airdrop-Befund unten heißt das: Den Koop-Modus erst einschalten, wenn `airdrop-auswahl` und `inventar-ui` die Eingaben von P2
  über den Kontrollkanal liefern (`Patches::AllowRemoteCoop()`).
  **Nachtrag 06.11.2026:** Der Koop-Modus bleibt dauerhaft aus. Airdrop und Lager laufen ohne ihn über `inventar-lokal`,
  `bestaetigen-alle` und `rundenende-client`; `inventar-ui` ist damit ohne eigene Umsetzung erledigt.
- **[Belegt]** Verlassen und harter Abbruch des Clients entfernen nur die eigene P2-Bindung, `IsReconnectRequired` bleibt falsch; der
  Neubeitritt bindet den neuen Controller.

### Airdrop-Auswahl für beide Spieler (`airdrop-auswahl`)

Stand 05.11.2026, Build `26187885`, zwei Instanzen auf einem PC über die Steam-Lobby
der Mod, Tag 1, Level-up-Airdrops. Rohdaten und Probe auf `task/client-visuell`.

- **[Belegt] Ohne Koop-Modus:** Egal wer einsammelt, öffnet nur der Host das normale
  Inventar-Panel („Nimm 1 von 3 Items“), der Client sieht keine Auswahl. Die Weltpause
  kommt über die replizierten WorldSettings auch beim Client an. Die native
  Koop-Reward-Sitzung bleibt leer. Nach einer vom Client eingesammelten Kiste kann
  dessen Reward-Queue beim Host auf der alten Kiste hängen bleiben; der nächste
  Airdrop öffnete sich dann ohne Auswahl.
- **[Belegt] Mit Remote-Client als P2** (Spike `!p2 on`, siehe oben): Beim Airdrop
  startet die native Koop-Sitzung von `UCoopInventoryCoordinatorComponent`:
  `AwaitingClaims`, `eligible=[0,1]`, `RequiredClaims=2`, Host-Panel mit beiden
  Rucksäcken. Nach dem ersten Bestätigen wartet sie auf den Claim von Spieler 1, die
  Pause bleibt. Ein Host-Aufruf `ClaimReward(1, Choice)` schließt die Sitzung
  (`Completed`, `claimed=[0,1]`).
- **[Belegt] Grenzen:** Das Host-Panel zählt seine Bestätigung als Spieler 0, auch
  wenn das Item im P2-Rucksack liegt. Nach dem Code-Claim für Spieler 1 blieb das
  Host-Panel ohne Bedienmöglichkeit offen, und die Pause blieb;
  `AcknowledgeRewardUIClosed` lieferte `false`. Ohne Platzierung landete die
  P2-Wahl im Lager von Spieler 0. `TransferItem` mit Quelle `RewardChoice` und Ziel
  `P2Backpack` endete mit `InvalidRequest`.
- **[Hypothese]** Das Panel schließt nativ erst nach Übergabe der UI-Autorität an
  P2 (`RequestUIAuthorityTransfer`), die ohne lokales P2-Gerät blockiert, siehe
  Remote-P2.
- **[Belegt] Reward-Queue je Figur:** `URewardQueueComponent` hängt an der Figur
  (`BP_DD_Character_C.RewardQueue`, `+0x980`). `RegisterReward` reiht eine Kiste ein
  und ruft `OpenNextReward` nur, wenn `+0x108` (Kiste offen) 0 ist. `OpenNextReward`
  gibt die nächste Kiste mit `SetRewardCanBeOpened(true)` frei; solange die aktuelle
  (`CurrentRewardObject`, schwacher Zeiger `+0x10C`) lebt und nicht fertig ist,
  ändert es nichts. `InventoryPanel.HandleConfirmButton` ruft es nur für die Queue des
  Panels (`+0x6B8`), also die des Hosts. Nach einer vom Client geöffneten Kiste blieb
  deshalb die Queue von P2 belegt, mit zerstörter Kiste als aktueller; alle weiteren
  Kisten hatten `CanBeOpened=false`.
- **[Belegt] Client-Panel:** `CreateItemInstance` ist `BlueprintAuthorityOnly`
  (Flags `0x4020405`), `ProcessEvent` überspringt es beim Client; der native Aufruf
  geht. Die Inventarfunktionen (`AddToInventory`, `AddToBackpack`,
  `OccupyBackpackSlots`, `RemoveFromInventory` …) sind Server-RPCs. Eine nur lokale
  Instanz kommt beim Host als Null an, `AddToBackpack` stürzt dann ab
  (`0x5708419`). Beim Wählen schickt das Panel zuerst `AddToInventory` (Wahl), nach
  „Bestätigen“ `AddToBackpack` und `OccupyBackpackSlots` mit den Feldern.
- **[Belegt] Pause:** Das offene Auswahl-Panel des Hosts setzt eine Zeitanfrage beim
  `TimescaleManager` (`active_requester=WP_Inventory_Panel`) und eine UI-Sitzung mit
  `blocks_gameplay`; die Spielzeit steht. Wählt der Client zuerst, bleibt sie bis zum
  Bestätigen des Hosts stehen.
- **[Belegt] Host bestätigt zuerst (`airdrop-warten`, 05.11.2026):** Gemessen alle 200 ms
  auf beiden Seiten an vier Airdrops (Zeitanfragen des `TimescaleManager`, UI-Sitzungen,
  `TimeDilation` und `PauserPlayerState` der WorldSettings, `SecondsSinceMissionStart` und
  `FreezeTimeManager` des `DDMissionGameState`). Hält die Mod das Bestätigen zurück, bleiben
  Zeitanfrage und UI-Sitzung des Host-Panels stehen, die Rundenuhr stand auf beiden Seiten
  bis zur Wahl des Clients (etwa 37 s lang auf 324). Die Uhr-Sperre `FreezeTimeManager`
  bleibt bei Airdrops leer. Der Eindruck „die Uhr läuft weiter“ war im Speicher nicht zu sehen.
- **[Belegt] Verlorener Klick:** Das nachgeholte Bestätigen schloss das Host-Panel einmal
  nicht, der Host musste erneut klicken. `HandleConfirmButton` (`0x5A6CB20`) kehrt ohne Wirkung
  zurück, wenn gerade ein Item gezogen wird (`+0x790`) oder die Prüfung der Koop-Autorität
  scheitert. Die Mod holte das Bestätigen nur einmal nach. Jetzt wartet sie den Drag ab und
  versucht es alle 500 ms erneut, bis die Sitzung endet, höchstens zehnmal. Danach endete das
  Host-Panel beim ersten Versuch, ohne zweiten Klick; der Drag-Fall ist nur im Code abgesichert.
- **[Belegt] Client:** Nach seinem Bestätigen setzt der Client lokal `TimeDilation=1,0`,
  solange der Host noch wählt. Er bleibt trotzdem stehen, weil der replizierte
  `PauserPlayerState` die Welt beim Client pausiert. Wählt der Client zuerst, stand die Uhr
  ebenfalls bis zum Bestätigen des Hosts.
- Nebenbei: Öffnet der Client sein Pausenmenü, läuft der Host weiter (Uhr 451 bis 466). Das
  ist die bekannte getrennte Pause, Aufgabe `pausen-sync`.

### Eingaben getrennt (`eingaben`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod über die Lobby, Godmode, Tag 1. Positionen und Gerätebindungen mit lokalen, nur
lesenden Skripten gemessen, Eingaben über `Game-Input.ps1` ins jeweilige Fenster.

**Ausgangslage, ohne Änderung gemessen:**

- **[Belegt]** Bewegung, Dodge, Klick/Zielen und Pausemenü wirken nur in der eigenen Instanz. `D` im Host-Fenster bewegt nur die
  Host-Figur, `A` im Client-Fenster nur die Client-Figur; mit Dodge ebenso (beim Host greift dabei der Dodge-Pfad aus
  `ausweichen-client`). Esc öffnet das Pausemenü nur beim Drückenden; Host-Eingaben bewegen den Host weiter, während der Client im
  Menü steht. Die Zielrichtung (`Hands`) wählt das Spiel automatisch nach Gegnern, sie ist auf beiden Seiten gleich repliziert.
- **[Belegt]** Gerätebindungen (`ULocalCoopSubsystem+0x150`): auf beiden Seiten nur Tastatur/Maus (Gerät 0) an Spieler 0, kein
  Entwurf. Router-Sitzungen haben Authority-Index 0. Der Host-Router hängt also keine Eingabe an den Remote-Slot.
- **[Belegt, Disassembly]** Die Lücke liegt im nativen lokalen Koop: `AssignPhysicalDevice` (`0x58D93B0`) erlaubt Index 0 und 1,
  `DraftAssignPhysicalDevice` (`0x58E5690`) -1 bis 1. Ein Gamepad oder eine weitere Tastatur ließe sich so an P2 binden, der beim Host
  der Remote-Spieler ist. `SpawnLocalPlayer(1)` (`0x5901E90`) gibt beim Host einen eingetragenen P2 nur zurück; beim Client oder
  ohne Bindung legt es über `CreateLocalPlayer` einen zweiten `LocalPlayer` an, beim Client also einen zusätzlichen Netzwerkspieler.

**Umsetzung:** `src/Game/LocalDevicePatches.cpp` hängt sich an diese drei nativen Einstiege. Im Netzwerkspiel (Host mit NetDriver
oder Client) lehnen sie Index ≥ 1 mit dem nativen Fehlerergebnis ab (`false` bzw. kein Controller); Index 0, das Lösen (-1) und das
Zurückgeben eines schon eingetragenen Remote-P2 beim Host bleiben. Ohne Netzwerk bleibt der lokale Koop des Spiels unverändert.
Nichts wird übertragen, keine neue Nachricht, `ModVersion` unverändert. Kein Ordner `src/Sync/Players`, weil nichts synchronisiert
wird. Regeln in `LocalDevicePolicy.h`, Unit-Tests in `tests/GameTests/PatchTests.cpp`. Die Bewegungs- und Dodge-Pfade aus `bewegung`
und `ausweichen-client` bleiben unberührt.

**Geprüft** (06.11.2026, `Start-Session.ps1 -Restart -Mod -Tunnel Lobby -Godmode -Brief`, `Run-Route.ps1 -Days 1 -StayLast`):

- 41 statt 38 Patches gesetzt. Bewegung (`D`/`A`) und Dodge (`W`/`S` mit Leertaste) je Seite: gleiche Wege wie ohne Änderung, die
  andere Figur bleibt stehen.
- Eine Wegwerf-Probe (nicht im Repo) rief auf dem Game Thread beider Instanzen `AssignPhysicalDevice(0, 1)`,
  `DraftAssignPhysicalDevice(0, 1)`, `SpawnLocalPlayer(1)`, dann `AssignPhysicalDevice(0, 0)` und `SpawnLocalPlayer(0)` auf.
  Client: P2-Zuordnung, Entwurf und lokaler Spieler abgelehnt (Log „Eingaben: … abgelehnt“), weiter ein `LocalPlayer`. Host:
  Zuordnung und Entwurf abgelehnt, `SpawnLocalPlayer(1)` lieferte den Remote-Controller aus `ActivePlayers[1]`, nichts angelegt.
  Index 0 ging auf beiden Seiten durch. Danach Bindungen weiter nur Gerät 0 an Spieler 0, Host und Client steuerten je ihre Figur.
- Gegenproben: Level-up-Airdrop, Client zuerst bestätigt (Knopf gelb), dann Host, beide Panels zu, Inventare gleich. Lager am Ende
  von Tag 1: Host bestätigt und wartet; nach Fortsetzen und Bestätigen beim Client öffnete der Host die Routenkarte. Ohne Probe keine
  „Eingaben“-Zeile und kein Fehler im Log, kein Absturz.
- Nicht geprüft: ein echtes Gamepad (keins am Test-PC) und das Beitrittsmenü des Spiels; der Weg dorthin endet in denselben drei
  Funktionen. Nebenbefund: `Run-Route.ps1` und `Travel-Day.ps1` bestätigen das Lager nur beim Host und bleiben deshalb seit
  `bestaetigen-rundenende` vor dem zweiten Tag stehen, bis der Client bestätigt. Behoben mit `skripte-rundenende`.

### Coop-Ablauf

Stand: Disassembly und Laufzeit-Speicher, Build `26187885`, SDK aus einer direkt geladenen Mission (02.11.2026). Die RVAs stehen in [Offsets](../OFFSETS.md#coop).

**Wie P2 entsteht**

- **[Belegt]** `SetCoopEnabled(b)` legt keinen Spieler an. Es setzt nur `bCoopEnabled` (`+0x180`), feuert `OnCoopStateChanged` und meldet den Zustand weiter.
  Einschalten geht nur, wenn eine Einstellung des Spiels Coop erlaubt. Ausschalten geht nur, wenn ein vorhandener P2 vorher entfernt werden kann.
- **[Belegt]** P2 entsteht nur über `SpawnLocalPlayer(1)`. Die Funktion prüft `0 <= Index < MaxLocalPlayers` und, für Index 1, `IsPlayerExpected`.
  Liefert `GetPlayerController(Index)` schon einen Controller, gibt sie diesen zurück und legt nichts an.
  Sonst ruft sie `UGameInstance::CreateLocalPlayer(Index, Error, bSpawnPlayerController=true)` auf. P2 ist also ein echter zweiter `ULocalPlayer`, die Engine spawnt seinen Controller über den normalen Login-Weg des `GameMode`.
  Danach trägt die Funktion ihn in `ActivePlayers` ein, setzt das Merkflag `+0x18A` („P2 nach Kartenwechsel neu anlegen“), feuert `OnPlayerJoined` und aktualisiert die Geräte.
  Für Index 1 übernimmt sie vorher die Vorschau-Figur als gewählte Figur von P2, falls noch keine gewählt ist.
- **[Belegt]** `SpawnLocalPlayer` hat drei Aufrufer: den Exec-Thunk (Blueprint), `ApplyDeviceAssignmentDraftAndJoin` und eine virtuelle Funktion von `ADDMissionGameMode` (VTable-Slot 111).
- **[Belegt]** `ApplyDeviceAssignmentDraftAndJoin` ist der Beitritt über die Geräte-Zuordnung: Ein Draft für P2 muss eine Eingabe haben. Dann setzt die Funktion `MaxLocalPlayers=2` und ruft `SpawnLocalPlayer(1)` auf.
  Scheitert das, stellt sie den alten Stand wieder her.
- **[Belegt]** Der `GameMode`-Slot 111 legt P2 nach jedem Kartenwechsel neu an, wenn `bCoopEnabled` und `+0x18A` gesetzt sind und `GetPlayerController(1)` nichts liefert.
  Wann der Slot läuft, ist nicht geprüft. Weil er den `GameState` liest, ist es vermutlich ein Start-Ereignis der Karte (**[Hypothese]**).
- **[Belegt]** `SetCoopEnabled` hat drei native Aufrufer:
  - Das Laden des Run-Zustands (`IRunPersistable` am Subsystem, VTable-Slot 91). Es setzt `MaxLocalPlayers=2`, stellt die Geräte-Zuordnung wieder her und übernimmt `bCoopEnabled` aus dem gespeicherten Run.
  - Ein Moduswechsel, der sich `bCoopEnabled` merkt, P2 entfernt und `SetCoopEnabled(false)` aufruft.
  - Sein Gegenstück, das `RestoreNormalSaveSlot` aufruft und Coop danach wieder einschaltet.

  Vermutlich ist das der Wechsel in einen Modus mit eigenem Spielstand-Slot, etwa die wöchentliche Herausforderung (**[Hypothese]**).
- **[Belegt]** In den Blueprint-Klassen dieses Mission-Dumps ruft keine `SetCoopEnabled`, `SpawnLocalPlayer` oder `SetMaxLocalPlayers` auf, nur Abfragen wie `IsCoopEnabled` und `GetPlayerController`.
  Der Beitritt läuft also in Widgets des Menüs oder der `MetaBase`, die in diesem Dump nicht geladen sind.

**Controller ohne lokalen Spieler**

- **[Belegt]** Beim Host steht im Feld `Player` (`+0x348`) des Remote-Controllers die `IpConnection`. `GetLocalPlayer()` liefert also `null`.
  Im laufenden Spike gilt auf beiden Seiten `bCoopEnabled=0`, `MaxLocalPlayers=2`, `+0x18A=0`.
  In `ActivePlayers` des Hosts steht nur ein veralteter schwacher Verweis aus der vorigen Karte. Das Subsystem lebt in der GameInstance und überdauert den Kartenwechsel.
- **[Belegt]** Diese Funktionen kommen ohne lokalen Spieler zurecht:
  - `GetPlayerIndex` und `IsSecondaryPlayer` fallen auf `UGameplayStatics::GetPlayerController(World, 0..1)` zurück. Beim Host liefert das für den Remote-Controller Index 1.
  - `GetPlayerController(Index)` sucht zuerst in `ActivePlayers`. Danach liefert es Index 0 immer über `GetPlayerController(World, 0)`, Index 1 nur bei `bCoopEnabled` oder gesetztem `+0x18A`.
- **[Belegt]** Im Spielcode gibt es 25 Aufrufe von `GetLocalPlayer()`. Fünf davon nutzen das Ergebnis ohne Prüfung:
  - `GetLocalPlayerIndex` (`0x5B0A2E0`) und das Spawnen der Figur im `GameMode` (`0x5901CE3`, Slot 234) sind die beiden bekannten Host-Abstürze, der Spike patcht sie.
  - Die übrigen drei liegen in der Figuren- und Haustier-Auswahl: `PetSelectionChanged` (`0x584C3B1`) und zwei Helfer (`0x583F364`, `0x584CD7D`).
    Dort wird der Index über `GetLocalPlayer()->GetControllerId()` bestimmt, ein Remote-Controller ließe das Spiel abstürzen (**[Hypothese]**, nicht ausgelöst).
- **[Belegt]** Die Figurenwahl hängt am Index des lokalen Spielers: Der `GameMode` holt die Figur in Slot 234 über `GetLocalPlayer()` und dessen Controller-ID. Fehlt er, nimmt der Spike-Patch den Standard-Pfad mit der Standardfigur.

**Folgerungen der damaligen Analyse** (Stand 02.11.; die Host-Anbindung und die lokale Geräte-/UI-Grenze sind inzwischen [geprüft](#remote-p2-geprüfte-anbindung-und-grenze-der-lokalen-ui))

- `SpawnLocalPlayer(1)` darf beim Host nicht laufen, solange P2 ein Netzwerkspieler ist. Sonst entsteht ein zweiter lokaler Spieler neben dem Remote-Controller.
  Der Weg über Geräte-Zuordnung und `GameMode`-Slot 111 bleibt aus, solange `+0x18A` nicht gesetzt ist.
- Mit `SetCoopEnabled(true)` beim Host liefert `GetPlayerController(1)` den Remote-Controller, weil der Rückgriff auf `GetPlayerController(World, 1)` greift. Das ist der wahrscheinlich kleinste Weg, ihn als P2 in die Coop-Logik zu bringen.
  Zusätzlich müsste die Mod ihn in `ActivePlayers` eintragen, ohne `CreateLocalPlayer` aufzurufen. Zu prüfen ist, was `bCoopEnabled` sonst noch einschaltet, etwa Coop-UI und Eingabe-Router.
- Beim Client ist die eigene Figur lokaler Spieler 0, er hält sich also für P1. Die Felder für P1 und P2 (`CoopP1Field`, `P2Backpack`) müssen beim Client daher umgedreht oder von der Mod gesetzt werden.
- Die Figuren- und Haustierwahl des Clients braucht einen eigenen Sync. Ohne lokalen Spieler beim Host bekommt P2 nur die Standardfigur.

### HUD-Porträt (`opt-portraet`)

Stand 23.11.2026, Build `26786272`, Mod mit Spike, ein PC, zwei Instanzen über die Lobby der Mod, frischer Test-Spielstand.
Auslöser: Am 02.11.2026 (Build `26187885`, nur Spike, vor `remote-spieler` und `charakter-wahl`) zeigte der Host an Tag 2 ein
anderes Figurenporträt mit violetter Leiste. Lesewerkzeug: `py tools/spike/portraits.py [--overlay] <pid> [<pid>]`,
Offsets: [HUD-Porträt](../OFFSETS.md#hud-porträt-opt-portraet).

- **[Belegt, SDK und Bytecode-Aufrufliste]** Das Porträt im Spieler-HUD ist `WP_PlayerPortrait_C` in `WP_PlayerOverlay_C`. Es hält
  `Player_Controller`, `FlipIfPlayer2` und `IndexFindAttempts`. Sein Ubergraph ruft `LocalCoopSubsystem.GetPlayerIndex`,
  `GetPlayerColor`, `Controller.K2_GetPawn`, `Image.GetDynamicMaterial`, `SetVectorParameterValue` und `SetRenderScale`. Die
  Hintergrundfarbe ist der Parameter `Color` des Materials `M_hud_player_bg`, die Figur die Textur des Materials
  `M_CharacterPortrait_Master`. Der Bytecode-Audit las den Ubergraph nicht vollständig (`complete: false`), welche Aufrufe die
  Figur-Textur setzen, ist darum nicht belegt (Vermutung: aus der Figur des Controllers).
- **[Belegt]** Die Spielerfarben sind `DA_PlayerColor_Blue` (P1) und `DA_PlayerColor_Green` (P2) aus
  `PlayerColorDeveloperSettings.AllPlayerColors`. Auf diesem Build gibt es also keine violette Spielerfarbe; geladen war in allen
  Messungen nur Blau.
- **[Belegt]** Der Patch „Spielerindex ohne LocalPlayer“ (`PlayerPatches.cpp`) gibt für jeden Controller ohne `LocalPlayer` Index 1
  zurück; der Spike vom 02.11.2026 hatte denselben Rückfall. Beim Host lag an Tag 2, 3 und 4 kurz nach der Ankunft noch das alte
  `WP_PlayerOverlay_C` des Vortags im Speicher, sein Controller ohne `Player`, an Tag 1 nicht. Einmal gemessen (Übergang zu Tag 3)
  lebte es beim Host rund 42 s, beim Client rund 12 s.
- **Messung:** MetaBase, Tag 1, 2, 3 und 4, beide Instanzen. Das Porträt im HUD zeigte auf beiden Seiten immer den eigenen Controller
  (`LocalPlayer`), die Figur `sps_char_survivor_idle` (beide `CD_Survivor`) und Blau. Beim Übergang zu Tag 3 je Instanz rund alle
  1,6 s gelesen und alle 9 s ein Bild des Hosts per `PrintWindow`: keine Änderung im Speicher, in allen zehn Missionsbildern dasselbe
  Porträt unten in der Mitte, kein zweites. Bilder beider Seiten an Tag 2 und Tag 4 zeigen dasselbe Porträt. Gegenprobe an Tag 4
  kurz nach der Ankunft: `RefreshPortrait` an allen 19 Porträts des Hosts per Spike, auch am alten Overlay ohne `Player`. Nichts
  änderte sich; ob der Graph für das alte Overlay überhaupt lief, zeigt das nicht, die Probe ist darum ohne Aussage. Keine
  Absturzberichte.
- **Ergebnis:** Die Abweichung ist auf `26786272` mit der Mod nicht reproduzierbar. Eine Ursache ist nicht belegt, darum gibt es
  keinen Codewechsel in `src`. Die alte violette Leiste passt zu keiner Spielerfarbe dieses Builds. **[Vermutung]** Möglicher Weg
  damals: Ein Porträt, dessen Controller keinen `LocalPlayer` hat (altes Overlay oder Remote-Controller), bekommt über den Rückfall
  Index 1; die Farbe käme dann von P2 oder, ohne gesetzte Farbe, aus der Vorgabe des Materials. Was lokal bleibt: alles, das
  Porträt leitet sich nativ aus dem eigenen Controller und der Figur ab und braucht keine Nachricht.
- **Nicht geprüft:** verschiedene Figuren auf beiden Seiten (beide hatten `CD_Survivor`, eine falsche Figur wäre nur über den
  Controller aufgefallen; die Meldung vom 02.11. lief ebenfalls mit frischem Spielstand, `-RealSave` gibt es erst seit 10.11.), zwei
  PCs, erneuter Beitritt, mehr als vier Tage, Release ohne Spike.

## Run-Ablauf

Stand: Laufzeit-Trace und Disassembly, Build `26187885`. Der Ablauf gilt für zwei Instanzen mit dem [Spike](../../research/spikes/a-connect/README.md). Ohne dessen Patches stürzt der Host schon beim Spawn ab.

### Wege zwischen den Karten

| Schritt | Auslöser | Weg im Spiel | Ergebnis mit Client |
|---|---|---|---|
| Menü nach `MetaBase` | Menüpunkt | Lokale Reise | Client folgt nur per `servertravel` |
| `MetaBase` in Mission | Figur läuft auf den Ring links neben dem Bus, Klick auf die Routenkarte | `FinalizeRunStart`, `LoadMapByInformation`, `ULoadingSubSystem::SeamlessTravelToLevel` | Beide in `DDDynamic_Map`, Gegner laufen von selbst |
| Missionsende | Bus oder `FinishMission` | `RoundEndPanel`, Lager, Routenkarte | Nur beim Host sichtbar, der Client spielt weiter |
| Mission in nächste Mission | Klick auf die Routenkarte | Wieder `SeamlessTravelToLevel` | Mit Inventar-Teilfix erreichen beide Tag 2, die Reise auf Tag 3 endet mit einem Host-Absturz |
| Mission ins Hauptmenü | Pausemenü, `ReturnToMainMenu` | `SetClientTravel` | Mit Inventar-Teilfix beide sauber im Hauptmenü. Ohne ihn stürzt der Client beim Trennen ab, siehe [Trennen](#trennen-ins-hauptmenü-trennen) |

`SeamlessTravelToLevel` reist nur lokal. Der Spike leitet die Reise in `servertravel <Karte>?listen` um, damit der Client folgt. Damit entfällt der Ladeablauf des Spiels, die Mission lief trotzdem normal.
Die Umleitung gilt nicht für das Hauptmenü: Dort stürzte der Host mit Umleitung ab, im Original nicht. Die Rückkehr in die `MetaBase` nach einer Niederlage läuft mit derselben Umleitung, siehe [Niederlage](#niederlage-niederlage).

`TriggerEndRound` meldet das Rundenende nur an die Persistenz und löst keine Reise aus. `FinishMission` zeigt das normale Tagesende, auch wenn vorher `Lose` gesetzt wurde. Der echte Weg bei einer Niederlage steht unten.

### Niederlage (`niederlage`)

Stand 04.11.2026, Build `26187885`. Zwei Instanzen auf einem PC mit `Start-Session.ps1` und CrashGuard, ohne Godmode, Route mit Seed `20795` bis in die Mission an Tag 1. Beide Figuren starben über `!cheats` und `DD_DamagePlayerAtIndex 1000 <Index>` beim Host.

- **[Belegt] Ablauf beim Host:** Stirbt der letzte Spieler, ruft das Spiel `DDMissionGameInstance.TriggerEndRound` mit Niederlage auf, danach öffnet sich „Du bist gestorben!“ (`WP_Round_Stats_C`, `RoundEndPanel` mit Run-Wertung). Nach der Wertung erscheint „Zurück zur Basis“. Der Klick reist über `SeamlessTravelToLevel` in die `MetaBase`, die vorhandene Spike-Umleitung macht daraus `servertravel /Game/Maps/MetaBase?listen`.
- **[Belegt] Client:** Der Phasenadapter meldet „Rundenübersicht, Eingabe gesperrt“. Die Wertung selbst sieht nur der Host. Nach der Reise folgt der Client in die `MetaBase`.
- **[Belegt] Absturz ohne Patch:** Nach dem Klick stürzte der Host ab: `EXCEPTION_ACCESS_VIOLATION reading address 0x0` bei `0x584CD85`. Der Handler `0x584CD20` läuft beim Run-Ende für jeden Controller, ausgelöst über eine Delegate-Kette aus dem Inventarbereich (`0x5956E00`, `0x596DA03`). Er prüft den Besitzer bei `this+0xA8` auf die Controller-Klasse, ruft `APlayerController::GetLocalPlayer` (`0x2E706D0`) und ohne Nullprüfung `+0x330` auf dem Ergebnis auf. Der Remote-Controller hat keinen `LocalPlayer`. Das ist dieselbe Annahme wie bei den Spawn-Patches.
- **Spike-Patch** (`RunEnd.cpp`): Ohne `LocalPlayer` gilt wie im Spieler-Index-Helfer Index 1 (P2), danach läuft die Funktion normal weiter.
- **[Belegt] Mit Patch:** kein Absturz. Beide stehen mit 2 Spielern und vollen HP in der `MetaBase`, beide Controller werden getauscht (`source=swap`). Danach startete ein neuer Run mit `Start-Run.ps1` über Routenkarte bis in die Mission an Tag 1, mit vollständigen und gleichen Inventaren.
- **Nebenbefund:** In der `MetaBase` zeigt der Client seinen eigenen Meta-Stand (andere Zähler und Gebäude als der Host). Seit der [Nutzerentscheidung vom 06.11.2026](../SYNC_REQUIREMENTS.md#nutzervorgabe-meta-fortschritt-des-hosts-06112026) soll fuer den gemeinsamen Run der Host-Stand gelten; die technische Umsetzung ist damit noch nicht belegt.
- **Nicht geprüft:** Niederlage an späteren Tagen oder in Bosskämpfen, nur ein Spieler tot (der andere lebt weiter), Niederlage über das Internet. Je Variante ein Lauf.

### Run-Ende bei Host und Client (`run-ende`)

Stand 10.11.2026, Build `26495302`, ein PC, Mod mit Spike über die Lobby, zwei Instanzen, Godmode bis zum Auslösen. Getestet per Cheat: Niederlage mit `!cheats` und `DD_DamagePlayerAtIndex`, Sieg mit `DD_SetCurrentDay 8` und `!finish`.

| Ende | Auslöser beim Host | Host | Client vorher | Client jetzt |
|---|---|---|---|---|
| Niederlage | `TriggerEndRound(Lose)` | „Du bist gestorben!“, Wertung, „Zurück zur Basis“ | Keine Anzeige, eingefrorene Mission, bis der Host reist | „Du bist gestorben!“, keine Knöpfe, wartet auf die Reise |
| Sieg | `FinishMission` am letzten Tag, setzt `LastRoundChangeReason` auf `Win` | „Du hast gewonnen!“, Wertung, „Zurück zur Basis“ oder Endlosmodus | Normales „Ende der Runde“ | „Du hast gewonnen!“, „Fortsetzen“ bleibt für den Endlosmodus |
| Abbruch | Pausemenü, „Zurück zum Hauptmenü“. Einen eigenen Menüpunkt zum Aufgeben gibt es nicht | Hauptmenü | Hauptmenü, Sitzung beendet | unverändert (`trennen`, `net-fehler`) |

- **[Belegt] Ursache der Lücke:** Bei einer Niederlage läuft `FinishMission` nicht, also meldete der Host nichts über `0x401`.
- **Lokal zuerst:** Lokal bleibt die native Übersicht des Clients, geöffnet wie bei jedem Rundenende mit `FinishMission` (`rundenende-client`). Geteilt wird nur der Ausgang als ein Byte in `0x401`, siehe [Kontrollkanal](../CONTROL_PROTOCOL.md#rundenende-rundenende-client). Der Host entscheidet, keine zweite Autorität. Auch die Rückkehr wählt nur der Host, der Client folgt über `servertravel` (`ClientMayStartTravel`).
- **[Belegt, gescheitert] `TriggerEndRound(Lose)` beim Client:** Es öffnete keinen Bildschirm, und sein Meta-Stand im Mod-Ordner änderte sich. Darum sperrt `RunLossAllowed` eine Niederlage beim Client jetzt ganz.
- **[Belegt, gescheitert] Umschalten auf jeder Instanz der Klasse:** `RefreshAsGameOver` auf der Vorlage im `WidgetTree` des Pakets stürzte ab (Lesen `0x110`, keine Besitzer-Instanz). Es gelten nur Instanzen, die über ihre Outer an der `DDMissionGameInstance` hängen.
- **[Belegt] Darstellung:** Nach `FinishMission` schaltet die Mod die Übersicht einmal um: `RefreshAsGameOver` (nur Niederlage), `SetNegativeText` oder `SetPositiveText`, Überschrift tauschen, `PlayRunFinishedAnimation`. Das Spiel blendet die Knöpfe nach der Animation wieder ein, darum blendet die Mod sie bei einer Niederlage jede Sekunde erneut aus.
- **[Belegt] Lauf auf dem Endstand:** Frische Testordner. Niederlage an Tag 1, beide in der `MetaBase`. Neuer Run in derselben Sitzung, Rundenende und Lager bei beiden, Reise nach Tag 2: Inventare `complete` und `equal`, Desync-Melder OK. Sieg, beide in der `MetaBase`. Danach Abbruch über das Pausemenü, beide im Hauptmenü. Kein Absturz.
- **[Belegt] Spielstände:** Die vier normalen Spielstände im Testordner blieben über Niederlage, zweiten Run und Sieg Byte für Byte gleich. `Management_SaveSlot_0.sav` des Clients im Mod-Ordner blieb gleich, beim Host änderte er sich. Ein Client bekommt also keine Meta-Gutschrift, siehe [Nutzervorgabe](../SYNC_REQUIREMENTS.md#nutzervorgabe-meta-fortschritt-des-hosts-06112026). Der Run-Slot des Clients wird weiter nur im Mod-Ordner geschrieben.
- **Grenzen:** Die Werte der Wertung sieht der Client als Nullen, weil die Run-Statistik nicht repliziert wird (`opt-ergebnis-werte`). Am Sieg-Bildschirm führt „Fortsetzen“ beim Client wie bisher ins Lager. Der Host entscheidet trotzdem über die Reise.
- **Nicht geprüft:** Zwei PCs und Internet, ein ausgespielter Endbosskampf, Niederlage im Bosskampf, Endlosmodus nach dem neuen Sieg-Bildschirm. Der Endlosmodus-Pfad des Clients ist bis auf die Überschrift unverändert ([`dauerlauf`](../../research/spikes/dauerlauf/README.md)).
- **Testhinweis:** Nach einer Niederlage und nach dem Fokuswechsel zwischen den Fenstern ging der erste Klick auf einen Knopf der Übersicht verloren, der zweite wirkte. Das betrifft `Complete-RoundEnd` beim ersten Rundenende nach einer Niederlage. Mit `-RealSave` fand `Start-Run.ps1` die Routenkarte nicht.

### Trennen ins Hauptmenü (`trennen`)

Stand: Disassembly und zwei Spieltests am 02.11.2026, Build `26187885`.

- **[Belegt]** Der Client-Absturz bei `0x5975A6A` ist eine Folge der fehlenden Inventar-Items, keine eigene Ursache beim Trennen. Er trat nur in Builds ohne den [Inventar-Teilfix](../../research/spikes/a-connect/README.md#inventar-ursache-teilfix-und-verbleibende-grenze) auf.
- **[Belegt]** Aufrufkette laut Absturzbericht: Der Client bekommt die Trennung und baut seine Welt ab. Dabei ruft `AActor::EndPlay` (`0x25E3350`) für jede gestartete Komponente `EndPlay` auf (Vtable `+0x3F0`). `UInventoryComponent::EndPlay` (`0x595BBD0`) läuft über `MyItems` (`+0x120`) und ruft für jedes Item `0x5975A40` auf.
- **[Belegt]** `0x5975A40` geht durch `UInventoryItemInstance::StateObjectLookup` (`TMap` bei `+0x318`) und ruft für jedes Zustandsobjekt die virtuelle Funktion `+0x2A0` und `0x572FBE0` auf. Eine Null-Prüfung des Items fehlt. Die erste Anweisung liest `Item+0x340`, die Bitanzahl der Belegungsbits der Map. Bei einem Null-Item ergibt das genau den gemeldeten Lesefehler an Adresse `0x340`.
- **[Belegt]** Dieselbe Schleife steckt in `RemoveAllItemEffects` (`0x5971BB0`). Das ruft unter anderem `LoadMapByInformation` (`0x5B11170`) für jeden Spieler auf. Fehlende Items können also auch dort abstürzen.

| Test | Client-Inventar in der Mission | Host über Pausemenü ins Hauptmenü |
|---|---|---|
| Spike mit Inventar-Teilfix | `complete` und `equal` wahr | Beide Instanzen landen sauber in `MainMenu`, kein Absturzbericht |
| Gegenprobe ohne Teilfix, lokal gebaut | `complete` und `equal` falsch | Client stürzt ab: `EXCEPTION_ACCESS_VIOLATION reading address 0x340` bei `0x5975A6A`, Rücksprung `0x595C039` in `UInventoryComponent::EndPlay` |

Folgerung: Kein eigener Null-Schutz nötig. Der Absturz verschwindet mit dem Teilfix, weil der Client dann echte Items hat. Fehlt ein Item trotzdem einmal, etwa auf Tag 3 oder bevor die Replikation fertig ist, stürzt der Client an dieser Stelle wieder ab.

Nicht getestet: Trennen an Tag 2 oder später, Trennen aus der `MetaBase`, Abbruch der Verbindung ohne Menü (Host beendet oder Netzwerkfehler). Mit Teilfix gab es nur einen Lauf.

### Was beim Kartenwechsel passiert

- **Controller:** Die Engine ersetzt beide Controller. In `SpawnedPlayers` bleibt der alte Remote-Controller stehen, der neue kommt nie hinein. Nach der Garbage Collection steht dort `null`, und der Gegner-Spawner wählt daraus zufällig ein Ziel. Das erklärt einen nur manchmal auftretenden Host-Absturz.
  `spawnedplayers`, 03.11.2026: Der Spike entfernt jetzt alte/null/doppelte belegte Einträge unter Erhalt von Hash und SparseArray-Buchhaltung und fügt aktuelle Controller über den nativen TSet-Helfer ein. Allokationsbits statt Zeiger-Sentinel; Prüfung im Game-Thread-Sekundentick. Das lesende `players.py` prüft Belegung, Pointer-Hash, Hash-Ketten und exakte PlayerArray-Übereinstimmung. Zwei direkte Missionstravels mit dem isolierten Fix waren konsistent; der bekannte Host-Callback `0x57CC398` trat beim folgenden Wechsel weiterhin auf. Einzelheiten und Testgrenzen im [Spike](../../research/spikes/a-connect/README.md#spawnedplayers-echte-mengeneinträge-spawnedplayers).
- **HUD:** Ab dem zweiten Wechsel wird die HUD des Clients gebaut, bevor der neue `GameState` da ist. `WP_UI` wartet in `PreConstruct` in einer Blueprint-Schleife auf ihn. Diese Schleife läuft auf dem Game Thread, der den `GameState` erst empfangen müsste, der Client hängt also für immer. Eine höhere `NetPriority` des `GameState` half nicht.
- **Inventar:** Die Unterobjekte fehlen schon an Tag 1 dauerhaft, nicht erst kurz beim zweiten Wechsel. Ursache und Teilfix siehe unten. `OnRep_Slots` zurückzuhalten half nicht.

### Inventar-Unterobjekte: Untersuchung `inventar`

Build `26187885`, zwei Instanzen auf einem PC, Loopback, getrennte Test-Spielstände, Start ausschliesslich mit Crash-Schutz.

- **[Belegt] Kontrolllauf nach erster Spike-Änderung:** Menüweg aus `TESTING.md` erneut ausgeführt. Bei frischem Teststand erschien zuerst die Erklärung zum Roadtrip, danach die Routenkarte. Der Routenknoten startete beide Instanzen in der Mission und Gegner erschienen selbständig. Host: je Spieler acht Slots und ein Item; Client: dieselben Array-Längen, aber ausschliesslich Null-Verweise. Auch nach längerer Wartezeit entstanden beim Client keine entsprechenden Unterobjekte. Beim nächsten Tageswechsel wieder Client-Absturz `0x59661C3`.
- **[Belegt] Statischer Befund:** `UInventoryComponent::ReplicateSubobjects` existiert und sendet bereits `MyItems` und `Slots`. Die Komponente hat aber `bReplicateUsingRegisteredSubObjectList` gesetzt. Damit wird dieser klassische virtuelle Pfad ausgelassen. `UBackpackSlot` und `UInventoryItemInstance` verwenden ausserdem den UObject-Standard für `IsSupportedForNetworking`, statt dynamische Netzwerkobjekte ausdrücklich zu unterstützen.
- **[Belegt] Versuch 1:** Nur Netzwerk-Support für beide Unterobjektklassen freischalten: weiterhin acht Null-Slots und ein Null-Item beim Client.
- **[Belegt] Versuch 2:** Zusätzlich in den beiden Erzeugungsfunktionen auf den klassischen Pfad umschalten: An Tag 1 kommen sämtliche Objekte beim Client an. Tag 2 stürzt weiter bei `0x59661C3` ab. Neue Inventarkomponenten übernehmen dort die bestehenden Arrays, ohne die Erzeugungsfunktionen erneut aufzurufen. Die Umschaltung muss also für jede neue Komponente erfolgen, nicht nur beim Anlegen ihrer Inhalte.
- **[Belegt] Teilfix:** `ReadyForReplication` jeder `UInventoryComponent` schaltet vor dem ursprünglichen Aufruf ausschliesslich diese Komponente auf ihren vorhandenen klassischen Pfad. Zwei klassenspezifische virtuelle Overrides erlauben Netzwerk-Support der Slots und Items. Keine Änderung an Outer, Persistenz oder globalen Engine-Einstellungen. Die ursprünglichen drei Null-Schutzsprünge sind vollständig entfernt.
- **[Belegt] Zwei unabhängige Sitzungen mit Teilfix:** Menü → Tag 1 → `!finish` → Lager → Routenkarte → Tag 2. Host und Client bleiben verbunden; auf dem Client sind beide Inventare vollständig. An Tag 2 wurden Slot-Koordinaten, Belegung relativ zu `MyItems`, ItemData, Pivot, Turns und die replizierten Zustandsbits zwischen Host und Client verglichen: identisch. In der zweiten Sitzung zusätzlich derselbe Vergleich an Tag 1 und nach zehn weiteren Sekunden an Tag 2. Das Werkzeug dafür ist `tools/spike/inventory.py`.
- **[Belegt] Grenze:** Beide Versuche der anschliessenden Reise auf Tag 3 endeten mit einem Host-Absturz im indirekten Callback bei `0x57CC395` beziehungsweise `0x57CC398` (nächster Stack-Eintrag `0x315A764`). Der Callback liest ein Objekt und springt über dessen Vtable bei `+0x490`; die Objektklasse und der Zusammenhang mit dem Inventar sind ungeklärt. In einer Sitzung folgte ein Client-Absturz bei `0x57D080C`. Keine Aussage, dass ein kompletter Run funktioniert oder diese Folgefehler unabhängig vom Teilfix sind.
- **Nicht geprüft:** Inventarbedienung/RPCs des Clients, Belohnungen mit mehreren Items, Item-Effekte, Internet/Latenz/Paketverlust, vollständiger Run. `obj gc` wurde an beide Instanzen gesendet; dessen tatsächliche GC-Ausführung ist mit den vorhandenen Logs nicht belegt.

#### Tag-3-Callback: Lebensdauer des Achievement-Detektors (`tag3`)

Stand 03.11.2026, Build `26187885`. Kein weiterer Null-Schutz in Inventar-Schleifen.

- **[Belegt, Disassembly und Laufzeit-Vtable]** Der einzige RIP-relative Verweis auf `0x57CC390` im untersuchten Codebereich kommt aus `0x57CB220`. Diese Funktion steht bei `HitByEnemyTypeAchievementDetectorComponent` im BeginPlay-Slot `+0x3E8`. Sie erzeugt einen Next-Tick-Timer mit einem **rohen Component-Zeiger** als TFunction-Capture. Der Callback liest diesen Zeiger und ruft virtuell `+0x490` auf.
- **[Belegt, Disassembly]** Der dazugehörige EndPlay-Override `0x57D0A40` ruft die Basisklasse und räumt eine Delegate-Bindung auf. Den Next-Tick-Timer räumt er nicht auf. Ein UObject-gebundenes Delegate, dessen Lebensdauer die Engine prüfen könnte, wird für diesen Callback nicht benutzt.
- **[Belegt, Gegenprobe]** Mit korrigierter `SpawnedPlayers`-Menge, aber unverändertem Timerpfad, reproduzierte ein direkter Wechsel nach zwei Missionstravels den Host-Absturz `0x57CC398`, Stack danach `0x315A764`. Eine intakte Controller-Menge alleine reicht also nicht.
- **[Umgesetzt]** `Inventory.cpp` bewahrt nur für diesen Callsite den echten zurückgegebenen TimerHandle und TimerManager auf. Beim EndPlay dieser Component wird der Handle über den nativen FindTimer-Pfad geprüft und ein noch lebender Timer vor dem ursprünglichen EndPlay gelöscht. Die ursprünglichen BeginPlay-/EndPlay- und Callback-Inhalte bleiben erhalten; keine Objekt-Nullprüfung im abstürzenden Callback, kein Abschalten des Achievement-Systems, keine neue Inventar-/Outer-Manipulation.
- **[Belegt, begrenzter Laufzeittest]** Byte-/Vtable-Prüfungen bestanden, Timer registriert und bei EndPlay wiederholt tatsächlich abgeräumt. MetaBase → Mission → Mission → MetaBase blieb verbunden; die Inventare waren nach dem zweiten Missionstravel vollständig und identisch. Beim folgenden Wechsel in die Mission blieb der Host am Leben, aber der Client stürzte neu bei `0x178BA90` ab (Lesen von `0x8C`, danach `0x58B41AB`, `0x58A6065`). Im lokalen Integrationstest mit `spawnedplayers` erneut reproduziert.
- **[Statisch eingegrenzt, nicht behoben]** Der neue Client-Stack führt über die Spawner-Initialisierung `0x58A58E0` nach `0x58B4160`. Dessen Schleife prüft die Figur, aber nicht deren `AttributeSet` bei `Character+0x7D8`; sie übergibt `AttributeSet+0x80` an den Getter `0x178BA90`, der nochmals `+0xC` liest. Ein fehlendes AttributeSet erklärt exakt `0x8C`. Ob Replikationsreihenfolge oder ein falscher lokaler Initialisierungspfad zugrunde liegt, ist offen. Kein weiterer Null-Schutz eingefügt.

**Einordnung:** Die Lebensdauerhypothese ist durch Capture, fehlenden Cleanup und den begrenzten Vergleich stark gestützt. Kein echter Menü-/Tagesablauf bis Tag 3 oder vollständiger Run mit dem neuen Fix belegt; die Inventar-Aufgabe bleibt offen. Direkte `servertravel`-Stresstests sind keine Tageswechsel über die Host-Route. Folgeabstürze und mögliche weitere unsichere Timer bleiben offen.

#### Echte Route bis Tag 4 (`tag3`, Übergabestand)

Stand 03.11.2026, Build `26187885`. Getestet nur über `Start-Session.ps1`: Menü → MetaBase → Run → Routenkarte, je Tag Knoten wählen, `!finish`, Lager bestätigen. Zwei Instanzen, Loopback.

- **[Belegt] Host-Absturz bei der Reise auf Tag 3 war nicht der Timer.** Mit Timer-Fix stürzte der Host auf der echten Route weiterhin ab. Ursache ist ein Lambda-Delegate des `AMapGenerator` (Vtable `0x9613280`, Execute `0x59CAE70`, ExecuteIfSafe `0x59CB020`). Es speichert einen rohen Generator-Zeiger bei `+0x18` und `&CurrentGenData` bei `+0x20` und ruft den Generierungsschritt `0x59D9090` ungeprüft auf. Nach der Reise feuert es für den Generator der alten Karte.
- **[Umgesetzt] `Inventory.cpp`:** Beide Vtable-Einträge prüfen, ob der Generator noch in `GUObjectArray` steht und zur aktuellen Welt gehört (Outer = Level, dessen Outer = `GWorld`). Sonst wird nur dieser Schritt ausgelassen und geloggt (`MapGen step: generator of an old world`).
- **[Gescheitert, korrigiert]** Die erste Fassung der Prüfung las den alten Generator ohne Schutz. Auf dem Weg zu Tag 4 war dessen Speicher schon freigegeben, und die Prüfung selbst stürzte beim Host ab. Jetzt fängt SEH eine Zugriffsverletzung ab und wertet sie als „alt“.
- **[Umgesetzt] `Client.cpp`, Absturz `0x178BA90`:** `ReadyExpAggregate` ersetzt den Einstieg `0x58B4160`. Fehlt bei einer Figur noch das AttributeSet (`Character+0x7D8`), gibt sie den bisherigen Wert bei `+0x314` zurück; der nächste Aufruf versucht es erneut. Keine Figuren übersprungen, keine Attribute erfunden. Die Entscheidung ist ohne Spiel getestet (`tests/Run-AttributeReadiness.ps1`). Auf der Route trat `0x178BA90` nicht mehr auf, im Log steht nur einige Male „awaiting character AttributeSet“.
- **[Belegt, zweimal] Tag 3 erreicht.** Beide Läufe kamen über die echte Route auf Tag 3, mit je genau einem ausgelassenen Generator-Schritt. `inventory.py` ergab an Tag 1, 2 und 3 `complete: true` und `equal: true`. Beim Host gab es danach keinen Absturz mehr.
- **[Belegt] Client-Abstürze an Tag 4**, jeweils direkt nach `OnRep_DayNum`. Der Client kennt dort Objekte nicht, die nur der Host hat:
  1. `0x4B68195`, Lesen `0x1080`, über `0x5847AEB`. Die AbilitySystem-Suche `0x4B68180` bekommt einen leeren Besitzer. Behoben mit `PatchDayAttributeLookup`: bei leerem `rcx` den Rest bis `0x5847AF2` auslassen. Die Funktion hat `+0xC8` zuvor schon geleert, der nächste Aufruf versucht es also erneut.
  2. `0x59DFD61` über `0x59D8194` (ProcessEvent). Ein Kartengenerator-Schritt `0x59DFC70` nutzt `+0xC8`, das es nur beim Host gibt. Behoben mit `PatchMapGenHostObject`: bei null zum vorhandenen Ausgang `0x59DFE07`.
  3. **Offen:** wieder `0x4B68195`, Lesen `0x1080`, diesmal über die Rücksprungadresse `0x59A4B90`. Der Aufruf liegt vermutlich bei `0x59A4B8B`. Stack: `0x59A4B90`, `0x25DDABB`, `0x2D8CBEC`, `0x5801443`, `0x25E19AD`, `0x323576A`, `0x2A842DC`. Kurz davor im Client-Log: „Exp aggregate: awaiting character AttributeSet“ und die Übernahme von `MGP_Forest_Roadstops` durch den Kartengenerator. Die Patches 1 und 2 waren aktiv und meldeten keine Byte-Abweichung, ihre Abstürze traten in diesem Lauf nicht mehr auf. Belegt ist das nur mit einem Lauf.

**Weiter in [Tageswechsel](#tageswechsel-client-verliert-die-playerstates-tageswechsel-übergabestand).** Die drei Abstürze waren Folgen davon, dass dem Client ab Tag 4 die PlayerStates fehlen.

**Abnahme:** Ein Run über die echte Route durch alle 8 Tage, mit dem Gebietswechsel nach Tag 4 (gestreifte Knoten, vermutlich Torboss) und dem Endboss am Ende. Tag 5 liegt auf der Routenkarte bei x≈400. Danach den Endlosmodus starten und über mindestens zwei Gebietswechsel weiterfahren. An jedem Tag `inventory.py` mit `complete` und `equal`, kein Absturz auf beiden Seiten.

**[Belegt, SDK] Endlosmodus**, nur statisch aus dem Dump, im Spiel nicht geprüft:

- `UEndlessmodeSubsystem` ist ein GameInstance-Subsystem mit `StartEndlessMode`, `ResetEndlessMode`, `IsEndlessModeActive` und `IsEndlessModeUnlocked`. Die Freischaltung hängt an einem Content-Locker, der Zustand an der Run-Persistenz.
- Tagesinhalte werden über den Tag innerhalb der Karte und `bIsEndlessMode` bestimmt, etwa Spezialruns und `RequiresGatewayBossForDay`. `GetNumDaysPerMissionMap` gibt die Tage je Karte vor.
- Gegnerwerte skalieren mit dem absoluten Tag (`CalculateScaledValueForAbsoluteDay`). Ein Fix darf deshalb weder eine Obergrenze von 8 Tagen noch feste Tageswerte annehmen.
- Offen: ob die Test-Spielstände den Endlosmodus freigeschaltet haben und wie der Wechsel vom Endboss in den Endlosmodus beim Client ankommt.

**Nicht geprüft:** Tag 5 und später, Endlosmodus, Client-Inventarbedienung, Belohnungen mit mehreren Items, Internet. Ob Patch 1 und 2 nur Symptome abfangen oder der Client dort grundsätzlich einen Host-Pfad ausführt, ist offen.

#### Tageswechsel: Client verliert die PlayerStates (`tageswechsel`, Übergabestand)

Stand 03.11.2026, Build `26187885`. Drei Läufe über die echte Route mit Seed `20795` und den Knoten (62, 213), (160, 213), (255, 213), (352, 112), (448, 230), Ablauf wie `Travel-Day.ps1`. Gestartet nur über `Start-Session.ps1`, zwei Instanzen, Loopback.

- **[Umgesetzt] Absturz 3 behoben, Patch 1 ersetzt.** `PatchAttributeLookupEntry` prüft am Anfang der AttributeSet-Suche `0x4B68180` selbst: Ist `rcx` null, gibt sie null zurück, wie für ein fehlendes Set. Das prüfen die Aufrufer schon. Damit sind alle Aufrufer gedeckt, auch `0x59A4B90`, und der tagesgebundene `PatchDayAttributeLookup` (Call `0x5847AE6`) entfällt. In allen drei Läufen gab es an Tag 4 keinen Absturz mehr bei `0x4B68195`.
- **[Belegt, drei Läufe] An Tag 4 hat der Client 0 PlayerStates**, der Host 2. An Tag 1 bis 3 sind beide Seiten vollständig, mit `complete` und `equal`. Das Client-Log zeigt dabei `NewActor failed: ... archetype=null` für die PlayerState-Kanäle. An Tag 5 stürzt der Client ab (`0x56B16D9`, Lesen `0x3D0`, über `0x58CED80`, `0x58C9311`, `0x58B4F08`), vermutlich als Folge davon. Die Abstürze 1 bis 3 aus `tag3` waren ebenfalls Folgen: Code, der beim Client einen PlayerState erwartet.
- **[Belegt] Ablauf beim Client.** `SerializeNewActor` (`0x2D09B90`) löst den Archetyp über eine NetGUID auf. Bei `0x2D0A426` ist er null, der Actor wird nicht angelegt. `UActorChannel::ProcessBunch` setzt den Kanal dann bei `0x2995F7B` auf Broken und schickt `NMT_ActorChannelFailure` (`0x29A2310`). Der Host ignoriert das, der Actor fehlt für die ganze Karte.
- **[Belegt] Im NetGUID-Cache des Clients fehlen an Tag 4 genau zwei Einträge:** `0x125` (`Default__BP_DDPlayerState_C`, der Archetyp) und `0x127` (Paket `/Game/DDSurvivors/Blueprints/Player/BP_DDPlayerState`). An Tag 1 bis 3 sind beide da, ihre Nachbarn `0x123` und `0x129` bleiben auch an Tag 4. Der Host hat beide Einträge weiter. Der Host schickt für bekannte GUIDs nur die Nummer, also kann der Client den Archetyp nicht mehr über den Pfad finden. Zwischen Tag 3 und 4 sank die Zahl der Einträge beim Client von 7257 auf 7055. Werkzeug: `tools/spike/guidcache.py <pid> DDPlayerState`.
- **[Belegt] Der Client lädt die PlayerState-Klasse beim Wechsel von Tag 1 auf 2 neu** (neuer Objektindex), der Host behält sie. Danach blieb sie in einem Lauf bis Tag 4 dieselbe, die Einträge fehlten trotzdem. Das Entladen der Klasse allein erklärt den Verlust also nicht.
- **[Gescheitert] Klassen im RootSet halten.** Jede Klasse, die der Client über das Netz anlegt, im RootSet halten, änderte nichts: Die Einträge fehlten weiter.
- **[Gescheitert] Ablauf in `CleanReferences` abschalten.** `FNetGUIDCache::CleanReferences` (`0x2CF34B0`) stempelt Einträge mit ungültigem Objekt und löscht sie 90 s später bei `0x2CF363F`, ohne erneut zu prüfen. Ein Patch bei `0x2CF362E`, der beim Client statische GUIDs behielt und nur den Stempel löschte, war aktiv und änderte nichts. Er ist wieder ausgebaut. Die Einträge gehen also auf einem anderen Weg verloren.
- **[Gescheitert] Diagnose an `ObjectLookup.Remove`.** `0x2D05470` hat nur zwei Aufrufer, `0x2D04C2D` und `0x2D04CB9`, beide in `0x2D04BE0` (Registrierung einer GUID für ein Objekt, entfernt vorher alte Einträge zur GUID und zum Objekt). Ein Log-Hook für statische GUIDs meldete in einem ganzen Lauf bis Tag 4 nichts.
- **[Gescheitert] Schnelltest mit `servertravel`.** Eine Schleife aus `servertravel /Game/Maps/DDDynamic_Map?listen` mit `gc.CollectGarbageEveryFrame 1` beim Client zeigte den Fehler auch ohne jeden Fix nicht. Sie bildet den Tageswechsel also nicht nach und taugt nicht als Testumgebung.

**Offene Spuren:** Weitere Wege, auf denen Einträge verschwinden oder unauffindbar werden: das Einfügen mit Ersetzen bei `0x2CE9D42` (in `0x2CE9BA0`, aufgerufen bei `0x2D04B94`), eingebettete Löschungen außerhalb von `0x2D05470`, ein Neuaufbau des ganzen Cache oder ein geänderter Schlüssel. Der Schlüssel wird mit `0x3FFFFFFFFFFFFF` maskiert, die Rohwerte der Slots um `0x125` sind noch nicht angesehen. Offen ist auch, ob Tag 4 am Tag selbst oder an der Laufzeit seit dem ersten Wechsel hängt.

**Nachtrag `testumgebung` (04.11.2026):** Die Läufe oben hatten einen kaputten Ladeablauf. Ab Tag 2 blieb die Welt pausiert, und die Figur des Clients wurde am Busplatz zerstört, siehe [Pausierte Welt und Busplatz](#pausierte-welt-und-busplatz-testumgebung). Mit beiden Korrekturen fehlten die PlayerStates an Tag 4 in keinem Lauf mehr, auch `0x125` und `0x127` blieben im Cache. Der Verlust hing also sehr wahrscheinlich am kaputten Laden. Offen bleibt der Client-Absturz an Tag 5 bei `0x56B16D9`, er kommt auch mit sauberem Laden. Das übernimmt `guidcache`.

#### Pausierte Welt und Busplatz (`testumgebung`)

Stand 04.11.2026, Build `26187885`, Route und Seed wie oben, Läufe mit `tools/spike/Run-Route.ps1`. Läufe liegen lokal unter `research/local/session/runs/`.

- **[Belegt] Ab Tag 2 war die Welt pausiert.** `AWorldSettings.PauserPlayerState` (`+0x4A8`) war gesetzt und wird zum Client repliziert. Die Mission startete nie, beide Figuren standen am statischen `PlayerStart` (3467, -399, 952, auf einem Dach), die Spielzeit blieb bei 00:00. Das war das „seltsame Laden“: Die Figuren erschienen irgendwo, bevor die Zone fertig aussah.
- **[Belegt] Ursache: liegengebliebene Zeitanfragen.** `FinishMission` legt im `UTimescaleManager` eine Anfrage des GameState an (Priorität 20, Pause). Normal räumt der Ladestart `0x595C910` aus `SeamlessTravelToLevel` (`0x5976AD0`) mit `ClearAllRequests` auf. Die Spike-Umleitung ersetzt diese Reise durch `servertravel` und übersprang damit das Aufräumen.
- **[Umgesetzt] Spike räumt vor der Reise auf.** `Travel.cpp` ruft vor dem `servertravel` `ClearAllRequests` mit leerer Ausnahmeliste auf, das Log meldet „Reise: Zeitanfragen abgeraeumt 2 -> 0“. Danach lief an jedem Tag die Spielzeit, und keine Seite war pausiert.
- **[Belegt] Die Figur des Clients wurde am Busplatz zerstört.** Beim Rundenstart setzt `BusSpawnPositionGenerator` (`0x59A6CE0`) Bus und Figuren an den Spawnplatz. Danach räumt `0x5991B70` alles weg, was die gesetzten Actors überlappt. Die Figur des Remote-Spielers stand auf derselben Stelle wie die Host-Figur, war aber nicht in der Schonliste. Sie bekam `EndPlay` mit Grund 0 (Destroyed), Stapel `0x5992238`, `0x59A7DDE`, `0x59D9223`. Der Client stand danach ohne Figur da.
- **[Umgesetzt] Busplatz schont alle Spielerfiguren.** `TestEnv.cpp` hängt sich an `0x5991B70` und ergänzt die Schonliste um die Figuren aller PlayerStates (`PawnPrivate`). Log: „Busplatz: 1 geschuetzt, 1 Spielerfiguren ergaenzt“. Für die Mod gehört das in den Sitzungsteil beim Host.
- **[Belegt, zwei Läufe] Ergebnis.** Mit Tutorial-Sperre, Aufräumen und Busplatz-Hook waren Tag 1 bis 4 in beiden Läufen sauber: beide Seiten 2 PlayerStates, 2 Figuren am Bus, gleiche Zahl an `MapTile`s, keine Pause, NetGUID-Cache wachsend (2248, 3339, 5435, 5620 und 2260, 3374, 5489, 5572), kein `NewActor failed`. An Tag 5 stürzt der Client in beiden Läufen bei `0x56B16D9` ab (Lesen `0x3D0`, Stapel `0x58CED80`, `0x58C9311`, `0x58B4F08`).
- **[Hinweis] Ring in der `MetaBase`.** Der Startring löst nur bei einer durchgehenden Bewegung hinein aus, nicht bei mehreren kurzen Tastendrücken. Steht der Host schon im Ring, muss er erst hinaus. `Start-Run.ps1` liest dafür die Position und versucht es bis zu dreimal.

#### Tag-5-Absturz: lokaler Blockaden-Ablauf auf dem Client (`guidcache`)

Untersuchung am 04.11.2026, Build `26187885`, eingefrorene Entwicklungskopie. Eigene Sitzung mit `Start-Session.ps1 -Build`/CrashGuard und getrennten Test-Spielständen, Seed `20795`, echte Route. Tag 1 bis 4 erneut sauber geprüft; beim nächsten Knoten (448, 230) derselbe Client-Absturz: `0x56B16D9`, Lesen `0x3D0`. Keine fehlenden PlayerStates bis Tag 4. Der automatische erste Lauf erreichte wegen einer zu kurzen äußeren Laufzeitgrenze nur die Rundenübersicht an Tag 4; Fortsetzen/Lager und die Tag-5-Auswahl wurden danach in derselben Sitzung manuell über die Testskripte bedient.

- **[Belegt, dynamisch mit REA/Frida]** Auf dem Client startet ein `HighwayBlockageEventComponent` den Ablauf `0x58B4E40` → `0x58C9180` → `AEnemySpawner`-Spawn-Schleife `0x58CECE0`. Welt und NetDriver sind vorhanden, `ServerConnection` ist gesetzt, der World-GameMode und `EnemySpawner.GameMode` (`+0x3C8`) sind null. Der Host führt Spawns mit gültigem GameMode aus. Client-Beobachtung: Evidence `ev_86713c41335be51388d87208e5e66f66aedd61b01bc2ddf8e6c327db63930209`; Host-Gegenbeobachtung `ev_ccc1b3ccf1407d9ec7b406d4ec90dbd7fca53016733c8761ce43d0f10bfd984c` (begrenzte Aufzeichnungsmenge). Rohdaten bleiben privat.
- **[Belegt, Disassembly]** Bei `0x58CED42` wird der GameMode des Spawners geladen. Ohne Nullprüfung addiert `0x58CED70` dessen `SpawnedPlayers`-Offset `0x388` und ruft die Mengen-Kopie `0x56B16C0`. Deren Zugriff `Quelle+0x48` bei `0x56B16D9` ergibt bei null genau `0x388+0x48=0x3D0`. Der ältere Nullschutz bei `0x58CEDC7` liegt erst dahinter und schützt nur einen ausgewählten Controller, nicht den GameMode.
- **[Belegt, Reflection und Disassembly]** `UBlockadeEventComponent::OnLoadingFinished` führt über den Exec-Thunk `0x5666F90` zum gemeinsamen Einstieg `0x58BB360`. Dort wird ein verzögerter Timer eingerichtet (`DelayedLoadHandle`, `+0x118`); dessen Adapter `0x58AA5F0` ruft den virtuellen Blockadenstart bei VTable-Byteoffset `0x4E8` auf. Es handelt sich nicht um `UActorComponent::BeginPlay`. Der Highway-Ablauf erzeugt Gegner und Missionsziele und ist damit ein Host-/Autoritätsablauf, kein bloßes Client-Rendering.
- **[Fix in Prüfung]** `Client.cpp` prüft am gemeinsamen `OnLoadingFinished`-Einstieg die aktuelle Netzrolle über World/NetDriver/ServerConnection, bevor der Timer angelegt wird. Netzwerk-Clients führen diesen lokalen Blockadenablauf nicht aus; Host und Standalone behalten das Original. Kein erfundener Client-GameMode, kein Tag-/Biomvergleich, keine NetGUID-Sonderliste und kein globaler Schutz im Mengen-Kopieroperator. Der Fix soll somit auch andere Blockaden-Unterklassen und spätere Gebietswechsel abdecken; diese Reichweite ist noch im Spiel zu prüfen.

**Offene Abnahme:** Korrigierten Lauf wiederholen, Tag 5 und spätere Tage prüfen, anschließend Endlosmodus mit mindestens zwei Gebietswechseln. Ein behobener Tag-5-Einstieg ist noch kein Beleg für einen dauerhaft stabilen Run oder vollständig replizierte Blockaden-/Missionszielanzeigen.

**Folgebefund (04.11.2026):** Drei Läufe mit Blockaden-Schutz blieben am Leben, verloren an Tag 5 aber die beiden PlayerStates. Der gezielte Frida-Trace belegt das Entfernen von PlayerState-Paket und Archetyp (GUIDs `0x127`/`0x125`, Flags `0x10`) durch den Ablaufzweig von `CleanReferences`, Aufrufer `0x2CF369A` (Evidence `ev_917dca7c04a1e6bfd24ce90991f884ed8a3f6e7c38caca213a297c24f5c56bb6`). Ein erster allgemeiner Trace war auf 256 Meldungen begrenzt und enthielt diese späteren Löschungen nicht.

**Nicht erfolgreich:** Der anschließende Lauf mit zusätzlichem Ablauf-Schutz für nachladbare statische Pfade verlor an Tag 5 wieder die PlayerStates und meldete zwei neue `NewActor failed`. Das Client-Log bestätigt die Installation des Patches; synthetische Tests allein sind daher kein Wirksamkeitsnachweis. Der Schutz bleibt ein zu untersuchender Kandidat, keine abgeschlossene Lösung. Ein weiterer instrumentierter Lauf mit explizitem Test-Godmode untersucht die Laufzeitbedingungen des Schutzes. Acht Tage und Endloswechsel sind weiterhin nicht abgenommen.

**Ursache des fehlenden Schutzes belegt:** Im instrumentierten Folgelauf ist `GWorld` beim Ablauf und Entfernen beider GUIDs null, obwohl der iterierte Cache weiterlebt (Evidence `ev_04e83adc6c227abbe9d8058d2f17d8ffcb1760aa43c08b5f695b8cd4e4da5a52`). Damit ist die bisherige World-basierte Cache-Prüfung gerade während Travel-GC unwirksam. Der nächste Kandidat liest den eigenen Driver aus `FNetGUIDCache+0x150` (Laufzeitbeobachtung `ev_8437130ab5cb5a1cc53d9282cc333308e3113994df1954d2ba29a1bd88ae27c8`), prüft dessen ServerConnection und den Rückverweis `Driver+0x1C8` auf genau den iterierten Cache. Kein gecachter alter World-Zeiger und weiterhin kein starker UObject-Verweis.

**Test-Godmode, erste Schadens-Gegenprobe:** Auf Tag 5 blieben beide autoritativen Figuren beim Host mit `State.Invincible` nach je 5 angefordertem Schaden bei 100 HP. Nach `!god off` senkten dieselben Befehle beide auf 95 HP; anschließend wieder eingeschaltet. Das belegt den Schadenstest für Host- und Client-Spieler beim Host, noch nicht die vollständige Client-Replikation (in diesem Lauf fehlen dort bereits die PlayerStates). Wiederholbare Vollprobe: `tools/spike/Test-Godmode.ps1`, nur ohne gleichzeitige Routenautomatisierung; setzt beide Instanzen abschließend auf Godmode EIN.

**Erster erfolgreicher Acht-Tage-Übergangslauf:** Mit Cache-eigenem Driver statt `GWorld` wurden am 04.11.2026 Tag 1–8 einschließlich der zweiten Tag-5-Mission erreicht. Sämtliche protokollierten Einstiegskontrollen waren sauber: beidseits zwei PlayerStates/Spielerfiguren, passende Kartenobjekte/Positionen, erhaltene Spieler-GUIDs und null neue `NewActor failed`. Die Inventarvergleiche an Tag 5, der Folgemission sowie Tag 6–8 waren vollständig und gleich. Die sinkende Zahl lebender Cache-Einträge ist kein Fehler für sich; `check_round.py` trennt jetzt SparseArray-Slots von tatsächlich gelesenen Einträgen und prüft weiterhin die benötigten Identitäten.

**Godmode-Vollprobe:** EIN/AUS/EIN mit Schaden an beiden autoritativen Spielern und Prüfung ihrer Client-Replikate bestand an Tag 5 und erneut nach Reise an Tag 6. Mit Schutz bleiben die HP konstant, ohne Schutz sinken sie und der niedrigere Wert repliziert; erneutes Einschalten heilt nicht und verhindert weiteren Abzug. An Tag 6 lief während der ausgeschalteten Gegenprobe zusätzlich Kampf (ein Spieler sank auf 25 statt nur 95 HP); damit ist dieser Lauf kein isolierter numerischer 5-Schaden-Nachweis, wohl aber eine positive/negative Schutz- und Replikationsprobe. Die Testhilfe sollte nur in einer ruhigen Situation geprüft werden.

**Grenze:** Missionen wurden mit `!finish` abgekürzt, an Tag 8 erschien der Sieg-Bildschirm. Das belegt Reisen/Rundenübergänge, keinen natürlich ausgespielten Bosskampf. Der sichtbare Endlos-Einstieg wurde bestätigt, anschließend scheiterte aber bereits das Laden von Tag 9 (Siedlungen) an einem neuen Client-Absturz `0x58C5D8B`, Lesen `0xA8`, Aufrufer `0x58CBBCE`. Die Endlos-Abnahme mit zwei weiteren Gebietswechseln bleibt ausdrücklich offen.

#### Endlos-Tag 9: SneakApproach verwendet unvollständiges Ziel wieder (`guidcache`)

- **[Belegt, Crash/Disassembly]** `0x58C5D40` ruft die Zielinitialisierung `0x58A51F0` auf, liest anschließend `Component+0xE8` und daraus ungeschützt `+0xA8`; ein nuller PlayerCharacterMesh erklärt genau den Zugriff `0xA8` bei `0x58C5D8B`. Der Tick `0x58CBBB0` ruft die Funktion auf.
- **[Belegt, Runtime-VTable]** Der Tick liegt im Slot 128 von `SneakApproachComponent` (VTable `0x95D1428`), identifiziert am Defaultobjekt des Hosts mit REA/Frida: Evidence `ev_f9bdb05be2f72c1203183f37744f4c6b7c4eb79b7f2346750e20d80fbf40987d`.
- **[Belegt, Disassembly]** Die Initialisierung schreibt zunächst das ausgewählte Ziel an `+0xE0`, danach dessen Mesh und PlayerState an `+0xE8`/`+0xD8`. Am Ende prüft sie beide Abhängigkeiten. Beim folgenden Aufruf überspringt sie aber alle Prüfungen und liefert direkt Erfolg, sobald der Zielzeiger unverändert ist (`0x58A5266` → `0x58A530D`). Ein noch nicht vollständig repliziertes Ziel kann damit im nächsten Tick als vollständig gelten.
- **[Kandidat, noch im Lauf zu prüfen]** Der Wiederverwendungszweig prüft nun ebenfalls Mesh und PlayerState; fehlen sie, wird die originale Zielinitialisierung erneut ausgeführt. Keine erfundenen Meshes, kein pauschales Abschalten von Client-Gegnern und kein Überspringen des letzten Speicherzugriffs. Die vollständige Entscheidungsmatrix und der tatsächlich erzeugte Stub sind an synthetischem Speicher geprüft. Ein frischer Wiederholungslauf mit allen drei Korrekturen läuft; erst dessen Ergebnisse können Laufzeitwirksamkeit belegen.

**Wiederholungsergebnis:** Mit allen drei Korrekturen Tag 1–8 erneut geladen und den Endlosmodus bis Tag 13 gefahren. Tag 9–11 und Tag 13 hatten saubere Einstiegskontrollen und vollständige, gleiche Inventare. Der zweite Endlos-Biomwechsel ist damit im begrenzten Übergangstest erreicht: Siedlungen (9/10) → Felder (11/12) → Wälder (13). Tag 13 zeigt auf beiden Instanzen dieselbe Highway-Szene und Spieler am Bus; das Missionsziel-Banner ist nur beim Host sichtbar und nicht als replizierte UI abgenommen.

Der Tag-9-Client-Trace beobachtete genau den neuen Wiederholungszweig: gleiches Ziel, PlayerState vorhanden, Mesh noch null (Evidence `ev_1dafead1d3b2e7e0783b95f9eee9fccd35dc273bb3c5f3f5a6194b8e20585f94`, auf zwölf Meldungen begrenzt). Die ursprüngliche Absturzsituation ist also im korrigierten Lauf tatsächlich wieder aufgetreten, nicht nur zufällig ausgeblieben.

**Nicht als sauber umetikettieren:** Im Wiederholungslauf meldete die spätere Tag-8-Kontrolle nur den Abstand beider Figuren vom Bus als Abweichung; Positionen waren zwischen Host/Client gleich, keine neuen Actor-Fehler und Inventare vollständig/gleich. Diese spätere Kampfaufnahme ersetzt keine Spawn-Messung direkt nach Laden. An Tag 12 meldete die Prüfung eine pausierte Welt; ein sichtbares Belohnungsfenster beim Host erforderte das Ablegen eines Gegenstands ins Inventar und Bestätigen. Danach war die Pause auf beiden Seiten aufgehoben, die erneute Prüfung sauber und auch der neue Revolver vollständig/gleich repliziert. Kein Entfernen von PauserPlayerState per Speicherpatch.

**Testgrenzen vor der Abschlussentscheidung:** Der Lauf verwendet Godmode und abgekürzte Missionen (`!finish`), also keinen natürlich ausgespielten Endboss. Die automatische Route wurde erst im Verlauf um gespeicherte Inventarvergleiche für jeden einzelnen Tag ergänzt; der neue automatische Einzelnachweis für Tag 1–4 wurde in diesen Läufen nicht nachgeholt. Ein begrenzter Lauf bis Tag 13 beweist keine unbegrenzte Stabilität. Die eigene Sitzung wurde nach Sicherung von Logs, Gesundheits-/Inventarzustand und Frida-Evidence beendet; anschließend waren alle 54 eingefrorenen Originaldateien unverändert.

#### Abschluss und akzeptierter Testumfang (`guidcache`)

**Nutzerentscheidung vom 04.11.2026:** Der erreichte Run-/Endlos-Stand gilt für diese Aufgabe als ausreichend geklärt und abgesichert; `guidcache` ist abgeschlossen. Weitere genauere Endlos-Tests, ein natürlich ausgespielter Bosskampf oder das Nachholen der automatischen Einzelprotokolle sind vorerst keine Abschlussvoraussetzung. Die oben genannten Testgrenzen bleiben als Tatsachen erhalten, nicht als offene Restaufgaben. Erst wenn im weiteren Testing ein konkretes neues Problem auftritt, wird dafür ein neues, abgegrenztes TODO mit Reproduktion und Nachweisen angelegt. Keine vorsorgliche Dauer-Testaufgabe und keine Behauptung unbegrenzter Stabilität.

Wichtiger Übergabestand für Build `26187885`:

- **Blockaden:** Auf dem Client keine lokalen Host-Ziel-/Spawn-Timer anlegen; Host und Standalone behalten ihren Originalablauf.
- **NetGUIDs:** Nachladbare statische Pfadidentitäten im Verbindungscache erhalten, nicht UObjects pinnen. Dynamische, NoLoad- und Broken-Einträge bleiben bereinigbar; Read-only-Zeitstempel unverändert lassen. Während Travel-GC ist `GWorld` null: Cache-eigenen Driver und dessen Rückverweis prüfen.
- **SneakApproach:** Dasselbe Ziel ist erst mit Mesh und PlayerState wiederverwendbar. Bei fehlenden Abhängigkeiten die Originalinitialisierung erneut versuchen; keinen pauschalen Client-KI-Stopp einbauen.
- **Testhilfe:** `Start-Session.ps1 -Build -Godmode`, je Instanz `!god on`/`!god off`; nur Spike, nicht Spielstand oder Produktionsmod. EIN/AUS/EIN-Schaden und Client-HP-Replikation geprüft; keine Heilung. Gegenprobe nur in ruhiger Situation ohne Kampf/Reise.
- **Abnahme:** Bis Tag 13, Endlos-Wechsel Siedlungen → Felder → Wälder; PlayerStates, Spieler-GUIDs, Positionen und Inventare geprüft. Tag-8-Abstandsabweichung und normale Tag-12-Belohnungspause bleiben im Verlauf dokumentiert. UI-/Internet-Sync und Portierung nach `src/Game` bleiben bei ihren bestehenden Aufgaben.
- **Prüfungen/Datenschutz:** 84 Python-Tests vor der späteren TODO-Struktur-Integration, native Stub-/Policy-Tests und Spike-Build bestanden. Rohlogs, Screenshots, SDK und dekompiliertes Material bleiben privat. Den aktuellen Nach-Integrations-Teststand nennt der PR.

#### Tutorial-Pause hält den Run an (`testumgebung`)

Ein offener Tutorial-Hinweis pausiert die Welt für beide Seiten über eine Zeitanfrage seiner DialogComponent. In der Testumgebung verfälscht das Ladezeiten und Positionen, im Coop hält es den Partner an. `UTutorialStateSubsystem::SetForceSkipTutorials(true)` schaltet alle Hinweise ab. Das Flag liegt bei `+0xB8`, steht nicht im Spielstand und ist nach jedem Start wieder aus. Der Spike setzt es deshalb auf beiden Seiten, sobald das Subsystem da ist, und prüft es jede Sekunde (`Cheats.cpp`, `SkipTutorials`). `!notutorial` meldet den Stand.

Die Mod macht dasselbe in `src/Game/TutorialAdapter.cpp` (`tutorial-aus`): Als Host oder Client ruft sie einmal je Sekunde `SetForceSkipTutorials(true)`, solange der Schalter nicht steht. Allein, also ohne NetDriver, bleibt das Tutorial an. Geprüft am 04.11.2026 mit einem Spike ohne eigenes Abschalten: Der Host schaltet im Hauptmenü ab, der Client direkt nach dem Verbinden. `Start-Run.ps1` kam ohne Dialoge bis zur Routenkarte, und in der Mission an Tag 1 lief die Uhr ohne offenen Hinweis. Der Schalter blieb über den Kartenwechsel stehen, es gab keinen zweiten Aufruf.

### Was beim Client laufen darf

| Bereich | Host | Client |
|---|---|---|
| Run-Zustand, Seed, Route, Persistenz | Führt | Nicht ausführen. Der Client hat diesen Zustand nicht und braucht einen eigenen Sync |
| Routenkarte, Rundenende, Lager | Führt | Nicht öffnen, Phase nur anzeigen und Eingabe sperren, im Spike umgesetzt (`phasenadapter`) |
| Kartenwechsel | Startet ihn für beide | Folgt nur, startet keinen eigenen |
| Kartenerzeugung | Führt | Darf nicht frei laufen, siehe unten |
| Gegner, Spawner, Loot, Missionsende | Führt | Nur replizierte Ergebnisse anzeigen |
| Kamera | Führt | Läuft lokal auf den replizierten Spielern |
| Eigene Figur | Nimmt die Position vom Client an | Führt Bewegung und Eingabe |
| HUD | Normal | Erst bauen, wenn der `GameState` da ist |
| Inventar | Führt | Darf erst laufen, wenn die replizierten Einträge da sind. Ohne Lösung kein Run über mehrere Tage |

### Rundenende über Tank und Bus (`rundenende-absturz`)

Stand 05.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Seed `20795`, Tag 1.

- **Rundenende:** Eine Runde endet regulär, wenn der Tank voll ist und die Spieler mit dem Bus flüchten (Nutzerangabe). Der Absturz
  „rund 12,5 Minuten nach Missionsstart“ aus dem [Desync-Lauf](../DESYNC.md#langzeitmessung-im-spiel-05112026-nach-merge-von-main) lag
  davor und war deshalb kein Rundenende.
- **[Belegt] Rundenende über den Bus:** Tank beim Host per Speicherschreiben auf 118 von 120 (`UFuelMeter.CurrentFuel` am
  `GS_DDMissionState_C`, `+0xF8`), der Client übernahm den Wert über die Replikation. Der Nutzer sammelte einen Kanister (128) und flüchtete
  mit dem Bus. Host mit „Ende der Runde“, Client mit Spielansicht und Phasenhinweis, kein Absturz, Desync-Melder OK. Danach Lager,
  Routenkarte und Reise zu Tag 2: `check_round.py` sauber, 63 Kacheln auf beiden Seiten, Figuren am Bus.
- `DD_QuickFinishMission` beendet die Runde ohne Tank und Bus, wie `!finish`. Es ersetzt den Busablauf nicht.
- **Offen:** Der Tank ist je Teilnehmer getrennt gewertet, jeder PlayerState hat einen eigenen `UFuelMeter` (Maximum 100). Nach
  Nutzervorgabe ist er ein Gruppenwert, Folgeaufgabe `tank-gemeinsam`. Nachtrag: Der Tank am GameState ist schon der Gruppenwert, siehe [Tank als Gruppenwert](#tank-als-gruppenwert-tank-gemeinsam).

### Tank als Gruppenwert (`tank-gemeinsam`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode, Tag 1. Der Nutzer steuerte beide Figuren.
Ergebnis: **Der Tank ist im Spiel schon ein Gruppenwert, die Mod braucht dafür keinen Code.**

- **[Belegt] Tankanzeigen zur Laufzeit:** In der Mission hat jede Seite einen `UFuelMeter` am `GS_DDMissionState_C` (Maximum 120) und
  je Spieler einen am `BP_DDPlayerState_C` (Maximum 100). Dazu kommen die Vorlagen der Klassen. Gelesen mit `fuel.py` und einer
  Zuordnung über den Outer. Der Tank am GameState startet bei 10.
- **[Belegt] Reflektierte Funktionen:** `DDMissionGameState.GetFuelMeter`, `FuelMeter.IncreaseFuel`, `GetLastLootClaimer`,
  `OnRep_CurrentFuel`, `FuelLoot.Loot`, `LootBlueprintFunctionLibrary.DropRequiredFuel`. Einen Cheat für Treibstoff gibt es nicht.
- **[Belegt] Kanister:** Nach `DD_OpenAllLootSpots` (nach `!cheats`) lagen rund 30 `BP_FuelLoot_C` über die ganze Karte verteilt.
- **[Belegt] Jeder Kanister zählt einmal für beide:** Mitschnitt aller Tanks auf beiden Seiten alle 0,25 s. Kanister des Hosts:
  GameState-Tank 10 → 20, Kanister des Clients: 20 → 30, jeweils bei Host und Client in derselben Sekunde. Die PlayerState-Tanks
  blieben bei 0, nichts zählte doppelt. Nach Auffüllen beim Host auf 118 (Speicherschreiben, der Client übernahm den Wert sofort) zwei
  weitere Kanister: 128, 138 auf beiden Seiten. Der Wert darf das Maximum übersteigen.
- **[Belegt] Voller Tank gibt die Busflucht frei:** Bei vollem Tank liefen beide Figuren zum Bus, die Runde endete. Host-Log
  „Rundenende: Host beendet die Runde, Client wird benachrichtigt“, Client-Log „Host hat die Runde beendet, Client öffnet
  Rundenübersicht und Lager selbst“; der Client zeigte „Ende der Runde“. Die Abfahrtsprüfung des Clients blieb unterdrückt
  (`bus-ende`). Damit ist auch das Rundenende über den echten Bus für `rundenende-client` belegt.
- **Vermutung:** Die PlayerState-Tanks sind ungenutzt oder für einen anderen Spielmodus. Beim Einsammeln änderten sie sich nicht.
- **Nebenbefund, nur Anzeige:** Die Rundenübersicht des Clients zeigt eigene, lokale Werte (Kills 0, „Tag 0/0“). Kein Hindernis für
  einen Run, Kandidat für die optionalen Optimierungen.
- **Werkzeug:** `fuel.py --fill` schreibt alle Tanks, auch einen PlayerState-Tank und die Vorlage der Klasse. Für den Test egal,
  gemeint ist nur der Tank am GameState.

### Busabfahrt nur beim Host (`bus-ende`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode, Tank per Speicherschreiben fast voll.

- **[Belegt] Fehlerbild:** Im Coop-Test endete die Runde nur beim Client. Laut Spike-Trace rief der Client selbst
  `ExtractionPointBase.CanBusTakeOff` und 3 s später `DDMissionGameState.FinishMission` auf und stand danach auf einer Routenkarte, auf
  der er keinen Tag wählen konnte. Der Host blieb in der Mission.
- **[Belegt] Native Funktionen:** Über die `FNameNativePtrPair`-Tabelle gefunden. `CanBusTakeOff(EBusCantLeaveReason&)` liegt bei
  `0x59C3E10` (Thunk `0x56E3A70`), `CheckTakeOffCondition` bei `0x59C4930` ruft es bei `+0x1F` auf. `FinishMission(bool IsLoading)` liegt
  bei `0x58E84C0` (Thunk `0x56BB8C0`). Beide laufen nicht über `ProcessEvent`, deshalb ein Funktions-Hook.
- **Umsetzung** (`ClientPatches.cpp`, Patch „Busabfahrt und Rundenende nur beim Host“): Beim Netz-Client liefert `CanBusTakeOff` immer
  `false` mit Grund `None`, und `FinishMission` läuft nur noch mit `IsLoading`. Der Host entscheidet, der Client folgt über die Reise.
  Regeln `BusTakeOffMayDecide` und `MissionFinishAllowed` in `PatchPolicy.h`, mit Tests.
- **[Belegt] Lauf:** Der Client meldete dreimal „Abfahrtsprüfung beim Client unterdrückt“, der Host beendete die Runde mit dem Bus.
  Host über Rundenübersicht, Lager und Routenkarte nach Tag 2 (Welt 3), der Client folgte in dieselbe Welt mit 2 Spielern.
  Desync-Melder danach zweimal OK, kein Absturz.
- **Nachtrag:** Rundenübersicht und Lager sieht der Client seit `rundenende-client` selbst, siehe
  [Rundenübersicht und Lager beim Client](#rundenübersicht-und-lager-beim-client-rundenende-client).

### Rundenübersicht und Lager beim Client (`rundenende-client`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode, Seed `20795`.

- **Ablauf:** Was lokal bleibt: Rundenübersicht, Lager, Routenkarte und das Ordnen des eigenen Inventars, alles mit dem nativen
  `FinishMission` des Clients. Geteilt wird nur, dass der Host die Runde beendet hat: `FinishMissionHook` merkt sich beim Host das
  Ende der aktuellen Welt, der Kontrollkanal bringt es als `0x401` zum Client, siehe [Kontrollkanal](../CONTROL_PROTOCOL.md#rundenende-rundenende-client).
  Der Client ruft `FinishMission(false)` einmal selbst auf, vorbei an der Sperre aus `bus-ende`, nur wenn die Karten-Id zu seiner
  übernommenen Karte passt (`ClientMayFollowRoundEnd`). Das Ziel wählt weiter nur der Host: `SeamlessTravelToLevel` reist beim
  Client nicht mehr, außer ins Hauptmenü (`ClientMayStartTravel`). Die Inventaränderungen im Lager laufen über die nativen Server-RPCs,
  der Host entscheidet, das Ergebnis repliziert. Code in `MapPatches.cpp`, `ClientPatches.cpp`, `TravelPatches.cpp`, `MapSync.cpp`.
- **Spike:** Mit der Mod sperrt der Phasenadapter (`Mission.cpp`) den Client nur noch beim Warten auf den Host und während der Reise,
  nicht mehr in Rundenübersicht, Lager und Routenkarte.
- **[Belegt] Lauf:** Host-`!finish` an Tag 1. Der Client meldete 280 ms später „Client öffnet Rundenübersicht und Lager selbst“ und
  zeigte „Ende der Runde“, nach „Fortsetzen“ sein Lager mit eigenem Inventar. Er legte seine Pistole ins Lager, bestätigte und stand
  auf einer Routenkarte ohne wählbaren Knoten. Klicks auf Knotenposition und „Zurück“ lösten nichts aus. Danach Host über Lager und
  Routenkarte nach Tag 2: beide in derselben Welt mit 2 Spielern, Karte vom Host übernommen, `Get-Status -Inventory` vollständig und
  gleich, die Pistole des Clients auf beiden Seiten im Lager. Desync-Melder an Tag 2 dreimal OK, Uhr des Clients läuft, kein Absturz.
- **[Belegt] Zwischenstand im Lager:** Solange der Client sein Lager offen hatte, meldeten Desync-Melder und `inventory.py` das Inventar
  ungleich. Der Host hatte die Ablage übernommen (Pistole nicht mehr im Rucksack), beim Client stand sie noch mit lokalem Pivot im
  Rucksack. Nach der Reise war es gleich. Das ist die lokale Anzeige des offenen Panels, wie bei der offenen Airdrop-Auswahl.
- **[Belegt] Spielstand des Clients:** Das lokale `FinishMission` schreibt den Spielstand des Clients (`SaveSlot_DDR_0.sav` im
  Test-`UserDir`, 3093 → 7867 Bytes zum selben Zeitpunkt) mit eigenem Run-Seed, Tag 0, `EndOfDay` und dem Inventar. Der Client hatte
  den Spielstand schon beim Beitritt geschrieben. Ob dabei ein laufender eigener Run eines echten Spielstands verloren geht, ist nicht
  geprüft (Vermutung: ja, der Run-Slot wird überschrieben). Seit [`mod-saves`](#spielstände-der-mod-mod-saves) schreibt die Mod das nur noch in `SaveGames_DDCoop`.
- **Nicht geprüft:** Mehrere
  Rundenenden hintereinander, Itemsäcke im Lager, ein Client, der den Host im Lager überholt. Die Reisesperre des Clients griff im Lauf
  nicht, weil seine Routenkarte keinen Knoten anbot; sie ist nur in Tests belegt. Das Rundenende über den echten Bus ist seit
  [`tank-gemeinsam`](#tank-als-gruppenwert-tank-gemeinsam) belegt.

### Tagesablauf: Tag, Uhr, Tank, Nacht und Ziele (`tagesablauf`)

Stand 08.11. und 10.11.2026, Build `26495302`, ein PC, Mod mit Spike über die Lobby, Godmode, Seed `20795`. **Ergebnis: Der Tagesablauf
repliziert nativ, die Mod braucht dafür keinen neuen Sync-Pfad und keine neue Nachricht.** Neu ist nur die Messung.

- **Messung:** Die Testkanal-Anfrage `day` (`src/Game/DayView.cpp`, nur mit `-ddcoop_control`, schreibt nichts) zählt per Reflexion alle
  skalaren Felder des `GS_DDMissionState_C`, seiner Unterobjekte und deren Unterobjekte (Tank, Nacht, Gefahrenstufe, Wallets) und
  aller `DDObjective`-Instanzen auf, Structs eine Ebene tief. `tools/spike/day_state.py` vergleicht Host und Client nach Klasse und Feld,
  `Run-Route.ps1 -DayState [-DaySeconds n]` nach jeder Ankunft, spät am Tag und auf der Routenkarte.
- **[Belegt] Tag 1 über 300 s (08.11.):** Neun Messungen alle 30 s. `DayNum` 1, `SecondsSinceMissionStart` (Uhr im HUD) 60 bis 302 s,
  `FuelMeter.CurrentFuel` 0 → 10 (Kanister) bei `MaxRequiredFuel` 120, `NightModeComponent` (Nacht nach 150 s, Controller
  `AutoNightController`, `NightmodeStartedSeconds`) und `ManualNightController` auf beiden Seiten gleich, in jeder Messung.
  `check_round.py` sauber, Inventare gleich.
- **[Belegt] Ankunft Tag 1 (10.11., nach Merge von main bis #203):** Tag, Uhr, Tank, Nacht und alle Wallets gleich.
- **[Belegt] Missionsziele:** An Tag 1 gibt es auf keiner Seite eine `DDObjective`-Instanz. Das Ziel „Tank füllen“ ist die Tankanzeige
  selbst, die über `FuelMeter` repliziert. Boss-Ziele legt das Spiel nur beim Host an, die Mod baut die Leiste beim Client nach,
  siehe [Bosse](../../src/Sync/Enemies/README.md).
- **[Belegt] Nur beim Host:** `ThreatLevel.GameMode`, `.GameState` und `.FreezeThreatLevelManager` (samt Unterobjekt) setzt nur der
  Server, der die Gefahr steuert. Beim Client null, kein Fehler. `day_state.py` blendet sie aus.
- **[Belegt] Schrott, 08.11., vor `lager-handel-client`:** `ScrapWalletComponent.CurrencyAmount` beim Host 1/2, beim Client 46/92. Der
  Stand vom 08.11. hatte die Schrott-Übertragung `0x309` aus #170 noch nicht. Am 10.11. war Schrott bei Ankunft auf beiden Seiten 0,
  später im Tag nicht erneut gemessen. `day_state.py` meldet eine Abweichung wieder als Fehler.
- **Nicht mit `-DayState` gemessen:** Tag 2 bis 5, Biomwechsel nach Tag 4 und Endlosmodus. Der Lauf vom 10.11. wurde nach Tag 1 auf
  Anweisung des Nutzers beendet, der den Test als erfolgreich abgenommen hat. Reise und Rundenende über mehrere Tage sind aus anderen
  Läufen belegt ([`dauerlauf`](../../research/spikes/dauerlauf/README.md), 12 Tage mit Endboss und Endlosmodus ohne Absturz; `spiel-update`, `Run-Route.ps1 -Days 2` sauber); `DayNum` vergleicht
  der Desync-Melder ohnehin laufend.
- **Abgegrenzt:** Run-Info, Routenkarte und Gefahrenstufen-Anzeige des Clients liegen bei `opt-routenkarte`.

### Routenkarte beim Client (`routenkarte-client`)

Stand 07.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode, Seed `20795`. Nur gelesen, kein Code geändert.
Gelesen wurde `FCurrentRunInfo` der GameInstance (`+0x2A0`): Run-Seed `+0x0`, `CurrentRoute` `+0x8` mit `MissionChain` `+0x2B0`,
Anzahl `+0x2B8`, `CurrentMissionIndex` `+0x2C0`, `IsEndOfMissionChain` `+0x2C8`, `ChosenMissionIndexes` `+0x328`; Tag aus
`ADDMissionGameState.DayNum` (`+0x390`).

| Zeitpunkt | Host | Client |
|---|---|---|
| MetaBase vor dem Run | Seed 21492 (eigener Spielstand), Route leer, Index −1 | Seed 20807 (eigener Spielstand), Route leer, Index −1 |
| Routenkarte in der MetaBase | Seed 20795, volle Karte mit Biomen und Knoten, Route noch leer | Seed 20807, sieht weiter die MetaBase, keine Karte |
| Tag 1 in der Mission | 1 Eintrag `Biome_Cities`, 11 × 11 Kacheln, Index 0, gewählt `[2]`, Tag 1 | Route leer, Index −1, Tag 1 |
| Routenkarte nach dem Rundenende | Index 0, Ende der Kette, Karte mit Bus und Spalte „Tag 2“ | Index 0, Ende der Kette, Kette leer; Karte nur mit Wolken und Hintergrund, Bus oben links mit „999“ |
| Tag 2 nach der Reise des Hosts | Eintrag `Biome_Cities`, 6 × 6 Kacheln, gewählt `[2, 2]`, Vorroute = Tag 1, Tag 2 | Route leer, Index 0, Tag 2 |

- **[Belegt] Ursache der leeren Karte:** Die Run-Info der GameInstance repliziert nicht. Der Client behält Run-Seed und leere Route
  aus seinem eigenen Spielstand, auch nach dem Wechsel in die Mission des Hosts. Sein lokales `FinishMission` (`rundenende-client`)
  setzt nur den Index von −1 auf 0 und das Ende der Kette, auf einer leeren Kette. Das Panel `WI_MissionChoicePanel_C` hat beim Client
  also nichts zu zeichnen. Das passt zur leeren Route aus dem [PCG-Befund](#pcg-vegetation-beim-client-pcg).
- **[Belegt] Nur Anzeige bei Karte und Tag:** Ein Klick des Clients auf die Knotenposition für Tag 2 bewirkte nichts, das Log zeigt
  keinen Reiseversuch, also auch keinen Eingriff von `ClientMayStartTravel`. Nach der Reise des Hosts stand der Client mit 2 Spielern
  in derselben Welt, `check_round.py` sauber, Tag 2 aus dem GameState wie beim Host, Rundenzähler im HUD auf beiden Seiten „2“.
- **[Belegt] Abweichung im HUD:** Die Zahl unter der Stoppuhr (Gefahrenstufe) zeigte an Tag 2 beim Host „2“, beim Client „0“.
  **[Vermutung]** Die Anzeige kommt aus dem aktuellen Routeneintrag (`GetDisplayThreatLevel(FRouteMission)`), der beim Client fehlt.
  Die eigentliche Gefahr steuert der Host, die Komponente `ThreatLevel` repliziert.
- **[Belegt] Routenkarte in der MetaBase** gibt es nur beim Host, der Client läuft dort weiter durch die Basis. Das ist kein Fehler
  der Karte, der Client wählt den Run ohnehin nicht.
- **[Vermutung] Weitere Folgen der fehlenden Run-Info:** Alles, was beim Client Seed, Route oder Biom der GameInstance liest, rechnet
  mit falschen Werten: `GetCurrentMissionSeed` (Run-Seed 20807 statt 20795), biomabhängige Darstellung beim Biomwechsel nach Tag 4
  (`OptionalPreviousBiome`), Torboss- und Endboss-Knoten, Endlosmodus. Die Karte selbst kommt über `MapSync` vom Host, der
  PCG-Graph über den Patch in `MapPatches.cpp`. Der frühere Lauf bis Tag 13 mit zwei Biomwechseln hatte saubere Einstiegskontrollen, ein gestörter
  Spielablauf ist bisher nicht belegt. Nicht geprüft: Biomwechsel, Bossknoten und Endlosmodus mit Blick auf die Routenkarte des Clients.
- **[Vermutung] Fehlbedienung:** Der Client sieht nicht, wohin die Reise geht, und klickt auf eine leere Karte, auf der auch „Zurück“
  nichts tut, siehe [Lauf in `rundenende-client`](#rundenübersicht-und-lager-beim-client-rundenende-client). Er kann den Ablauf
  nicht stören, versteht ihn aber nicht.
- **Lösungsweg, nicht umgesetzt:** Der Host schickt über den Kontrollkanal Run-Seed und gewählte Indizes, der Client setzt den Seed
  wie `DD_SetCurrentRunSeed` und baut `CurrentRoute` daraus nach, oder er übernimmt die Route direkt. Die Reisesperre bleibt, der
  Client sieht dann dieselbe Karte, wählen kann er weiter nicht. Bei echten Spielständen nur in den Mod-Spielständen
  ([`mod-saves`](#spielstände-der-mod-mod-saves)).

**Nachtrag 09.11.2026, zurückgestellt als `opt-routenkarte`:** Build `26495302`, ein PC, Mod mit Spike über die Lobby, Godmode,
Seed `20795`, frischer Spielstand (Tag 1 startet ohne Routenkarte). Kein Code geändert, nur gelesen und disassembliert. Auf
Wunsch des Nutzers verwaltet im ersten Release nur der Host die Routenkarte; der Client bekommt währenddessen Pause und
Eingabesperre (Sperre und volle Karte beim Client laufen später gemeinsam unter [`opt-routenkarte`](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues?q=is%3Aissue+is%3Aopen+label%3Averbesserung)).

- **[Belegt] Offsets gelten auch auf `26495302`:** `FCurrentRunInfo` an `GameInstance+0x2A0` wie oben. Host nach Tag 1: Seed 20795,
  `RouteMissionStructureIdentifier` `(0, 1)`, Kette 1, Index 0, Ende der Kette, `ChosenMissionIndexes` `[2]`,
  `LinkedNextMissionIndexes` `[0, 2]`, `Position` 2. Client: eigener Seed, Kennung `(0, 0)`, Kette leer, gewählt `[]`.
- **[Belegt] Missionsstruktur ist beim Client schon gleich:** `UMissionGenerationSubsystem.CachedMissionStructure` (`+0x30`,
  Elemente `FPossibleMissionGroup` zu `0x20` Bytes) hatte nach `DD_SetCurrentRunSeed 20795` beim Client dieselben 8 Gruppen wie beim
  Host (Cities, Cities, Suburbs, Suburbs, Woods, Woods, Meadows, Meadows mit 3/3/3/3/1/3/3/1 Routen).
- **[Belegt] Seed allein reicht nicht:** Nach `DD_SetCurrentRunSeed` beim Client, auch vor dem nächsten Rundenende gesetzt, blieb die
  Karte leer. `WI_MissionChoicePanel_C.SpawnedChoices` (`+0x448`, Anzahl `+0x450`) ist beim Client 0, beim Host 20.
- **[Belegt] Eigentliche Sperre ist eine Rollenprüfung im Spiel:** `UMissionChoicePanel::SetChoices` (Exec-Thunk `0x57545F0`,
  Implementierung `0x5ABD220`) hat genau einen nativen Aufrufer in der Funktion ab `0x5AB7090`, vermutlich
  `UBusPanel::OpenMapIfRequired` (BP-Klasse `WI_BusScreen_C`, `MissionChoicesPanel` an `+0x330`). Sie kopiert `CurrentRoute`
  (`GameInstance+0x2A8`) und prüft dann bei `0x5AB7183` `cmp byte ptr [rax+168h], 3` auf dem Ergebnis von vtable `+0x2C8`
  (`0x3FE2F10`, liefert den besitzenden PlayerController aus `+0x310`). `AActor::Role` liegt an `+0x168`, 3 ist `ROLE_Authority`.
  Nur mit Autorität ruft sie `SetChoices(GetMissionStructure(-1))` (`0x58EDDD0`). Beim Client ist der Controller
  `ROLE_AutonomousProxy`, das Panel bleibt leer, egal welche Run-Info er hat.
- **Weg für `opt-routenkarte`, nicht umgesetzt:** (1) Run-Info des Hosts übertragen (Seed, Strukturkennung, `ChosenMissionIndexes`,
  Index, Ende der Kette, Gefahrenstufen-Erhöhung) wie `MapSync` über den Kontrollkanal. (2) Beim Client die Rollenprüfung in
  `0x5AB7090` umgehen (Sprung `jne` bei `0x5AB718A`, 6 Bytes `0F 85`) oder nach dem Öffnen `SetChoices` selbst aufrufen. Ob Bus,
  Tagesspalte und gereiste Linien dann stimmen und ob `CurrentRoute.MissionChain` für HUD-Gefahrenstufe nachgebaut werden muss, ist
  nicht geprüft; der Versuch mit dem ausgehebelten Sprung wurde abgebrochen und nicht ausgewertet. Die Reisesperre
  (`ClientMayStartTravel`) muss bleiben, weil mit befülltem Panel Knoten klickbar werden.
- **[Belegt, Versuch `routenkarte-sperre`, 09.11.2026] Hook auf `OpenMapIfRequired` sperrt die Karte nicht:** Hook auf `0x5AB7090` (Referenz-RVA `0x05AB20C0`, eindeutig umrechenbar) im Ein-PC-Test mit Mod und Spike, Seed `20795`, Tag 1, `!finish`. Beim Client läuft die Funktion nur einmal, mitten in `FinishMission` (`FollowHostRoundEnd`), und der Hook unterdrückte sie dort. Die leere Karte (Wolken, Bus „999“, Knopf „Zurück“) ging trotzdem nach dem Bestätigen im Lager auf, ihr Öffnen läuft also über einen anderen Weg (vermutlich Blueprint oder Bus-Panel-Animation, nicht gefunden). Der Hook wurde verworfen, kein Code übernommen. Die Reisesperre `ClientMayStartTravel` hält Klicks auf Knoten beim Client weiter ab. Offen für eine spätere Sperre: den Öffner der Karte finden (`WI_BusScreen_C`, `MissionChoicesPanel` `+0x330`) oder das Panel beim Client per `SetVisibility` unbedienbar machen und einen Hinweis zeigen. Zur Umrechnung von Adressen des neuen Builds auf die Referenz: Muster der neuen Funktion in der alten Exe suchen (`tools/rva_map.py`-Hilfen `masked` und `find_unique`), dann Zeile in `RvaMap<build>.inc` und `patch_signatures.py generate --write`.

### Seltenheit und Aufwerten beim Client (`werkbank-client`)

Stand 06.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode.

- **[Belegt] Seltenheit repliziert nicht:** `UInventoryItemInstance.ItemRarity` (`+0x118`) ist beim Host für jedes Item gesetzt
  (`Rarity_0_Common` usw.), beim Client für jedes replizierte Item null, auch für die eigenen. Lokale Anzeige-Instanzen der Airdrop-Auswahl
  haben sie, weil der Client sie selbst mit Seltenheit anlegt. Ohne Seltenheit wertet das Panel beim Ablegen auf ein gleiches Item nie
  auf (`UpgradeDroppedItem` liest `ItemRarity->NextUpgradableRarity`). Die Mod schickt sie jetzt für das Clientinventar (`0x308`).
- **[Belegt] Aufwerten nativ:** Ablegen und Werkbank enden in `UInventoryComponent::UpgradeItems`, nativ ohne `ProcessEvent`. Sie legt die
  Ausgabe mit `CreateItemInstance` an, setzt `Broken` zurück, legt sie mit `AddToInventory` ab und überträgt Modifikatoren der Eingaben.
- **[Belegt] Im Lager keine sichtbare Replikation:** Nach der Übernahme eines Edits mit Aufwertungen kamen die neuen Items des Hosts beim
  Client weder im Lager noch auf der Routenkarte an, er behielt seine lokalen Ausgaben. Nach der Reise in den nächsten Tag standen die
  replizierten Objekte in der Reihenfolge des Hosts da, die lokalen waren weg. Passt zu `rundenende-client`. Ablauf in
  [Werkbank und Aufwerten beim Client](../../src/Game/README.md#werkbank-und-aufwerten-beim-client).

### Rundenende: Befund und offene Phasenübertragung (`rundenende`)

Build `26187885`, ein PC, zwei Loopback-Instanzen, getrennte Test-Spielstände und CrashGuard. Untersuchung auf eigenem Branch von `origin/main`, ohne den noch nicht gemergten Inventar-Teilfix.

- **[Belegt] Menü-/Host-Ablauf erneut beobachtet:** Nach `!finish` Rundenübersicht, nach Fortsetzen Lager, nach Bestätigen Routenkarte. Der Client zeigt bei allen drei Schritten weiter die Mission, nicht diese Ansichten. Die Folge wurde bis zur Routenkarte geprüft, keine Weiterreise mit dem bekannten Inventarfehler ausgelöst.
- **[Belegt] Zustandsgrenze:** Vor Missionsende Host `MissionChain.Num=1`, `CurrentMissionIndex=0`, Client `0` bzw. `-1`. Nach Missionsende Host `LastRoundChangeReason=1`, Client weiterhin `0`. `DayNum` und `SecondsSinceMissionStart` sind auf beiden Seiten vorhanden; nach Host-Ende lag der replizierte Sekundenwert bei 53 auf beiden Seiten. Gleiche Sekunden sind deshalb **kein** Beleg, dass der Client seine lokale Endphase verarbeitet.
- **[Belegt] Ansatz Ereignis weiterreichen:** Die reflektierten Funktionen `FinishMission`, `TriggerEndRound` und `SetFreezeTime` sind keine Netzwerk-RPCs. `OnMissionFinishing`, `OnMissionFinished`, `OnBeforeMissionFinished` und die Freeze-Delegates sind lokale Delegates. Der vorhandene Aufruf allein transportiert die UI-Phase nicht.
- **[Verworfener Ansatz] Host-Ablauf lokal wiederholen:** `TriggerEndRound` läuft über die GameInstance/Persistenz, und dem Client fehlt die Route. Entsprechend der bestehenden Trennung zwischen Host-Spiellogik und Client-Anzeige wurden diese Pfade nicht als Client-Sync ausgeführt. `Mission.cpp` weist nun die beiden Diagnosebefehle `!finish` und `!round` auf einem verbundenen Client ausdrücklich zurück. Negativtest in einer neuen geschützten Sitzung: beide Befehle abgelehnt, beide Prozesse weiter in MetaBase, Client-Grund unverändert `NoReason`.
- **[Belegt] Ansatz UI-Phase aus Panels erkennen:** `UAbstractPanel::AnimationContainer` und `UPanelAnimationContainer::IsOpen` sind mögliche Andockpunkte, lieferten im Test aber bei den beobachteten Panels keinen lesbaren Containerzustand. Widgets können ausserdem an der GameInstance hängen und Karten überleben. Objektpräsenz oder Class-Namen allein sind deshalb kein zuverlässiger Phasenwechsel. Das lesende Werkzeug `tools/spike/roundstate.py` weist unbekannte Container und World-/GameInstance-/ungeklärte Outer-Zuordnung explizit aus; es behauptet keine sichtbare Phase.
- **Teilumsetzung 03.11.2026, ohne Laufzeitanschluss:** `research/spikes/a-connect/RoundPhase.h` implementiert einen UE-unabhängigen Codec und Empfänger für `Playing/RoundEnd/Stash/Route/Travel`. Feste 48-Byte-Little-Endian-Snapshots enthalten Session, Run, Weltgeneration, Sequenz, Tag, Grund und Host-Fortschritt. Keine Objektzeiger, Befehle oder Run-Persistenz. Eine getrennt verifizierte Bindung muss vor Empfang Session/Run/Welt festlegen; eine Nachricht darf diese Bindung nicht selbst wechseln.
- **[Belegt, synthetische Tests]** `tests/Run-RoundPhase.ps1` prüft den Ablauf, initiale Route, Win/Lose, vollständigen Spätbeitritt-Snapshot, Duplikate, widersprüchliche Wiederholungen, alte/fremde Session-/Run-/Welt-Nachrichten, rückläufige Phasen, Sequenzüberlauf, ungültige Felder und abgeschnittene Nachrichten. Der Empfänger übernimmt Anzeigedaten und `InputBlocked`-**Modell** gemeinsam; bei neuer verifizierter Welt wartet er gesperrt auf den ersten passenden Snapshot. Disconnect entfernt nur dieses Modell. Tests mit MSVC C++20 `/W4 /WX` bestanden; kein SDK/Spiel nötig.
- **Weiter offen:** Autoritative Ereignisquelle am Host, tatsächlicher Transport/Handshake und Weltbindungsnachweis, sichtbare Client-Anzeige und Anwendung/Rücknahme der Sperre für Tastatur, Maus, Gamepad und bereits gehaltene Eingaben. Der Modellwert `InputBlocked` ist **keine im Spiel wirksame Eingabesperre**. Dafür sind geeignete Engine-/UI-Anschlüsse separat nachzuweisen. Im Spike ist der Header absichtlich noch nicht aktiviert; er darf nicht als funktionierender UI-Sync ausgegeben werden.

Die Aufgabe bleibt ungelöst. Getestet sind Beobachtung, Befehlsgrenzen sowie Codec-/Empfängerregeln an künstlichen Nachrichten, **nicht** eine synchronisierte Endphase, wirksame Client-Eingabesperre, echter Spätbeitritt/Netzwerktransport, Internet oder vollständiger Run. Keine erneute lokale Ausführung der Host-Persistenz und keine Panelpräsenz als Phasensignal. Initialisierungs-/Tick-Anschluss in `Mission.cpp` und gemeinsame Schnittstellen bleiben ein eigener Integrationsschritt.

**Nachtrag 03.11.2026, ohne Spielbetrieb:** Ein lokaler Adapter in `Mission.cpp` ergänzt den Modellkern um einen monotonen Host-Publisher, atomaren 48-Byte-Dateitransport, Heartbeat/Timeout und Client-Textausgabe/Win32-Nachrichtenfilter. Die tatsächliche Adapterimplementierung wurde gegen eigene Speicherpuffer geprüft, der Dateitransport zwischen zwei eigenen fensterlosen Testprozessen; C++20 `/W4 /WX` und vollständiger Spike-DLL-Build bestanden. `Main.cpp` verbindet Befehl/Tick/Filter, Host-`!finish`/`!round` liefern ihre Aufrufe; bis zur expliziten Diagnosebindung bleibt der Adapter inaktiv. Der globale Beobachter für normale Menü-/Busereignisse ist noch nicht eingehängt, Host-Rundenendeaufrufe sind noch nicht im Spiel beobachtet; Lager/Route werden ausschließlich manuell diagnostisch markiert. Keine automatische Panelerkennung behauptet, kein vollständiger UE-/Gamepad-Inputschutz, kein Internetkanal und kein P0-Abschluss. Siehe [konkrete Integration, Tests und verbleibende Nachweise](../../research/spikes/a-connect/RoundPhaseRuntime.md).

**Abschluss `phasenadapter`, 04.11.2026:** Die Phase läuft jetzt automatisch vom Host zum Client. Damit ist die Aufgabe für einen PC gelöst.

- **[Belegt] Hostquellen:** Jedes Panel meldet sich über `AbstractPanel.OnOpenStateChanged(bOpen)`, das durch `ProcessEvent` läuft. Rundenübersicht ist `WP_Round_Stats_C`, Lager `WP_Inventory_Panel_C`, Routenkarte `WI_MissionChoicePanel_C`, auch die erste Route in der MetaBase. Dazu kommen `FinishMission` und `TriggerEndRound`, beide ebenfalls über `ProcessEvent`. Das Inventar-Panel öffnet sich auch bei der Belohnungsauswahl mitten in der Mission und gilt deshalb nur nach einem Rundenende als Lager.
- **[Belegt] Eingabesperre:** `AActor::DisableInput(PC)` auf Controller und Figur des Clients nimmt beide aus dem Input-Stack. Nur damit bewegte sich die Client-Figur bei gedrückter Taste nicht, Esc öffnete kein Pausenmenü. Ohne Sperre ging beides. Der Fensterfilter kommt dazu, lässt aber Loslassen-Nachrichten durch.
- **[Belegt] Lauf:** Erste Route und Rundenende an Tag 1, 2 und 3, beim Client jeweils dieselbe Folge wie beim Host, danach in der neuen Welt wieder frei. Fällt der Host weg, gibt der Client nach 5 s frei.
- **Offen, mit eigener Aufgabe:** Transport über das Netz (`transport`, `protokoll`). Natürliches Tagesende und Gamepad sind nicht im Spiel geprüft, siehe [Grenzen](../../research/spikes/a-connect/RoundPhaseRuntime.md#grenzen).

**Karte:** Im echten Ablauf erzeugt der Host 144 bis 167 `MapTile`, der Client bleibt bei 17 und zeigt eine andere Karte. Die Figur des Clients startet deshalb weit vom Bus entfernt, weil seine Position beim Host übernommen wird. Das ist der Einstieg in Thema 3.

### Live-Test auf zwei PCs am 06.11.2026 (`livetest-befunde`)

Build `26187885`, Mod-Stand `main` bis `installer` (#131), zwei Haushalte über das Steam-Relay, Ping 32 ms, kein Paketverlust. Lobby,
MetaBase, Tag 1 und Tag 2 mit 14 Airdrops des Clients, Abbruch durch einen Absturz des Clients im Lager am Ende von Tag 2. Ausgewertet
sind das Mod-Log und der Speicher des Hosts, nur lesend; das Client-Log lag bei der Auswertung noch nicht vor.

- **[Gemeldet] Aufwerten beim Client geht nicht.** Erwartet: `UInventoryComponent::UpgradeItems` und `InventoryPanel.TryToUpgradeDroppedItem`
  sind laut SDK lokale Funktionen, kein Server-RPC. Die Mod deckt das Aufwerten noch nicht ab, siehe `werkbank-client`.
- **[Belegt, Host] Waffe des Clients nach der Itemauswahl nicht ausgerüstet.** Der Client wählte unter anderem Pistole, Messer und zweimal MP.
  Beim Host lagen danach Pistolen, Messer und Fahrradpumpe des Clients außerhalb des Rucksacks (`IsInBackpack` 0, Pivot aber gesetzt), im
  Rucksack nur Batterie, MP, Bohrer und Charakter-Item. `ADDCharacter.EquippedWeapons` (`+0x7B8`) der Client-Figur beim Host enthielt nur
  `Data_SMG`. Alle Edits übernahm der Host mit `vollständig=true`. Verdacht, nicht belegt: Während der Bearbeitung verwirft der Client alle
  fremden Server-RPCs (`InventoryEdit.cpp`, `Kind::Foreign`), und beim Umlegen nimmt der Host ein verschobenes Item mit
  `ForceRemoveAllEffects` heraus und setzt die Wirkung nur neu, wenn das Panel des Clients `ApplyAddToBackpackEffect` gerufen hatte.
- **[Belegt, Host] Inventar dauerhaft abweichend.** Ab der fünften Wahl (Tag 2) meldete der Desync-Melder nach fast jeder Übernahme
  `ABWEICHUNG Inventar` und wurde nicht wieder gleich. Vorher war der Abgleich nach jeder Übernahme binnen Sekunden wieder `OK`. Der Nutzer
  sah beim Client unsichtbare Items. Ob `opt-desync-pivot` einen Teil davon erklärt, ist offen.
  **Nachtrag (`inventar-client-abweichung`, 09.11.2026):** Siehe [Lager-Edit des Clients mit Reparatur und Aufwertung](#lager-edit-des-clients-mit-reparatur-und-aufwertung-inventar-client-abweichung).
- **[Gemeldet] Dodge-Reparatur beim Client wirkt nicht mehr.** Beim Host stand je Karte „Laufrichtung der Client-Figur für den Dodge beim
  Host eingetragen“, keine Ablehnung aus `eingaben`. Was beim Client fehlt, braucht sein Log.
- **[Belegt, Host] Absturz des Clients im Lager, Host reist weiter.** Rund 77 s nach „Client im Lager“ (Ende Tag 2) kamen keine Daten mehr
  vom Client, 3 s später meldete der Host „Client meldet sich nicht mehr aus dem Lager“ und bestätigte dann allein („alle bereit“), reiste
  nach Tag 3 und verlor erst dort die Verbindung (Timeout 4001). Absturzadresse und Client-Log fehlen noch.

**Zweite Sitzung am selben Abend, Rollen getauscht** (dieser PC Client, Ausgewertet: Client-Log, Client-Speicher, Absturzbericht):

- **[Belegt] Mehr als ein Mitspieler geht nicht.** Die Lobby nimmt bis zu 4 Mitglieder auf (`Session::kMaxMembers`), der Transport des
  Hosts lehnt aber jeden weiteren mit `Busy` ab („es gibt schon einen Mitspieler“), und Remote-P2, Airdrop-Auswahl, Inventar-Edit und
  Desync-Melder kennen genau einen Client. Ein Spiel zu dritt ist mit dem aktuellen Stand nicht möglich.
- **[Belegt] Vier Airdrops, alle Edits übernommen.** Das Panel des Clients ruft beim Ablegen einer Waffe jedes Mal
  `ApplyAddToBackpackEffect`, den der Host nachholt. Verworfen wird während der Bearbeitung aber `CharacterEffectManager.RemoveItemFromBackpack`;
  ob dadurch Effekte herausgenommener Items hängen bleiben, ist offen.
- **[Belegt, Client] Gegner weichen ab, im Lager auch das Inventar.** Ab 19:13:41 UTC (im Kampf, während einer Itemauswahl) meldete der
  Melder `ABWEICHUNG Gegner`, nach dem Rundenende im Lager alle 30 s `Gegner, Inventar`, bis zum Ende. Der Client hatte im Lager 116
  sichtbare `EnemyBase`, alle `SimulatedProxy` vom Host, keine lokal entstandenen. Die Zahl des Hosts lag nicht vor.
- **[Belegt] Dodge-Reparatur greift laufend.** „Dodge-Werte der eigenen Figur hingen, Reibung und Schwerkraft zurückgesetzt“ stand oft
  mehrmals je Minute, ohne sie rutschte der Client.
- **[Belegt] Client-Absturz, als der Host im Lager das Spiel beendete (Alt+F4).** `EXCEPTION_ACCESS_VIOLATION reading address 0xE0` bei
  `0x5AB513A`. Die Funktion ab `0x5AB5120` liest `UItemRepresentation.ItemInstance` (`+0xA28`) und davon ohne Prüfung `ItemData`
  (`UInventoryItemInstance +0xE0`). Darunter UMG/Slate und die Blueprint-VM, also ein Inventar-Widget, dessen Item beim Verbindungsabbau
  schon weg ist. Verdacht: derselbe Weg wie beim ersten Absturz im Lager, sobald dort ein Item-Widget sein Item verliert; vergleiche
  [Trennen](#trennen-ins-hauptmenü-trennen), wo ein fehlendes Item in `EndPlay` abstürzte.
  **[Belegt, Disassembly]** `0x5AB5120` ist eine `void`-Funktion, die nur die Größe des Widgets aus der Itemform setzt (je 66 px minus
  3), neun direkte Aufrufer. `lager-absturz-client` überspringt sie ohne Item, und der Host wartet bei stummem Client bis zum
  Verbindungsabbau, siehe [Lager am Rundenende](../../src/Game/README.md).

### Live-Test auf zwei PCs am 07.11.2026 (`livetest-0711`)

Build `26495302`, Mod-Stand `main` `49e0194` (nach `update-inventar`, #155), nur Mod (`-Mod -Tunnel Lobby -NoSpike`), zwei Haushalte
über das Steam-Relay (Frankfurt), Ping 40 bis 43 ms, kein Paketverlust. Je PC eine Rolle, zwei Menschen. Ablauf mit
`Guided-Test.ps1` beim Client (16 Schritte, 14 ok, 2 mit Abweichung), beim Host Statusaufzeichnung und Mod-Log. Zeiten in MEZ.
Ausgewertet: Mod-Logs beider Seiten, Overlay-Verlauf, `crashes.py` beider Seiten. Keine Absturzberichte auf beiden PCs.

- **[Belegt] Alle Patch-Listen auf dem neuen Build.** Der Client lief ohne `-PartialPatches` und meldete „Patches: 43 gesetzt“. Der Host lief
  mit `-PartialPatches`, sein Log meldet „Teilinstallation (DDCOOP_PARTIAL_PATCHES), 13 von 13 Listen gesetzt“, also ebenfalls keine
  fehlende Liste. Der Client trat der Lobby ohne Host-Absturz bei (früher `0x5904DE8`), der Handshake bestätigte Build, Mod-Version und Rolle.
- **[Belegt] Drei Rundenenden ohne Absturz.** Tag 1, Tag 2 und nach dem Wiederbeitritt ein drittes. Der Client öffnete Rundenübersicht
  und Lager jeweils selbst, „Bestätigen wartet auf alle“. Der frühere Client-Absturz beim Rundenende auf `26495302` (`0x59677FD`) trat nicht auf.
- **[Belegt] Dodge des Clients.** 40 Dodges des Clients kamen beim Host mit Richtung an, keiner mit (0,0). Der Mensch am Client sah kein
  Rutschen, die Ausdauer sank wie beim Host, Richtungswechsel und gedrückt gehaltene Taste verhielten sich wie beim Host, beide Figuren
  bewegten sich beim jeweils anderen ohne Sprünge. Zwei Abbrüche durch den Host setzte der Client sofort zurück („Reparatur 1/2“).
  Hinweis: Der Host setzte 8-mal hängende Dodge-Werte der Client-Figur zurück, die Reparatur griff jedes Mal. Im Client-Log stehen
  Dodges oft paarweise im Abstand von etwa 70 ms, ohne dass der Mensch einen doppelten Dodge bemerkte; Ursache nicht untersucht.
- **[Belegt] Airdrops.** 5 Dodges in bzw. durch Airdrops auf beiden Seiten ohne Absturz. Der abgesicherte Fall in `SetupInventory`
  (kein Inventar) trat nicht auf, darum keine Aufrufer-RVA. Belohnungswahl beim Client: Edit vom Host übernommen, Item bei beiden gleich.
- **[Belegt] Inventar kurz abweichend.** Der Desync-Melder meldete dreimal `ABWEICHUNG Inventar`, jeweils während einer Airdrop-Auswahl
  oder beim Umlegen im Lager, und war nach etwa 10 s wieder `OK`. Keine dauerhafte Abweichung wie am 06.11.
- **[Gemeldet] Verkaufen und Reparieren im Lager gehen beim Client nicht**, beim Host schon. Items verschieben geht. Am Rundenende lassen
  sich beim Client nicht reparierte Items nicht ausrüsten. Offen, ob das Spiel kaputte Items auch beim Host sperrt. Neue Aufgabe `lager-handel-client`. **Nachtrag (`lager-handel-client`):** Behoben, das Spiel sperrt kaputte Items auch beim Host; siehe [Verkaufen und Reparieren beim Client](../../src/Game/README.md#verkaufen-und-reparieren-beim-client).
- **[Belegt] Client im Lager hart beendet.** 11:43:41 Prozess des Clients beendet. Der Host erkannte den stummen Client um 11:43:50 und
  wartete; auch nach seinem eigenen Bestätigen (11:43:56) meldete er nicht „alle bereit“. Beim Verbindungsabbau (Timeout 11:43:58,
  Grund 4001) löste der Host die P2-Bindung und holte sein Bestätigen nach („Client nicht mehr im Lager“), reiste aber nicht ab: Laut
  Host-Log blieb er bis zum Wiederbeitritt im Lager, die Reise begann erst 11:44:45.
- **[Belegt] Wiederbeitritt in die laufende Mission.** Mit derselben Lobby-ID trat der neu gestartete Client direkt der laufenden Mission
  bei, nicht der MetaBase. Der Host reichte das Rundenende nach, der Client stand wieder im Lager („Bestätigen nachgeholt (alle bereit)“).
  Host-Log ab 11:44:29: Verbindung angenommen, Handshake bestätigt, Karte und Rundenende gesendet, P2 neu gebunden (`Spieler=2 gültig=true`),
  11:44:30 „Client im Lager“. Das vor dem Abbruch abgegebene Bestätigen des Hosts blieb gültig: Als der Client 11:44:43 bestätigte, reiste
  der Host 11:44:45 sofort zum nächsten Tag. Darum brauchte der zweite Abbruchtest ein weiteres Rundenende (Tank gefüllt, Busflucht).
  `Start-Session.ps1 -Role Client` wartet danach weiter auf die MetaBase und muss abgebrochen werden.
- **[Belegt] Host beendet im Lager.** Rundenende 11:47:01, beide im Lager, keiner bestätigte. 11:47:24 beendete der Host über das Menü:
  Spielstand im Mod-Ordner gespeichert, 11:47:25 Hauptmenü, 11:47:27 Lobby geschlossen und Transport beendet. Der Host-Prozess lief bis
  zum Schließen von Hand (11:51) ohne Absturzbericht. Der Client meldete
  „Spiel läuft ohne Host“, „Der Host hat die Sitzung verlassen“ und landete ohne Absturz im Hauptmenü.

### Gate G2 auf zwei PCs am 07.11.2026 (`integration-g2`)

Build `26495302`, Mod-Stand `main` `8705c9a`, nur Mod (`-Mod -Tunnel Lobby -NoSpike`, Host mit `-PartialPatches`), zwei Haushalte
über das Steam-Relay, Ping 40 bis 47 ms, kein verworfenes Paket. Run per `Start-Run.ps1`, danach eine Mission auf `DDDynamic_Map`
von 11:54:55 bis nach 12:04:53 (Log-Zeit), also rund zehn Minuten mit Laufen, Kampf, Dodges und Airdrops. Ausgewertet: Mod-Log und
Absturzberichte des Hosts, Rückmeldung der Menschen an beiden PCs.

- **[Belegt] Stabil.** Keine Trennung während der Mission, keine Absturzberichte beim Host, beide Menschen meldeten keine Probleme.
- **[Belegt] Kein dauerhafter Desync.** Der Desync-Melder meldete 44-mal `OK` und sechsmal kurz `ABWEICHUNG` (fünfmal Inventar, zweimal
  Gegner, einmal beides), jeweils innerhalb weniger Sekunden wieder `OK`, wie am 07.11. bei Airdrop-Auswahl und Umlegen.
- **Ergebnis:** Gate G2 bestanden, die Runde war stabil, ohne dauerhaften Desync und spielbar. Offen für Phase 5 bleibt `update-welt`.

### Live-Test auf zwei PCs am 10.11.2026 (`livetest-1011`)

Build `26495302`, Mod-Stand `main` `8a0c493` (Mod-Version 9), zwei Haushalte über die Lobby, Ping 43 bis 54 ms, kein verworfenes
Paket. Ein PC Client, der andere Host. Ausgewertet sind nur das Mod-Log und der Absturzbericht des Clients sowie, nur lesend, sein
Speicher; das Host-Log lag nicht vor. Drei Rundenenden, 18 Airdrop- und Level-up-Auswahlen, 20 Edits des Clients (19 übernommen,
1 abgelehnt), Desync-Melder 77-mal OK, 28-mal Abweichung (fast alle während offener Auswahl oder Lager, danach wieder OK).

- **[Belegt, Client] Bestätigt:** Lobby-Beitritt über die Steam-Einladung, Handshake, Karte nach etwa 2 s, Pausen bei jeder Auswahl
  (`pausen-sync`), Airdrop- und Level-up-Edits samt neuer Felder und Aufwertung im Bearbeitungsmodus, Lager wartet auf beide
  (`bestaetigen-rundenende`), Busabfahrt mit vollem Tank. Für `lager-handel-client`: 5 Verkäufe in einem Edit vom Host übernommen,
  Schrott danach beim Client auf dem Stand des Hosts (80). Reparatur und Ausrüsten nicht in einem übernommenen Edit geprüft.
- **[Belegt, Client] Großer Lager-Edit abgelehnt (`lager-edit-ablehnung`).** 17:39 MEZ: 6 Verkäufe, Reparatur einer Granate, 2
  Aufwertungen und 4 neue Felder in einem Edit, vom Host nach 0,3 s abgelehnt. Wiederherstellung `vollständig=false` (Revolver
  abweichend, „Felder neu angezeigt, 13 statt 17“). Danach liefen zwei Aufwertungen „außerhalb einer Bearbeitung … läuft nativ“ nur
  beim Client, Verkäufe wurden verworfen, das Bestätigen war wegen zu vieler Items gesperrt, bis der Mensch Items ins Lager legte.
  **[Gemeldet]** Angebaute Felder, Luftpumpe und die violette Schrotflinte fehlten danach; die Rucksackgrafik stand neben den Feldern,
  die Felder blieben nutzbar. Der Ablehnungsgrund steht nur im Host-Log.
- **[Belegt, Client] Absturz beim Bestätigen im dritten Lager (`lager-bestaetigen-absturz`).** 17:56:50 „Client bereit, wartet auf den
  Host“, 17:56:51 „Bestätigen nachgeholt (alle bereit)“, Sekundenbruchteile später `EXCEPTION_ACCESS_VIOLATION`: Ausführung an Adresse
  0 (Aufruf über einen leeren Funktionszeiger), aufgerufen aus `DDSurvivors-Win64-Shipping.exe+0x5a71965`, darüber Rücksprünge in
  `DDCoop.dll` (`+0x283950`, `+0x2843f8`, `+0x28ce10`, `+0x9d75d`, `+0x86051`, `+0xc849e`). **[Belegt]** Das nachgeholte native
  Bestätigen (`ReleaseRoundEndConfirm`) traf ein nach der Reise schon freigegebenes Panel, siehe
  [Absturz beim Bestätigen im Lager](#absturz-beim-bestätigen-im-lager-lager-bestaetigen-absturz). Der Crash-Reporter blieb gesperrt, Bericht nur lokal.
- **[Belegt, Client] Schrott springt beim Aufsammeln (`opt-schrott-anzeige`).** 764 Korrekturen „Schrott: Stand des Hosts übernommen“,
  in Gruppen alle etwa 270 ms, lokal kurz bis 185 statt 9; der Endstand stimmt.
- **[Belegt, Client] Takt.** 1025 Meldungen „Takt: … hielt den Frame … auf“ (Busbalken, Patches, Sync, Sync-Fortschritt, Boss-Leiste,
  meist 8 bis 13 ms), siehe `opt-client-takt`.
- **[Gemeldet]** Die Client-Figur schaut beim Client nur nach hinten (`opt-blickrichtung-client`), die Laufanimation stimmt nicht
  (`opt-laufanimation-client`), Warnanzeigen sprintender und spuckender Zombies fehlen (`opt-gegner-indikatoren`), Sound-Fehler der
  Level-up-Kiste im Endbildschirm (`opt-levelup-sound`), der Client stempelt das geschaffte Level nicht ab (`opt-rundenstempel`).
- **Nicht geprüft:** `fortschritt` (Giftwolke, Item-Effekte, Werte nach Upgrade), Reparatur und Ausrüsten für `lager-handel-client`.

### Testlauf auf einem PC am 11.11.2026 (`testlauf-1111`)

Build `26495302`, Mod-Stand `main` `3e7379e` (Mod-Version 12, ohne den Fix aus `opt-levelup-sound`). Host und Client auf einem PC über
die Lobby (`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode`), danach `Run-Route.ps1 -Days 4 -Godmode -DayState -DaySeconds 150`
mit Seed 20795: MetaBase, vier Tage mit je rund 150 s Mission, vier Rundenenden mit Lager, zusammen rund 13 Minuten. Ausgewertet sind
die Mod- und Spike-Logs beider Seiten und die Prüfungen des Skripts. Die Uhrzeiten unten stammen aus den Mod-Logs und liegen eine
Stunde hinter der Ortszeit.

- **[Belegt] Bestätigt:** Kein Absturz im Lauf. Alle vier Kartenwechsel `sauber`, Inventare nach jedem Tag vollständig und gleich,
  Tag, Uhr, Tank und Ziele in 11 von 12 Vergleichen gleich. Keine `ERROR`-Zeile, kein abgelehnter Edit, kein `NewActor failed`, kein
  verworfenes Paket. Beim Client liefen Schadenszahlen (1885 empfangen, alle an den Handler, kein unbekanntes Ziel), Tod-Effekte
  (752 Gegnertode, 752 gespielt), Zerfall (709 von 709), Warnanzeigen (14 Sprint-Striche gemeldet und gezeigt) und der Lootbalken.
- **[Belegt] Absturz beider Instanzen mit veralteter `spike.dll`.** Der erste Start ohne `-Build` nahm eine eine Woche alte `spike.dll`
  aus `research/local/session`. Host und Client stürzten beim Erstellen der Lobby mit demselben Stack ab (Zugriffsverletzung,
  `b843 152e6 15dbd 17076a6 4685a9f …`). Nach `-Build` lief derselbe Start durch. Das betrifft das Testwerkzeug, nicht die Mod.
  **Vermutung:** Der alte Spike passt nicht zu den Patches von Version 12. `Start-Session.ps1` warnt nicht vor einer `spike.dll`, die
  älter ist als der Quelltext. Bis dahin nach jedem `git pull` einmal mit `-Build` starten.
- **[Belegt] Takt beim Client.** 380 Meldungen „Takt: … hielt den Frame … auf“ beim Client, 38 beim Host. Beim Client vor allem `Sync`
  (144, im Mittel 10,8 ms, höchstens 16,9 ms) und `Sync-Fortschritt` (141, im Mittel 9,5 ms), jeweils etwa alle 5 s, dazu
  `Boss-Leiste` (37, rund 8,5 ms), obwohl kein Boss da war. Bekannt, siehe `opt-client-takt`.
- **[Belegt] Schrott einmal ungleich.** Am Ende von Tag 2 las der Vergleich `ScrapWalletComponent.CurrencyAmount` 11 beim Host und 10
  beim Client. Der Host hatte den Stand 11 erst 0,1 s vor dem Rundenende gebucht, danach waren beide gleich. **Vermutung:** Die
  Messung fiel in die rund 0,2 s zwischen Buchung beim Host und Übernahme beim Client. `Run-Route.ps1 -DayState` zählt das als
  Abweichung.
- **[Belegt] „ABWEICHUNG Gegner“ im Lager nach Tag 4.** Der Desync-Melder meldete 19 s nach dem Rundenende 112 Gegner beim Host und
  109 beim Client. An Tag 1 bis 3 reiste der Lauf nach rund 15 s weiter, bevor der Melder auslöste. Bekannt, siehe `opt-gegnerzahl`;
  anders als dort beschrieben hatte hier der Host mehr als der Client.
- **[Belegt] Späte Bereit-Meldung.** Beim Host stand einmal „Lager: Client bereit (eigenes Rundenende passt nicht)“, 22:47:40, direkt
  nach dem Laden von Tag 2 und 0,25 s nach „Rundenende vorbei“. Eine Folge war nicht zu sehen. **Vermutung:** eine späte oder
  wiederholte Meldung des Clients aus dem alten Lager. Der Host verwirft sie nicht, sondern merkt sie sich mit der alten Nummer; sie
  bleibt folgenlos, weil alles gegen die Nummer des laufenden Rundenendes verglichen wird (`SetRoundEndClient`). Mit echtem Ping
  beobachten.
- **[Belegt] Dodge des Clients.** 11 Dodges an den Host gemeldet, 6-mal „Dodge der eigenen Figur abgebrochen, Reibung und Schwerkraft
  sofort zurückgesetzt“. Die 11 Meldungen bilden sechs Gruppen (Schlüssel 1–3, 4–5, 6–8, 9, 10, 11), jede endet mit genau einer
  Rücksetzung 67 bis 142 ms nach der letzten Meldung. Bei den verketteten Gruppen ist das der dokumentierte Schutz (der Host lehnt
  die verkettete Aktivierung ab). Auch die drei einzelnen Dodges wurden zurückgesetzt, am 07.11. gab es dabei keine Rücksetzung.
  **Vermutung:** Entweder stellt `GA_Dash` die Werte nach dem Ende nicht mehr selbst zurück, oder die Mod kommt dem nur einen Frame
  zuvor. Zum Klären den Grund des Wegfalls in `CheckFigure` loggen.
- **[Belegt] Rund 1 % der Schadenszahlen kommt beim Client nicht an.** Zeilen beider Seiten, die weniger als 1 s auseinander liegen:
  Host gesendet / Client empfangen 511 / 509 (Tag 2), 1127 / 1114 (Tag 3), 1643 / 1624 (Tag 4). Die Lücke wächst über den Lauf, mit
  einem Sprung um etwa 9 an Tag 3. Der Host zählt „gesendet“ vor dem Senden und wertet das Ergebnis von `SendControl` nicht aus
  (`src/Sync/Sync.cpp`), der Client zählt ein fehlgeschlagenes Dekodieren nicht. Wo die Zahlen verloren gehen, ist damit offen.
  Ein Treffer ohne NetGUID wurde beim Host verworfen statt falsch gesendet, der Puffer war nie voll.
- **[Belegt] Kleinere Zähler.** Blut: 6 von 752 Gegnern „erneut gestorben“. Das heißt nur, dass dasselbe Objekt schon einmal starb
  (Wiederverwendung aus dem Pool). Die Doppelsperre griff nie (0 übersprungen), alle 752 Effekte liefen. Das Tempo der Client-Figur
  wechselte mindestens 59-mal (das Log endet nach 20 Zeilen je Figur und Welt), bis hinunter auf 252. Der Client übernimmt damit das
  replizierte Tempo-Attribut des Hosts (**Vermutung:** gestapelte Verlangsamung durch Gegner im Godmode).
- **[Belegt] Logmenge beim Client.** 188 kB gegen 67 kB beim Host in 13 Minuten, vor allem `XP-Anzeige` (354 Zeilen) und
  `Inventar lokal` (308 Zeilen). Kein Fehler, in einem langen Run wächst das Log aber auf mehrere MB.
- **Nicht geprüft:** zwei PCs und echter Ping, Tod und Wiederbelebung (Godmode), Sound (stumm, nur Logs), gezieltes Looten, Spucker
  (keine Kreise), Bosse, Tag 5.

### Live-Test auf zwei PCs am 13.11.2026 (`livetest-1311`)

Build `26495302`, Mod-Version 12 auf beiden Seiten (Handshake bestätigt; der Client lief mit `main` `de2f58a`, der genaue Commit des
Hosts ist aus dem Log nicht belegt). Zwei Haushalte über die Lobby per Steam-Einladung, Route über ein Relay, Ping 32 bis 36 ms, kein
verworfenes Paket. Rund 44 Minuten: MetaBase, elf Karten (darunter zweimal `MGP_MerchantEvent`, einmal `MGP_HighwayBlockage`, zuletzt
`MGP_Burger_Boss_Nature`), zehn Rundenenden mit Lager. Ausgewertet sind die Mod-Logs beider Seiten und die Meldungen der Spieler mit
Bildschirmfotos. Uhrzeiten aus den Logs, eine Stunde hinter der Ortszeit. Der Host nutzte siebenmal den Dev-Tab (Aktionen 2 und 3,
zuletzt 5 s vor dem zehnten Rundenende); Sound wurde gehört, nicht gezählt.

- **[Belegt] Bestätigt:** Kein Absturz auf beiden Seiten in zehn Rundenenden; der Client drückte in jedem Lager „Bestätigen“
  (`lager-bestaetigen-absturz` damit bestanden). 38 Edits des Clients gesendet, alle 38 vom Host übernommen, darunter zwei gemischte
  Lager-Edits (7 Verkäufe mit 7 Reparaturen, 3 Verkäufe mit 8 Reparaturen, dazu Aufwertungen durch Ablegen), Schrott danach gleich
  (`lager-handel-client`: Reparatur belegt, Ausrüsten danach nicht eigens beobachtet). Beim Client liefen Tod-Effekte (6171 von 6171),
  Zerfall (6164, 7 über der Obergrenze) und Warnanzeigen (165 Kreise, 119 Sprint-Striche).
  **Nachtrag 13.11.2026 abends, ein PC (`lager-handel-client`, Ausrüsten):** Zwei Instanzen, `Start-Session.ps1 -Build -Mod -Godmode
  -Tunnel Lobby`, Run-Route Tag 1, Host `!give ItemData_Pistol broken` und `!give ItemData_Knife broken`, `!finish`. Eingaben per
  `Game-Input.ps1` (neu: `hold` hält eine Maustaste; im Lager links reparieren, rechts verkaufen). Host verkaufte seine beiden kaputten
  Items, der Client übernahm den Schrott (16). Der Client reparierte die Pistole (Schrott 4 als Vorschau, Item heil, „Automatisch
  ausrüsten“ angeboten) und legte sie in den Rucksack, die Hände-Leiste zeigte 2/2. Beim Bestätigen: Host „Handel: Edit … gebucht, 0 von
  0 verkauft, 1 von 1 repariert, Schrott 16 zu 4“, „Edit … übernommen, vollständig=true“, Client übernahm Schrott 4. `inventory.py`
  danach `complete=true equal=true`: Die Client-Figur hat bei beiden Seiten zwei heile Pistolen im Rucksack, das kaputte Messer bleibt
  im Lager. „Lager: Host bestätigt, alle bereit“, kein Absturz. Damit lässt sich ein beim Client repariertes Item ausrüsten.
- **[Belegt] Dodge über das Internet unauffällig.** 249 Dodges des Clients, 3 Rücksetzungen. Der Verdacht aus `testlauf-1111`
  (Rücksetzung auch bei jedem einzelnen Dodge) zeigte sich mit echtem Ping nicht.
- **[Belegt] Schadenszahlen fehlen weiter.** Zeitgleiche Zeilen: Host gesendet 10407, Client empfangen 10358 (rund 0,5 %), die Lücke
  wächst über den Run. Neue Aufgabe `opt-schadenszahlen-verlust`, Ursache inzwischen gefunden, siehe
  [Verlorene Schadenszahlen](#verlorene-schadenszahlen-opt-schadenszahlen-verlust).
- **[Gemeldet, Ursache teils belegt] Händler: Client friert ein und kann nicht kaufen.** Öffnet der Host den Shop, steht die Welt für
  beide (`Pause: Weltzeit angehalten … Pauser true` auf beiden Seiten, dreimal je 3 bis 16 s). Beim Host steht „POI-Betreten der
  Remote-Figur beim Host übergangen“ und sechsmal „AddToInventory ohne Item vom Client verworfen“, jeweils in den beiden
  Händler-Karten. **Vermutung:** Der Host lässt die Client-Figur den Händler nicht betreten und verwirft deren Kauf. Neue Aufgabe
  `opt-haendler-client`.
- **[Gemeldet, Beleg im Log] Werkbank geht beim Client nicht, beim Host schon.** Im zweiten Händler-Event beim Client: „Aufwertung beim
  Client außerhalb einer Bearbeitung (2 Eingaben, Aufrufer 0x5a5f56e), läuft nativ“. Beim Host gibt es dazu keine Zeile, die
  Aufwertung kam also nicht an. Aufwerten durch Ablegen im Airdrop und im Lager ging. Neue Aufgabe `opt-werkbank-station`;
  `werkbank-client` deckte nur das Panel ab.
- **[Belegt] Zwei Airdrop-Edits mit Aufwertung zurückgenommen.** Beim Client zweimal „Edit mit 1 Aufwertungen ungültig, Bearbeitung
  zurückgenommen“ (11:21:22 und 11:26:28), beide Male direkt nach „alle bereit“ in einer Airdrop-Auswahl mit vorheriger
  Aufwertung. Aufgabe `opt-airdrop-edit-ungueltig`, Auswertung der Logs vom 13.11.2026:
  - **[Belegt] Nichts ging verloren.** Das Panel öffnete sich jeweils rund 0,3 s später erneut mit denselben drei Choices
    (Sitzungen 14 und 20). Der Spieler wertete noch einmal auf und bestätigte, der Host übernahm beide Edits mit Aufwertung
    („übernommen … vollständig=true“). Der Spieler sah aber keinen Grund, die erste Bearbeitung war einfach weg.
  - **[Belegt] Auslöser im Log:** Nur in diesen beiden Auswahlen folgt nach der Aufwertung und vor dem Bestätigen noch einmal
    `AddToInventory` für ein Item derselben Art wie die Ausgabe (Magazines, TrooperHelmet), dazu verlassen die beiden anderen
    Choices den Rucksack: Der Spieler nahm noch einmal ein Item aus der Belohnungsanzeige auf. In allen sieben übernommenen
    Airdrop-Edits mit Aufwertung fehlt dieser Block. Beide Male war die Belohnung Eingabe der Aufwertung (Wahl=2, 2 Eingaben).
  - **[Vermutung, aus Code und Log abgeleitet] Prüfung:** `WellFormed` verlangt, dass jede Eingabe einer Aufwertung im Edit als
    entfernt steht („Eingabe noch vorhanden“). Die lokale Belohnungsanzeige behält die Instanz, die `UpgradeItems` schon
    verbraucht hat; nimmt der Spieler sie erneut auf, liegt sie wieder im Inventar und ist zugleich Eingabe. Jede andere Lage der
    Ausgabe (Rucksack, Lager) wäre gültig gewesen. Welche Bedingung genau scheiterte, stand nicht im Log; ab jetzt nennt die Zeile
    den Grund (`Malformed`).
  - **Änderung:** Beim Bestätigen entfernt der Client eine erneut aufgenommene, schon aufgewertete Eingabe lokal wieder und
    schickt den Edit mit der Aufwertung („… erneut aufgenommen, wieder entfernt; die Aufwertung bleibt“). Der Host prüft
    unverändert. Im Spiel noch **nicht nachgestellt**: Das braucht einen Menschen, der im Panel des Clients aufwertet und die
    Belohnung danach erneut aufnimmt. Offen ist auch, ob das Solo-Spiel die verbrauchte Belohnung aus der Anzeige nimmt.
- **[Gemeldet] Endboss erscheint nicht.** Die Boss-Karte `MGP_Burger_Boss_Nature` lud bei beiden; in beiden Logs gibt es danach keine
  Boss-Zeile. Der Lauf endete 25 s nach dem Laden über das Pausemenü, die Beobachtung stützt sich also auf höchstens diese Zeit. Die
  Rundenübersicht zeigte „Tag 2/8“ mit Boss-Feld an achter Stelle, gespielt wurden elf Karten. Neue Aufgabe `endboss-spawn`,
  Voraussetzung für `integration-run`.
- **[Gemeldet] „Räume den Highway!“:** Es erschien kein Benzin, das Ziel verlangte einen Abschluss (Bild: 2/10). **Vermutung:** Das
  Event hat ein eigenes Ziel statt Tank; ob es bei beiden zählt und endet, ist nicht belegt. Die Runde endete nach 4:38 Minuten, 22 s
  nach Dev-Aktionen des Hosts. Neue Aufgabe `opt-highway-ziel`.
- **[Gemeldet] Airdrops bleiben über Level hinweg hängen:** Lässt man einen Airdrop liegen, erscheint im nächsten Level keiner mehr.
  **Vermutung:** Die Reward-Queue der Figur bleibt auf der alten Kiste stehen, wie unter `airdrop-auswahl` beschrieben. Neue Aufgabe
  `opt-airdrop-uebertrag`. Auswertung des Host-Logs je Karte („Airdrop: Actor- und Bewegungsreplikation aktiviert“ zählt gelandete
  Kisten, „Sitzung … Stufe“ geöffnete):

  | Karte | gelandet | geöffnet (davon Client) | Stufen der Auswahl |
  |---|---|---|---|
  | GolfCourse | 9 | 8 (3) | 2 bis 9 |
  | Circus | 3 | 3 (1) | 11 bis 13 |
  | Mountains_Residential_Camping | 2 | 2 (0) | 14, 15 |
  | MerchantEvent | 0 | 0 | – |
  | Mountains_Camping | 9 | 7 (3) | 16 bis 22 |
  | HighwayBlockage | 11 | 7 (5) | 25 bis 30, 32 |
  | Mountains_MilitaryBase_Without_Valley | 2 | 1 (1) | 36 |
  | Forest_Roadstops | 3 | 2 (1) | 39, 38 |
  | MerchantEvent, Canyon_Roadstops (36 s), Burger_Boss_Nature (25 s) | 0 | 0 | – |

  - **[Belegt]** Nach liegen gelassenen Kisten kamen auf der nächsten Karte meist wieder Airdrops und ließen sich öffnen, auch vom
    Client (GolfCourse → Circus, Mountains_Camping → HighwayBlockage). Ein dauerhaft hängender Zustand ist im Log nicht zu sehen.
  - **[Belegt]** Nach HighwayBlockage (4 Kisten liegen gelassen) landeten auf der nächsten Karte nur 2 Kisten für die Stufen 33 bis 37;
    zu den Stufen 33 bis 35 gibt es keine Landung. Das passt zur Meldung, belegt aber keine Ursache: Das Log hatte damals keine Zeilen
    zur Queue des Hosts, und ob eine Stufe ohne Landung an einer vollen Queue, an der Zeit oder am Spawner lag, ist offen.
  - **[Belegt]** `AdvanceRemoteQueue` schaltete bisher nur die Queue der Remote-Figur weiter. Die Queue der Host-Figur schaltet nur
    das Bestätigen im Panel weiter; verschwindet ihre aktuelle Kiste ohne Bestätigen, bleibt sie belegt (aus dem Code, nicht
    beobachtet).
  - **[Belegt] Messung 13.11.2026, ein PC** (`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map`,
    ohne Eingaben, Kartenwechsel über den Testkanal `travel`, Speicher nur gelesen): Nach MetaBase → Mission und Mission → Mission
    sind beide Figuren (Host und Remote-Spieler) und ihre `RewardQueueComponent` neue Objekte, nicht belegt, ohne aktuelle Kiste.
    **Die Vermutung „Queue bleibt über den Kartenwechsel auf der alten Kiste“ ist damit widerlegt.** Was die fehlenden Landungen auf
    der Karte nach HighwayBlockage verursachte, ist weiter offen.
  - **Nicht prüfbar ohne Eingaben:** In einer direkt geladenen Missionskarte landet nach `DD_CheatAddExperience` (Stufe steigt,
    `OnLevelChanged`) kein Airdrop; `DD_OpenAirdrop 1` öffnet die Auswahl direkt, ohne Kiste und Queue. Echte Kisten gibt es nur in
    einem Run über die Routenkarte, und Start-Run, Routenklick, Einsammeln und Bestätigen brauchen derzeit echte Eingaben.
  - **Nebenbefund:** Reist der Host bei offener Auswahl weiter, endet die Sitzung mit „endet ohne Wahl des Clients“; ob der Client
    dabei eine Belohnung verliert, wurde nicht geprüft.
  - **Änderung:** Beide Queues stehen jetzt bei jeder Änderung im Log („Reward-Queue Host/Remote-Spieler: … belegt …, aktuelle Kiste
    keine/lebt/zerstört“). Ist die Queue des Hosts belegt und ihre Kiste zerstört, schaltet die Mod sie wie die des Remote-Spielers
    weiter. Der nächste Live-Test zeigt damit, ob und wo eine Queue innerhalb einer Karte hängt.
- **[Gemeldet] Sound:** Beim Einsammeln von Items wie Benzin nach dem Looten gibt es einen Sound-Fehler (neu: `opt-item-sound`; #219
  behob nur Schrott; Ursache und Fix unter [Aufsammelsound](#aufsammelsound-von-benzin-und-items-beim-client-opt-item-sound)). Schusssounds fehlen beim Client (bekannt, `opt-waffen-sound`).
- **[Gemeldet] Client-Figur in höheren Leveln:** Die Schuss-Animation ist kaputt (Bild: Waffen übereinander an der Figur), und die
  Figur gleitet über den Boden. Offen, ob die Laufanimation fehlt oder die Figur nachrutscht. Neue Aufgabe `opt-schuss-animation`.
- **[Gemeldet, Bilder] Anzeige:** Im Rucksack des Clients überlappen Items (zwei Revolver, Magazin, Ratte und Pumpe auf denselben
  Feldern). Im Desync-Melder stand dazu 17-mal „ABWEICHUNG Inventar“ (bis 11:24). **Überholt:** Nach der Auswertung unter
  `opt-rucksack-ueberlappung` zeigen diese Meldungen die Überlappung nicht, sie sind offene Bearbeitungen und der Fehlalarm aus
  `opt-desync-pivot`. Neue Aufgabe `opt-rucksack-ueberlappung`. Die Rundenübersicht des Clients zeigte einmal nur Nullen und einmal
  rote Abzüge (`opt-ergebnis-werte`), die Routenkarte „DAY 999“ und einen grauen Bereich (`opt-routenkarte`).
- **[Belegt] Erneut gesehen:** „ABWEICHUNG Gegner“ 30-mal (`opt-gegnerzahl`), Takt-Warnungen beim Client 1124, beim Host 187
  (`opt-client-takt`), „Client bereit (eigenes Rundenende passt nicht)“ nach dem Laden einer Karte, ohne Folge.
- **Nicht geprüft:** `fortschritt` (Giftwolke, Item-Effekte, Werte nach Upgrade), Treffereffekte für `opt-blut`, Tod und
  Wiederbelebung, Reconnect.

### Live-Test auf zwei PCs am 13.11.2026 abends (`livetest-1311-abend`)

Build `26495302`, beide Seiten mit bestätigter Mod-Version (Handshake „Build, Mod-Version und Gegenrolle bestaetigt“), der Client
lief mit `main` `82002dc`. Zwei Haushalte, Route über ein Relay. Ausgewertet ist nur das Mod-Log des Clients, dazu Meldungen und ein
Bildschirmfoto des Client-Spielers; das Host-Log liegt nicht vor. Uhrzeiten aus dem Log, eine Stunde hinter der Ortszeit. Ablauf:
MetaBase, Run über elf Karten mit elf Rundenenden (darunter `MGP_CopyShopEvent`, einige Level per vollem Tank übersprungen), Endboss
`MGP_Burger_Boss_Nature` besiegt, Sieg, Rückkehr in die MetaBase, Ende durch den Host. Zwei Abstürze des Clients, beide Male
wieder beigetreten.

- **[Belegt, gemeldet] Bestätigt:** Run bis zum Sieg zu zweit. Endbildschirm (Sieg) und Rückkehr in die MetaBase beim Client nativ
  und vom Spieler als korrekt gemeldet (`run-ende`, Sieg und Rückkehr). Hotjoin in die laufende Boss-Karte, Boss besiegbar,
  Boss-Leiste danach korrekt. Kauf an einer Station des Händler-Events ging beim Client als Edit an den Host und wurde übernommen
  (`opt-haendler-client`, vom Spieler bestätigt). Alle Edits des Clients übernommen, darunter 24 Airdrop-Edits nach dem Hotjoin.
  Tod-Effekte beim Client vollständig (356 von 356). Das Ende durch den Host („Der Host hat die Verbindung beendet“) brachte den
  Client ohne Absturz ins Hauptmenü.
- **[Belegt] Absturz des Clients beim Betreten der Boss-Karte, Mod im Stack.** 22:10:16, `EXCEPTION_ACCESS_VIOLATION` beim Lesen
  von `0xD8`. Stack: Spiel `+163b33f`, `+58de4b1`, `+56ba4bb`, `+1527c28`, `+160c55b`, darüber sechs Rahmen aus `DDCoop.dll`
  (`+89842`, `+a0f06`, `+9c196`, `+9d42f`, `+98508`, `+98c9a`). Im Log direkt davor:
  - 22:10:14.604 „Boss-Leiste: Boss erkannt (Maximum 300000), lege Objective an“, 22:10:14.627 „lokal angelegt (Maximum 300000,
    Anzeigen 2)“;
  - 22:10:15.611 noch einmal „lege Objective an“, kein „lokal angelegt“ mehr, dann der Absturz.

  **[Vermutung, aus Code und Log]** Ein zweites `Create` gibt es in `BossBarAdapter::TickBossBar` nur, wenn `ScanObjects` das
  eben angelegte Objective nicht mehr findet (`S.Ours` wird 0). Das zweite `CreateAndStartObjective` mit `OnObjectiveStarted` an
  die Anzeigen stürzt ab. „Anzeigen 2“ trat nur hier auf (Kartenwechsel 0,8 s vorher), beim Hotjoin war es eine Anzeige ohne
  Absturz; vermutlich war eine Anzeige ein abgebautes Widget der alten Karte, `ScanObjects` prüft nur den Manager-Zeiger. Welche
  Funktion `0xD8` liest, ist ohne Symbole nicht belegt. Neue Aufgabe `boss-karte-absturz`. **Nachtrag 21.11.2026:** Der Absturz
  kommt aus der Klassensuche beim zweiten Anlegen und ist behoben; warum es das zweite Anlegen gab, bleibt offen, siehe
  [Absturz beim Betreten der Boss-Karte](#absturz-beim-betreten-der-boss-karte-boss-karte-absturz).
- **[Belegt] Absturz des Clients in der MetaBase**, rund 4 Minuten nach dem Verbinden: `EXCEPTION_ACCESS_VIOLATION` beim Lesen von
  `0x40`, Stack `+5a1b79c`, `+5a1752b`, `+5500ddd`, `+5a0f3f3`, ohne Mod-Rahmen; im Log davor nur Dodges. Neue Aufgabe
  `opt-metabase-absturz`.
- **[Gemeldet, Bild] Rucksack des Clients massiv versetzt** (`opt-rucksack-ueberlappung`, nicht bestanden). Früh im Run lag eine
  Luftpumpe eine Spalte versetzt und um 180° gedreht; nach mehreren Erweiterungen per Airdrop (+4, +4, +6, +4, +3 Felder) lagen
  Items übereinander, rechts und unten außerhalb des Rasters. Die Pivots der Edits wurden dabei immer negativer (bis X −4, später
  Y −1), auch bei ungedrehten Items. Beim Öffnen „10 Rucksack-Anzeige(n) aus replizierten Pivot-Feldern positioniert“. Alle Edits
  übernommen, Desync-Melder danach „OK … Inventar“. **[Vermutung]** Der Rasterursprung des Client-Widgets passt nach einer
  Erweiterung nach links oder oben nicht mehr zu den replizierten Pivots; der Versatz wächst mit jeder Erweiterung. Ein
  Vergleichsbild des Hosts fehlt.
- **[Belegt, gemeldet] Klon nach Aufwertung im Airdrop** (`opt-airdrop-edit-ungueltig`, nicht bestanden). Vorher 2 grüne und 1 blaue
  Luftpumpe, nach der lokalen Aufwertung (2 Eingaben zu Rare) 2 blaue und 1 grüne: Eine verbrauchte Eingabe lag weiter im
  Inventar. Erst beim Bestätigen rund 2,5 min später „1 schon aufgewertete Eingabe(n) erneut aufgenommen, wieder entfernt“, der Host
  übernahm den Edit. Der Fix greift also, aber zu spät. **Nutzerentscheidung 13.11.2026:** Der Klon darf gar nicht erst sichtbar
  werden; die verbrauchte Eingabe muss schon beim Aufzeichnen der Aufwertung lokal verschwinden. Vier spätere Aufwertungen im
  Airdrop (Feuerwerk, Gummiball, Gabel, Edelstein) ohne erneutes Aufnehmen liefen ohne Klon.
- **[Belegt, gemeldet] Kopierladen nur lokal.** In `MGP_CopyShopEvent` kopierte der Client ein Item, die Kopie kam nicht ins Lager.
  Im Log keine „Inventar lokal“-Zeile und kein Edit; der Client zog lokal 17 Schrott ab, der Host setzte ihn zurück („23 statt 6“).
  Wie die Werkbank vor `opt-werkbank-station` läuft die Station nur nativ beim Client. Neue Aufgabe `opt-kopierladen`.
- **[Gemeldet] Zonenziel „Töte die Titanen“:** Der Client sieht die Fortschrittsanzeige nicht, im Log keine Zeile zum Ziel. Neue
  Aufgabe `opt-zonenziel-anzeige`.
- **[Gemeldet] Run-Items bleiben nach dem Sieg in der MetaBase.** Desync-Melder danach „OK … Inventar“, beide Seiten also gleich.
  Ob das Solo-Spiel das Inventar beim Betreten der MetaBase oder erst beim nächsten Run leert, ist offen. Neue Aufgabe
  `opt-metabase-inventar`, Ursache siehe [Run-Stand des Clients](#run-stand-des-clients-nach-dem-run-ende-opt-metabase-inventar).
- **[Gemeldet] Kleinere Anzeigefehler beim Client:**
  - Die eigene Figur gleitet ohne richtige Laufanimation (`opt-schuss-animation`, nicht bestanden).
  - Itemsäcke aus Containern werden erst direkt an der Figur sichtbar, der Flug fehlt (neu: `opt-itemsack-flug`).
  - Der Busindikator bei vollem Tank fehlte einmal. Im Log beim ersten Mal nur „Abfahrtsprüfung beim Client unterdrückt“, später
    „Busbalken: Abfahrt beim Client abgeleitet (Tank voll, 2 von 2 Figuren im Bereich)“ (`opt-busbalken` weiter prüfen).
  - Der Stempel am Rundenende erscheint falsch oder ohne Animation (`opt-rundenstempel`).
  - Die Boss-Leiste zeigte nach dem Hotjoin kurz 0/0, danach korrekt.
- **[Belegt] Nebenbefunde:** `opt-airdrop-uebertrag`: Nach einem liegen gelassenen Airdrop landete im nächsten gespielten Level
  wieder einer und ließ sich öffnen (Sitzung 8); die Host-Queue ist ohne Host-Log nicht gegengeprüft. In der MetaBase meldete der
  Client am Ende rund 40 eigene Dodges mit Richtung (0, 0) im Abstand von 6 ms, Ursache offen. Öffnet der Client bei offener
  Auswahl eine zweite Kiste, bleibt sie beim Host („lokale Client-Oeffnung beim Host belassen“), wie vorgesehen.
- **Nicht geprüft:** `opt-werkbank-station`, Treffereffekte für `opt-blut`, Niederlage und neuer Run in derselben Sitzung
  (`run-ende`), Host-Seite aller Befunde.

### Live-Test auf zwei PCs am 17.11.2026 (`livetest-1711`)

Build `26669225` (Patch 1.0.2) auf beiden Seiten, der Client lief mit `main` `68f06bd`. Teilinstallation mit 18 von 18 Listen
und keinem ausgelassenen Patch. Zwei Haushalte, Route über ein Relay. Ausgewertet sind das Mod-Log des Clients, Bilder aus dem
Spielfenster des Clients und Meldungen des Client-Spielers; das Host-Log liegt nicht vor. Uhrzeiten aus dem Log, eine Stunde
hinter der Ortszeit. Ablauf: Fortsetzung des Runs vom 16.11. ab Host-Level 10, rund 50 Minuten, elf Rundenenden, darunter ein
Händler-Event, `MGP_LabyrinthEvent` und die Boss-Karte `MGP_Burger_Boss_Nature`, Sieg. Kein Absturz. Nach dem Test gilt dieser
Stand als **Mod-Version 1.0** (Nutzerentscheidung, siehe [Roadmap](ROADMAP.md#stand-und-nächste-schritte)).

- **[Belegt] Bestätigt:**
  - Beitritt und Wiederbeitritt per Steam-Einladung ohne Absturz des Hosts (`update-1-0-2-client`).
  - Rundenende mit Weiterreise elfmal, jedes Mal mit nachgeholtem Bestätigen (`rundenende-1-0-2`). Der Client bestätigte im Log
    jeweils zuerst oder gleichzeitig; ob der Host je zuerst klickte, lässt das Client-Log nicht erkennen.
  - Über 40 Airdrops übernommen, davon zehnmal die Belohnung als Eingabe einer Aufwertung, mit Drehung 0, 1 und 3 der Eingabe
    (`airdrop-belohnung-aufwertung`, Checkliste Teil D).
  - Sieben Käufe beim Händler und 25 Verkäufe im Lager, alle vom Host übernommen (`update-1-0-2-handel`). Insgesamt 56 Edits
    des Clients übernommen, keine Ablehnung.
  - Lager-Edits bis 28 Items mit neuen Feldern, Aufwertungen und Verkäufen, alle übernommen; der Host gab dabei zeitweise
    gleichzeitig Schrott aus, die Anzeige des Clients zog die eigene Vorschau korrekt ab. Eine Ablehnung trat nicht auf.
  - Stations-Zug im Händler-Event: Rucksackteil mit Drehung 3 abgelegt, 6 neue Felder, Host übernahm, Desync-Melder danach OK
    einschließlich Inventar (`opt-station-zug`; `inventory.py` und Host-Log nicht genutzt).
  - Nach einer liegen gebliebenen Kiste am Rundenende kamen im nächsten Level wieder Airdrops und ließen sich öffnen
    (`opt-airdrop-uebertrag`, Host-Queue ohne Host-Log nicht gegengeprüft).
  - Waffensound-Zähler beim Client: 8745 Schüsse, davon 5809 mit Sound und 2936 als doppelt ausgelassen, Nachladen
    1349 von 1383 gespielt (34 ohne Hände). Gehört wurde es nicht
    bestätigt (`update-1-0-2-waffensound`).
  - Betreten der Boss-Karte einmal ohne Absturz (`boss-karte-absturz` verlangt dreimal), Sieg mit Ergebnisbildschirm beim Client,
    „eigener Run-Stand des Clients geleert (Sieg)“, Host danach auf Level 1 (`opt-metabase-inventar`, neuer Run nicht geprüft).
  - Vom Spieler gemeldet: Inventar, Händler und Aufwerten nach dem Rundenende funktionieren.
- **[Belegt, Bild] Client fällt im Labyrinth-Event durch die Karte.** Nach der Reise auf `MGP_LabyrinthEvent` übernahm der Client
  die Kartenwerte des Hosts, setzte aber Seeds für 0 ISM-Komponenten (normale Karten: 7) und meldete, die fremde Figur stehe auf
  einer Unterlage, die der Client nicht kennt. Im Bild ist alles schwarz bis auf die eigene Figur. Das Event trat im Coop zum
  ersten Mal auf. **[Vermutung]** Das Labyrinth baut seine Geometrie anders als die übrigen Karten, und der Client erzeugt sie
  nicht; ob das erst mit 1.0.2 kam, ist offen. Neue Aufgabe `labyrinth-event-client`.
- **[Belegt] Wiederbeitritt verliert den Run-Stand des Clients.** Nach Verbindungsverlust trat der Client per Einladung in den
  laufenden Run wieder ein: Karte, Airdrops und Rundenende liefen, aber der Client begann mit Startinventar (2 Items, 4 Felder statt
  46 und 54) und laut Spieler auf Level 1; Schrott kam vom Host. Danach meldete der Desync-Melder eine Inventar-Abweichung, die
  sich nach dem nächsten Stations-Edit auflöste. Gehört zu `reconnect` und `client-runstand-abbruch`, keine neue Aufgabe.
  Nachtrag 18.11.2026: Der eigene Stand des Clients ist daran nicht beteiligt, das Inventar kommt vom Host, siehe
  [Run-Stand beim Verlassen](#run-stand-des-clients-beim-verlassen-client-runstand-abbruch); offen bleibt nur `reconnect`.
- **[Gemeldet] Heil- und Wurf-Items wirken beim Client nicht.** Im Log stehen dazu nur Inventarzüge, keine Auslösung.
  **[Vermutung]** Der Effekt läuft nur mit Autorität beim Host und verpufft beim Client. Neue Aufgabe `client-items-wirkung`,
  behoben am 18.11.2026, siehe [Heil- und Wurf-Items beim Client](#heil--und-wurf-items-beim-client-client-items-wirkung).
- **[Gemeldet] Rüstung des Astronauten** wird beim Client nicht angezeigt und nicht zurückgesetzt. Welches Attribut und welche
  Anzeige das sind, ist offen. Neue Aufgabe `opt-astronaut-ruestung`.
- **[Gemeldet] Endboss ohne Lebensleiste beim Client.** Auf der Boss-Karte nannte das Log als neue Gegnerklasse
  `BP_BallerinaBoss_C`; ob das der Endboss war, ist **[Vermutung]** (am 13.11. war es auf derselben Karte „Kugeleis“). Die
  Boss-Leiste des Clients ist nur für SpikeBoss und FrankensteinBoss belegt (`gegner-alle`). Neue Aufgabe `opt-endboss-leiste`, Befund siehe
  [Boss-Leiste aller Bosse](#boss-leiste-aller-bosse-beim-client-opt-endboss-leiste).
- **[Belegt, Bild] Airdrop-Auswahl wartete rund 10 Minuten** mit grauem Bestätigen, nachdem der Client die Belohnung zu einer
  Aufwertung verbraucht hatte; danach „Client bereit, wartet auf alle“ und 0,7 s später übernommen. **[Vermutung]** Der Host hatte
  in der Zeit noch nicht bestätigt; kein Fehler, solange das nicht wieder auftritt.
- **Nicht geprüft:** Lebensleisten nach Schaden (`update-1-0-2-lebensleisten`), Werkbank über das Rezept-Panel
  (`opt-werkbank-station`), Lager-Ablehnung (`lager-edit-ablehnung`), neuer Run mit Level 1 und Rollentausch, Host-Seite aller
  Befunde.

### Heil- und Wurf-Items beim Client (`client-items-wirkung`)

Stand 18.11.2026: ein PC, Builds `26495302` und `26669225` (dort mit `-PartialPatches`), `Start-Session.ps1 -Build -Mod -Tunnel Lobby
-Map /Game/Maps/DDDynamic_Map` mit `DDCOOP_TEST_MAP_PROFILE` auf `MGP_Forest`, ohne echte Eingaben. Behoben, auf beiden Builds gemessen.

- **[Belegt] Items wirken über Gameplay-Abilities, nicht über eine Taste.** `UInventoryItemData.ItemEffectWrappers` (`+0x118`) nennt je
  Wirkung eine `GameplayAbility` (`FItemEffectWrapperBase +0x48`). Liegt das Item im Rucksack, vergibt der `CharacterEffectManager` des
  Hosts sie an das AbilitySystem des Spielers (`ApplyItemToBackpack`, `ApplyEffectsFromItem`).
  - `ItemData_HealthKit`: `GA_DelayedHeal_C` (`LocalPredicted`, beim Vergeben aktiviert). Die Fähigkeit hört auf Lebensverlust und
    heilt danach in Pulsen einen Teil des Schadens zurück (gemessen 8 von 40 bei Seltenheit 2).
  - `ItemData_Grenade`: `GA_GrenadeThrower_C` (`LocalOnly`, Unterklasse von `ProjectileThrowAbility`), ausgelöst vom Zeit-Effekt
    `BP_Effect_TriggerTimer_Xs_OnlySelf_C` desselben Items.
- **[Belegt] Ursache 1, Granate: Die Fähigkeit läuft nur dort, wo die Figur lokal gesteuert ist.** Das Spiel kennt nur lokalen Coop,
  dort ist jede Figur beim Host lokal. Für die Figur eines Netz-Clients reicht die Engine eine `LocalOnly`-Aktivierung nur an den
  Client weiter. Dort läuft sie ohne Autorität. Vor der Korrektur gab es beim Host kein einziges Granaten-Projektil mit der
  Client-Figur als Auslöser; die Host-Figur warf normal.
- **[Belegt] Ursache 2, Heil-Kit: `SetupAbility` läuft nur für lokal gesteuerte Figuren.** `GA_DelayedHeal_C` erbt von
  `UDDGameplayAbilityWithState`. Deren `SetupAbility(ActorInfo, Spec)` setzt Figur, AbilitySystem und Attribute, die Aktivierung bindet
  danach das Lebens-Ereignis. Im Trace ruft der Host `SetupAbility` nur für die eigene Figur, der Client nur für seine. Die Instanz der
  Client-Figur beim Host war aktiv, aber leer (`CachedCharacter` und `CachedCommonAttributes` null) und heilte nie; die Instanz beim
  Client war eingerichtet, hat aber keine Autorität. Messung vorher: 40 Schaden an beiden, Host-Figur 60 → 68, Client-Figur blieb bei 60.
  Die Richtlinie war beim Heil-Kit nicht die Ursache: Schon ohne Korrektur war die Fähigkeit der Client-Figur beim Host aktiv, die
  Engine reicht eine `LocalPredicted`-Aktivierung über den Client zum Host zurück. Ein Versuch, auch sie auf `ServerOnly` zu stellen,
  änderte an der Heilung nichts.
- **[Belegt] Korrektur beim Host, ohne eigene Nachricht** (`src/Game/ItemAbilityPatches.cpp`, Wire-Format unverändert):
  1. Vor jedem `ApplyEffectsFromItem` und `ApplyItemToBackpack` stellt der Host die `LocalOnly`-Fähigkeitsklassen des Items auf
     `ServerOnly` (Klassen-Defaultobjekt, `UGameplayAbility.NetExecutionPolicy +0x198`). Dann läuft sie beim Host für jede Figur. Für
     die eigene Figur des Hosts ändert das nichts. Umgestellt wird nur, was das Item selbst auslöst
     (`ActivateGameplayAbilityOnGive` oder `TriggerableGameplayAbility`) und keinen Eingabe-Tag trägt. `LocalPredicted` bleibt: Diese
     Fähigkeiten laufen beim Host schon, und der Client behält seine Vorhersage wie beim Dodge (`GA_Dash_C`).
  2. Vor dem ersten `K2_ActivateAbility` einer `UDDGameplayAbilityWithState`-Instanz einer Client-Figur ruft der Host das native
     `SetupAbility` selbst, mit der ActorInfo der Instanz und ihrem Spec.

  Was bleibt lokal: nichts Neues beim Client, er zeigt Projektil, HP und Lebensleiste aus der vorhandenen Replikation. Wer entscheidet:
  der Host. Mit `DDCOOP_ITEM_ABILITIES_NATIVE=1` bleibt zum Vergleich das Verhalten des Spiels.
- **[Belegt] Betroffene Klassen.** Von 127 geladenen Items tragen 23 Fähigkeitsklassen, keine davon einen Eingabe-Tag
  (`UDDGameplayAbility.StartupInputTag +0x3A0`, bei `GA_SlideAbility_C` nicht sicher lesbar):
  - **Umgestellt, 11 Klassen:** `LocalOnly`, über den Auslöse-Effekt, alle Unterklassen von `BombThrowerAbility`: `GA_GrenadeThrower_C`,
    `GA_MolotovThrower_C`, `GA_KnifeThrower_C`, `GA_GlassBottleThrower_C`, `GA_TeslaCoilShooter_C`, `GA_LightningThrower_C`,
    `GA_BalloonThrower_C`, `GA_BananaThrower_C`, `GA_EggThrower_C`, `GA_KnabenKolaThrower_C`, `GA_PumpkinThrower_C`.
  - **Unverändert, 12 Klassen:** `LocalPredicted`: `GA_DelayedHeal_C`, `GA_ArmorHealInterval_C`, `GA_HealIfPossible_C` (Verband),
    `GA_AttachLava_C`, `GA_FireTrail_C`, `GA_PizzaRotator_C`, `GA_Pushback_Pulse_C`, `GA_SeedTrapAbility_C`,
    `GA_Passive_SeedTrapCircle_C`, `GA_SurfboardDash_C`, `GA_VampireBatRotator_C`, `GA_SlideAbility_C`.
  - **Mit Zustand (`SetupAbility` wird nachgeholt):** `GA_DelayedHeal_C`, `GA_ArmorHealInterval_C`, `GA_FireTrail_C`, `GA_PizzaRotator_C`,
    `GA_SurfboardDash_C`, `GA_VampireBatRotator_C`. Gemessen sind nur Heil-Kit und Granate.
- **[Belegt] Messung nachher, beide Builds gleich:**

  | Prüfung | `26495302` | `26669225` |
  |---|---|---|
  | 40 Schaden an beiden Figuren, Heil-Kit im Rucksack | beide 60 → 68 nach 10 s, Host und Client lesen dasselbe | ebenso |
  | Granate, Projektil und Explosion beim Host mit Client-Figur als Auslöser | ja | ja |
  | Trefferprotokoll des Hosts, Verursacher `BP_Grenade_Explosion_C`, Schütze Client | 120 Schaden je Treffer | 120 Schaden je Treffer |
  | Client sieht das Projektil seiner Figur (repliziert) | ja | ja |
  | Desync-Melder, `inventory.py` | OK einschließlich HP und Inventar, gleich | ebenso |

  **Items schon beim Kartenstart im Rucksack** (der Fall aus dem Live-Test), beide Builds: Nach einer Reise auf die nächste Karte ohne
  neues Ausrüsten vergibt das Spiel die Fähigkeiten neu, der Host richtet die Heil-Fähigkeit der Client-Figur wieder ein (Logzeile
  „… beim Host eingerichtet“), beide heilen 61 → 68, und die Client-Figur trifft wieder mit Granaten (Treffer der Client-Figur in
  25 s Welle: 13 mit 515 Schaden auf `26495302`, 13 mit 610 auf `26669225`, also mehr als die 25 je Pistolentreffer).
  **Entfernen** (`DD_ClearInventoryOfAllPlayers`, nur `26495302`, mit einem Zwischenstand der Korrektur): die Specs verschwinden bei
  beiden, 20 Schaden bleiben ohne Heilung, kein Absturz, Desync-Melder OK.

- **Testweg ohne echte Eingaben:** `!give <ItemData>` legt ins Lager, der neue Spike-Befehl `!equip <ItemData>` legt das Item bei jedem
  Spieler in den Rucksack (derselbe native Ablauf wie beim Übernehmen eines Client-Edits, fehlende Felder legt er an). Schaden über
  `!cheats` und `DD_DamagePlayerAtIndex <Schaden> <Index>`, Gegner fernhalten mit `DD_KillAllEnemies 0`, für die Granate `!god on` und
  `!wave`. Das Trefferprotokoll des Spikes nennt jetzt die ersten Treffer je Schütze und Verursacherklasse.
- **Nicht geprüft:** Ablegen über das echte Panel des Clients (Ziehen braucht echte Eingaben; der Host durchläuft dabei dieselben
  nativen Aufrufe), zwei PCs, die übrigen 21 Fähigkeitsklassen (gemessen sind nur Heil-Kit und Granate), Entfernen auf
  `26669225`, Ton und Effekte. `CleanupAbility` holt der Host nicht nach; `GA_DelayedHeal_C` räumt in `K2_OnEndAbility` selbst auf,
  für die anderen Klassen mit Zustand ist das offen. **[Belegt]** Der Client hatte in keinem Lauf ein
  `BP_Grenade_Explosion_C`, auch nicht für Granaten der Host-Figur: Die Explosion repliziert nicht, ihre Anzeige beim Client fehlt
  also weiter (Optik, kein Schaden).
- **Hinweis zur direkten Reise:** Ohne Testschalter erzeugte `-Map /Game/Maps/DDDynamic_Map` meist `MGP_HQ8_Boss`; der Boss tötet beide
  Figuren ohne Godmode binnen Sekunden. Einmal stürzte der Client beim Start an der bekannten Stelle von `boss-karte-absturz` ab.

### Labyrinth-Event beim Client (`labyrinth-event-client`)

Stand 17.11.2026: ein PC, beide Builds, ohne echte Eingaben. Der Live-Fall über die Route (nur der Client fällt) ließ sich nicht
nachstellen. Das Symptom selbst (Fall, Schwarzbild) tritt bei direkter Reise auf, dann aber bei Host und Client. Die Ursache ist offen, es
gibt keinen Fix.

- **[Belegt] So baut das Profil das Labyrinth.** `MGP_LabyrinthEvent`, aus dem Speicher gelesen:
  - `MinSizeInTiles` und `MaxSizeInTiles` sind 13 × 9, `FallbackTile` ist `BP_Street_0_Pavement`.
  - `SubGenerators`: `BP_Labyrinth_Entrance_Generator` und `BP_Labyrinth_Main_Generator` (beide `RandomTilesGenerator`),
    `BP_ExtendMapForFog`, `BP_NoGround_FogTile_Edges_Generator` und `BP_NoGround_FogTile_Corner_Generator`.
  - `PostInstanceGenerators`: `BP_Foliage_PCGVolumeSubGenerator`, `BP_Labyrinth_LootSpotSelector` (`DestroyTaggedActorsGenerator`)
    und `BP_LabyrinthEventMapPreparator` (`EventMapSetupGenerator`).

  Das Labyrinth besteht aus den Parzellen `BP_Labyrinth_Entrance` und `BP_Labyrinth_02` (Unterklasse von `BP_BaseLabyrinth`, einer
  `MapTileParcel`). Ihre Wände sind Kachel-Actors: `BP_Labyrinth_Filler`, `_Straight`, `_T`, `_Cross`, `_End` und `_Edge`.
  `BP_Labyrinth_02` trägt die `LabyrinthBlockadeEventComponent` mit dem Ziel „Finde die Benzinkiste!“. Alles entsteht über denselben
  Weg wie die übrigen Karten, also über `StartMapGeneration` mit Seed, Profil und Größe des Hosts.
- **[Belegt] Der alte Testschalter erzeugte kein Labyrinth.** `DDCOOP_TEST_MAP_PROFILE` tauschte nur das Profil. Die Größe kam weiter
  vom Routenknoten oder von `-Map` (gemessen 5 × 7, 5 × 5 und 8 × 10). Die Labyrinth-Generatoren setzten dann nichts, Host und Client
  hatten nur 35 Pflaster-Ersatzkacheln und Nebelränder.

  Die ersten beiden Tests dieses Tages (direkte Reise auf beiden Builds) zeigten daher kein Labyrinth. Die dort gezählten 350 Filler
  waren Vorlagen in den Blueprint-Klassen, keine erzeugten Kacheln. Seit dieser Aufgabe setzt der Schalter auch die Größe des Profils,
  siehe [Testen](../TESTING.md#gezielt-in-eine-karte).
- **[Belegt] Mit Größe und Routenknoten entspricht das Client-Log dem Live-Log.** Ablauf: Start über die Routenkarte ohne echte Eingaben
  (Teleport in den Startring, Knopf und Knoten per ProcessEvent, siehe [Testen](../TESTING.md#gezielt-in-eine-karte)), Tag 1 mit
  Labyrinth-Profil. Das Client-Log zeigt dieselben Zeilen wie live:
  - „Client übernimmt … PCG-Graph `PCG_ForestSpawner_v2`“;
  - „replizierte Child Actors unterdrückt: 1“;
  - „Blockade: Ablauf des Hosts beim Client unterdrückt“;
  - „Seeds für 0 ISM-Komponenten“ (beim Host ebenso, also für dieses Profil normal).
- **[Belegt] Über die Route steht der Client am Eingang, auf beiden Builds, jeweils mit Spike.**
  - Build `26495302`: Host und Client haben dieselben Kacheln (`BP_Labyrinth_02` 1, Entrance 1, Filler 70, Straight 23, T 14, Edge 13,
    End 9, Cross 1, Nebelränder 48).
  - Build `26669225` mit `-PartialPatches`: dieselben Zahlen, dazu 6 Truhenplätze auf beiden Seiten.

  Das Bild aus dem Client-Fenster (PrintWindow) zeigt Boden, Wände und Bus im Eingang (`BP_Labyrinth_Entrance`). Die Client-Figur steht
  auf Z 90 wie die des Hosts, auch nach Tageszeit 00:45 (das Live-Bild zeigte 00:43). Nach `!shop away` (+3000 X, im selben Gang) steht
  sie weiter auf Z 90. Nicht gesehen: das Innere von `BP_Labyrinth_02`, Laufen per Eingabe, Release ohne Spike über die Route
  (ohne Spike gibt es keinen Routenstart ohne Eingaben).
- **[Belegt, Bild] Bei direkter Reise fallen beide Figuren, das Bild wird schwarz.** Mit Testschalter (13 × 9) und direkter Reise nach
  `DDDynamic_Map` (Build `26669225`, einmal nur Mod per `Send-GameTravel`, einmal mit Spike per `-Map`) standen die Figuren bei Host
  und Client nach rund 15 s auf Z −30000 bis −57000.
  - Beide Fenster waren schwarz bis auf HUD und Figur, wie im Live-Bild. Die Kamera folgt der fallenden Figur unter die Karte.
  - Die Kacheln waren auf beiden Seiten vollständig.
  - Das Client-Log meldete 1,2 s nach dem Laden „fremde Figur hing …, Modus 3 aus der Replikation gesetzt“: Die Host-Figur fiel
    schon beim Host (Modus 3 = Falling).
  - Mit Pflasterkarte (kleine Größe) blieben die Figuren bei direkter Reise stehen.

  **[Vermutung]** Das Schwarzbild im Live-Test war derselbe Fall, nur traf er dort allein den Client: Eine Figur wird gesetzt, bevor
  unter ihr Boden mit Kollision steht. Über die Route wartet der Ladeablauf des Hosts offenbar auf die Karte; die direkte Reise ist kein
  Spielweg. Beim Client bindet nichts den Start der eigenen Figur an das Ende der eigenen Kartenerzeugung. Live lagen zwischen
  „Client übernimmt“ und „Kamera gesetzt“ 0,58 s, im Routentest 1,0 s. Belegt ist das nicht. Offen ist auch, ob das Spiel ohne Mod bei
  direkter Reise ebenso fällt.
- **[Belegt] Sichtbare Unterschiede, die kein Durchfallen erklären:**
  - Der Client hat kein Blockade-Ziel (Komponente ohne `ObjectiveInstance`, so gewollt).
  - Der Client hat weniger zerstörbare Objekte (50 statt 174, nur die replizierten in seiner Nähe).
  - Der Boden im Labyrinth ist beim Host dunkel, beim Client heller Asphalt. **[Vermutung]** Die Abdunklung gehört zum Event-Ablauf, den
    der Client nicht startet; das ist ein Schönheitsfehler.
- **[Offen] Was dem Nachbau noch fehlt:** Ladezeit und Ablauf des Clients wie live, zwei PCs mit Relay und Latenz, ein langer Run (Tag 5, Level 48), die Figur Astronaut und der
  echte Knoten aus der Routentabelle. Der Testschalter ersetzt nur Profil und Größe, Missionsdaten und Tags bleiben die des Knotens.
  Ausgeschlossen ist der Start „nach 0 ms“: Er kam auch bei normalen Karten vor (`MGP_GolfCourse`, `MGP_City`, `MGP_HQ8_Boss`), und die
  liefen. Nächster Schritt ist ein Live-Test zu zweit. Erreicht der Run das Labyrinth wieder, beim Client vor dem Durchfallen
  festhalten:
  - Figurenposition und Z (`objects.py`);
  - Kachelzahlen (die Zählung oben);
  - ein Bild;
  - dazu das Host-Log.
- **[Vermutung, gestützt durch das Host-Log] Theorie Spawn vor Kartenaufbau** (ausgewertet am 18.11.2026). Beim Start einer Zone
  lädt die Karte, die Figuren stehen schon in der Welt und werden kurz darauf an den Bus gesetzt. Im Labyrinth kam dieses Setzen so
  früh, dass beim Client unter seiner Figur noch kein Boden mit Kollision stand. Die Figur fiel, und als der Boden fertig war, lag sie
  schon darunter.
  - **Host-Log des Live-Tests (17.11.2026).** Die Zeile `Busplatz: … Spielerfiguren ergänzt` stammt aus der Freiräumung am Bus
    (`ClearSpawnAreaHook` in `src/Game/PlayerPatches.cpp`), also aus dem Moment, in dem die Figuren an den Bus kommen. Abstand von
    „Werte … an den Client gesendet“ (erste Sendung) bis zum Busplatz:

    | Karte | Abstand |
    |---|---|
    | normale Karten (`MGP_Mountains_River_Nature`, `MGP_Forest_Campgrounds`, `MGP_Mountains_Nature`, `MGP_Mountains_Camping`, `MGP_Circus`, `MGP_GolfCourse`, `MGP_Canyon_MilitaryBase`) | 1,2 bis 3,4 s |
    | `MGP_LabyrinthEvent` | **0,29 s** |
    | `MGP_MerchantEvent` (dreimal) | −0,03 bis 0,17 s, ohne Durchfallen |

    Der Client beginnt seine Kartenerzeugung erst nach dem Empfang der Werte (Ping 39 ms) und braucht dafür mehrere Frames. Beim
    Labyrinth blieben ihm also höchstens rund 0,25 s bis zum Setzen der Figur; der Host selbst brauchte für seine Erzeugung bis zu den
    Seeds 0,75 s.
  - **Warum nur der Client fällt.** Der Host übernimmt die Position der Client-Figur so, wie der Client sie simuliert
    (`AcceptClientPositions` in `src/Game/PlayerPatches.cpp`). Fällt die Figur beim Client ins Leere, übernimmt der Host den Fall. Die
    Host-Figur steht auf der Karte des Hosts, die zu diesem Zeitpunkt schon steht.
  - **Was im Code fehlt.** `ClientGenerationActive()` in `src/Game/MapPatches.cpp` weiß, wann die Erzeugung beim Client fertig ist,
    wird aber nur für das Unterdrücken replizierter Child Actors benutzt. Nichts hält die eigene Figur des Clients fest, bis sein Boden
    steht.
  - **Passt zum Nachbau auf einem PC.** Dort lagen zwischen „Client übernimmt“ und „Kamera gesetzt“ 1,0 s, live 0,58 s. Ein Wettlauf
    zwischen Kartenaufbau und Spawn tritt nur manchmal auf und erklärt, warum der Fall nicht nachzustellen war.
  - **Was nicht passt.** Beim `MGP_MerchantEvent` war der Abstand noch kleiner, und niemand fiel. **[Vermutung]** Die Händlerkarte ist
    klein, und der Bus steht nahe einem Boden, den der Client schon hat; dazu passt, dass bei direkter Reise auf der kleinen
    Pflasterkarte niemand fiel. Nicht geprüft.
  - **Nicht belegt.** Das Client-Log des Live-Tests liegt auf dem anderen PC, und die Mod schreibt beim Client kein Ende der eigenen
    Kartenerzeugung ins Log. Die Reihenfolge „Figur gesetzt“ vor „Boden fertig“ ist darum beim Client nicht gemessen.
  - **Prüfen im nächsten Live-Test.** Beim Client die Zeit von „Client übernimmt“ bis zum Ende der Erzeugung
    (`ClientGenerationActive()` wird falsch) neben das Setzen der Figur legen, dazu Figur-Z in den ersten Sekunden. Steht die Figur vor
    dem Ende der Erzeugung am Bus und fällt danach, ist die Theorie bestätigt. Dann gilt die Aufgabe `spawn-nach-kartenaufbau`.
  - **Überlegung für die Lösung, nur bei Bestätigung.** Lokal beim Client, ohne neue Nachricht: Die eigene Figur bleibt bis zum Ende der
    eigenen Kartenerzeugung festgehalten (etwa Bewegungsmodus `MOVE_None` oder Schwerkraft aus) und übernimmt danach einmal den
    replizierten Ort des Hosts. Der Host bucht weiter allein den Spawn; die Übernahme der Client-Position darf erst nach der Freigabe
    wieder greifen. Eine Wartezeit beim Host vor dem Busplatz wäre die zweite Möglichkeit, verzögert aber beide Spieler und hängt an der
    Ladezeit des Clients. Beides muss normale Karten, Join, Reconnect und Travel unverändert lassen.

### Live-Test auf zwei PCs am 24.11.2026 (`livetest-2411`)

Zwei PCs über das Internet (Relay), Build `26786272` (Patch 1.0.3), Mod-Stand `391cc9f` (Mod-Version 16), Spieler am Client, Host
extern. Belege: Mod-Logs von Client und Host, Bilder aus dem Client-Fenster (PrintWindow), ein Bild vom Host, Rückmeldungen der Spieler.
Logzeiten unten sind die des Clients, die Uhr des Hosts geht etwa 3,5 s vor.

- **Verlauf.** Rund 57 Minuten. Ein erster Run brach nach dem Rauswurf unten ab; der zweite lief ab 14:20 über 14 Karten bis zur
  HQ-Karte, darunter `MGP_MerchantEvent` (zweimal), `MGP_LabyrinthEvent`, `MGP_CopyShopEvent` und `MGP_Burger_Boss_Nature`, Host-Level
  bis 42. Der Host beendete um 15:12 ohne Fehler ins Hauptmenü. Jede Karte übernahm der Client nach 0 bis 1,3 s, mit Busplatz.
- **Labyrinth-Event (`labyrinth-event-client`).** Zweiter Lauf ohne Fallen: Karte nach 187 ms, im Bild bei Kartenzeit 00:10 stehen beide
  Figuren im Gang. Die Weiterreise nach `MGP_City` (gleicher Seed) lief ohne Absturz, das Log läuft über 12 s danach weiter
  (am 21.11. Absturz nach 3,6 s). Erster Live-Beleg für den Fix aus `karte-nach-labyrinth-absturz`.
- **Boss (`boss-client-einfrieren`, `opt-endboss-leiste`, `boss-karte-absturz`).** Boss-Karte über die Route ohne Absturz. „Boss-Leiste:
  wartet, Boss da, Kampf läuft noch nicht“, mit Kampfbeginn angelegt (`BP_LazyBoss_C`, nicht phasenbezogen, Maximum 1960000), im Bild
  beim Client sichtbar, „Boss weg, Leiste entfernt“ beim Tod. Danach zeigte der Client den Hinweis, solange der Host die Abschlusstafel
  offen hatte (`opt-boss-tafel-client`), spielte weiter, und die nächste Karte lief normal; Zeitanfragen des Clients nur bei offener
  Airdrop-Auswahl.
- **Roboterarm (`client-roboterarm`).** Lager-Bearbeitung mit Roboterarm: „Hände-Vorschau 3 statt 1“, Host übernimmt nach 0,4 s, laut
  Spieler wirkt der Arm.
- **Absturz des Clients, Host läuft weiter (`opt-host-absturz-trennung`).** Nach dem Client-Absturz unten trennt der Host nach 10,7 s
  ohne Empfang („Grund 4001 Timeout“), baut die Figur ab und läuft weiter. Am 21.11. stürzte er 4,9 s danach ab.
- **Händler.** Fünf Käufe des Clients an `MGP_MerchantEvent`, jeder nach 0,3 bis 0,8 s vom Host übernommen. Lager-Bearbeitungen mit
  Zusammenlegen, Verkauf und Reparatur wurden übernommen.
- **Hot Join mit frisch gestartetem Spiel.** Nach dem Absturz und Neustart trat der Client der laufenden Mission bei; die Karte kam
  sofort, beide Figuren waren da.

Neue Befunde, die den Run zu zweit aufhalten:

- **Rauswurf mitten im Run (`lobby-rauswurf`).** 14:18:08, Tag 1, Ping 64 ms, Abgleich 3 s vorher in Ordnung: Der Host trennt den Client
  mit Grund 1005 („Mitspieler ist nicht mehr in der Lobby“). Der Host gleicht die Steam-Lobby-Mitglieder laufend ab
  (`Session::SyncLobbyMembers`) und trennt ein Konto, das länger als `RevokeAfterMs` (10 s) fehlt. Der Client verließ die Lobby laut
  seinem Log nicht. Keines der beiden Logs zeigt Mitgliederzahl oder Lobby-Ereignis; Ursache offen (Vermutung: Steam meldet die
  Mitgliedschaft kurz leer, während P2P gesund ist).
- **Kein Kartenaufbau beim Wiedereintritt ohne Neustart (`wiedereintritt-karte`).** Nach dem Rauswurf trat der Client derselben
  laufenden Mission im selben Spielprozess wieder bei: „Werte vom Host“ kamen, aber kein „Client übernimmt“, keine Karte, die Figur fiel
  durch. Dreimal gleich. Ursache im Code: `FreshValues` in `src/Game/MapPatches.cpp` nimmt Werte nur bei neuer Id oder gleicher Welt;
  die Id der laufenden Host-Karte ist schon als `UsedId` verbraucht, die Welt aber neu. `UsedId` wird beim Verbindungsende nicht
  zurückgesetzt. Ein Neustart des Spiels umgeht es (belegt um 14:49).
- **Absturz bei einer Airdrop-Auswahl ohne Inventar (`airdrop-auswahl-absturz`).** 14:49:09, Karte nach einem Händler-Halt: Auswahl
  mit 3 Belohnungen, zweimal „SetupInventory ohne Inventar ausgelassen“ (Aufrufer `0x1527C28` und `0x5A7007C`), 0,3 s später
  `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x108`. Oben in der Aufrufliste `0x596BF0F`, `0x59660D5`, **`0x5A7008C`** (direkt hinter dem
  ausgelassenen Aufruf), weiter unten `0x1527C28`. Der Schutz aus `airdrop-dodge-absturz` (`SetupInventoryHook` in
  `src/Game/RewardPatches.cpp`) lässt den einen Aufruf aus, der Aufrufer liest danach selbst das fehlende Inventar. Crash-Reporter
  gesperrt, Bericht nur lokal.

Weitere Befunde (keine eigene Kennung, siehe Fokus in `CLAUDE.md`):

- **Rezept an der Werkbank (`opt-werkbank-station`).** Host: „Aufwertung 3 zu ItemData_Molotov passt weder zum Ablegen noch zu einem der
  20 Rezepte“, der ganze Edit (Verkäufe, zwei gültige Seltenheits-Aufwertungen) wurde abgelehnt und beim Client zurückgesetzt. Vorher
  verwarf der Client selbst eine Bearbeitung, weil eine Rezept-Ausgabe verkauft wurde („Aufwertung: Ausgabe verkauft“). Ein dritter
  Versuch mit Molotov scheiterte mit „passt nicht in den Rucksack des Clients“; danach überlappten sich im Rucksack des Clients die
  zwei zuvor beim Händler gekauften Items. Ohne Rezept übernahm der Host. Das Molotov hat im Client-Log keine Seltenheit (Vermutung:
  Eingaben oder Seltenheit passen nicht zum Rezept-Datensatz des Hosts).
- **Level-Anzeige des Clients.** Mehrfach zu niedrig: HUD 5 bei Host-Level 8, 10 bei 16, 2 bei 40, 15 bei 42; dazwischen auch richtig
  (13 bei 13 direkt nach einem Kartenwechsel). `ShowSharedProgress` (`src/Game/ProgressAdapter.cpp`) ruft `UpdateLevel` nur, wenn sich das
  Host-Level ändert (`Ref.Level`); Vermutung: Das Spiel schreibt zwischendurch das lokale Level des Clients ins HUD.
- **Power-ups.** Energy Drink und einsammelbares Level-Up wirken beim Client laut Spieler nicht; keine Tempo-Änderung, kein Levelsprung
  im Log. Weder Client- noch Host-Log nennen das Aufsammeln eines Power-ups durch den Client. Aufsammeln allgemein: 0 Objekte „nach
  6000 ms wieder gezeigt“ (`opt-loot-aufnahme-client`).
- **Bus-Pin.** Beim Host steht unter beiden Figuren der gelbe Bus-Pin (Bild vom Host, Tank nicht voll), beim Client fehlt er.
- **Kopierladen (`opt-kopierladen`).** Wie am 13.11.: keine Bearbeitung, der Schrott-Abzug wird vom Host zurückgesetzt, die kopierte
  SMG ist nach dem Rundenende weg.
- **Hot Join.** Inventar der Client-Figur aus dem Run weg (Abgleich meldet beide Seiten gleich), kein Astronautenanzug, Rüstung 0; der
  Host wendet den Charakter danach 8 s lang jede Sekunde neu an. Die Schrottanzeige im Airdrop-Panel zeigte bis zum nächsten
  Rundenende 140000 statt rund 230. Gehört zu `reconnect`. Laut Spieler wäre ein Spawn bei der Figur des Hosts besser als am Bus.
- **Ton.** Im Bosskampf fiel beim Client der Ton aus, obwohl das Mod-Log weiter Sounds zählt (über 8000 Einschläge mit Sound).
- **Porträt (`opt-portraet`).** Beim Client durchgehend die eigene Figur, nur im ersten Bild direkt nach einem Kartenwechsel kurz eine
  andere; die Seite des Hosts ist nicht geprüft.

### Live-Test auf zwei PCs am 21.11.2026 (`livetest-2111`)

Zwei PCs über das Internet (Relay), Build `26786272` (Patch 1.0.3), Mod-Stand `8c313b7` mit 57 gesetzten Patches. Erster Lauf zu zweit
auf diesem Build. Belege: Mod-Logs von Client und Host, Bilder aus dem Client-Fenster, Rückmeldungen des Spielers am Client. Logzeiten
unten sind die des Clients, die Uhr des Hosts geht etwa 1 s nach.

- **Verlauf.** Rund 38 Minuten ab der MetaBase bis Host-Level 49 über sieben Karten (`MGP_Mountains_Nature`, `MGP_Mountains_Roadstops`,
  `MGP_Sands_Camping`, `MGP_Sands_Nature`, `MGP_MerchantEvent`, `MGP_LabyrinthEvent`, `MGP_Forest`), sechs Rundenenden. Kein `[ERROR]`
  in beiden Logs bis zum Absturz.
- **Edits des Clients.** 52 Edits vom Host übernommen (45 bestätigte Airdrop-Auswahlen, dazu Lager), jeweils nach 0,3 bis 0,6 s, keine
  Ablehnung, keine Rücknahme. Eine absichtliche Ablehnung (`lager-edit-ablehnung`) wurde nicht ausgelöst.
- **Labyrinth-Event (`labyrinth-event-client`).** Der Client übernahm die Host-Karte nach 47 ms, der Busplatz kam 0,64 s danach. Im Bild
  bei Kartenzeit 00:07 stehen beide Figuren auf dem Labyrinthboden zwischen den Wänden, der Client fiel nicht. Die Runde endete nach
  1:45 min ohne Fehler. Ein Lauf, also noch keine Abnahme.
- **Rüstung des Astronauten (`opt-astronaut-ruestung`).** Im selben Bild direkt nach dem Kartenwechsel: drei Rüstungspunkte im HUD des
  Clients und die Rüstungsleiste über seiner Figur. Lebens- und Rüstungsleiste beider Figuren waren zu Kartenbeginn sichtbar.
- **Zähler des Clients.** 8267 Gegnertode mit 8267 Tod-Effekten; Schadenszahlen 15938 empfangen, 15934 an den Handler (4 ohne bekanntes
  Ziel), keine fehlende Nachricht.
- **Bestätigen am Rundenende.** Im Host-Log steht je Rundenende ein Klick des Hosts („Host bereit, wartet auf den Client“), danach
  „Bestätigen nachgeholt (Client bereit)“. Ein doppeltes Bestätigen ist im Log nicht zu erkennen; die Bestätigung durch den Spieler am
  Host steht aus.

Neue Befunde:

- **Absturz des Clients nach dem Labyrinth (`karte-nach-labyrinth-absturz`).** 00:27:30, 3,6 s nach der Reise aus dem Labyrinth-Event
  nach `MGP_Forest`: `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x348`. Die Aufrufliste hat 26 Rahmen, alle in der Spiel-Exe, keiner
  in `DDCoop.dll`; oberste RVAs `0x15C0407`, `0x469869D`, `0x5872172`, `0x25DDC9B`, `0x2D8CDBC`, `0x5803507`, `0x25E1B8D`. Davor: Karte
  nach 328 ms übernommen, 1001 replizierte Child Actors unterdrückt, „fremde Figur hing (ohne Bewegungsmodus), Ort und Modus 3 aus der
  Replikation gesetzt“, gemeinsame Kamera gesetzt, Busplatz, Zerfall-Cues für sieben Gegnerklassen. Die neue Karte trug denselben Seed
  wie das Labyrinth. Der Crash-Reporter blieb gesperrt, der Bericht liegt nur lokal. Ursache offen; `0x348` ist ein Feldzugriff auf
  einen Nullzeiger.
  **Nachtrag:** Ursache belegt und behoben, es ist der Sensenmann des Hosts beim Client, siehe
  [Client-Absturz am Sensenmann](#client-absturz-am-sensenmann-karte-nach-labyrinth-absturz).
- **Absturz des Hosts nach der Trennung (`opt-host-absturz-trennung`).** Der Host lief nach dem Absturz des Clients weiter (Schrott an
  den Client, neuer Airdrop). Gut 10 s nach dem Absturz meldet er „Verbindung beendet, Grund 4001 Timeout; remote problem“ (10,6 s ohne Empfang),
  entfernt den Remote-Spieler („P2-Bindung entfernt“) und stürzt 4,9 s danach selbst ab. Auch dort blieb der Crash-Reporter gesperrt.
  Absturzdaten des Hosts liegen nicht vor. Es waren also zwei Abstürze nacheinander, der zweite als Folge der Trennung (Vermutung zur
  Ursache: Abbau der Client-Figur ohne Abmeldung mitten in der Mission). Nachgestellt und behoben, siehe
  [Host-Absturz nach hartem Wegfall des Clients](#host-absturz-nach-hartem-wegfall-des-clients-opt-host-absturz-trennung).
- **Roboterarm beim Client (`client-roboterarm`).** Laut Spieler wirkt der Roboterarm beim Client nicht und die Arme fehlen an der
  Figur. Host-Log: zweimal „Client wählt … (Roboterarm (Legendär)), ins Inventar des Clients gelegt=true“. Client-Log: Item im
  Rucksack, „ApplyAddToBackpackEffect vorgemerkt“, durchgehend „Hände belegt 2, Rucksack braucht 2“. Das Item ist also gebucht, Wirkung
  und Anzeige fehlen. Ursache und Korrektur: [Roboterarm beim Client](#roboterarm-beim-client-client-roboterarm) (dem Client
  fehlte die zusätzliche Hand während der eigenen Bearbeitung).
- **Endlose Loot-Aufnahme beim Client (`opt-loot-aufnahme-client`).** Laut Spieler nahm der Client Schrott und Benzin aus einem
  gelooteten Auto scheinbar endlos auf. Client-Log am Ende: „Loot beim Client: 680 Objekte je einmal gespielt, 74546 Wiederholungen
  ausgelassen“, in der Spitze rund 12000 Wiederholungen je Minute. Der Schutz spielt den Ton je Objekt einmal, die Aufnahme selbst läuft
  mehrfach. Der Schrott-Stand folgte 269-mal dem Host in Schritten von 1 bis 2, eine Doppelbuchung ist nicht belegt. Der Benzin-Stand
  wurde nicht verglichen, der Host loggt dazu nichts.
  Ursache und Fix unter [Loot-Aufnahme beim Client](#loot-aufnahme-beim-client-opt-loot-aufnahme-client).
- **Fehlalarm des Desync-Melders in offenen Bearbeitungen (`opt-desync-bearbeitung`).** 39 Meldungen „ABWEICHUNG“ beim Client und 38
  beim Host (Inventar, Gegner oder beides), beim Client jeweils während eines offenen Airdrop-Panels mit lokaler, noch unbestätigter
  Aufwertung und angehaltener Weltzeit. Nach jedem Bestätigen übernahm der Host den Edit. Einzeln zugeordnet und behoben unter
  [Desync-Melder in offenen Bearbeitungen](#desync-melder-in-offenen-bearbeitungen-opt-desync-bearbeitung).

Nicht geprüft: Boss und Boss-Leiste, Abschlusstafel, Werkbank mit Rezept-Panel, Waffensound nach Gehör, Heil- und Wurf-Items des
Clients, neuer Run mit Level 1 und Rollentausch. Für `update-26786272-run` gilt damit: Route über sieben Karten, Händler-Event,
Labyrinth-Event und sechs Rundenenden liefen zu zweit, Bosse und der Rest der Abnahme stehen aus.

### Desync-Melder in offenen Bearbeitungen (`opt-desync-bearbeitung`)

Ausgewertet am 21.11.2026 aus den Mod-Logs von Host und Client des Live-Tests vom selben Tag (Build `26786272`, Uhr des Hosts rund 1 s
hinter der des Clients).

- **[Belegt, Log] Alle 38 Meldungen des Hosts fallen in eine offene lokale Bearbeitung des Clients.** Zugeordnet über „Inventar lokal:
  Bearbeitung beginnt“ bis „Host hat Edit … übernommen“ im Client-Log (52 Bearbeitungen): 22 Meldungen in 10 Airdrop-Auswahlen, 16 im
  Lager von 4 Rundenenden. 37 liegen zwischen Beginn und Übernahme. Eine (00:13:49 beim Host) steht
  rund 0,5 s nach der Übernahme: Es ist der Text des noch stehenden Gegner-Alarms aus derselben Auswahl, nachdem das Inventar wieder
  passte; 0,8 s später war er aufgehoben. Außerhalb einer Bearbeitung entstand keine Abweichung. 9 der 38 Zeilen wiederholen nur eine
  schon gemeldete Abweichung im 30-s-Takt, 3 weitere sind derselbe Alarm mit geändertem Text, nachdem ein Feld wegfiel.
- **[Belegt, Log] Inventar (17 Meldungen, 10 Wertepaare):** immer der lokale, noch nicht übernommene Stand des Clients. Nach der
  Übernahme stand jedes Mal wieder „OK“ oder „Abgleich“.
- **[Belegt, Log] Gegner (31 Meldungen, 12 Pausen): Die Abweichung beginnt mit der Pause, nicht mit dem Edit.** Ein Gegner-Alarm braucht
  2 s Ruhe und acht gleiche Proben (rund 16 s). Zurückgerechnet lag der Beginn −1,3 bis +2,9 s am Pausenbeginn (Öffnen der Auswahl oder
  Rundenende). Im Lager begann die Bearbeitung erst 5,6 bis 8,6 s nach dem Rundenende, also danach. Der Host zählte 1 bis 3 sichtbare
  Gegner mehr als der Client (etwa 227 zu 226, 238 zu 235, 265 zu 263), und das Wertepaar blieb über die ganze Pause gleich, im längsten
  Fall 4 min. 12 von 15 Pausen ab 18 s lösten den Alarm aus, 3 nicht (Rundenende 91 s, Auswahl 56 s und 32 s). **Vermutung:** Bei
  Pausenbeginn noch nicht replizierte Gegner kommen beim Client erst nach der Pause an; im laufenden Spiel holt er binnen rund 8 s auf
  (`opt-gegner-spawnverzug`).
- **[Belegt, Log] Eine Abweichung erklärt die Pause nicht: Labyrinth-Event, 00:27:01, Host 101, Client 2 sichtbare Gegner.** Sie fällt
  ins Lager des Rundenendes (Bearbeitung seit 10 s offen), begann aber wie die anderen mit der Pause. Während der ganzen Karte (1:45 min)
  stand das Feld auf „offen Gegner“, ein Gleichstand ist nicht belegt. Das ist wahrscheinlich ein echter Unterschied der Gegnerzahl im
  Labyrinth (**Vermutung**, Ursache offen, eigene Aufgabe `opt-gegnerzahl-labyrinth`). Eine Folge im Spiel ist nicht belegt, die Runde endete normal.

**Änderung.** Der Client kennt seine Bearbeitung selbst, und die Probe trägt schon je Feld ein Stabil-Bit. Solange er bearbeitet, meldet
er Inventar und Gegner nicht als stabil; der Host vergleicht sie dann nicht und verwirft seine Bestätigungen. Keine neue Nachricht, kein
neues Format, `ModVersion` bleibt. Der Host braucht den Zustand nicht zu kennen (vom Lager-Edit erfährt er ohnehin erst beim Bestätigen).

| Zustand beim Client | Zurückgehalten |
|---|---|
| Lokaler Stand: Bearbeitung offen, Edit unbeantwortet, Zurückrollen, lokale Instanzen nach der Übernahme (höchstens 3 s) | Inventar, Gegner |
| Airdrop-Auswahl oder Lager des Rundenendes offen, noch nichts geändert | Gegner |

Das zweite gilt, weil die Gegner-Abweichung mit der Pause beginnt: Mit der Bearbeitung allein wäre der Alarm im Lager nur ausgeblieben,
wenn der Spieler vor der achten Probe etwas zieht. Das Inventar bleibt im Lager ohne Änderung im Abgleich, damit eine dauerhafte
Abweichung nach einer Ablehnung (`lager-edit-ablehnung`) sichtbar bleibt. Was die Sperre bei der Gegnerzahl verdeckt, zählt der Client
weiter und schreibt es einmal als Info ins Log („Gegner in offener Bearbeitung nicht gemeldet, host=… client=…“); der Fall 101 zu 2
stünde so weiter im Log. HP, Spieler, Tag und Phase werden auch während der Bearbeitung gemeldet. Code: `HeldByEdit` in
`src/Game/DesyncSnapshot.h`, `StableWhileEditing` in `src/Sync/DesyncState.h`, Unit-Tests in `tests/NetTests/DesyncTests.cpp`.

**[Belegt, Messung] 21.11.2026, ein PC, Host und Client, Build `26786272`** (`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map -Godmode`, nur Spike-Befehle, Konsole und Testkanal, keine Maus- oder Tastatureingaben; Zeiten aus den Mod-Logs):

| Schritt | Host | Client |
|---|---|---|
| Vorher, zwei Revolver über `!give`, `!wave` | „OK“ mit allen sechs Feldern | ebenso |
| `DD_OpenAirdrop 1`: Auswahl bei beiden offen (11:49:09) | „Abgleich; offen Gegner, Inventar“ | ebenso, dazu „Bearbeitung offen, nicht gewertet: Gegner, Inventar“ |
| Client `!shop upgrade` (11:49:20, „Aufwertung 1 lokal, 2 Eingaben“), danach 85 s offen | keine Meldung „ABWEICHUNG“ | keine |
| Auswahl endet (Host reist in eine neue Karte, 11:50:45) | nach 5 s „OK“ mit allen sechs Feldern | Zeile „Bearbeitung offen“ nach rund 1 s weg, nach 5 s „OK“ |
| Echte Abweichung außerhalb einer Bearbeitung (`desync_difference.py`, Broken-Flag eines Client-Items, 14 s) | nach 7 s „ABWEICHUNG Inventar“ mit beiden Prüfsummen, nach dem Rücksetzen „OK“ | „ABWEICHUNG Inventar“, danach „OK“ |
| Rundenende (`!finish`, 11:52:09), Client noch ohne Änderung | „Abgleich; offen Gegner“ | „nicht gewertet: Gegner“ |
| Client `!shop upgrade` im Rundenende (11:52:38, „Lager wird lokal bearbeitet“), 95 s offen | „offen Gegner, Inventar“, keine Meldung | „nicht gewertet: Gegner, Inventar“, keine Meldung |
| Rundenende verlassen (Host reist in eine neue Karte, Client rollt zurück) | nach 3 s „OK“ | Sperre weg, nach 3 s „OK“ |

In der ganzen Sitzung standen genau zwei Meldungen „ABWEICHUNG“ in jedem Log, beide absichtlich erzeugt (die zweite ist die
Vorher-Messung zu `opt-desync-pivot`). Kein Absturz, kein `[ERROR]`. Vor der Änderung meldete derselbe Zustand im Live-Test nach 11 bis
17 s „ABWEICHUNG Inventar“.

**Nicht geprüft:**

- **Wiederaufnahme des Vergleichs in derselben Welt.** Beide Bearbeitungen endeten durch die Reise des Hosts. Eine Reise wechselt
  Welt und NetGUID, der Melder beginnt dann ohnehin neu. Im Spiel belegt ist damit nur, dass die Sperre des Clients mit der Bearbeitung
  endet und danach wieder verglichen wird; dass der Host nach einer Bearbeitung in derselben Welt von vorn zählt und eine bleibende
  Abweichung meldet, belegen nur die Unit-Tests. Ein Ende durch Bestätigen mit Übernahme beim Host ging nicht ohne Eingaben: Die
  Airdrop-Auswahl braucht das Ziehen der Wahl, das Lager den Fortsetzen-Knopf der Rundenübersicht. Der Spike-Befehl dafür (`!shop click
  ContinueButton`, kein echter Klick) wurde in dieser Sitzung von der Berechtigungsprüfung des Agenten abgelehnt und nicht umgangen.
- Gegner-Abweichung in einer Pause: Mit `!wave` auf einem PC blieb die Gegnerzahl beider Seiten gleich, die Zeile „Gegner in offener
  Bearbeitung nicht gemeldet“ entstand nicht. Belegt ist dieser Weg nur durch die Unit-Tests.
- Zwei PCs mit Ping, Werkbank und Händler in der Mission (dort hält nur der lokale Stand zurück, kein Panel-Zustand).

**Nebenbefund:** `tools/spike/Test-Desync.ps1` erwartet noch den alten Text „OK Tag, Phase, Spieler, HP, Inventar / Ausgenommen: Gegner“.
Seit `gegnertyp` ist die Gegnerzahl im Abgleich, das Skript wartet deshalb vergeblich auf „beide OK“. Gemessen wurde hier mit
`desync_difference.py` und den Mod-Logs. Mit `opt-desync-pivot` ist das Skript angepasst.

### Rasterposition außerhalb des Rucksacks im Desync-Melder (`opt-desync-pivot`)

- **[Belegt, frühere Befunde]** Das Inventar-Panel setzt Rasterposition (`ZeroPivotTile`) und Drehung eines Items beim Ziehen lokal,
  auch wenn es außerhalb des Rucksacks liegt. Beim Host-Spieler repliziert das zum Client, beim Client-Spieler bleibt es beim Host auf
  dem alten Stand (Coop-Test 06.11.2026: Pistole, Host `(0, 0)`, Client `(-19, -2)`; `livetest-1311`: vier Meldungen nach einem Edit,
  der ein Item aus dem Rucksack nahm; 14.11.2026: dauerhafte Meldung nach einem übernommenen Lager-Edit). Im Spiel hat die Lage
  außerhalb des Rucksacks keine Folge, der Melder meldete aber dauerhaft „ABWEICHUNG Inventar“ und verdeckte so echte Inventarfehler.
- **Änderung.** Der Item-Hash des Inventar-Messfelds (`ItemRecord` in `src/Game/DesyncSnapshot.h`) nimmt Rasterposition und Drehung nur
  noch bei Items mit `IsInBackpack`. Die Drehung gehört dazu, weil das Panel sie mit der Position zusammen lokal setzt. Datenpfad,
  Broken, Reward, Trash und das Rucksack-Flag selbst zählen weiter, ebenso die belegten Rucksackfelder über die `BackpackSlots`. Das
  Nachrichtenformat ist unverändert, `ModVersion` bleibt. Grenze: Mischen zwei PCs den alten und den neuen Stand, meldet der Melder
  für Items außerhalb des Rucksacks mit Position ungleich `(0, 0)` wieder eine Abweichung.

**[Belegt, Messung] 21.11.2026, ein PC, Host und Client, Build `26786272`** (`Start-Session.ps1 -Build -Mod -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map -Godmode`, keine Eingaben). `desync_difference.py --field pivot` verschiebt beim Client die Rasterposition
des ersten Items außerhalb des Rucksacks um `(-19, -2)` (hier ein Revolver aus `!give`) und setzt sie danach zurück:

| Stand | Pivot verschoben | Broken-Flag eines Client-Items gekippt |
|---|---|---|
| Vorher (Stand von `opt-desync-bearbeitung`), 16 s | nach rund 7 s bei beiden „ABWEICHUNG Inventar“, nach dem Rücksetzen „OK“ | – |
| Mit der Änderung, 20 s | durchgehend „OK“ mit allen sechs Feldern bei beiden | nach rund 7 s bei beiden „ABWEICHUNG Inventar“, danach „OK“ |

`Test-Desync.ps1 -Seconds 10` lief danach durch (10 Messungen ohne Fehlalarm, Abweichung auf beiden Seiten erkannt und wieder OK). Das
Skript erwartete noch den Statustext mit ausgenommener Gegnerzahl und ist auf die sechs Felder angepasst. Unit-Test in
`tests/NetTests/DesyncTests.cpp`.

**Nicht geprüft:** der Weg über das echte Panel (Item im Lager ziehen, Edit bestätigen) und zwei PCs. Die Verschiebung kam hier aus
dem Testhelfer, nicht aus dem Panel; der Wert entspricht dem Befund vom 06.11.2026.

### Client-Absturz am Sensenmann (`karte-nach-labyrinth-absturz`)

Stand 21.11.2026, Build `26786272`: Absturzbericht und Logs des Live-Tests, Disassembly der Exe, SDK, Test auf einem PC (zwei
Instanzen, Lobby, mit Spike, ohne echte Eingaben).

- **[Belegt, Disassembly] Die Aufrufliste gehört zum Sensenmann, nicht zur Karte.** Aufgelöst gegen die Exe von `26786272`
  (eine `RvaMap26786272.inc` gibt es nicht mehr, der Build ist die Referenz):

  | RVA | Stelle |
  |---|---|
  | `0x15C0407` | `cmp [rcx+8],edi` in `0x15C03F0`, erste Zeile der Delegatliste; `rcx` ist `0x340`, daher Lesen von `0x348` |
  | `0x469869D` | Delegat binden (`0x46985F0`, `AddDynamic`) |
  | `0x5872172` | `UReaperComponent::BeginPlay` (`0x5871F20`), Rücksprung hinter der Bindung von `OnNewPlayerSpawned` |
  | `0x25DDC9B` | `AActor::BeginPlay` (`0x25DDAD0`), `call [rax+3E8h]` je Komponente |
  | `0x5803507` | Funktion `0x58034F0`, ruft `0x25DDAD0`; **[Vermutung]** `BeginPlay` des Gegner-Actors |
  | `0x25E1B8D`, `0x2996997` bis `0x299D3AF` | nicht disassembliert; **[Belegt, Test]** dieselben Rahmen entstehen, wenn der replizierte Sensenmann beim Client ankommt (Nachstellung unten), also der Weg vom Netztreiber zum neuen Actor |

  `BeginPlay` castet `World->AuthorityGameMode` auf `ADDMissionGameMode`, legt das Ergebnis in `+0x188` ab (`0x5872149`) und bindet
  ohne Nullprüfung an `GameMode+0x340` (`OnNewPlayerSpawned`) und `GameMode+0x350` (`OnPlayerDespawned`). Der Client hat keinen
  GameMode. Der Sensenmann (`BP_ReaperEnemy_C` mit `UReaperComponent`) ist ein replizierter Gegner des Hosts; sobald er beim Client
  ankommt, stürzt dieser ab. Das ist der Fehler, der am 14.11. als „Sensenmann-Fehler“ notiert wurde (siehe
  [Tod des Clients](#tod-des-clients-tod-client)), damals ohne eigene Aufgabe.
- **[Belegt] Seed, hängende Figur und Child Actors sind nicht die Ursache.** Keiner dieser Wege steht in der Aufrufliste. Dass die
  Karte nach dem Labyrinth denselben Seed trägt, trat im Test ebenfalls einmal auf (`MGP_City_LittleItaly` nach dem Labyrinth) und
  blieb ohne Folgen.
- **[Belegt, Messung] So entsteht der Sensenmann.** Jede Missionskarte hat einen `BP_ReaperSpawner_C` (`AReaperSpawner`), bei Host
  und Client. `SpawnAfterMinutes` ist 12; nach dem Laden stellt `0x58BD820` den Zeitgeber, wenn `ShouldSpawnReaper` (`+0x528`)
  gesetzt ist. Im Labyrinth-Event ist das Feld 0 (`DisableReaperSpawning` des `EventMapSetupGenerator`), in den normalen Karten 1.
  Beim Client läuft derselbe Zeitgeber.
- **[Belegt, Messung] Der Spawner des Clients erzeugte einen eigenen Sensenmann.** Zeitgeber beim Client auf 3 s gestellt (mit Wächter,
  ohne den zweiten Patch): Nach 7 s stand beim Client ein `BP_ReaperEnemy_C` mit Rolle 3 (Authority), `WasReaperSpawned` 1; der Host
  hatte keinen. `0x58C9E20` prüft die Autorität nicht. Nach 12 Minuten hätte der Client also einen zweiten, nur lokalen Sensenmann
  neben dem replizierten des Hosts; ohne Wächter stürzte er schon an diesem ab (`BeginPlay` ohne GameMode).
- **[Offen] Warum der Sensenmann im Live-Test schon 3,6 s nach der Ankunft kam.** Im Test stand der Spawner nach der Reise aus dem
  Labyrinth auf beiden Seiten auf 12 Minuten, in 36 s und in drei weiteren Karten kam kein Sensenmann von selbst. **[Vermutung]**
  Im Live-Lauf (Host-Level 49, siebte Karte) lief das Karten-Ereignis `OME_EarlyReaper` (`UMapEvent_EarlyReaper`,
  `MinutesUntilReaper`) oder ein Schwierigkeits-Modifikator. Daten des Hosts dazu gibt es nicht. Für den Fehler ist es gleich: Jede
  Karte, in der der Sensenmann erscheint, führte zum Absturz, spätestens nach 12 Minuten (so am 14.11.).
- **[Belegt, Test] Nachgestellt ohne Wächter.** Run über die Routenkarte, erste Karte Labyrinth (Testschalter), Tagesende, nächster
  Knoten `MGP_Forest_Campgrounds`, dann der Zeitgeber des Spawners beim Host auf 3 s (`!shop reaper`). Rund 30 s danach, als der
  Sensenmann beim Client ankam, stürzte der Client ab: `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x348`, Aufrufliste `15c0407
  469869d 5872172 25ddc9b 2d8cdbc 5803507 25e1b8d 2996997 …`, dieselben Rahmen wie im Live-Bericht.
- **[Belegt, Absturzbericht] Nebenbefund für `opt-host-absturz-trennung`: Auch der Absturz des Hosts danach kommt vom Sensenmann.**
  Im Nachstelllauf stürzte der Host nach dem Verlust des Clients ab, wie live: Lesen von `0x1B8`, Aufrufliste `589a8a3 55177d3
  315a9a6 2bfc5dd …`. `0x589A8A3` liegt in `0x589A650`, einer Zeitgeber-Funktion des `UReaperComponent`: Sie geht über `Players`
  (`+0x178`) und liest je Figur `+0x1B8` (`RootComponent`) ohne Nullprüfung. **[Vermutung]** Nach der Trennung steht dort die
  zerstörte Client-Figur als null, weil sie ohne Abmeldung verschwand. Der Live-Absturz des Hosts (4,9 s nach dem Entfernen des
  Clients, Sensenmann vorhanden) passt dazu, Host-Daten von damals fehlen. Hier nicht behoben, das gehört zur genannten Aufgabe.
- **Lokal zuerst:** Der Baustein bleibt beim Client ganz lokal (Ton nach Abstand, Farbwechsel, Tempo-Übergang). Geteilt wird
  nichts Neues, der Sensenmann repliziert wie jeder Gegner, der Host entscheidet weiter allein über Spawn, Bewegung und Schaden.
  Ersetzt wird kein Weg. Die beiden ausgelassenen Bindungen melden dem Baustein neue und entfernte Spielerfiguren; beim Host laufen
  sie unverändert. Beim Client liest `BeginPlay` die vorhandenen Figuren weiter selbst ein (`0x5B11480`).
- **Fix** (`src/Game/ClientPatches.cpp`, Patch „Sensenmann ohne GameMode“, Regel `EmitReaperGameModeGuard` in `PatchPolicy.h`, mit
  Test): Sprung bei `0x5872149` in einen Wächter. Er schreibt das Feld wie das Original und springt ohne GameMode hinter beide
  Bindungen (`0x587219B`), sonst zurück nach `0x5872150`. `EndPlay` (`0x5878ED0`) prüft das Feld selbst, die übrigen Funktionen des
  Bausteins lesen es nicht. Keine Nachricht, keine `ModVersion`-Erhöhung.
  Zweiter Patch „Sensenmann erzeugt nur der Host“ (Regel `ReaperMaySpawn`, mit Test): Hook auf `0x58C9E20`, beim Netz-Client kehrt
  er sofort zurück, Host und Einzelspieler laufen unverändert. Die Mod setzt damit 59 Patches. Folge beim Client: `OnReaperSpawned`
  des Spawners (Ansage, Ton, Tagesuhr, Ausweitung der Spawn-Biome) läuft dort nicht mehr lokal. **[Vermutung]** Dem Client fehlen
  Ansage und Uhr-Wechsel; nicht geprüft, siehe `opt-sensenmann-ansage-client`.
- **[Belegt, Test] Abnahme mit Wächter**, eine Sitzung, `Patches: 58 gesetzt` (Stand vor dem zweiten Patch), kein `[ERROR]` bei
  Host und Client:

  | Lauf | Reise | Sensenmann beim Client | Danach |
  |---|---|---|---|
  | 1 | Labyrinth → `MGP_Gated_Modern` | `ReaperComponent` an `BP_ReaperEnemy_C`, Rolle 1, `GameMode` leer | 25 s gelebt, Reise ins nächste Labyrinth, kein Absturz |
  | 2 | Labyrinth → `MGP_Forest_Roadstops` | ebenso | 25 s gelebt, Reise ins nächste Labyrinth, kein Absturz |
  | 3 | Labyrinth → `MGP_City_LittleItaly` | ebenso | 25 s gelebt, Reise ins nächste Labyrinth, kein Absturz |

  Die Weiterreise zerstört den Sensenmann beim Client, damit lief auch `EndPlay` dreimal. Im Lauf 3 fand das Testskript den Knoten
  erst im zweiten Anlauf; die Sitzung blieb so lange im Labyrinth.
- **[Belegt, Test] Endstand mit beiden Patches**, eigene Sitzung, `Patches: 59 gesetzt`, normale Karte (`MGP_City_LittleIndia`):
  Zeitgeber beim Client auf 3 s, Log „Sensenmann: Spawn beim Client unterdrückt, der Host entscheidet“, 12 s danach kein
  `ReaperComponent` beim Client. Danach Zeitgeber beim Host: Sensenmann beim Client mit Rolle 1, 25 s gelebt, Tagesende und Reise
  nach `MGP_Industrial`, kein Absturz, kein `[ERROR]`. Die Reise Labyrinth → normale Karte ist mit dem Endstand nicht erneut gefahren.
- **Testwege:** `DDCOOP_TEST_MAP_PROFILE_EVERY=2` (Event und normale Karte im Wechsel) und `!shop reaper`, siehe
  [Testen](../TESTING.md#gezielt-in-eine-karte). Die Konsolenbefehle `SpawnReaper` und `SetSpawnReaperAfterMinutes` wirkten im
  Shipping-Build nicht, weder über den Testkanal noch über den Spike.
- **Nicht geprüft:** zwei PCs über das Internet; der Sensenmann nach den natürlichen 12 Minuten; Ton und Farbwechsel beim Client
  nach Gehör und Bild; Kampf gegen den Sensenmann und sein Tod; Tod eines Spielers durch ihn; die Mod ohne Spike. Adressen stehen in
  [OFFSETS](../OFFSETS.md#sensenmann-karte-nach-labyrinth-absturz).

### Roboterarm beim Client (`client-roboterarm`)

Ausgewertet am 21.11.2026, Build `26786272`: Mod-Logs beider Seiten aus dem Live-Test, SDK, Speicher beider Instanzen (nur gelesen,
`tools/spike/hand_effects.py`) und ein Test auf einem PC (zwei Instanzen, Lobby, `MGP_Forest`, ohne Maus und Tastatur).

- **[Belegt] Was der Roboterarm nativ tut.** `ItemData_RobotArm` hat genau eine Wirkung: Typ `GameplayEffect`,
  `GE_IncreaseHands_C`, dazu die Standardwirkung `BP_Effect_RemoveIllegalWeapons_C`. Der Effekt hat einen Modifikator: `ExtraHands`
  (`UDDCharacterAttributeSet`), additiv, Größe 1,0 mal Kurve `CT_Occupy_Hands` (Zeile `Curve`, Stützpunkte 1 → 1 und 8 → 8). Die
  Stufe kommt aus `FD_RobotArm_Hands` (`URarityScalingFloatData`, 1,0, ohne Spielerstufe). Ein Arm gibt damit eine Hand, zwei Arme
  zwei, auch ein kaputter Arm (gemessen mit `!give ItemData_RobotArm broken`). Der Effekt hängt als Rucksackwirkung am
  `UCharacterEffectManager` der Figur (`EffectedBackpackSpecifications`), `ExtraHands` repliziert über das Attributset des
  PlayerState.
- **[Belegt] „Arme an der Figur“ ist die zusätzliche Waffe.** Der Arm selbst hängt der Figur nichts an: Der Komponentenbaum
  beider Figuren (19 Komponenten samt angehängter Actors) ist in beiden Prozessen mit und ohne Arm gleich
  (`hand_effects.py --figure`, leeres Inventar gegen Arm im Rucksack). Erst die Waffe, die man mit der zusätzlichen Hand ausrüstet,
  kommt dazu (Messer: Waffen-Actor an den Händen, bei beiden Figuren auf beiden Seiten). Ohne die Hand gibt es keine zweite Waffe
  und nichts zu sehen. Nicht verglichen: Material oder Sprite vorhandener Komponenten.
- **[Belegt] Host-Seite und Replikation sind in Ordnung.** Legt der Host den Arm für beide Figuren in den Rucksack (`!equip`,
  derselbe Ablauf wie beim Übernehmen eines Client-Edits), steht `ExtraHands` bei beiden PlayerStates in beiden Prozessen auf 1,
  `GE_IncreaseHands_C` ist aktiv, eine zweite Waffe (MP) hängt bei beiden Figuren auf beiden Seiten an den Händen. Nach einem
  Kartenwechsel (`travel`) unverändert. `ApplyAddToBackpackEffect` muss der Host nicht nachholen: `AddToBackpack` ruft es selbst.
- **[Belegt] Ursache: Dem Client fehlt die Hand während seiner eigenen Bearbeitung.** Der Client verwirft während einer lokalen
  Bearbeitung alle Wirkungs-RPCs und merkt `ApplyAddToBackpackEffect` nur vor; den Effekt legt erst der Host beim Übernehmen an.
  `ExtraHands` ändert sich beim Client also erst nach dem Bestätigen. Für belegte Hände gab es seit `waffe-client-auswahl` eine
  lokale Vorschau, für zusätzliche nicht. Im Live-Test begann die Lager-Bearbeitung um 00:20:20 („Bearbeitung beginnt“, „Hände
  belegt 2, Rucksack braucht 2“, „Lager: Zug im Rucksack beim Client“), der Spieler legte den Arm um 00:20:38 und erneut um
  00:21:02 ab und meldete das Problem in derselben Minute (01:21 Ortszeit), noch im selben Lager: keine Hand frei, das Panel lässt
  keine weitere Waffe zu. Der Lager-Weg läuft damit über dieselbe Bearbeitung (`BeginClient`) wie die Airdrop-Auswahl.
  Beide Airdrop-Wahlen davor hatten den Arm nur ins Lager gelegt. Der Host übernahm den Lager-Edit um 00:24:50, sieben Sekunden vor
  der Reise ins Labyrinth; dort gibt es kein Panel, die Hand blieb ungenutzt, danach kam der Absturz.
- **[Belegt] Was „freie Hände“ liest (Disassembly).** `InventoryEffectHelperLibrary.GetFreeHands` (Implementierung `0x5968520`)
  holt das Attributset der Figur und rechnet `ExtraHands` (aktueller Wert) + Konstante − `OccupiedHands` (aktueller Wert). Genau
  diese beiden Werte schreibt die Vorschau. Ob die Hände-Prüfung des Panels diese Funktion ruft, ist nicht belegt: Ihr einziger
  direkter nativer Aufrufer liegt bei `0x5A40C2E` im Bereich der Inventar-Oberfläche, Aufrufe aus Blueprints sind so nicht zu sehen.
- **[Belegt] Vorher, gemessen mit `DDCOOP_HANDS_PREVIEW_NATIVE=1`** (Verhalten vor der Korrektur). Client in offener Airdrop-Auswahl,
  Pistole ausgerüstet, zwei Hände, eine frei:

  | Schritt beim Client | `GetFreeHands` | `ExtraHands` Client | `ExtraHands` Host |
  |---|---|---|---|
  | Auswahl offen | 1 | 0 | 0 |
  | Arm abgelegt | 1 | 0 | 0 |
  | Messer abgelegt (Aufruf des Panels ohne dessen Prüfung) | 0 | 0 | 0 |
  | bestätigt, Host hat übernommen | 1 | 1 | 1 |

- **[Belegt] Nachher, dieselbe Abfolge mit der Korrektur:**

  | Schritt beim Client | `GetFreeHands` | `ExtraHands` Client | `ExtraHands` Host |
  |---|---|---|---|
  | Auswahl offen | 1 | 0 | 0 |
  | Arm abgelegt | 2 | 1 | 0 |
  | Messer abgelegt | 1 | 1 | 0 |
  | beides wieder herausgenommen | 1 | 0 | 0 |
  | beides erneut abgelegt | 1 | 1 | 0 |
  | bestätigt, Host hat übernommen | 1 | 1 | 1 |
  | zweite Auswahl, Messer und Arm herausgenommen | 1 | 0 | 1 |
  | bestätigt | 1 | 0 | 0 |

  Nach jedem Bestätigen `inventory.py` gleich, beim Host für die Client-Figur `Data_Knife` und `Data_Pistol` ausgerüstet, keine
  Geisterwaffe. Im Fensterbild des Clients ist der Hände-Balken nach dem Ablegen des Arms länger als bei offener Auswahl davor
  (ein Bildpaar aus einer dritten Auswahl, 800 × 450).
- **Korrektur (nur Client, kein Wire-Format, `ModVersion` bleibt).** Die Hände-Vorschau in `InventoryEdit.cpp` rechnet jetzt auch
  `ExtraHands` vor: Ausgangswert des Hosts plus (Hände, die die Rucksackitems geben, jetzt minus beim Beginn der Bearbeitung). Die
  Hände eines Items liest der Client aus dessen Daten und rechnet mit den Funktionen des Spiels
  (`UFloatData.GetContextualValueForRarity` für die Stufe, `UDataTableFunctionLibrary.EvaluateCurveTableRow` für die Kurve); die
  Regeln stehen testbar in `HandPreview.h`. Was sich so nicht sicher ausrechnen lässt (berechnete Größen, Stufe von der
  Spielerstufe abhängig), bekommt keine Vorschau. Die Länge des Balkens setzt `HandBarDisplay.UpdateMaxHandsBar` mit
  `GetFreeHands` + belegt. Eine Autorität: Der Host legt den Effekt an, nach dem Übernehmen gilt sein replizierter Wert, bei
  Ablehnung oder Abbruch stellt der Client den Ausgangswert wieder her. Keine neue Nachricht.
- **Testweg ohne Maus und Tastatur.** `DD_OpenAirdrop 1` (Host, nach `!cheats`) öffnet die Auswahl für den Client. Neue
  Spike-Befehle in der Instanz des Clients: `!shop place <ItemData>` und `!shop take <ItemData>` rufen die Inventar-Aufrufe des
  Panels (`SetZeroPivotTile`, `AddToBackpack`, `OccupyBackpackSlots` bzw. `UnoccupyBackpackSlots`, `RemoveFromBackpack`), `!shop
  choose <n>` nimmt eine Belohnung an, `!shop hands` liest `GetFreeHands`, `ExtraHands` und `OccupiedHands` der eigenen Figur.
  Danach `!shop confirm 0` bei Client und Host.
- **Weitere Items mit Wirkung auf Hände** (alle geladenen Item-Daten, `hand_effects.py --items`): 31 Waffen mit
  `BP_Effect_Occupy_Hands_Reducable_C` (belegte Hände, Vorschau seit `waffe-client-auswahl`), `ItemData_Dumbell` und
  `ItemData_HandOfBlood` mit `BP_Effect_ReduceWeaponRequiredHands_C`, `ItemData_PlasmaHand` mit
  `BP_Effect_BuffOtherItems_IgnoreHandRequirements_C`. In dieser Liste ändert nur der Roboterarm `ExtraHands`; sie umfasst nur
  Item-Daten, die in der Mission geladen waren, und nur Wirkungen, deren Klassenname „Hand“ enthält. Die Vorschau selbst sucht
  nicht nach Namen, sondern nach Modifikatoren auf das Attribut. **[Vermutung]** Hantel, Hand des
  Blutes und Plasmahand sind in der offenen Bearbeitung genauso betroffen, falls ihre Wirkung erst mit `ApplyEffect` beim Host
  entsteht: Die Vorschau fragt zwar `GetHandsRequiredForItem` lokal, die Wirkungen legt beim Client aber niemand an. Der Versuch
  mit der Hantel scheiterte am Platz im Rucksack (`!shop place` legt nur auf freie Felder, die Hantel passte nicht), eigene
  Aufgabe `opt-haende-vorschau-items`.
- **Nicht geprüft, darum Bestätigungstest ausstehend:** das Ziehen mit der Maus im Panel des Clients und dessen eigene
  Hände-Prüfung (Annahme: Sie liest dieselben Werte wie `GetFreeHands`). Außerdem nicht geprüft: der Lager-Weg am Rundenende im
  Spiel (nur aus Log und Code), Ablehnung eines Edits (Rücknahme der
  Vorschau nur über das Herausnehmen belegt), höhere Seltenheiten des Arms, zwei PCs.

### Host-Absturz nach hartem Wegfall des Clients (`opt-host-absturz-trennung`)

Stand 21.11.2026, Build `26786272`: Host-Log des Live-Tests, Disassembly der Exe, Test auf einem PC (zwei Instanzen, Lobby, mit
Spike, ohne echte Eingaben, Client-Prozess der eigenen Sitzung mit `Test-ClientKill.ps1` hart beendet oder selbst abgestürzt).

- **[Belegt, Absturzbericht] Der Host stürzt im Zeitgeber des Sensenmanns ab.** Kontrolllauf ohne Fix (V6 unten):
  `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0x1B8`, Aufrufliste `589a8a3 55177d3 315a9a6 2bfc5dd 2a4a49c 4685c64 …`. Dieselbe
  Liste hatte `karte-nach-labyrinth-absturz` als Nebenbefund notiert.
- **[Belegt, Disassembly] Ursache.** `0x589A650` ist eine Zeitgeber-Funktion des `UReaperComponent` (Baustein am Sensenmann
  `BP_ReaperEnemy_C`). Sie läuft über `Players` (`+0x178`, `TArray<ADDCharacter*>`, Anzahl `+0x180`) und sucht den kleinsten Abstand
  zum Sensenmann: `mov rax,[rcx]` bei `0x589A8A0`, dann `mov rdx,[rax+1B8h]` (`RootComponent`) ohne Prüfung von `rax`. Zwei weitere
  Schleifen über dieselbe Liste prüfen den Eintrag ebenfalls nicht (`0x5885E50`, `0x58860A6`), zwei prüfen ihn (`0x5878FF0`,
  `0x5885980`). Die Liste pflegt die Funktion `0x58858F0` (**[Vermutung]** der native Teil von
  `UReaperComponent.OnPlayerDespawned`, die UFunction gibt es): Sie nimmt die Figur des übergebenen Controllers
  (`Controller+0x2E8`) heraus und kehrt ohne Figur sofort zurück.
- **[Belegt, Messung] Bei einer Trennung ohne Abmeldung bleibt die Figur in der Liste.** Mit Fix meldet der Host in jedem Lauf genau
  einen abgebauten Eintrag, laut Log 9 bis 10 ms nach „Welt: … 1 Spieler“. **[Vermutung]** Das Spiel meldet den Wegfall
  nicht oder erst, wenn der Controller keine Figur mehr hat; welcher der beiden Fälle gilt, wurde nicht gemessen. **[Vermutung]** Die
  nächste Garbage Collection setzt den Eintrag der zerstörten Figur auf null, der nächste Zeitgeber-Lauf liest dann am Nullzeiger;
  gemessen ist nur das Lesen von `0x1B8` an dieser Stelle. Das würde den wechselnden Abstand erklären: live 4,9 s nach dem Entfernen,
  im Kontrolllauf 50,5 s (61,4 s nach dem Kill).
- **[Belegt] Ohne Sensenmann kein Absturz.** Fünf Läufe ohne Sensenmann, Host jeweils 50 bis 60 s nach dem Entfernen des Clients
  beobachtet, kein Absturz, kein `[ERROR]` (V1 bis V5). Der Live-Lauf hatte einen Sensenmann: Der Client stürzte dort an dessen
  `BeginPlay` ab (`karte-nach-labyrinth-absturz`), also stand er beim Host. **[Vermutung]** Der Live-Absturz des Hosts hatte dieselbe
  Ursache: Ablauf und Lage passen, eine Aufrufliste des Hosts von damals gibt es nicht.

  | Lauf | Lage beim Kill | Timeout des Hosts | Host danach |
  |---|---|---|---|
  | V1 | Routen-Mission Tag 1, Gegner aktiv | 10,7 s, Grund 5003 | läuft, 60 s beobachtet |
  | V2 | zwei Airdrops am Boden, Host öffnet 2,5 s nach dem Entfernen die Auswahl | 10,7 s | läuft, Auswahl offen |
  | V3 | Airdrop entsteht 6 s nach dem Kill und landet nach dem Timeout, Host öffnet die Auswahl 5 s danach (Ablauf wie im Live-Log) | 10,7 s | läuft |
  | V4 | Kill 3,5 s nach der Ankunft in der Mission, sonst wie V3 | 10,9 s | läuft |
  | V5 | beide Figuren mit Items des Live-Laufs (Ratte, Schlange, Flummi, Roboterarm, Granate, Feuerschuhe, Jo-Jo, Feuerwerk, Ballonpumpe, MP, Dart, Magnet), 30 s Kampf, sonst wie V3 | 10,9 s | läuft, 60 s beobachtet |
  | V6, ohne Fix | Sensenmann 12 s vorher ausgelöst (`!shop reaper 3`), Client per Skript beendet | 10,7 s | **Absturz** 61,4 s nach dem Kill, Lesen von `0x1B8` |

  Lokal endet die Verbindung mit Grund 5003 (`Connection dropped`), live über das Relay mit 4001; für den Ablauf im Spiel ist das
  gleich, beide Male meldet der Host „Verbindung zum Mitspieler verloren“ und die Welt hat danach einen Spieler.
- **Lokal zuerst:** Nichts wird geteilt, keine Nachricht, keine `ModVersion`-Erhöhung. Der Sensenmann bleibt Sache des Hosts, die
  Mod pflegt nur dessen eigene Liste nach, wo das Spiel den Wegfall nicht verarbeitet. Kein bestehender Weg wird ersetzt.
- **Fix** (`src/Game/RemoteP2Patches.cpp`, `TickReaperPlayers`; Regeln `RemoveDeadPlayers` und `PlausibleReaperPlayers` in
  `RemoteP2Policy.h`, mit Test): Der Host merkt sich die Figur des Remote-Spielers mit Platz und Serial im Objekt-Array. Ist sie
  abgebaut (Trennung, Timeout, Absturz, auch Tod), geht er im selben Tick einmal über das Objekt-Array und nimmt aus `Players` jedes
  `UReaperComponent` alle Einträge, die null oder abgebaut sind, also vor der nächsten Garbage Collection. Logzeile „Sensenmann: Remote-Figur abgebaut, n Einträge … genommen“. Kein Code-Patch, die Zahl der gesetzten Patches bleibt.
- **Grenze.** Läuft die Garbage Collection in genau dem Frame, in dem die Figur zerstört wird, und der Zeitgeber vor dem nächsten
  Tick der Mod, greift der Fix zu spät. **[Vermutung]** Das Fenster ist ein Frame; in den Läufen trat es nicht auf. Eine Nullprüfung
  an den drei Schleifen wäre der zweite Schutz und ist nicht umgesetzt.
- **[Belegt, Test] Abnahme mit Fix**, je Lauf Sensenmann beim Host vorhanden, Host mindestens 130 s nach dem Entfernen beobachtet
  (der Kontrolllauf stürzte nach 50,5 s ab), kein `[ERROR]`. In F1, F2 und F4 stürzte der Client selbst am Sensenmann ab, bevor das
  Skript ihn beenden konnte; für den Host ist beides ein Prozessende ohne Abmeldung:

  | Lauf | Wegfall des Clients | Einträge entfernt | Host danach |
  |---|---|---|---|
  | F1 | Client stürzt selbst am Sensenmann ab (`0x348`, wie live), Zeit bis zum Timeout nicht gemessen | 1 | läuft, 150 s beobachtet |
  | F2 | Client tritt der laufenden Mission wieder bei und stürzt gleich beim Beitritt wieder am Sensenmann ab; der Host hatte ihn 11 s als zweiten Spieler | 1 | läuft, 140 s beobachtet |
  | F3 | Client 6 s nach dem Auslösen des Sensenmanns per Skript hart beendet, Timeout nach 10,5 s | 1 | läuft, 130 s beobachtet |
  | F4 | neue Sitzung, Client stürzt nach weniger als 6 s selbst am Sensenmann ab | 1 | läuft, 144 s nach dem Entfernen |
  | F5 | Gegenprobe zur Reihenfolge: Client ohne Sensenmann per Skript hart beendet (Timeout 10,5 s), Sensenmann erst 3 s nach dem Entfernen ausgelöst | 0 (noch kein Sensenmann) | läuft, 170 s beobachtet, Sensenmann steht beim Host |

- **Offen.** Bestätigung auf zwei PCs über das Internet (Grund 4001). Der Absturz des Clients am Sensenmann selbst gehört zu
  `karte-nach-labyrinth-absturz`; solange dessen Wächter fehlt, verliert der Host den Client weiter, läuft aber selbst weiter.
  Testweg: `!shop reaper 3` beim Host, dann `Test-ClientKill.ps1`, siehe [Spielzeit sparen](../TESTING.md#spielzeit-sparen).

### Run-Stand des Clients nach dem Run-Ende (`opt-metabase-inventar`)

Ausgewertet am 14.11.2026, Build `26495302`: Disassembly der Exe, Mod-Logs beider Live-Tage (13.11. abends Host, 14.11. Client, beide
von diesem PC), Kopien der Mod-Spielstände dieses PCs (nur gelesen) und ein Test auf einem PC (zwei Instanzen, Lobby, ohne Maus und
Tastatur über Spike- und Mod-Befehle).

**Meldung:** Nach dem Sieg am 13.11. und der Niederlage am 14.11. hatten beide Spieler ihre Run-Items in der MetaBase. Der nächste Run
am 14.11. begann beim Host mit Level 35, das Spiel skalierte die Gegner danach.

- **[Belegt, Log] Level 35 stand schon in der MetaBase.** Der Client meldete beim Beitritt in die MetaBase 14.11. 12:00:24 (Logzeit)
  „XP-Anzeige: Host-Level 35“, also vor dem Run-Start, und in der ersten Mission weiter 35. Host war an diesem Tag der andere PC, also
  der Spieler, der am 13.11. abends Client war. Nach der Niederlage dieses Runs begann der nächste (12:27) beim selben Host mit Level 1.
- **[Belegt, Disassembly] Wo das Spiel den Run zurücksetzt.** `TriggerStartRun` (`0x5908150`) ruft zuerst `PrepareForNewRun`
  (`0x58FB3E0`). Das leert die Reisezustände der GameState-Komponenten (`PendingGameStateComponentTravelStates`, darüber reist das
  gemeinsame Level von `LevelSystemComponent` am `DDMissionGameState` von Karte zu Karte), Run-Info und Seed, aber **nicht** den
  Run-Container. Den leert nur `URunPersistencyManager::OnRoundChanged` (`0x5936BE0`) bei `Win` oder `Lose`: Container zurücksetzen,
  speichern. Bei `NewDay` schreibt es den Stand mit `RunDataState = EndOfDay`. Ausgelöst wird es über
  `DDMissionGameInstance.TriggerEndRound`. Inventar (`UInventoryComponent` am `BP_DDPlayerState`) und Level sind `IRunPersistable` und
  werden beim Anmelden aus diesem Container geladen.
- **[Belegt, Spielstand] Host nativ richtig, Client nicht.** Die Sicherung dieses PCs vom Sieg als Host (13.11. 22:22:07) enthält einen
  leeren Run (`"Components": {}`): Beim Host lief der native Win-Pfad. Der aktuelle Stand desselben PCs nach den Client-Runs vom 14.11.
  steht dagegen auf `EndOfDay` (12:32:03) mit `LevelSystem_Player0` Level 14 und Inventar: Der Client schreibt bei jedem Tagesende
  seinen eigenen Run-Stand (das tut er seit `rundenende-client`, nur im Mod-Ordner), bekommt das Run-Ende aber nie nativ. Die Niederlage
  sperrt `RunLossAllowed` beim Client ganz, weil `TriggerEndRound(Lose)` dort den Meta-Stand änderte; der Sieg läuft bei ihm nur als
  nachgezogenes Tagesende.
- **Folge:** Wer im Coop Client war, hat danach einen offenen Run im eigenen Spielstand. Hostet er später oder spielt er allein mit der
  Mod, lädt sein Spiel daraus das Level des alten Runs, im Fall vom 14.11. Level 35. **[Belegt, Test]** Host-Testordner mit offenem
  Stand (`EndOfDay`, Level 3, je 3 Pistolen), Spiel neu gestartet: Schon in der frischen MetaBase „Host-Level 3“, nach direkter Reise
  in eine Mission weiter Level 3; das Inventar begann dort mit der Startausrüstung (je 1 Pistole). Der Spielstand des anderen PCs
  vom 14.11. selbst ist nicht gelesen.
- **Lokal zuerst:** Lokal bleibt alles bis auf den Ausgang. Geteilt wird nichts Neues: Der Client kennt Sieg und Niederlage schon aus
  dem Byte in `0x401` (`run-ende`). Der Host entscheidet weiter allein, keine zweite Autorität. Wiederverwendet wird der native Teil
  des Run-Endes, der nur den Run-Container betrifft.
- **Fix:** Meldet der Host `Lost` oder `Won`, merkt sich der Client das Ende und ruft einmal `RunPersistencyManager.OnRoundChanged`
  mit `Lose` bzw. `Win` über ProcessEvent (`ClearClientRunSave`), nicht `TriggerEndRound`. Frühestens im Sekundentakt nach dem eigenen
  nachgezogenen Tagesende (dessen `EndOfDay` sonst den geleerten Stand überschreiben würde) oder sobald der Client die Welt des Endes
  verlassen hat, auch getrennt (`ClientClearsRunSave`, Unit-Test). Log „Run-Ende: eigener Run-Stand des Clients geleert“. Kein neuer
  Nachrichtentyp, Mod-Version bleibt 13.
  **Ersetzt am 18.11.2026** durch `client-runstand-abbruch`: Der Client schreibt keinen eigenen Run-Stand mehr, `ClearClientRunSave`
  und diese Logzeile gibt es nicht mehr, siehe [Run-Stand beim Verlassen](#run-stand-des-clients-beim-verlassen-client-runstand-abbruch).
- **[Belegt, Test mit dem Fix]** `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode -Brief`, `DDCOOP_TEST_MAP_PROFILE` auf
  `MGP_Forest`, Mission per `travel`, Rundenende per `!finish`, Niederlage per `!god off`, `!cheats`, `DD_DamagePlayerAtIndex`, Sieg per
  `DD_SetCurrentDay 8` und `!finish`. Run-Stand beider Testordner nach jedem Schritt aus `SaveSlot_DDR_0.sav` gelesen:

  | Schritt | Host | Client |
  |---|---|---|
  | Start (Client-Stand aus dem abgebrochenen ersten Lauf) | leer | `EndOfDay`, offen |
  | Rundenende Tag 1 | `EndOfDay` | `EndOfDay` |
  | Niederlage | leer (`Uninitialized`), nativ | leer, 1 s nach dem Host, Log „geleert (Niederlage)“ |
  | Rückkehr in die MetaBase, neue Mission, Rundenende | `EndOfDay` | `EndOfDay` |
  | Sieg | leer, nativ | leer, Log „geleert (Sieg)“ |

  Dritter Lauf mit echtem Stand: `!give ItemData_Pistol` zweimal (je Spieler 3 Pistolen), Wellen per `!wave` bis Host-Level 3,
  Rundenende, Niederlage. Beide Run-Container danach leer, Client per Fix. **[Belegt] Zweiter Träger:** In der MetaBase nach der
  Niederlage hatten beide Seiten weiter je 3 Pistolen (`inventory.py`), Host-Level 3 (XP-Anzeige des Clients); nach direkter Reise in
  eine Mission (`travel`, ohne `TriggerStartRun`) ebenso. Die umgeleitete Reise (`servertravel`) behält PlayerStates samt Inventar und
  die Reisezustände des Levels. Das deckt sich mit dem 13.11.: Der Host-Container war leer, die Items standen trotzdem in der MetaBase.
  Ob der echte Run-Start (Ring, Routenkarte, `TriggerStartRun` mit `PrepareForNewRun`) Inventar und Level zurücksetzt und ob das Spiel
  ohne Umleitung schon beim Betreten der MetaBase leert, ist offen; beides braucht Maus und Tastatur und wartet auf die Freigabe des
  Nutzers. `PrepareForNewRun` leert laut Disassembly die Reisezustände (Level), ein Leeren des PlayerState-Inventars ist dort nicht
  zu sehen.

  Der Meta-Stand des Clients blieb gleich: `Management_SaveSlot_0.sav` unterscheidet sich nur in `CreatedTime`, im Slot ändern sich
  außerhalb des Run-Containers nur Größenangaben und der Speicher-Zeitstempel. Kein Absturz im zweiten Lauf.
- **Fehlversuch im Test:** Nach `!finish` per `servertravel` aus dem offenen Lager weitergereist; dabei läuft das Abräumen der
  Zeitanfragen aus `TravelPatches` nicht, die Welt blieb angehalten (Pauser gesetzt), die Niederlage löste erst nach `pause` aus. Die
  zufällig gewählte zweite Karte war `MGP_HQ8_Boss`, der Client stürzte beim Anlegen der Boss-Leiste ab, Stack gleich
  `boss-karte-absturz` (Lesen `0xD8`, `+163b33f`, `+58de4b1`, …). Darum der zweite Lauf mit `DDCOOP_TEST_MAP_PROFILE` auf `MGP_Forest`.
- **Nicht geprüft / Grenzen:** Ein Solo-Run ganz ohne Mod (Run-Start über Ring und Routenkarte braucht Maus und Tastatur); die native
  Rücksetzung ist aus der Disassembly und dem Host-Stand belegt, der Host-Pfad ist ungepatcht. Run-Start zu zweit nach dem Fix und
  Rollentausch (Client hostet danach) nicht gespielt; das ist die offene Live-Bestätigung. Die Items und das Level in der MetaBase nach dem
  Run-Ende sind nicht gegen solo geprüft (zweiter Träger oben). Verlässt der Client einen Run vor dessen Ende (Pausemenü, Absturz, Host beendet),
  bleibt sein Stand weiter offen; das ist der native Ablauf eines abgebrochenen Runs, für den Coop-Client aber ebenso falsch. Wer schon
  einen offenen Stand hat, behält ihn bis zum nächsten Run-Ende. Der echte Mod-Spielstand dieses PCs steht so (`EndOfDay`, Level 14,
  Client-Run vom 14.11. über das Pausemenü verlassen); er wurde nicht verändert. Neue Aufgabe `client-runstand-abbruch`.

### Run-Stand des Clients beim Verlassen (`client-runstand-abbruch`)

Stand 18.11.2026: ein PC, zwei Instanzen über die Lobby, Builds `26495302` und `26669225` (dort mit `-PartialPatches`, 18 von 18 Listen,
nichts ausgelassen), `DDCOOP_TEST_MAP_PROFILE` auf `MGP_Forest`, ohne echte Eingaben. Behoben, alle Fälle auf beiden Builds gemessen.

**Entscheidung:** Der Client leert seinen Run-Stand nicht beim Verlassen, er schreibt ihn gar nicht erst. Der Run-Stand gehört dem, der
den Run hostet. Damit gibt es keinen Zeitpunkt, den ein Absturz verpassen kann, und ein eigener offener Run des Clients bleibt erhalten.

- **[Belegt, Disassembly] Zwei Stellen schreiben den Run-Stand.** `URunPersistencyManager::OnRoundChanged` (`0x5936BE0`) hat nur einen
  Aufrufer, seinen Exec-Thunk, wird also über den Delegate des Rundenwechsels gerufen: `NewDay` legt den Container neu an, setzt
  `EndOfDay`, serialisiert alle Persistables und speichert; `Win` und `Lose` leeren und speichern. `ResavePersistable` (`0x593EBA0`,
  fünf native Aufrufer und der Thunk) schreibt eine einzelne Komponente in den Container und speichert, aber nur, wenn `RunDataState`
  (`+0x88`) nicht `Uninitialized` ist, also nur in einen offenen Run. `BeginOfDay` schrieb in allen Läufen nur der Host beim Run-Start.
- **[Belegt, Vergleichslauf mit `DDCOOP_RUN_SAVE_NATIVE=1`, Build `26495302`] Ursache.** Echter Run-Start beim Host über Ring und
  Routenknoten, Tagesende per `!finish`: Der Client schrieb `EndOfDay` mit 17 Komponenten in den eigenen Stand (Inventar des Runs,
  Level-Komponente mit Erfahrung 40). Host-Prozess beendet, Client nach 30 s im Hauptmenü, Stand weiter `EndOfDay`. Derselbe Prozess
  hostete danach (Lobby erstellt, MetaBase, Ring, Routenknoten): Der neue Run begann mit `BeginOfDay`, Level 1 und **Erfahrung 40**
  statt 0, das Inventar mit der Startausrüstung. Der echte Run-Start setzt das Level eines offenen Stands also nicht zurück; das
  deckt sich mit Level 35 am 14.11. Die lokale Level-Komponente des Clients folgt Cheat-XP nicht (`DD_CheatAddExperience` beim Host
  hob nur dessen Level, beim Client gerufen ebenfalls nur das des Hosts), darum hier Erfahrung statt Level als Merkmal.
- **[Belegt] Der eigene Stand spielt beim Wiederbeitritt keine Rolle.** Am 17.11. hatte der Client vor dem Verbindungsverlust fünf
  eigene `EndOfDay`-Stände geschrieben und begann nach dem Wiederbeitritt trotzdem mit Startinventar. Nachgemessen auf beiden Builds:
  Client-Prozess beendet, Testordner geleert, `Restart-Instance.ps1`: Der Client hat danach 1 Item, vorher 3. Das Inventar kommt vom
  frischen PlayerState des Hosts. Der Host-Stand enthält das Inventar beider Spieler (`Inventory_Player0`, `Inventory_Player1`); das
  wäre die Quelle für eine Wiederherstellung und bleibt Sache von `reconnect`. Der Fix ändert am Wiederbeitritt nichts.
- **Lokal zuerst:** Lokal bleibt alles, geteilt wird nichts Neues, keine Nachricht, Mod-Version bleibt 14. Der Host entscheidet und
  speichert den Run nativ wie bisher. Ersetzt wird `ClearClientRunSave` aus `opt-metabase-inventar` (Leeren nach Sieg oder Niederlage
  des Hosts): Es griff nur beim gemeldeten Run-Ende und leerte auch einen eigenen offenen Run des Clients.
- **Fix** (`src/Game/ClientPatches.cpp`, Patch „Run-Stand gehört dem Host“, Richtlinie `RunSaveChangeAllowed`): Hooks auf
  `OnRoundChanged` und `ResavePersistable`. Bei einem Netz-Client laufen beide nicht, bei Host und Solo unverändert. Log beim Client
  „Run-Stand: Client lässt seinen eigenen Run-Stand unberührt“ und „… schreibt keine einzelne Komponente …“. Rundenübersicht, Lager,
  Reise und Ergebnisbildschirm des Clients hängen nicht am eigenen Stand und laufen wie zuvor. `DDCOOP_RUN_SAVE_NATIVE=1` stellt zum
  Vergleich das Verhalten des Spiels her.
- **Fehlversuch:** Zuerst nur `OnRoundChanged` gesperrt (über ProcessEvent). Ein Client mit eigenem offenem Run bekam am Tagesende
  trotzdem `GameStats_Player0` des Host-Runs in seinen Stand, Zustand und Zeitstempel blieben. Das war `ResavePersistable`. Ein leerer
  Stand blieb schon damit leer.
- **[Belegt] Messung mit dem Fix,** Run-Abschnitt aus `SaveSlot_DDR_0.sav` des Client-Testordners nach jedem Schritt mit
  `tools/spike/run_save.py` gelesen (Zustand, Komponenten, SHA-256 über den Abschnitt). Auf beiden Builds gleich:

  | Fall | Stand des Clients danach |
  |---|---|
  | Tagesende, Reise, zweites Tagesende, Client ohne eigenen Run | leer, unverändert |
  | Dasselbe, Client bringt einen eigenen offenen Run mit (`BeginOfDay`) | bitgleich, Inventare beider Seiten `equal` |
  | Verlassen über das Pausemenü (Knopf-Ereignis `BackToMenuButton`, dann `ContinueReturnToMainMenu`), Stand leer oder eigener offener Run | unverändert bzw. bitgleich, Client im Hauptmenü |
  | Absturz (Client-Prozess hart beendet) nach einem Tagesende, eigener offener Run | bitgleich |
  | Host beendet (Host-Prozess beendet) nach einem Tagesende, Stand leer oder eigener offener Run | unverändert bzw. bitgleich, Client nach 30 s im Hauptmenü |
  | Früherer Client hostet im selben Prozess, echter Run-Start (Ring, Routenknoten) | `BeginOfDay`, Level 1, Erfahrung 0, 1 Item |
  | Niederlage des Hosts | Host nativ leer, Client unverändert |

  Der gehostete Run ist wie der Vergleichslauf gemessen: derselbe Client-Prozess vom Beitritt in der MetaBase an, zwölf `!wave` in
  der Mission (Host-Fortschritt 0,4 wie im Vergleichslauf, dort stand danach Erfahrung 40 im Client-Stand), Tagesende, Host-Prozess
  beendet, dann hosten. Ein erster Durchgang ohne Wellen und mit neu gestartetem Client hätte auch ohne Fix Erfahrung 0 gezeigt und
  zählt darum nicht. Die lokale Erfahrung des Clients ließ sich vor dem Host-Ende nicht direkt lesen (`day` nennt sie nicht), sie
  ist aus dem gleichen Ablauf abgeleitet.

  Nur auf `26669225` gemessen, mit normal verbundenem Client, der einen eigenen offenen Run hat: Sieg (`DD_SetCurrentDay 8`,
  `!finish`) und Niederlage: Host nativ leer, Client zeigt den Ergebnisbildschirm (Sieg bzw. Niederlage), sein eigener Run bleibt
  bitgleich. Auf `26495302` lief die Niederlage mit einem mitten in der Mission wieder beigetretenen Client: Der hatte nach 60 s keine
  Kartenwerte des Hosts und zog das Ende deshalb nicht nach (Grenze von `reconnect`, nicht dieses Fixes). Kein Absturzbericht.
- **Offline geprüft:** Beide Adressen auf `26669225` eindeutig (`rva_map.py`), Signaturen in beiden Exes genau einmal
  (`patch_signatures.py check`), Byte-Prüfungen mit `expect_check.py` für beide Builds. Unit-Tests: Richtlinie, Adresstabelle,
  `tests/test_run_save.py`.
- **Beobachtung nebenbei, nicht Teil der Aufgabe (`opt-metabase-inventar`, zweiter Träger):** Nach Sieg oder Niederlage per
  `servertravel` zurück in die MetaBase und echter Run-Start über Ring und Routenknoten: Der Host begann den neuen Run mit Level 3
  bzw. 4 und je 3 Items, obwohl sein Run-Container leer war. `TriggerStartRun` setzte das nach der umgeleiteten Rückkehr also nicht
  zurück. Die Rückkehr war eine Testabkürzung, der Knopf des Ergebnisbildschirms ist nicht geprüft; darum nur Hinweis.
- **Nicht geprüft / Grenzen:** Zwei PCs mit Rollentausch. Start des früheren Clients nach einem Neustart des Spiels (der Stand auf
  der Platte ist als unverändert belegt, der gehostete Run lief im selben Prozess). Fortsetzen eines eigenen offenen Runs nach einem
  Coop-Run als Client (der Stand ist bitgleich, das Fortsetzen selbst nicht gespielt). Stände, die ältere Mod-Versionen als Client
  geschrieben haben, bleiben, bis ihr Besitzer den Run als Host beendet. **[Vermutung]** Sie lassen sich von einem eigenen Run nicht
  sicher unterscheiden: Vom Client geschriebene Stände hatten 17 Komponenten, vom Host geschriebene 14 bis 21. Der echte Mod-Stand dieses PCs ist seit dem Sieg vom 17.11. leer (nur gelesen). Inventar und Level nach
  einem Wiederbeitritt stellt weiter niemand her (`reconnect`).

### Rucksack-Überlappung beim Client (`opt-rucksack-ueberlappung`)

Ausgewertet am 13.11.2026: Mod-Logs beider Seiten aus `livetest-1311` und ein Test auf einem PC (Build `26495302`, Mod-Version 12,
`Start-Session.ps1 -Build -Mod -Godmode -Tunnel Lobby`, Tag 1, `!give` für je zwei Revolver und Magazine, Pumpe, Gewehr, `!finish`, Lager
des Clients per Skript-Eingabe bedient, Vergleich mit `tools/spike/inventory.py`).

- **[Belegt] Die 17 Meldungen „ABWEICHUNG Inventar“ aus `livetest-1311` zeigen die Überlappung nicht.** 13 fallen in eine offene lokale
  Bearbeitung des Clients (Airdrop-Auswahl oder Lager): Der Client ist lokal voraus, der Host kennt den Stand erst mit dem Edit. Nach
  jedem übernommenen Edit meldete der Melder wieder „OK“. Die übrigen 4 (11:02:36 bis 11:03:59) folgen einem Edit, der ein vorhandenes
  Item aus dem Rucksack nahm: Beim Client blieb der Pivot auf dem letzten Wert des Ziehens, beim Host auf dem alten, und das Messfeld
  rechnet den Pivot auch außerhalb des Rucksacks mit. Das ist die Klasse aus `opt-desync-pivot`; sie endete mit dem Lager-Edit, der das
  Item wieder ablegte. Der Satz unter `livetest-1311` („nicht nur der Fehlalarm“) ist damit überholt.
- **[Belegt] Fehler: native Züge im Lager vor der lokalen Bearbeitung kommen beim Host unvollständig an.** Bisher begann die lokale Bearbeitung im Lager erst mit der
  ersten Aufwertung, dem ersten Verkauf oder der ersten Reparatur; Ablegen und Drehen davor liefen als native Server-RPCs. Gemessen
  nach drei solchen Zügen (Revolver, Magazin gedreht, Pumpe gedreht): Beim Host sind die Felder belegt und `IsInBackpack` gesetzt,
  `ZeroPivotTile` und `Turns` aber `(0, 0)` und 0. Beim Client stehen Pivot und Drehung lokal richtig (`(2, 2)` mit Drehung 1,
  `(1, 1)` mit Drehung 1, `(-1, 2)`), `IsInBackpack` und die Feldbelegung fehlen, weil im Lager nichts zurückrepliziert (bekannte
  Grenze aus `rundenende-client`). Der Melder meldet ab dem ersten Zug „ABWEICHUNG Inventar“, der Zähler „Lager 6/4“ des Clients
  bleibt stehen, „Bestätigen“ bleibt gesperrt.
- **[Belegt] Sichtbare Folge im selben Lager:** Mit dem ersten Verkauf beginnt die lokale Bearbeitung, das Panel baut sich aus dem
  Stand des Clients neu auf, und alle vorher abgelegten Items springen zurück ins Lager (Bild lokal). Beim Host liegen sie weiter im
  Rucksack. Der Edit meldet nur, was sich danach ändert; die liegen gelassenen Items bleiben beim Host mit Pivot `(0, 0)` im Rucksack.
- **Vermutung, nicht bis zum Bild nachgestellt (Zusammenhang mit dem Live-Test):** Nach der Reise bekommt der Client die Instanzen des Hosts. Die Anzeige richtet sie
  aus dem Pivot aus (`RestoreBackpackVisuals`), mehrere Items mit Pivot `(0, 0)` liegen dann auf denselben Feldern; so sah es im
  Live-Test aus (zwei Revolver, Magazin, Ratte, Pumpe). Der Melder sagt dabei „OK“, weil beide Seiten denselben falschen Pivot haben.
- **Fix:** Der erste Inventar-RPC des Clients im Lager (Ablegen, Feldbelegung, Pivot, Lagerflags, Entfernen) beginnt jetzt die lokale
  Bearbeitung (`ChangesInventory`, `FilterRewardEvent`). Alle Züge laufen damit lokal, der Host übernimmt beim Bestätigen einen Edit mit
  Pivot, Drehung und Feldern über die nativen Setter, wie schon bei Airdrop und Handel. Kein neuer Nachrichtentyp, Mod-Version bleibt 12.
- **Nicht geprüft:** Der Fix im Spiel (Ablegen und Drehen im Lager, Edit beim Host, Reise, Rucksackbild). Dafür braucht es Züge mit
  der Maus im Client-Fenster; ein Mensch muss sie spielen. Ebenfalls offen: Ob `SnapRepresentationToTile` für gedrehte Items das
  Pivot-Feld oder die obere linke Ecke erwartet. Der native Aufrufer bei `0x5A8105E` übergibt ein anderes Feld der Ablage-Struktur
  (`+0xC`) als das, das als Pivot gesetzt wird (`+4`); bei Drehung 1 lag der Pivot im Test auf dem rechten der beiden Felder. Stimmt
  die Vermutung, stehen gedrehte Items nach der Reise um ein Feld versetzt und überlappen Nachbarn; das wäre eine zweite, vom Fix
  nicht berührte Ursache der Überlappung, auch auf dem Weg über den Airdrop. Die Messung mit beiden Varianten war vorbereitet, lief
  aber nicht mehr.
- **Fehlversuch:** `0x5A92030` aus `docs/OFFSETS.md` ist die Adresse von `SnapRepresentationToTile` im alten Build `26187885` und
  liegt in `26495302` mitten in einer anderen Funktion; dort beginnt sie bei `0x5A96EF0` (in der Tabelle nachgetragen).
- **[Belegt, Disassembly, 14.11.2026] `SnapRepresentationToTile` bekommt nativ nicht den Pivot.** Die Funktion
  (`0x5A96EF0`) rechnet Feld mal 66 px als Position des Widgets im Rucksack-Raster. Nur bei Drehung 1 und 3 zieht sie den Unterschied
  aus Breite und Höhe des Widgets ab (Größe aus `0x5A6D0F0`, mit einer Konstante multipliziert, vermutlich 0,5); bei Drehung 0 und 2
  rechnet sie nichts um. Einen Rasterursprung addiert sie nur im nativen Koop-Panel (`Panel+0x900` gesetzt, Versatz aus `+0x388` oder `+0x398`),
  sonst null. Der native Ablage-Weg (`0x5A80DE0`) füllt eine Struktur mit Drehung (`+0`), Pivot (`+4`, geht an
  `SetZeroPivotTile`) und einem zweiten Feld (`+0xC`), und nur dieses zweite geht an den Snap (`0x5A8105E`).
  `RestoreBackpackVisuals` übergab dagegen den replizierten Pivot. **[Vermutung, aus der Rechnung abgeleitet]** Das zweite Feld ist
  die obere linke Ecke der belegten Fläche: Nur so passt Feld mal 66 px ohne Ausgleich bei Drehung 2. Bei gedrehten Items liegt der
  Pivot nicht auf der Ecke (im
  Ein-PC-Test bei Drehung 1 auf dem rechten der beiden Felder), die Anzeige stand dann um bis zu Itemlänge minus 1 Felder nach
  rechts oder unten versetzt. Das passt zur um eine Spalte versetzten, um 180° gedrehten Luftpumpe und zu Items rechts und unten
  außerhalb des Rasters im Live-Test am Abend. **Nicht erklärt** ist damit, dass der Versatz dort mit jeder Erweiterung wuchs: Ein
  Fehler aus Pivot statt Ecke ist durch die Itemlänge begrenzt und trifft ungedrehte Items nicht. Offen ist, welchen Container
  `GetBackpackContainer` liefert (die nativen Aufrufer übergeben `Panel+0x448` und `+0x420`, bei `+0x458` schreibt der Snap den
  Positions-Cache nicht) und ob sich dessen Geometrie nach einer Erweiterung nach links oder oben verschiebt. Das Client-Log des
  Abends lag auf diesem PC nicht vor, die Drehung der versetzten Items ist also nicht gegengeprüft.
- **Fix (14.11.2026, Branch `task/opt-rucksack-versatz`):** `RestoreBackpackVisuals` richtet jedes Rucksack-Item an der oberen
  linken Ecke seiner replizierten belegten Felder aus (`SnapTile` in `InventoryEditPlan.h`, mit Unit-Test), ohne Feldbelegung
  weiter am Pivot. Nichts Neues wird geteilt. Die Logzeile nennt, bei wie vielen Items die Ecke vom Pivot abweicht.
  Das ist ein Kandidat für die gedrehten Items, keine belegte Gesamtursache. **Nicht im Spiel geprüft:** Build und Unit-Tests
  bestehen; der Test braucht einen Menschen, der beim Client ein gedrehtes Item ablegt und den Rucksack nach links oder oben
  erweitert, bestätigt und das Panel erneut öffnet, dazu ein Bild desselben Rucksacks beim Host. Nicht belegt ist auch, wie der native Weg das zweite Feld berechnet
  (`0x5A68150`, nur teilweise gelesen) und ob Items mit leerer Ecke (Winkel) nativ genauso an der Ecke der Fläche liegen.

### Händler und Werkbank im Händler-Event (`opt-haendler-client`, `opt-werkbank-station`)

Ausgewertet am 13.11.2026: Code der Mod, die Exe des Builds `26495302`, die Logs beider Seiten aus `livetest-1311` und ein Spieltest
auf einem PC (Lobby, Godmode, Händler-Event über `DDCOOP_TEST_MAP_PROFILE` direkt aus der MetaBase, also ohne laufenden Run; bedient
ohne Maus und Tastatur über die Spike-Befehle `!shop …` und den Trace `DDCOOP_TRACE_INVENTORY`).

- **[Belegt, Code] „POI-Betreten der Remote-Figur beim Host übergangen“ ist Absicht.** Der Händler ist ein `BP_MetaBase_POI_C`. Sein
  Panel ist lokale UI, der Client öffnet es bei sich selbst; beim Host liefe das Betreten mit dem Remote-Controller ohne `LocalPlayer`
  und sperrte nur die Bewegung (`FilterRemotePoiOverlap`). Das verhindert keinen Kauf.
- **[Belegt, Exe] Der Kauf läuft nativ beim Client.** `UShopPanelItem::TryBuyItem` prüft den Preis aus dem `CostDisplay` über einen
  Funktor des Panels, zieht ihn über einen zweiten Funktor lokal ab und ruft dann `AddToInventory` mit der Instanz des Shops, die es nur
  beim Client gibt. Beim Host kommt der Server-RPC mit Null an und wird verworfen („AddToInventory ohne Item vom Client verworfen“). Das
  Schrottkonto repliziert nicht, der Abzug blieb also auch lokal. Automaten setzen `ManuallyCallClearAndAdd` und legen das Item erst
  später über `ClearItemAndAddToInventory` ab.
- **[Belegt, Exe] Die „Werkbank“ ist das Rezept-Panel im Inventar-Panel.** Der Aufrufer aus dem Client-Log liegt in
  `InventoryPanel.ConfirmAllStagedIngredients`. Im Händler-Event gibt es kein Rundenende, darum begann keine lokale Bearbeitung und
  `UpgradeItems` lief nativ; dessen `AddToInventory` der Ausgabe ist die vierte verworfene Meldung beim Host (zeitgleich im Log).
- **[Belegt, Spieltest] Die Pause ist nativ und kommt vom Host.** Das Händler-Panel pausiert, solange es offen ist
  (`PauseGameWhileOpen`), über `AWorldSettings.PauserPlayerState`. Den Pauser kann nur der Host setzen, er repliziert: Öffnet der Host
  den Händler, steht die Welt für beide (`Pause: Weltzeit angehalten … Pauser true` auf beiden Seiten, `pause_state.py`: Pauser ist der
  PlayerState des Hosts). Öffnet der Client seinen Händler, pausiert nichts. Die Mod setzt hier keinen Pauser und ändert daran nichts.
  Während der Pause kann der Client nicht laufen, ein schon offenes Panel bleibt aber bedienbar: Ein Kauf des Clients während der Pause
  des Hosts wurde übernommen und gebucht, `inventory.py` war noch in der Pause vollständig und gleich. Dazu passt das Live-Log: Die
  Pausen dort überdecken die Käufe des Hosts (sein Schrott sinkt), die Meldungen des Clients fallen nur in dieselbe Zeit.
- **[Belegt, Spieltest] Ablauf beim Händler.** Betritt die Figur den POI (`BP_Event_POI_C`), öffnet sich das Händler-Panel
  (`WI_MerchantPanel_C`) beim Client, beim ersten Besuch mit einem Dialog davor. Es schließt nicht, wenn die Figur den POI verlässt.
  Der Zurück-Knopf öffnet das Inventar-Panel mit „Bestätigen“; erst dieses Bestätigen beendet den Besuch. Das Händler-Panel bekommt
  dabei nur Ereignisse seines Blueprints, nie `UAbstractPanel.OnOpenStateChanged(false)`. Das Feld `AnimationContainer` der Basisklasse
  ist bei Händler- und Inventar-Panel leer.
- **[Belegt, Spieltest] Angebot und Preise.** Jede Seite würfelt ihr Angebot selbst, bei jedem Start anders (sechs Plätze). Gesehene
  Preise gegen den Verkaufspreis beim Host (`GetBaseSellPrice`): Messer gewöhnlich 15 und 16 zu 8, Ratte ungewöhnlich 23 zu 12,
  Luftpumpe ungewöhnlich 23 und 24 zu 12, Pistole ungewöhnlich 22 zu 12, Feuerzeug episch im Angebot 28 zu 24 (sonst 55). Mit Rabatt
  ging es bis auf den Verkaufspreis hinunter (Luftpumpe für 12 zu 12). Im Händler-Panel standen Rabattchance 0,125 und Rabatt von 0,25
  bis 0,75 (gelesen an den Offsets des SDK von `26187885`, darum **Vermutung**); ein Kaufpreis unter dem Verkaufspreis ist damit
  möglich.
- **[Belegt, Spieltest] `UpgradeItems` räumt Rucksackfelder nicht frei.** Die Funktion nimmt die Eingaben aus Rucksack und Inventar,
  ruft aber kein `UnoccupyBackpackSlots`; das macht sonst das Panel. Beim Host blieb darum das Feld einer verbrauchten Rucksack-Pistole
  von einem zerstörten Item belegt, wenn die Ausgabe woanders landete. Behoben in `opt-werkbank-station`.
- **[Belegt, nicht untersucht] Zwei Abstürze durch die Testbefehle, nicht im Spielablauf.** `HandleConfirmButton` an einem unbenutzten
  Inventar-Panel des Clients (Lesen von Adresse `0x3e0`, das Spiel ruft die Funktion dort nie) und ein Absturz des Hosts, als nach einem
  fehlgeschlagenen Sitzungsstart Befehle wie `!finish` und `!shop click ContinueButton` im Hauptmenü ankamen; in dessen Stapel liegt
  auch ein Rahmen der Mod. Beide Berichte blieben lokal.
- **[Belegt] Die lokalen SDK-Dumps stammen noch von Build `26187885`.** Funktionsadressen daraus gelten für `26495302` nicht; die
  Adressen hier stammen aus den Namenstabellen der Exe dieses Builds.

### Bedrohungsstufe beim Client (`opt-bedrohung-sound`)

Untersucht am 21.11.2026, Build `26786272`, ein PC, `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode`, echter Run an Tag 1 über
die Routenkarte ohne Maus und Tastatur, Stufen über `DD_SetThreatLevel`. Ton der Spielprozesse aus, **gezählt, nicht gehört**
(`!fx`, `!fx events WBP_Stopwatch_C`), Speicher nur gelesen.

- **[Belegt] Wer den Sound startet.** `PlayEvent2D <- WBP_Stopwatch_C.ExecuteUbergraph_WBP_Stopwatch`. Die Stoppuhr bindet ihr
  Blueprint-Ereignis `CustomEvent(Old, New)` (zwei `int32`) an `ThreatLevel.OnThreatLevelChanged`. Beim Host kam das Ereignis je
  gesetzter Stufe einmal an (5 Aufrufe), `UI_ThreatIncrease` lief 2-mal; **Vermutung:** nur bei einem Anstieg.
- **[Belegt] Die Stufe repliziert nicht.** Die Komponente `ThreatLevel` am GameState hat kein Feld für die Stufe in der Reflexion
  (nur `GetCurrentThreatLevel`). Im Speicher steht sie beim Host bei `+0x1B8` (4, später 10), beim Client an derselben Stelle −1.
  Der Delegate ist beim Client gebunden, feuert aber nie: Stoppuhr-Ereignisse beim Client 0, `UI_ThreatIncrease` 2 / 0, und die Zahl
  unter der Stoppuhr zeigte beim Host „4“, beim Client „0“. Das korrigiert die frühere Annahme „die Komponente `ThreatLevel`
  repliziert“ aus [Tagesablauf](#tagesablauf-tag-uhr-tank-nacht-und-ziele-tagesablauf): Die Komponente repliziert, ihr Wert nicht.
- **Umsetzung** (`src/Game/ThreatAdapter.cpp`, Regeln in `ThreatPolicy.h`, Format in `src/Sync/World/ThreatState.h`, mit Tests):
  Neue Nachricht `0xC00` (Mod-Version 15) mit der Stufe als Stand. Der Host liest sie viermal je Sekunde über
  `ThreatLevel.GetCurrentThreatLevel` und sendet bei jeder Änderung und alle 2 s. Der Client ruft damit `CustomEvent(Old, New)`
  seiner eigenen Stoppuhr auf: Zahl, Animation und Sound entstehen nativ. Der erste Stand einer Welt läuft als `(N, N)`, setzt also
  nur die Zahl. Format in [CONTROL_PROTOCOL.md](../CONTROL_PROTOCOL.md#bedrohungsstufe-mod-kompatibilität-15).
- **Antworten zum neuen Pfad.** Lokal bleiben Zahl, Animation und Sound der Stoppuhr. Geteilt wird nur die Stufe, weil sie beim
  Client aus nichts Repliziertem folgt. Es entscheidet der Host (seine Komponente steuert die Gefahr); die Komponente des Clients
  wird nicht beschrieben, es gibt keine zweite Autorität. Kein bestehender Weg wird ersetzt. Verlust, Join und eine Stoppuhr, die noch
  fehlt, fängt die Wiederholung alle 2 s ab; ungültige Werte verwirft der Client; der Weltwechsel vergisst den gezeigten Stand.
- **[Belegt, ein PC] Nachher.** Gemessen am 21.11.2026 mit einem lokalen Sammelstand aus den drei Zweigen `opt-gegner-sound`, `opt-airdrop-sound` und `opt-bedrohung-sound` (nicht gepusht), ein PC, Host und Client über den Spike, echter Run an Tag 1 ohne Maus und Tastatur, Ton der Spielprozesse aus, **gezählt, nicht gehört**, Stufen über `DD_SetThreatLevel` (3, 5, 7, 10, dann 4 und 6): `UI_ThreatIncrease`
  je Abschnitt 2 / 2, 1 / 1 und 1 / 1, in einer zweiten Mission 2 / 2 (vorher 2 / 0). Der erste Stand je Welt (`0 auf 0`) und das
  Sinken von 10 auf 4 liefen beim Client durch die Stoppuhr, ohne Sound, wie beim Host. Dass je Anstieg nicht immer ein Sound
  kommt (beim Host 5 Anstiege, 4 Sounds), ist auf beiden Seiten gleich; **Vermutung:** Die Stoppuhr spielt nicht, solange
  ihre Animation noch läuft. Im Mod-Log „Bedrohung Client: Stoppuhr von 4 auf 6“. Der Aufruf kostete beim Client einmal je Änderung
  rund 10 ms (Suche der Stoppuhr). Keine Absturzberichte.
- **Nicht geprüft:** die Zahl unter der Stoppuhr im Bild (nur der Aufruf mit dem Wert ist belegt), Stufen aus dem normalen
  Zeitablauf statt aus dem Cheat, Paketverlust und später Beitritt im Spiel (nur als Unit-Test), zwei PCs, gehört.
- **Grenzen.** Gehen Zwischenstände verloren, hört der Client einen Sprung als einen Sound. Die Routenkarte und andere Anzeigen
  der Gefahr beim Client (`opt-routenkarte`) ändert das nicht.

### Sound und Effekte beim Client (`vfx-sound`)

Gemessen am 11.11.2026, Build `26495302`, Mod-Stand `main` `3e7379e` (Mod-Version 12), ein PC, `Start-Session.ps1 -Mod -Tunnel Lobby
-Godmode`, Seed `20795`, Tag 1 und 2, beide Figuren meist stehend. Ton war stumm: Nachweis über Zähler, **nicht gehört**. Der Spike-Befehl
`!fx` zählt in jeder Instanz jeden gestarteten FMOD-Sound mit Ereignispfad (die Exe lädt `fmodstudio.dll` verzögert, gezählt wird am
Delay-Import `EventInstance::start`) und dazu Sound-, Niagara- und Pool-Aufrufe aus Blueprints je Aufrufer. Jeder Prozess spielt seine
Sounds selbst, die Zahlen sind also das, was Host und Client hören würden. Je Zeile: Host / Client in einem Messfenster.

| Bereich | Ereignis | Host / Client | Ergebnis |
|---|---|---|---|
| Waffen | `weapon_Pistol`, `weapon_Revolver`, `weapon_SawedOffShotgun`, `weapon_Reload` | 184 / 0, 4 / 0, 7 / 0, 15 / 0 je Minute | **[Belegt] fehlt beim Client**, auch für die eigene Figur → `opt-waffen-sound` |
| Gegner getroffen | `zombie_Hurt` | 154 / 4 je Minute | **[Belegt] fehlt fast ganz** → `opt-gegner-sound` |
| Gegnerangriff | `StandardEnemyAttack` aus `GA_SmallJumpAttack` | 52 / 0 je Minute | **[Belegt] fehlt beim Client** → `opt-gegner-sound` |
| Schrott | `ScrapPickup` | 0 / 3886 je Minute | **[Belegt] Dauerschleife beim Client** → `opt-levelup-sound` |
| Airdrop | `PlaceAirdrop` aus `BP_Airdrop_Lootable_C` (Landung) | 1 / 0, dreimal | **[Belegt] fehlt beim Client** → `opt-airdrop-sound` |
| Airdrop | `Airdrop_beep`, `airdrop_openCrate` | 1 / 1 | gleich |
| Bedrohung | `UI_ThreatIncrease` aus `WBP_Stopwatch_C` | 1 / 0, zweimal | **[Belegt] fehlt beim Client** → `opt-bedrohung-sound` |
| Rundenübersicht | `meta_stickerGood` (Stempel) | 1 / 0 | fehlt, gehört zu `opt-rundenstempel` |
| Level-up | `player_LevelUp`, `NS_Level_Up` über `Handle Level Up Effects` | 2 / 2, 2 / 2, 2 / 0 | zweimal gleich, einmal fehlend; nicht als Lücke gewertet |
| XP, Bus, UI | `EXP_pickup`, `Bus_*`, `UI_*Inventory`, `UI_OpenMap`, Knöpfe | gleich | gleich |
| Pools | `LonglivingChaosDestructionActor_C` | gleich | gleich (Zerfall aus `opt-koerperteile`) |
| Pools | `BP_Projectile_C` | 184 / 0 | erwartet: Der Client sieht replizierte Projektile, kein eigener Pool (`kampf`) |

- **[Belegt] Schrott-Dauerschleife.** Ab dem ersten Schrotthaufen, den der Client aufsammelt („Schrott: Aufsammeln beim Client nur angezeigt,
  der Host bucht“), startet `ScrapPickup` beim Client etwa 65- bis 170-mal je Sekunde, minutenlang, beim Host nie. Aufrufkette über
  `!fx stack Scrap`: Blueprint-Takt → `DDCoop.dll`-ProcessEvent-Hook → `exe+5734726` → `exe+59AF41C` → … → `exe+47B9A0A` (FMOD-Start).
  Der Hook `ScrapLootHook` aus `opt-schrott-anzeige` ruft beim Client `LootBase.Loot` (Klang und Delegates) statt `ScrapLoot.Loot`.
  **Vermutung:** Was `ScrapLoot.Loot` sonst tut, damit derselbe Haufen nicht erneut eingesammelt wird, fehlt, der Attraktor des Clients
  sammelt denselben Haufen jeden Takt erneut.
- **[Belegt] Waffen.** Schuss- und Nachladesounds laufen nur beim Host, beim Client für beide Figuren nie. **Vermutung:** Die Waffe feuert nur
  beim Host, beim Client kommen nur die replizierten Projektile an. Bestätigt und behoben unter
  [Waffensounds beim Client](#waffensounds-beim-client-opt-waffen-sound).
- **Level-up-Kiste (`opt-levelup-sound`).** Der Öffnungssound des Level-up-Airdrops (`airdrop_openCrate`) lief bei Host und Client je einmal,
  eine Kiste im Endbildschirm war in zwei Rundenenden nicht zu sehen. Laut Nutzer war mit dem gemeldeten Fehler der
  Schrott-Dauersound gemeint, er wird unter `opt-levelup-sound` behoben.
- **Nicht gemessen:** Boss-Angriffe, Kisten und Tonnen (`BP_EnvironmentObjectLootspot_C`), Dash-Aufprall (`opt-dash-aufprall`), Tod der
  Gegner (`opt-blut`). Effekte aus C++ (Niagara, Pools ohne Blueprint-Aufruf) sieht `!fx` nicht. Die Rundenübersicht des Clients zeigte
  bei allen Werten außer der Dauer 0 (Kills, Schaden, Level-ups); **Vermutung:** dieselbe Ursache wie `opt-ergebnis-werte`.
- **Nebenbefund.** In einem Lauf stürzten Client und Host ohne Spike-Adressen im Stapel ab (Client `exe+15C0407` nach 757 s, Host
  `exe+5899663` 10 Minuten später, während er auf den Client wartete). Nicht nachgestellt, Ursache offen. Zwei frühere Abstürze kamen
  vom Zähler selbst (Pfad einer schon entladenen Sound-Beschreibung gelesen) und sind behoben.

#### Landesound des Airdrops beim Client (`opt-airdrop-sound`)

Untersucht am 21.11.2026, Build `26786272`, ein PC, `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode`, echter Run an Tag 1 über
die Routenkarte ohne Maus und Tastatur, Kisten über `DD_CheatAddExperience` (in einem echten Run landet je Stufe eine Kiste, in einer
direkt geladenen Karte nicht). Ton der Spielprozesse aus, **gezählt, nicht gehört** (`!fx`, `!fx events BP_Airdrop_Lootable_C`).

- **[Belegt] Wer den Sound startet.** `PlayEventAtLocation <- BP_Airdrop_Lootable_C.ExecuteUbergraph_BP_Airdrop_Lootable`, also der
  Graph der Kiste beim Host, nach `StartFallDown` in einer verzögerten Fortsetzung. Gemessen mit Proben alle 20 ms: Die Kiste
  erscheint (schon am Boden, der Fall ist eine Skelettanimation), **2,5 s später** startet `PlaceAirdrop`, weitere 2,0 s später wird
  sie bereit (`LootableReady`). Fünf Kisten in zwei Schüben, jedes Mal dieselben Abstände.
- **[Belegt] Warum der Client ihn nicht hört.** Die Kiste repliziert von sich aus nicht; die Mod schaltet die Replikation beim Host
  bis zu 1 s nach dem Erscheinen ein (`PrepareAirdropReplication`). Der unzuverlässige Multicast `StartFallDown` ist dann schon
  gelaufen, der Graph der Kopie beim Client läuft nie: Dort kommen an der Kiste nur `OnRep_ReplicateMovement` und die Aufrufe der Mod
  an. `Airdrop_beep` (C++, an der Figur) und `airdrop_openCrate` laufen auf beiden Seiten. Vorher in 60 s: `PlaceAirdrop` 2 / 0.
- **Umsetzung, rein lokal, ohne neue Nachricht** (`src/Game/AirdropAdapter.cpp`, Regel `AirdropLandingSound` in `AirdropPolicy.h`
  mit Tests): Der Host schickt im Fortschrittsbild schon je Kiste die Position ihrer Fallanimation und ob sie bereit ist
  (`AirdropView` aus `airdrop-auswahl`). Der Client spielt `PlaceAirdrop` an seiner Kopie genau einmal, sobald die Position 2,5 s
  erreicht. Eine Kiste, die er zum ersten Mal schon gelandet oder bereit sieht (Beitritt, Reise, spät repliziert), bleibt stumm.
  Kommt keine Animationsposition an, spielt der Sound ersatzweise beim Bereitwerden. Den Graphen der Kiste führt der Client
  weiterhin nicht aus (er enthält auch Spielwirkungen). Die 2,5 s sind gemessen, nicht aus dem Blueprint gelesen.
- **[Belegt, ein PC] Nachher.** Gemessen am 21.11.2026 mit einem lokalen Sammelstand aus den drei Zweigen `opt-gegner-sound`, `opt-airdrop-sound` und `opt-bedrohung-sound` (nicht gepusht), ein PC, Host und Client über den Spike, echter Run an Tag 1 ohne Maus und Tastatur, Ton der Spielprozesse aus, **gezählt, nicht gehört**: in zwei Missionen `PlaceAirdrop` 2 / 2 und 4 / 4 (vorher 2 / 0). Der Client
  startete den Sound bei Animationsposition 2,50 bis 2,71 s (sechs Kisten, alle über die Animation, keine über den Ersatzweg),
  `Airdrop_beep` blieb gleich (2 / 2, 4 / 4). Keine Absturzberichte.
- **Nicht geprüft:** Beitritt oder Reise mit liegenden Kisten im Spiel (nur als Unit-Test), der Ersatzweg ohne
  Animationsposition, zwei PCs mit echtem Ping, gehört.

#### Waffensounds beim Client (`opt-waffen-sound`)

Untersucht am 13.11.2026, Build `26495302`, ein PC, Disassembly und SDK, gemessen mit `!fx` (Ton der Spielprozesse aus, **gezählt,
nicht gehört**). Mission direkt über den Testkanal (`Start-Session.ps1 -Mod -Tunnel Lobby -Godmode -Map /Game/Maps/DDDynamic_Map`),
Gegner über `!wave`, die Figuren standen und feuerten von selbst. Keine Maus- oder Tastatureingabe.

- **[Belegt, Disassembly] Wo der Host den Schusssound startet.** `AHands::FireIfPossible` (`0x59278C0`) läuft je Frame in der Feuerschleife
  der Hände und startet nach jedem Schuss `WeaponData.FireWeaponSoundEvent` über `PlayEventAtLocation` (`0x47B98D0`) am Ort der Hände
  (Aufruf `0x5927FE0`). Aufrufkette mit `!fx stack weapon_`: `exe+5927FE5` ← `exe+594515A` (Takt der Hände).
- **[Belegt] Warum das beim Client nie läuft.** Die Schleife arbeitet `AHands.CurrentRangedWeapons` (`+0x3B0`) ab. Beim Client ist die Liste
  für beide Figuren leer (`hands.py`: `ranged 0`, `ParentCharacter` leer), die Waffeninstanzen und `EquippedWeapons` replizieren nicht.
  Die Waffen-Actors (`BP_Pistol_C`) replizieren dagegen, und mit jedem Schuss kommt ihr unzuverlässiger Multicast
  `Weapon.TriggerWeaponShotFX` (Mündungsfeuer, Hülsen) beim Client an.
- **[Belegt, Disassembly] Nachladen.** Den Nachladesound startet die Nachladelogik der Waffeninstanz (`0x5A45F5C`) aus derselben
  Feuerschleife über den Event-Wrapper von `Hands.PlayReloadSound` (`0x5707870`, mit `WeaponData.ReloadWeaponSoundEvent`, sonst
  `DefaultReloadSound` der Hände). Ohne Blueprint-Überschreibung springt der Wrapper direkt in die `_Implementation` (vfunc `+0x740`) und
  läuft **nicht** über `ProcessEvent`. Beim Client gibt es dafür kein repliziertes Signal; die Nachladeanzeige
  (`BP_ReloadIndicator_Component_C`) hängt nur an den Händen des Hosts.
- **Fehlversuch.** Der erste Stand beobachtete `PlayReloadSound` über `ProcessEvent`. Er sah nichts: Host 18 Nachladesounds in drei Minuten,
  gemeldet 0, Client 0.
- **Umsetzung** (`src/Game/WeaponSoundPatches.cpp`, Regel `WeaponShotRepeated` in `PatchPolicy.h`, Nachricht in
  `src/Sync/Combat/WeaponSoundState.h`, mit Tests):
  - Schuss, rein lokal: Der Client startet bei jedem ankommenden `TriggerWeaponShotFX` den `FireWeaponSoundEvent` der `WeaponData`, deren
    `WeaponActorToSpawn` die Klasse des Waffen-Actors ist, über `FMODBlueprintStatics.PlayEventAtLocation` am Ort der Waffe. Mehrere Aufrufe
    derselben Waffe unter 10 ms zählen als ein Schuss. Nahkampfwaffen sind ausgenommen (nicht untersucht).
  - Nachladen, neue Nachricht `0xB00` (Mod-Version 13): Der Host hängt am Wrapper `0x5707870` und meldet je Aufruf die Hände (NetGUID) und
    den Namen des Sounds. Der Client ruft `Hands.PlayReloadSound` an seinen eigenen replizierten Händen auf. Format in
    [CONTROL_PROTOCOL.md](../CONTROL_PROTOCOL.md#nachladesound-mod-kompatibilität-13).
  - Antworten zum neuen Pfad: Lokal bleiben Auswahl, Ort und Abspielen der Sounds. Geteilt wird nur der Nachlade-Zeitpunkt, weil er beim
    Client aus nichts Repliziertem folgt. Zielwahl, Schuss, Munition, Nachladezeit und Schaden entscheidet weiter der Host. Ein verlorenes
    `0xB00` kostet einen Sound, ein verlorener Multicast einen Schuss-Sound, beides ohne Wiederholung. Nach Travel oder Join gibt es nichts
    nachzuholen.
- **[Belegt, ein PC, nur Pistole] Nachher**, Schlussmessung mit dem endgültigen Stand, je 90-Sekunden-Fenster Host / Client:

  | Fenster | `weapon_Pistol` | `weapon_Reload` |
  |---|---|---|
  | 1 | 112 / 112 | 8 / 8 |
  | 2 | 108 / 108 | 10 / 10 |
  | ganze Sitzung (Mod-Log) | 230 Schüsse beim Client, alle mit Sound, 0 doppelt | 18 beim Host gemeldet, 18 beim Client gespielt |

  Die Zahlen beider Seiten enthalten beide Figuren. Eine frühere Messung mit demselben Code zeigte beim Nachladen 8 / 6 und 8 / 8, die
  Lücke lag an der Fenstergrenze (die Meldung kommt einen Takt später). Vorher (11.11.): Client 0 Schuss- und 0 Nachladesounds. Keine
  Absturzberichte.- **Nicht geprüft:** Schrotflinte und andere Waffen (`!give` legt sie nur in den Rucksack, ausgerüstet blieb die Pistole), Nahkampf,
  Drohnen (`ProjectileAmmoBasedDroneAttackComponent` hat einen eigenen `FireWeaponSoundEvent`), zwei PCs mit echtem Ping, gehört.

#### Gegner-Sounds beim Client (`opt-gegner-sound`)

Untersucht am 21.11.2026, Build `26786272`, ein PC, `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode`, echter Run an Tag 1 über
die Routenkarte ohne Maus und Tastatur (Spike-Befehle wie in [Gezielt in eine Karte](../TESTING.md#gezielt-in-eine-karte)), Gegner über
`DD_SetThreatLevel 10`. Ton der Spielprozesse aus, **gezählt, nicht gehört**: `!fx` je Prozess, dazu der neue Spike-Befehl
`!fx events <Klasse>`, der alle `ProcessEvent`-Aufrufe an Objekten einer Klasse zählt (was beim Client überhaupt ankommt).

- **[Belegt, Disassembly] `zombie_Hurt` ist kein Sound des Gegners, sondern der Einschlagsound des Projektils.** Aufrufkette mit
  `!fx stack`: `exe+5A1CE59` ← `exe+5773311` (Ereignis `Projectile.OnValidOverlap`) ← `ProcessEvent`. Die native Trefferbehandlung
  des Projektils (Funktion ab `0x5A1C310`) startet bei `bUseImpactSounds` (`+0x3C1`) den `HitImpactSoundEvent` (`+0x3C8`) über
  `PlayEventAtLocation` am Ort des Projektils (Aufruf `0x5A1CE54`), außer das getroffene Objekt gehört zu einer ausgenommenen Klasse.
  Alle 12 geladenen Projektilklassen mit gesetztem Einschlagsound tragen dort `zombie_Hurt`.
- **[Belegt] Warum er beim Client fast fehlt.** Die Projektile replizieren, und auch die Kopie des Clients ruft bei einer eigenen
  Überlappung `OnOverlapBegin` und spielt dann denselben Sound. Sie berührt den Gegner aber nur selten selbst, bevor der Host sie
  abbaut oder in den Pool zurücknimmt: In 120 s an Tag 1 beim Host 40 Schüsse, 40 gültige Überlappungen, 35 Sounds, beim Client 23
  Überlappungen, 14 gültige, 13 Sounds. Bei vielen Gegnern (Bedrohung 10, 60 s) 234 zu 3. Am Gegner selbst kommt je Treffer kein
  Ereignis an (`!fx events BP_StandardEnemy_C`: nur `OnRep_ReplicatedMovement`), seine HP replizieren nicht.
- **[Belegt] Vorhandenes Signal je Treffer:** die Schadenszahl-Nachricht `0xA00` aus `opt-schadenszahlen` (Host 1377 gemeldet,
  Client 1377 empfangen). Sie kommt aber für jeden Schaden, auch für Flächen- und Dauerschaden ohne Sound (Endboss-Karte: 52
  Zahlen bei 14 Einschlagsounds). `FDamageInformation.DamageCauser` (`+0x1C`) nennt beim Host das Projektil.
- **[Belegt] `StandardEnemyAttack`** startet der Blueprint der Fähigkeit `GA_SmallJumpAttack_C` (`PlayEventAtLocation <-
  GA_SmallJumpAttack_C.ExecuteUbergraph_GA_SmallJumpAttack`, 378 in 60 s bei Bedrohung 10, Client 0). Die Fähigkeit läuft nur beim
  Host, ihre Klasse und das Sound-Objekt sind beim Client nicht einmal geladen. Beim Host gehören dazu 367 `OnLaunched` an
  `BP_StandardEnemy_C`, beim Client kommt davon kein Ereignis an. Der Sprung selbst repliziert aber:
  `ACharacter.ReplicatedMovementMode` steht beim Client während des Sprungs auf 3 (`MOVE_Falling`), sonst auf 10 oder 1
  (30 Proben je Gegner über 2 s: Host 68 von 3150 in der Luft, Client 94 von 3150).
- **Nebenbefunde, nicht behoben:** `JumpZombie_Jetpack` (`GA_JumpyJetpackAttack_C`, 15 zu 0) und `zombie_fire_Igniting` (2 zu 0)
  fehlen beim Client ebenfalls, dazu die Angriffssounds der Bosse (`GA_StompAttack_C`, `GA_NewVacuumAttack_C`, `Impact_Grenade`
  948 zu 0 auf der Endboss-Karte). Sie kommen aus Fähigkeiten, die nur beim Host laufen.
- **Umsetzung** (`src/Game/EnemySoundPatches.cpp`, Regeln in `EnemySoundPolicy.h` mit Tests, `FmodSound.h`):
  - Treffer: Der Host markiert in `0xA00` je Treffer ein neues Byte (Bit 0: Einschlagsound), wenn der Verursacher ein Projektil mit
    `bUseImpactSounds` und gesetztem `HitImpactSoundEvent` ist und das Ziel ein Gegner, je Projektil und Takt einmal
    (Flächenschaden). Der Client spielt dafür den `HitImpactSoundEvent` der Grundklasse `BP_Projectile_C` am Ziel, ohne Ziel am
    gemeldeten Ort. Damit nichts doppelt läuft, schaltet er `bUseImpactSounds` an seinen replizierten Projektilen ab (beim
    Abgleich der Actor-Liste alle 250 ms). Mod-Version 16, Format in
    [CONTROL_PROTOCOL.md](../CONTROL_PROTOCOL.md#schadenszahlen-mod-kompatibilität-12).
  - Angriff, rein lokal: Der Client beobachtet je Takt `ReplicatedMovementMode` seiner `BP_StandardEnemy_C` und spielt
    `StandardEnemyAttack` (über den Pfad geladen) am Gegner, wenn ein schon beobachteter Gegner vom Boden in `MOVE_Falling` wechselt.
    Höchstens 12 Gegner-Sounds je Takt, je Gegner 300 ms Ruhe.
  - Antworten zum Sync-Pfad: Lokal bleiben Auswahl, Ort und Abspielen der Sounds, der Angriffssound ganz. Geteilt wird nur ein Bit
    je ohnehin gemeldetem Treffer, weil die Kopie des Projektils beim Client den Treffer nicht verlässlich selbst sieht. Es
    entscheidet der Host (sein Projektil trifft). Wiederverwendet wird `0xA00`, keine neue Nachricht. Ein verlorenes Paket kostet
    Sounds, keine Wiederholung; nach Join oder Travel gibt es nichts nachzuholen.
  - Grenzen: Die Marke nennt den Sound nicht, ein Projektil mit anderem Einschlagsound klänge beim Client wie die Grundklasse (heute
    gibt es keins). Der Angriffssound hängt am Sprung, nicht an der Fähigkeit: Ein Standardgegner, den etwas anderes in die Luft
    wirft, klingt beim Client ebenfalls, und der Zeitpunkt ist der des replizierten Sprungs.
- **Fehlversuch.** Ein Beobachter für `ReceiveBeginPlay` sollte neue Projektile des Clients sofort stummschalten. Er sah im
  Spieltest kein einziges (0 bei 9 abgeschalteten Projektilen) und ist wieder entfernt; der Abgleich alle 250 ms reicht.
- **[Belegt, ein PC] Nachher.** Gemessen am 21.11.2026 mit einem lokalen Sammelstand aus den drei Zweigen `opt-gegner-sound`, `opt-airdrop-sound` und `opt-bedrohung-sound` (nicht gepusht), ein PC, Host und Client über den Spike, echter Run an Tag 1 ohne Maus und Tastatur, Ton der Spielprozesse aus, **gezählt, nicht gehört**, je Prozess über die ganze Mission (etwa 2,5 Minuten, davon 60 s mit
  `DD_SetThreatLevel 10`), Host / Client:

  | Sound | Vorher (60 s, Bedrohung 10) | Nachher |
  |---|---|---|
  | `zombie_Hurt` | 234 / 3 | 298 / 283 |
  | `StandardEnemyAttack` | 378 / 0 | 513 / 484 |

  Von den 283 Treffersounds des Clients kamen 280 aus der Mod und 3 noch aus eigenen Projektilen (Aufrufkette über `exe+5A1CE59`),
  also höchstens 3 Doppel; der Host markierte 289 seiner 298 Sounds. **Vermutung** zu den 9 ohne Marke: Treffer, für die der Host
  den Schadenszahl-Handler nicht aufruft. Im Mod-Log des Clients: 288 Einschlagsounds, alle am Ziel, 506 Sprünge gesehen und
  gespielt (Log 10 s nach der Zählung). Der gemessene Stand hatte den Beobachter noch, der nie auslöste; der abgegebene Stand ist
  ohne ihn neu gebaut und nur mit den Unit-Tests geprüft. Keine Absturzberichte.
- **Nicht geprüft:** andere Waffen als die Pistole, Projektile mit Flächenschaden, Bosse, zwei PCs mit echtem Ping, gehört.

### Absturz beim Bestätigen im Lager (`lager-bestaetigen-absturz`)

Ausgewertet am 10.11.2026 aus Mod-Log und Minidump des Clients vom [Live-Test](#live-test-auf-zwei-pcs-am-10112026-livetest-1011),
nur lesend. Die `DDCoop.dll`-Adressen gehören zum Release-Build von `main` `8a0c493`, neu gebaut; der Code an allen Stapeladressen ist
Byte für Byte gleich mit der eingesetzten DLL.

- **[Belegt] Aufrufkette.** `SetHostRoundEndStatus` (`+0xC849E`) → `ReleaseRoundEndConfirm` (`+0xC709E`, Rücksprung nach
  `call OriginalConfirm`) → `HandleConfirmButton` (`0x5A71900`) → bei `0x5A71960` Aufruf von `0x5AF5030`. Diese Funktion lädt
  `[[Panel+0x798]+0x3E0]` und springt über dessen VTable-Slot `+0x2A8`, der 0 war. Die übrigen `DDCoop.dll`-Werte auf dem Stapel
  (`+0x283950`, `+0x2843F8`, `+0x28CE10`) liegen in `.rdata`/`.data` und sind keine Rücksprünge, `+0x9D75D` und `+0x86051` sind alte
  Werte aus `ReadPointer` und `CurrentRole`.
- **[Belegt] Das Panel war schon freigegeben.** Im Minidump lag am Panel-Zeiger kein UObject-Kopf mehr, sondern gleichmäßige 16-Bit-Werte.
  Das Objekt hinter `+0x3E0` hatte `InternalIndex` −1, an seiner VTable-Stelle stand ein Zeiger auf den nächsten freien Block.
  Direkt vor „Bestätigen nachgeholt (alle bereit)“ meldete der Desync-Melder „wartet auf Kontrollkanal/Missionswelt“: Der Host war
  nach seinem Bestätigen schon weitergereist, die Missionswelt des Clients samt Lager-Panel abgebaut, das Rundenende aber noch nicht
  zurückgesetzt. Der Stand „alle bereit“ des Hosts kam in diesem Frame an.
- **[Belegt] Warum die Prüfung durchging.** `ReleaseRoundEndConfirm` prüfte `Alive` (Flags am Objektzeiger) und `IsA` (Klasse am
  Objektzeiger). Beides liest den alten Speicher, der Kopf des freigegebenen Panels stand dort noch.
- **Fix.** Zurückgehaltene Panels und der gelbe Knopf werden mit Platz und Serial im Objekt-Array und der Welt gemerkt. Nachgeholt wird
  nur, wenn der Platz noch auf dasselbe, nicht abgebaute Objekt zeigt und die Welt dieselbe ist, sonst wird das Bestätigen verworfen.
  Gilt auch für das zurückgehaltene Airdrop-Bestätigen bei Host und Client, siehe [src/Game/README.md](../../src/Game/README.md).
- **[Belegt, ein PC] Nachtest.** `Start-Session.ps1 -Mod -Tunnel Lobby -Godmode`, fünf Rundenenden mit Bestätigen im Lager: Host
  zuerst mit 1 s Abstand, Client zuerst mit 1,5 s, beide gleichzeitig, Client 0,2 s vor dem Host. Kein Absturz, kein Absturzbericht.
  Im letzten Fall reiste der Host 0,1 s nach seinem Bestätigen, das Rundenende des Clients endete vor dem Nachholen, also wieder genau
  das Rennen von oben, diesmal ohne nativen Aufruf. Der Zweig „Welt gewechselt“ selbst trat im Test nicht auf.
- **Nebenbefund.** In `Run-Route.ps1` ging der Klick „Fortsetzen“ des Hosts 6 s nach `!finish` zweimal verloren, der Host blieb in der
  Rundenübersicht. Ein späterer Klick wirkte. **Vermutung:** Die Übersicht nimmt Eingaben erst später an; nicht von der Mod verursacht.

### Client-Darstellung im Live-Spiel am 07.11.2026 (`todo-client-optik`)

Build `26495302`, Mod-Stand `main` `971819d`, zwei PCs über die Lobby, Ping etwa 46 ms. Gemeldet von den beiden Spielern, dazu nur
lesend der Speicher des Clients (Objekt- und Funktionsliste, keine Eingaben, keine Änderung). Der Host-PC wurde nicht gelesen.

- **[Gemeldet] Schadenszahlen fehlen beim Client.** **[Belegt, Client]** Die Anzeige läuft über `DamageNumberActor.ShowDamageText`
  (nativ, kein Netz-RPC); beim Client gab es 0 `DamageNumberActor` und 0 `DamageNumberWidget`. Daneben gibt es die Einstellung
  `BP_EnableDamageNumbersSetting` (`DDGameUserSettings.GetEnableDamageNumbers`). **Vermutung:** Die Zahlen entstehen beim Schaden, und
  den rechnet nur der Host. Lokal zuerst: Der Client zeigt sie selbst, wenn die replizierte Gesundheit eines Gegners sinkt.
- **[Gemeldet] Körperteile sterbender Zombies fehlen beim Client.** Eine eigene Klasse dafür war nicht zu finden (gesucht: Gib, Gore,
  Dismember, BodyPart, Corpse). **Vermutung:** Sie entstehen im Todesablauf beim Host, wie Blut und Treffereffekte (`opt-blut`).
  Behoben und genauer belegt unter [Körperteile beim Client](#körperteile-beim-client-opt-koerperteile): Chaos-Zerfall über einen
  GameplayCue, dazu Fleisch und Knochen aus `opt-blut`.
- **[Gemeldet] Der Lootbalken fehlt beim Client** (Fortschritt beim Durchsuchen von Kisten, Tonnen und Säcken). **[Belegt, Client]**
  `BP_EnvironmentObjectLootspot_C` hat `OnLootingUpdate`, `OnRep_IsLooting`, `ExecuteLooting` und `TryPlayFinishedLootingSound`; beim
  Client gab es 75 davon und 29 `WBP_LootWidget_C`. **Vermutung:** Der Host treibt den Balken in `OnLootingUpdate`, beim Client kommt nur
  das replizierte `IsLooting` an. Lokal zuerst: Balken beim Client aus `IsLooting` und der Lootdauer selbst laufen lassen. Behoben und
  genauer belegt unter [Lootbalken beim Client](#lootbalken-beim-client-opt-lootbalken): Auch `Progress` repliziert, ein eigener Timer ist unnötig.
- **[Gemeldet] Kein Geräusch, wenn der Client mit dem Dash gegen ein Objekt prallt.** Seit `ausweichen-client` führt der Host den Dodge
  des Clients nativ aus. **Vermutung:** Der Aufprall und sein Sound laufen deshalb nur beim Host.
- **[Belegt, Client] Inventar weiter abweichend.** Der Desync-Melder des Clients meldete ab spätestens 12:44 (Log-Zeit, UTC) alle 30 s
  `ABWEICHUNG Inventar`, siehe `inventar-client-abweichung`.

Alle vier gemeldeten Punkte verhindern keinen Run und stehen deshalb unter den optionalen Optimierungen.

### Körperteile beim Client (`opt-koerperteile`)

Stand 11.11.2026, Build `26495302`, zwei Instanzen auf einem PC über die Lobby, Mod mit Spike, `-Godmode`, Seed 20795, zwei
Missionstage. Statische Disassembly der Exe, Speicher beider Seiten nur gelesen.

- **[Belegt, Speicher] Zwei Arten von Stücken.** Beim Gegnertod zeigt der Host zwei verschiedene Dinge:
  - weiße Knochen und rosa Fleischstücke, das ist das Niagara-`FleshVfx` aus `AEnemyBase::ActivateDeathVFX`, siehe
    Aufgabe `opt-blut` (PR #216);
  - den Zerfall der Gegnerfigur in Chaos-Bruchstücke. Das ist dieser Abschnitt.
- **[Belegt, Speicher] Kette des Zerfalls:** `BP_StandardEnemy_C` (auch `BP_FireEnemy_C`) hat in `StartupAbilities` (`+0x708`)
  `BP_GA_EnemyDying_C` (`UEnemyDyingAbility`), dessen `ChaosDestructionCueTag` (`+0x3A8`) `GameplayCue.ChaosDestruction` ist. Den Cue
  bedient `GCB_ChaosActorSpawner_C` (`UChaosDestructionProxyGameplayCue`, `ProxyActorClass` `+0x40` =
  `LonglivingChaosDestructionActor_C`), der Bruchstücke stammen aus `DirectionCharacterChaosDestruction` des Gegners
  (`CharacterChaosDestructionGeometryCollection`). Die Actors sind gepoolt, je Seite hielt der Pool im Test 4 davon.
- **[Belegt, Disassembly] Warum der Client nichts sieht:** Die Dying-Ability läuft nur beim Host, ihr Cue repliziert nicht. Der
  Blueprint-Weg `UGameplayCueFunctionLibrary::ExecuteGameplayCueOnActor` hilft beim Client nicht: Für ein Ziel mit ASC ruft er den Cue
  nur, wenn `AActor::Role` (`+0x168`) `ROLE_Authority` ist, sonst gar nichts. Nur Ziele ohne ASC gehen an
  `UGameplayCueManager::ExecuteGameplayCue_NonReplicated` (`0x4BC58D0`). Diese Funktion holt den GameplayCueManager und ruft dessen
  `HandleGameplayCue(Target, Tag, Executed, Parameters)`, ohne Rollenprüfung.
- **Umsetzung** (`BodyPartPatches.cpp`, `TickBodyParts`, Regeln `BodyPartsRepeated` und `BodyPartsMayShow` in `PatchPolicy.h`, mit
  Tests): Ein Beobachter am vorhandenen ProcessEvent-Hook erkennt beim Client das empfangene `DDCharacterBase.Multi_OnDie` (zuverlässiger
  Multicast) eines `EnemyBase`. Die Mod liest den Tag aus der Dying-Ability der Gegnerklasse und ruft
  `ExecuteGameplayCue_NonReplicated(Gegner, Tag, Parameter)` mit genullten `FGameplayCueParameters` (`0xD8` Byte) und dem Ort des Gegners.
  Danach läuft der native Cue des Clients mit seinem eigenen Pool. Der Host tut nichts zusätzlich. Keine Nachricht, kein Hook, kein
  geänderter Code: Die eigene Patchliste `BodyPart` prüft nur die Signatur der Funktion, ohne passende Signatur bleibt der Zerfall aus.
  Keine `ModVersion`-Erhöhung.
- **Antworten zum neuen Pfad:** Lokal bleibt die ganze Darstellung: Cue, Pool, Physik und Lebensdauer des Clients. Geteilt wird nichts
  Neues, der native Multicast reicht. Es entscheidet weiter der Host über Schaden, Tod, XP und Drops; der Client ruft nur einen
  nicht replizierten Anzeige-Cue. Wiederverwendet wird der bestehende Beobachter-Pfad, ersetzt wird nichts. Ablehnung gibt es nicht;
  Verlust schließt `NetReliable` aus, verpasste Tode bei Join oder Reconnect werden nicht nachgeholt (kosmetisch, nicht getestet).
- **Stabilität:** Aufruf direkt im Ereignis auf dem Game Thread, nur für lebende Gegner (Platz im Objekt-Array, keine Garbage-Flags).
  Derselbe Gegner binnen 1 s wird übersprungen, später nicht, weil gepoolte Gegner erneut sterben. Höchstens 8 Zerfälle je Mod-Takt.
  Beim Weltwechsel vergisst die Mod UFunction und Tags. Jede Gegnerklasse wird einmal aufgelöst, höchstens 16 Klassen.
- **[Belegt, Live-Test 11.11.2026, nur dieser Stand]** Client-Log „Körperteile: Gegnerklasse BP_StandardEnemy_C mit Zerfall-Cue“, dann
  „Client zeigt den Zerfall eines Gegners lokal“. Vorher fehlten beim Client alle Zerfall-Actors (Tabelle oben,
  `visual_state.py` zählt Unterklassen von `EnemyChaosDestructionProxyActor` mit, also auch `LonglivingChaosDestructionActor_C`). Jetzt hält
  der Client wie der Host 4 davon mit Geometrie. Über 20 s je Sekunde gelesen standen die sichtbaren Bruchstücke beider
  Seiten an denselben Orten (Abweichung 0 bis 2 Einheiten, einzelne kamen auf einer Seite einen Messschritt früher). Zweiter Tag nach
  Rundenende und Lager: Tags neu aufgelöst, auch `BP_FireEnemy_C`, unter `!wave` weiter gleiche Orte. Fensterbilder: Der Client zeigt
  dieselben Zombies wie der Host, also keine unsichtbaren Gegner. Keine Absturzberichte, Inventare „vollständig, gleich“, keine
  Takt-Warnung der neuen Liste.
- **[Belegt, Speicher] Die Bruchstücke werden beim Client gezeichnet:** Je Sekunde gelesen hatten die sichtbaren Zerfall-Actors beider
  Seiten eine Geometrie-Komponente mit `bVisible` 1 und ohne `bHiddenInGame`, mit derselben Geometrie in derselben Richtung
  (`GC_BaseChar_frontBackL_Simple` oder `…R_Simple`). Im Fensterbild sind sie zwischen Zombies, Funken und Schrott nicht sicher von
  anderem zu trennen.
- **[Belegt, Bild] Ohne `opt-blut` fehlen Knochen und Fleisch weiter:** Im Bildpaar desselben Augenblicks liegen beim Host weiße und
  rosa Stücke um die Todesstellen, beim Client nur XP-Bälle und Funken. Diese Stücke sind `FleshVfx`, nicht der Chaos-Zerfall.
- **[Belegt, Live-Test 11.11.2026, zusammen mit `opt-blut`]** Für die Abnahme wurde `task/opt-blut` nur lokal und ohne Commit
  dazugenommen, danach verworfen. Bildpaar unter `!wave`: Beide Fenster zeigen Knochen, Fleischstücke und Bruchstücke an denselben
  Todesstellen. Client-Log: „129 Gegnertode beim Client, 129 mit Zerfall, 0 über der Obergrenze“, der Blut-Zähler im selben Moment 130
  von 130. Orte der Bruchstücke auf beiden Seiten gleich (bis 3 Einheiten). Rundenende, Lager, zweiter Tag mit `!wave`: ohne
  Absturzbericht, Inventare „vollständig, gleich“. Beide Aufgaben belegen je einen der vier Beobachterplätze (`AddEventObserver`),
  mit dem Lootbalken sind es drei.
- **Nicht geprüft:** zwei PCs, Reconnect, Join mitten in der Welle, Gegnertypen außer `BP_StandardEnemy_C` und `BP_FireEnemy_C`
  (Bosse). Die Flugrichtung der Stücke: `HitPosition` und `ShotFromDirection` des Gegners replizieren nicht, die Mod gibt dem Cue nur den
  Ort mit. Fehlt einer Gegnerklasse die Dying-Ability mit Tag, meldet das Log „ohne Zerfall-Cue“, und es passiert nichts.

### Steam-Lobby über das Internet (`lobby-live`)

Ausgewertet aus den Mod-Logs beider Sitzungen vom 06.11.2026 (siehe oben), ohne eigenen Termin. Zwei Steam-Konten in zwei Haushalten,
Route jeweils Steam-Relay `fra`, Ping 32 ms.

- **[Belegt] Beitritt nur über die Einladung bis in die MetaBase.** Zweite Sitzung, Client: „Einladung über Steam angenommen“,
  Lobby betreten, P2P über Relay verbunden, „Protokoll: Build, Mod-Version und Gegenrolle bestaetigt“, Tunnel steht, „Welt: MetaBase,
  Client, 2 Spieler“, alles binnen 1,6 s. Der Handshake des [Kontrollkanals](../CONTROL_PROTOCOL.md) ist damit über das Internet
  bestätigt; der Desync-Melder meldete 6 s später `OK` für alle Bereiche. Das deckt auch den ersten Fall von `lobby-auth-live`
  (eingeladener Freund verbindet), die Aufgabe bleibt aber wegen der beiden anderen Fälle offen.
- **[Belegt] Weitere Beitritte.** Zwei Beitritte ohne Einladungsvermerk (Lobby-ID) und einer nach Neustart des Hosts verliefen genauso.
  Auf dem Host-PC der ersten Sitzung stand „Lobby erstellt“, „P2P bereit, nur Lobby-Mitglieder“ und 12 s später der Client über Relay.
- **[Belegt] Host verlässt.** Zweimal „Der Host hat die Sitzung verlassen“ (Grund 1001 `ddcoop`): Der Client trennt im Spiel, landet im
  Hauptmenü und kann sofort einer neuen Lobby beitreten. Ein Beitritt zur geschlossenen Lobby endet mit „Die Lobby gibt es nicht mehr,
  der Host hat sie geschlossen“ ohne Absturz.
- **[Belegt] Host nach Verbindungsverlust.** Erste Sitzung: „Verbindung zum Mitspieler verloren“, danach „Lobby geschlossen: Das Spiel
  ist im Hauptmenü“. Auslöser war allerdings der Absturz des Clients, kein geordnetes Verlassen.
- **Nicht geprüft:** Start über `+connect_lobby` bei geschlossenem Spiel und geordnetes Verlassen des Clients aus Sicht des Hosts. Das
  war der Rest in `lobby-live-rest`, belegt am 07.11.2026, siehe [Lobby-Abnahme](#lobby-abnahme-auf-zwei-pcs-am-07112026-lobby-auth-live-lobby-live-rest).

### Lobby-Abnahme auf zwei PCs am 07.11.2026 (`lobby-auth-live`, `lobby-live-rest`)

Build `26495302`, Mod-Stand `main` `e0fdacd` beim Host, beim Client derselbe Stand plus `lobby-auth-live` (nur Skripte und eine Logzeile,
gleiche Mod-Version). Nur Mod, kein Spike. Zwei Konten in zwei Haushalten, Route Steam-Relay `fra`, Ping 39 bis 44 ms. VitaminStack Host
mit `Start-Session.ps1 -Role Host -Mod -Tunnel Lobby -NoSpike` und **einer** Lobby für alle drei Teile, dieser PC Client. Zeiten in UTC
aus den Mod-Logs beider Seiten. Kein Absturz auf beiden Seiten, der Host lief durchgehend in der MetaBase.

| Teil | Ablauf | Ergebnis |
|---|---|---|
| B: Beitritt und geordnetes Verlassen | Client `-Role Client -Tunnel Lobby -NoSpike -Peer <Lobby-ID>`, dann `Guided-Test.ps1` mit `guided/lobby-abnahme.txt` (5 von 5 ok), „Verlassen“ über das Overlay | 11:33:37 Host: „eingehende Verbindung eines berechtigten Kontos angenommen“, Handshake, MetaBase mit 2 Spielern, Desync `OK`. 11:35:29 Client: Transport beendet, `disconnect`, 0,2 s später Hauptmenü, Overlay „Sitzung verlassen“, Erstellen und Beitreten wieder frei. Host 11:35:35: Grund 1002, „Der Mitspieler hat die Sitzung verlassen“, „Welt: MetaBase, Host, 1 Spieler“, P2-Bindung gelöst, Lobby bleibt offen |
| C: Start über `+connect_lobby` | Client-Spiel geschlossen, `Start-Session.ps1 -Role Client -Mod -Tunnel Lobby -NoSpike -SteamLaunch`. Host lädt über das Overlay ein, der Mensch nimmt die Einladung in Steam an | Steam startete das Spiel aus seiner Installation mit `+connect_lobby <Lobby-ID>`. Client-Log 11:38:54 „Start über Steam-Einladung (+connect_lobby, Kommandozeile)“, 11:38:56 Steam bereit und Beitritt, 11:38:58 P2P über Relay, 11:38:59 „MetaBase, Client, 2 Spieler“, ohne weiteren Klick. Host 11:39:04 berechtigtes Konto angenommen. Danach erneut „Verlassen“: Host 11:41:07 Grund 1002, 1 Spieler, Lobby offen |
| A: Konto außerhalb der Lobby | Client nicht in der Lobby, `-Role Client -Mod -Tunnel Mod -NoSpike -Peer <SteamID64 des Hosts>` | Host 11:42:18 „Verbindung von einem Konto außerhalb der Lobby, warte bis zu 5000 ms auf die Lobby“, 11:42:23 „eingehende Verbindung abgelehnt“. Client: Grund 1005, „Der Host hat die Verbindung abgelehnt: nicht Mitglied seiner Lobby“. Der zweite Versuch (11:42:30) endete gleich, dann Sitzung beendet. Kein „angenommen“, der Host blieb bei 1 Spieler, der Platz frei |

- **[Belegt] Alle drei Fälle von `lobby-auth-live`.** Eingeladener Freund verbindet (Teil C, wie schon am 06.11.), ein Konto außerhalb der
  Lobby bekommt 1005 und keinen Platz (Teil A), der Host trennt nach dem Verlassen der Lobby und gibt den Platz frei (Teile B und C).
  Der Weg über `RevokeAfterMs` (Konto verschwindet aus der Lobby, Verbindung bleibt) lief live nicht, weil „Verlassen“ Transport und Lobby
  zusammen schließt; er bleibt durch `AuthorizationTests.cpp` abgedeckt.
- **[Belegt] `lobby-live-rest`.** Start durch Steam bei geschlossenem Spiel bis in die MetaBase ohne Klick, geordnetes Verlassen zweimal
  mit freiem Platz beim Host, ohne Absturz und ohne Rest-Lobby beim Client.
- **Hinweis zum Werkzeug.** `-SteamLaunch` legt die Mod für den Test in die Steam-Installation, weil Steam nie `PinnedGameDir` startet,
  und läuft dort ohne eigenes `-UserDir`; die Mod speichert trotzdem nur in `SaveGames_DDCoop`. `Stop-Session.ps1` nahm die Mod danach
  wieder heraus. Ein Probelauf ohne Einladung meldete richtig „ohne +connect_lobby“.

### Lager-Edit des Clients mit Reparatur und Aufwertung (`inventar-client-abweichung`)

Lokaler Test am 09.11.2026 (Build 26495302, `Start-Session.ps1 -Role Both -Mod -Tunnel Lobby -NoSpike`), Mensch spielte den Client.

- **[Belegt, Host-Absturz] Zurückrollen schickte Server-RPCs an den Host.** Nach „Edit mit 1 Aufwertungen ungültig, Bearbeitung
  zurückgenommen“ beim Client stürzte der Host rund 0,4 s später ab (`EXCEPTION_ACCESS_VIOLATION reading address 0xf0` im Spielcode,
  Aufruf über den durchgereichten `ProcessEvent`-Hook). `RevertClient` setzte `Phase::Idle` vor `Apply`. Verschachtelte Server-RPCs der
  nativen Inventarfunktionen (zum Beispiel `CharacterEffectManager.*`) liefen dadurch wieder zum Host und nannten die nur beim Client
  vorhandene Aufwertungs-Ausgabe. **Fix:** eigene Phase `Reverting`, in der fremde RPCs verworfen und eigene Inventar-RPCs nur lokal
  laufen; `Idle` erst nach `Apply`. Welche Funktion beim Host las, zeigt der Stapel nicht; nach dem Fix kein Absturz mehr.
- **[Belegt] Ganzes Lager-Edit abgelehnt, Inventar am nächsten Tag zurückgesetzt.** Der Client reparierte ein kaputtes Item (Lighter,
  Pistole) und wertete es im selben Edit auf. Ein verbrauchtes Item übernahm im Edit den Ausgangszustand aus `Session.States`, also
  „kaputt“. Der Host zählte die Reparatur nicht, `CanItemsBeUpgradedTogether` lehnte das bei ihm noch kaputte Item ab, und damit fiel das
  ganze Edit samt Verkäufen und Verschiebungen weg. **Fix:** Der Client merkt sich lokal reparierte Items (`Session.Repaired`) und meldet
  verbrauchte davon als repariert. Der Host bucht solche Eingaben als Reparatur, löscht das Kaputt-Flag nur für die native Prüfung kurz,
  repariert sie vor `UpgradeItems` nativ und bucht den Schrott wie jede Reparatur.
- **[Belegt] Nachtest.** Reparatur und Aufwertung im selben Edit: „Aufwertung 1 geprüft (Ablegen)“, „1 von 1 verkauft, 1 von 1 repariert“,
  „vollständig=true“, danach `Desync: OK … Inventar`. Am nächsten Tag hatte der Client die aufgewertete Waffe. Eine spätere kurze
  `ABWEICHUNG Inventar` fiel in eine offene Airdrop-Auswahl: Beim Client standen die drei lokalen Wahlinstanzen (`IsReward`) im Inventar.
- **Abgegrenzt.** Der dauerhafte Fehlalarm durch die Rasterposition von Items außerhalb des Rucksacks ist mit `opt-desync-pivot` behoben.

### Sekündlicher Ruckler beim Host (`host-lagspike`)

Ein-PC-Test am 09.11.2026 (Build 26495302, `Start-Session.ps1 -Mod -Tunnel Lobby -NoSpike`), Mensch spielte beide Seiten. Gemeldet war
etwa einmal pro Sekunde ein kurzer FPS-Einbruch beim Host, „wie ein Herzschlag“.

- **[Belegt] Ursache: Suchen über das ganze Objekt-Array im Sekundentakt.** Neue Zeitmessung im Game-Thread-Takt
  (`GameThread::SlowScope`, Log `Takt: <Name> hielt den Frame <ms> ms auf` ab 8 ms) zeigte beim Host in der MetaBase rund 75 ms für
  die Patch-Ticks in einem Frame (Karte, Spieler, Projektile, Bewegung) und 25 ms für den Desync-Abgleich. Jeder dieser Abgleiche lief
  einzeln über alle Einträge von `GObjects`.
- **[Belegt] Teuer je Objekt waren drei Dinge:** `Memory::Rva` suchte für `GObjects` und `GNames` bei jedem Zugriff in Adresstabelle und
  Signaturliste (jetzt `Memory::CachedRva`), `IsA` verglich die Klassenkette Namen für Namen als Text (jetzt Ergebnis je Klasse gemerkt,
  geprüft über den Namensindex der Klasse), und `CachedInventory` in `RewardPatches.cpp` verwarf sein Ergebnis bei Inventaren mit
  `Outer == PlayerState` und suchte jedes Mal neu.
- **[Belegt] Sekunden-Abgleiche über `ULevel::Actors`:** Spielerfiguren (`PlayerPatches`, `MovementPatches`), Projektile, Airdrops und
  Kamera/Controller des Clients lesen jetzt die Actor-Liste des Levels (`Objects::ForEachLevelActor`) statt des Objekt-Arrays.
- **Ergebnis:** Beim Host im Run kein Abschnitt mehr über rund 5 ms, der Mensch spürt keinen Ruckler mehr. Unit-Tests bestehen.
- **Rest beim Client:** Fortschritts-Anzeige (Widget-Suche je Sekunde) rund 12 ms und Boss-Leiste rund 10 ms, siehe `opt-client-takt`.

### Charakterwahl in der MetaBase (`charakter-wahl`)

Stand 10.11.2026, Build `26495302`, SDK, Disassembly und Live-Test auf einem PC. Auslöser: Beim Host erscheinen immer dieselben Spielfiguren.

- **[Belegt, SDK]** `UCharacterSelectionManager` (`UAbstractPersistentGameInstanceSubsystem`, `IRunPersistable`) hält `CharacterDefinitions`, `SelectedCharacters` (`TMap<int32, UPlayerCharacterDefinition*>`, Schlüssel Spielerindex) und die SaveGame-Felder `SelectedCharacterID`, `SelectedCharactersJson`. Er lebt in der GameInstance und repliziert nicht. Funktionen: `SetSelectedCharacter(PlayerIndex, Def)`, `GetSelectedCharacter`, `HasExplicitSelection`, `GetUnusedCharacterDefinitionOrRandom(Seed)`, Delegate `OnCharacterSelectionChanged`.
- **[Belegt, SDK]** `UCharacterSelectPanel` kennt zwei Spieler: `SelectedButtonsPerPlayer` (Index -> Knopf), Marker P1/P2 (`SetSelectionChipForPlayer`, `RefreshAllPlayerChips`), `HandleCharacterSelectAuthorityChanged`. Im Spiel wählt P2 am selben PC.
- **[Belegt, SDK]** `UCharacterDefinitionApplier` (Komponente an `ADDCharacter`) hält `CharacterSelectionManager` und `AppliedCharacterDefinition`, `ApplyInitialCharacterDefinition` wendet die Wahl an, `CharacterSelectionChanged(PlayerIndex, Def)` reagiert auf Änderungen. `AWandererManager` zeigt die Figuren in der MetaBase (`SpawnCharacter`, `OnCharacterChanged`, `OnPlayerJoined`).
- **[Belegt, früherer Befund]** Beim Host liefert `GetPlayerIndex` für den Controller des Clients Index 1 ([Remote-P2](#remote-p2-geprüfte-anbindung-und-grenze-der-lokalen-ui)).
- **[Belegt, Disassembly]** Die Vermutung „Index 1 beim Host“ stimmt nicht: Der Applier nimmt den Spielerindex aus `Pawn.Controller.Player` (vfunc `+0x330` des LocalPlayers), ohne LocalPlayer gilt Index 0. Eine Remote-Figur bekommt darum auf jeder Seite die eigene Wahl dieser Seite: beim Host die Figur des Clients, beim Client der Proxy des Hosts. Fehlt der Eintrag, fällt er auf `CharacterDefinitions[0]` zurück. `CharacterSelectionChanged` greift nur, wenn der Controller-Index zum gemeldeten passt, und erreicht eine Remote-Figur nie. Die eigentliche Arbeit macht die interne Funktion `0x5840DF0` (Definition vergleichen, Asset asynchron laden, Rest im Callback). Eine Definition steuert auch Rucksack, Startausrüstung, Loadout-Stufen und Klassen-Override, ist also mehr als Optik.
- **[Belegt]** Betritt die Remote-Figur beim Host die Kapsel eines MetaBase-POI, lief `TriggerCollisionActionForPlayer` mit dem Remote-Controller: kein Panel, aber `IgnoreMoveInput` blieb an beiden Controllern des Hosts stehen, der Host konnte sich nicht mehr bewegen.
- **Umsetzung:** Panel, Marker und Wahl im eigenen Manager bleiben nativ lokal. Jede Seite schickt nur den Namen der eigenen Definition (etwa `CD_BananaPerson`, Kontrolltyp `0x800`, bei Änderung und alle 2 s, damit Verlust, Beitritt und Reise ihn nachholen). Jede Seite wendet die Wahl der Gegenseite mit `0x5840DF0` auf die Remote-Figur an: beim Spawn über einen Hook auf `ApplyInitialCharacterDefinition` (`0x5837220`), danach per Sekunden-Abgleich. Die Spielwerte der Client-Figur rechnet wie bisher der Host, jetzt mit der Definition des Clients. Doppelte Wahl lehnt die Mod nicht ab: Jede Seite entscheidet nur über die eigene Figur, eine gemeinsame Autorität ist dafür nicht nötig. Beim Host übergeht `FilterRemotePoiOverlap` Betreten und Verlassen eines POI durch die Remote-Figur, der Client öffnet das Panel bei sich selbst. Lesewerkzeug: `tools/spike/characters.py <pid>`; `Start-Session.ps1 -RealSave` startet mit einer Kopie des echten Spielstands, weil ein frischer keine Figurenauswahl freigeschaltet hat.
- **Live-Test 10.11.2026, ein PC, zwei Instanzen:** Beide starten mit `CD_PraesidentKnabe`, die Remote-Figur wird beim Spawn mit der Wahl der Gegenseite angewendet. Der Client wählt in der MetaBase `CD_BananaPerson`, rund 0,4 s später wendet der Host sie auf die Client-Figur an, vom Menschen im Bild bestätigt. Der Host blieb beweglich, der Filter griff beim Betreten und Verlassen des POI. **Nicht geprüft:** zwei PCs, Reise und erneuter Beitritt mit gehaltener Wahl, Startausrüstung der gewählten Figur im Run. Rest (behoben in `opt-charakter-takt`): Der Sekunden-Abgleich hielt einmal 10 bis 11 ms den Frame auf (volle Objektsuche nach dem Applier).
- **[Belegt, SDK und Live-Test 11.11.2026] Takt (`opt-charakter-takt`):** `ADDCharacter` hält seine Komponente im Feld `CharacterDefinitionApplier` (`ObjectProperty`, SDK `0x840`). Der Sekunden-Abgleich liest sie darüber per Reflection und prüft sie (lebt, `Owner` ist die Figur, Klasse `CharacterDefinitionApplier`) statt GObjects zu durchsuchen; die alte Suche bleibt nur als Rückfall, falls das Feld fehlt, mit einer Warnung und einmal je Figur. Kein neuer Hook, keine neue Nachricht, keine Protokolländerung. Messung mit vorübergehendem Zeitmesser auf einem PC (zwei Instanzen, `-RealSave`, Wahl beider Seiten `CD_Sherrif`, die des Clients per Speicherschreiben eines Testhelfers auf `CD_BananaPerson` umgestellt): Suche der Remote-Figur über die Level-Akteure höchstens 0,13 ms, Applier lesen höchstens 0,23 ms (erster Aufruf mit Reflection-Auflösung, danach 0,002 ms), Anwenden 0,02 ms. In MetaBase, Run-Start, Reise in `DDDynamic_Map` und erneutem Beitritt (`Test-NetEnd.ps1 -Cases b`) keine Zeile `Takt: Charakterwahl` in beiden Logs. Die Wahl blieb: Nach der Reise wendet der Host `CD_BananaPerson` beim Spawn auf die neue Client-Figur an, nach dem erneuten Beitritt rund 1 s später über den Abgleich („Änderung“), gelesen mit `tools/spike/characters.py`. Kein Absturz, auch nicht während des Ladens ohne Remote-Figur. **Nicht geprüft:** zwei PCs, eine über das Panel gespeicherte Wahl nach Neustart, Startausrüstung der gewählten Client-Figur im Run.

### Endboss erscheint nicht (`endboss-spawn`)

Stand 13.11.2026, Build `26495302`, ein PC mit zwei Instanzen (Lobby über den Tunnel der Mod), Speicherlesen, Frida und Disassembly.
Auslöser: Im [Live-Test vom 13.11.](#live-test-auf-zwei-pcs-am-13112026-livetest-1311) erschien auf der Boss-Karte `MGP_Burger_Boss_Nature` kein Boss.
Offsets: [Boss-Parzelle](../OFFSETS.md#boss-parzelle-endboss-spawn). Lesewerkzeug: `tools/spike/boss_state.py <pid> [<pid>]`.

- **[Belegt] Wann und wodurch:** Der Tag-8-Knoten am Ende der Routenkarte lädt `DDDynamic_Map` mit einem Boss-Profil (hier
  `MGP_Burger_Boss_Nature`, Parzelle `BP_Parcel_BurgerBoss_01_C`, Basis `BP_BossParcel_BASE_C`, Klasse `ABossMapTileParcel`). Die
  Parzelle trägt die Startzone `StartFightZone`, den `BossSelector`, den `NightController` und die Arena. Der Kampf beginnt erst, wenn
  eine Figur die Startzone betritt (`OnBossfightTriggerZoneBeginOverlap`). Der Handler braucht `BossSelector.BossfightSpawnPoint`.
  Diesen Spawnpunkt setzt die Parzelle in `OnMissionStarted`: Der Handler plant einen Timer, dessen Lambda die Selector-Funktion
  `0x58C3370` ruft. Sie wählt den Boss aus `DA_BossSpawnLookup` (hier `BP_SpikeBoss`, „Kugeleis“) und legt dessen Spawnpunkt samt Proxy an.
- **[Belegt] Ursache:** Beim Host zu zweit lief `ABossMapTileParcel::OnMissionStarted` nie (Frida auf `0x59B09A0`), obwohl die
  Parzelle an `GameState.OnMissionStarted` gebunden war. Sie stand als letzter Eintrag in der Liste, `BossfightSpawnPoint` blieb
  null. Betrat eine Figur die Startzone, lief der Overlap-Handler beim Host und brach ohne Spawnpunkt ab. Darum gab es weder Boss noch
  Boss-Zeile im Log. Die Parzelle entsteht mit der Karte und bindet sich erst dann an den Missionsstart. Zu zweit reist der Host per
  `servertravel` statt über den eigenen Ladeablauf des Spiels (`TravelPatches.cpp`), die Mission läuft dann schon, wenn die Karte
  fertig ist. **[Vermutung]** Allein wartet der native Ladeablauf auf die Karte, bevor die Mission startet.
- **Umsetzung:** `MapPatches.cpp` merkt sich beim Host nach `StartMapGeneration` die Welt. Der Sekundentakt sucht höchstens 120 s
  lang die Boss-Parzelle. Läuft die Mission schon (`DDMissionGameState.IsMissionStarted`), fehlt der Spawnpunkt und hat der Kampf
  nicht begonnen, ruft er einmal den nativen Handler `OnMissionStarted` der Parzelle per ProcessEvent. Alles Weitere bleibt nativ:
  Spawnpunkt, Boss, Kampf, Leiste und Tod. Der Boss repliziert über die Engine, eine eigene Nachricht braucht es nicht. Allein
  (Standalone) und beim Client ändert sich nichts.
- **Live-Test 13.11.2026, ein PC, zwei Instanzen:** Route über acht Tage bis zum Boss-Knoten. Host-Log: „Boss: Parzelle hat den
  Missionsstart verpasst, Host holt ihn nach“, eine Sekunde nach dem Erzeugen der Karte. Danach steht `BP_SpikeBossSpawnPoint_C`
  mit `SpawnedBoss` beim Host, der Boss `BP_SpikeBoss_C` repliziert zum Client (Rolle 1). Die Host-Figur läuft per Tastendruck in die
  Startzone. Der Host zeigt das Boss-Intro „Kugeleis“, beide zeigen „Besiege den Boss!“ mit 80.000 HP, der Boss bewegt sich bei beiden.
  `!bossdmg 30000` beim Host senkt die Leiste bei beiden auf 40.000, nach weiteren Treffern stirbt der Boss. Der Host zeigt „Quest
  abgeschlossen – Burgerladen zerstört“, Bombenteil und Vergeltungsstufe, beim Client verschwindet der Boss. Nach dem Rundenende
  zeigt der Host „Du hast gewonnen!“ (Bosskills 1), der Client folgt ins Lager. Kein Absturz.
- **Gescheitert:** Ein direkter Aufruf der Selector-Funktion `0x58C3370` per Frida aus dem Overlap-Hook endete in einer Zugriffsverletzung.
  Ein Aufruf von ProcessEvent per Frida aus einem ProcessEvent-Hook ließ den Host abstürzen. Die Mod ruft den Handler deshalb im eigenen
  Game-Thread-Takt. Die Suche nach der nativen Bindestelle über den statischen FName `OnMissionStarted` (`0x4AC558E0`) fand keinen Leser im Code.
- **Nachtrag ([`boss-client-einfrieren`](#stillstand-des-clients-nach-dem-bosstod-boss-client-einfrieren)):** Die acht Anfragen im
  TimescaleManager des Clients waren verwaiste Reste der Rundenenden, der Client räumt sie jetzt nach jeder Reise ab. Der hier
  gemeldete Stillstand nach dem Bosstod ließ sich nur als replizierte Pause der Abschlusstafel des Hosts nachstellen, die mit dem
  Schließen der Tafel endet; ob am 13.11. mehr dahintersteckte, ist offen (Bestätigungstest ausstehend).
- **Nicht geprüft:** zwei PCs, die Karten `MGP_Burger_Boss_City` und `MGP_HQ8_Boss` (HQ-Endboss nach drei Bossen,
  `NumBossesBeforeEndBoss` 3), ein echter Kampf ohne `!bossdmg`, eine Niederlage im Bosskampf und der Endlosmodus.

### Hinweis beim Client, wenn der Host die Welt anhält (`opt-boss-tafel-client`)

Stand 21.11.2026, Build `26786272`, ein PC mit zwei Instanzen (Mod und Spike, Lobby über den Tunnel der Mod, Godmode), Kartenprofil
`MGP_Burger_Boss_Nature`, alles ohne Maus und Tastatur. Werte mit `tools/spike/pause_state.py`, das Hinweisfenster über die
Fensterliste des Client-Prozesses (Klasse `DDCoop.Notice`, Bild per `PrintWindow` nur aus diesem Fenster).

- **[Belegt] Zustand des Clients während der Tafel.** Der Host hält eine Zeitanfrage (`WP_EndGameUnlockSummaryPanel_C`,
  Priorität 1000, Pause), sein `PauserPlayerState` repliziert. Der Client hat dabei 0 Zeitanfragen, kein offenes Pausemenü und keine
  UI-Sitzung. Derselbe Zustand entsteht bei jeder Pause, die nur der Host hält (geprüft mit dem Konsolenbefehl `pause` beim Host).
- **[Belegt] Die Tafel öffnet beim Einsammeln, nicht beim Tod.** Der tote Boss lässt `BP_StoryItem_BASE_C` (und `BP_MemoDrop_C`)
  fallen. Stand die Host-Figur abseits, kam in zwei geprüften Läufen bis 12 s nach dem Tod keine Tafel und keine Pause; nach
  `!shop to <x> <y>` auf den Ort des Teils öffnete sie innerhalb von 7 s (ein Lauf). **[Vermutung]** Die Angabe „rund 3 s nach dem
  Bosstod“ unten galt für eine Figur neben dem Boss, die das Teil gleich einsammelt.
- **Warum nicht die Tafel selbst.** Der Client hat eine eigene Instanz, aber sie ist nicht anzeigbar, ohne dass er eigene Autorität
  bekäme: Die Klasse pausiert, solange sie offen ist (`pause_while_open`), sie bräuchte also eine eigene Zeitanfrage des Clients und
  fünf- bis sechsmal „Fortsetzen“ von ihm, und ihr Inhalt (`DisplaySummary`, 168 Byte Parameter) kommt aus dem Fortschritt des
  Hosts. Ein natives HUD-Element für freien Text fand sich nicht: `TimedMessagePopup.SetMessage(Text, Dauer)` gibt es nur im
  Inventar-Panel (`UpperWarningMessage`, `LowerWarningMessage`), `PopupSubsystem` und `NewUnlockMessageSubsystem` öffnen Panels mit
  Knöpfen.
- **Umsetzung, alles lokal, keine Nachricht, kein Wire-Format.** `Sync::Pause::RemotePauseNotice` (`PauseState.h`) entscheidet
  allein aus dem replizierten Zustand: Welt pausiert (Pauser gesetzt oder Zeitfaktor 0), aber weder eigenes Pausemenü noch eigene
  Zeitanfrage (`Game::Pause::ActiveTimeRequests`, nur gelesen) noch eine eigene offene Auswahl (Airdrop oder Belohnung, die die Mod
  dem Client selbst zeigt, `Game::Rewards::ClientReadyState`); dort sieht der Client sein Panel und muss selbst wählen. Nach 1 s zeigt das Overlay der Mod „Der Host hat das Spiel
  angehalten“ in einem eigenen kleinen Fenster oben in der Mitte des Spielbilds (`src/UI`, unabhängig von F8, nie aktivierbar,
  Klicks gehen ans Spiel). Der Client fordert keine Zeit an und drückt nichts; Ende der Pause, Weltwechsel und Trennung nehmen den
  Hinweis sofort weg. Der Hinweis gilt für jede Pause des Hosts (Tafel, Pausemenü, Airdrop-Auswahl), nicht nur für den Boss.
- **[Belegt] Messung.** Tafel offen: Hinweis beim Client sichtbar (325 × 37 bei 237/90 im Spielbild 800 × 450, Text wie oben),
  beim Host nie; Client durchgehend 0 Zeitanfragen; das Hinweisfenster war nie im Vordergrund. Nach sechsmal „Fortsetzen“ beim Host
  (Knopf-Ereignis per `!shop call`) Pauser bei beiden leer und Hinweis weg. Log des Clients: „Pause: Hinweis beim Client, der Host
  hält die Weltzeit an“ 1,0 s nach „Weltzeit angehalten“, „Hinweis beim Client weg“ im selben Takt wie „Weltzeit läuft“. Dasselbe
  mit `pause` in der Konsole des Hosts. Keine Abstürze.
- **Grenzen.** Der Hinweis ist ein Fenster über dem Spiel, kein HUD-Element: nur im Fenster- und randlosen Modus, nicht im
  exklusiven Vollbild, und nicht mit `overlay_enabled=false`. Ein Bild des Spielfensters (`PrintWindow`) enthält ihn nicht. Er sagt
  nicht, warum der Host pausiert.
- **[Belegt] Level-up pausiert nicht.** Drei Level-ups in Folge (Dev-Knopf „Spawn XP“ beim Client per Fensternachricht, Level 4
  bis 7): bei Host und Client kein Pauser, keine Zeitanfrage, keine UI-Sitzung, kein Hinweis.
- **Nicht geprüft:** zwei PCs, die Tafel über die echte Route, eigenes Pausemenü des Clients während einer Host-Pause und
  Weltwechsel (beides nur Unit-Tests), eine offene Airdrop-Auswahl des Clients (Bedingung nur im Code, die Auswahl lässt sich ohne
  Eingabe nicht öffnen), Pausemenü und Airdrop-Auswahl des Hosts (nur `pause` in der Konsole), andere
  Bildschirmskalierung, Spielton (keine Audiositzung gefunden).

### Stillstand des Clients nach dem Bosstod (`boss-client-einfrieren`)

Stand 19.11.2026, ein PC mit zwei Instanzen (Lobby über den Tunnel der Mod, Godmode), beide Builds (`26495302`, `26669225` über eine
Worktree-eigene `config/Local.props`). Kartenprofil `MGP_Burger_Boss_Nature` per `DDCOOP_TEST_MAP_PROFILE`, Run über die echte Route,
alles ohne Maus und Tastatur: Run-Start und Routenknoten wie in [Gezielt in eine Karte](../TESTING.md#gezielt-in-eine-karte), Kampf mit
`!shop trigger` und `!bossdmg 30000`, Tafel des Hosts über das Knopf-Ereignis
`BndEvt__WP_EndGameUnlockSummaryPanel_ContinueButton_…` (`!shop call`), Rundenübersicht über
`BndEvt__WP_Round_Stats_ContinueButton_…`, Lager mit `!shop confirm <n>` am Panel unter `WI_BusScreen_C`. Werte mit
`tools/spike/pause_state.py`, das jetzt jede Zeitanfrage mit Anfragendem, Priorität und Pause listet. Offsets:
[Zeitanfragen](../OFFSETS.md#zeitanfragen-und-weltzeit-boss-client-einfrieren).

- **[Belegt] Ursache der Anfragen beim Client.** `FinishMission` legt bei Host und Client je zwei Anfragen an: `GS_DDMissionState_C`
  (Priorität 20, Pause) und `WP_Round_Stats` (Faktor 0, Priorität 0). Der Host räumt sie in der Umleitung der Reise ab („Reise:
  Zeitanfragen abgeräumt 2 -> 0“, `TravelPatches.cpp`), nativ macht das der Ladestart. Der Client reist dem Host nur nach und lief an
  beidem vorbei: Die Anfrage der Rundenübersicht verschwand mit dem Widget, die des alten GameState blieb. Gemessen in zwei Läufen:
  nach der Reise zu Tag 2 hält der Host 0, der Client 1 Anfrage (Priorität 20, Pause, Anfragender zerstört), bei 2 Plätzen und
  1 freien. **[Folgerung]** Jedes Rundenende legt zwei Einträge hinter die verwaisten und gibt einen wieder frei; nach n Rundenenden
  ohne Neuwahl stehen n + 1 Plätze mit 1 freien da. „1 von 9“ vom 13.11. heißt dann: acht Rundenenden, acht verwaiste Einträge,
  keine lebende Anfrage beim Client und keine Neuwahl an dem Tag. Der Manager des Clients hielt die Zeit also nicht selbst an.
- **[Belegt, Disassembly `26495302`] Was eine verwaiste Anfrage anrichtet.** Der Manager wählt verwaiste Einträge nie aus: Die Suche
  nach der besten Anfrage (`0x46A5F70`) prüft jeden Weak-Zeiger und entfernt ungültige. `RemoveRequest` (`0x46A5920`) stellt die Zeit
  aber nur wieder her (Standardanfrage bei `+0x9C`), wenn die Liste danach leer ist. Liegt noch ein verwaister Eintrag darin, ruft es
  die Neuwahl (`0x46A6160`); findet die keine gültige Anfrage, kehrt sie zurück, ohne Faktor und Pause zurückzusetzen. Beim Client
  bleibt dann der Zustand der zuletzt entfernten Anfrage stehen. Die erste Neuwahl räumt die verwaisten Einträge auch ab, der Fehler
  trifft also höchstens einmal je Karte. **[Vermutung]** Sichtbar wird er nur, wenn der Host den Wert nicht ohnehin neu repliziert:
  Bei Airdrop und Pausemenü ändert der Host `TimeDilation` und `PauserPlayerState` selbst, die Replikation überschreibt dann den
  Client. Ein Fall, in dem der Client so sichtbar hängen bleibt, ist nicht gemessen.
- **Umsetzung.** Der Client ruft nach jedem Weltwechsel einmal das native `UTimescaleManager::ClearAllRequests` mit leerer
  Ausnahmeliste (`Game::Pause::ClearTimeRequests`, Entscheidung in `Sync::Pause::TravelCleanup`), also denselben Weg wie Ladestart
  und Host. Lokal bleibt alles, es gibt keine Nachricht und keine Protokolländerung. Die erste Welt nach dem Start zählt nicht, eine
  kurz nicht lesbare Welt ist kein Wechsel, ohne Anfragen gibt es keinen Aufruf, nach 30 s ohne erreichbaren Manager gibt der Client
  auf. Log beim Client: „Pause: Client räumt nach der Reise 1 Zeitanfrage(n) der alten Welt ab“.
- **[Belegt] Vorher und nachher.** Vorher (`26495302`, zwei Läufe): Client nach der Reise zu Tag 2 mit 1 Anfrage. Nachher: nach den
  Reisen zu Tag 2 und Tag 3 hält der Client 0 Anfragen, die Logzeile steht je Reise einmal da. Auf `26669225` dasselbe für die Reise
  zu Tag 2; die Rundenende-Anfragen beider Seiten dienten dort als Kontrolle der Offsets.
- **[Belegt] Sitzungsende mit dem Abräumen.** `Test-NetEnd.ps1` (`26495302`, alle Fälle: Host verlässt, Client verlässt,
  Neubeitritt per Lobby-ID, Client beendet und neu gestartet, Host beendet) bestanden, keine Abstürze. Der Weltwechsel beim
  Neubeitritt löst das Abräumen aus; Anfragen lagen dabei nicht vor, es gab also keinen Aufruf und keine Logzeile.
- **[Belegt] Der Stillstand selbst ist die Pause des Hosts.** Rund 3 s nach dem Bosstod öffnet der Host die Abschlusstafel
  `WP_EndGameUnlockSummaryPanel_C` („Quest abgeschlossen“, dann Bombenteil, Vergeltungsstufe, Geländeart) mit einer Anfrage
  Priorität 1000, Pause. `PauserPlayerState` repliziert zum Client, dessen Welt steht ohne eigene Anfrage und ohne Tafel, bis der
  Host die Tafel schließt (fünf- bis sechsmal „Fortsetzen“). Gemessen nach dem Fix an `UWorld.TimeSeconds` über 2 s (`26495302`,
  Ballerina an Tag 3): Tafel offen bei beiden +0,00, danach bei beiden +2,00. Vor dem Fix zeigte derselbe Ablauf an Tag 2 dasselbe
  am Pauser (`pause_state.py`: beim Client gesetzt, nach der Tafel bei beiden leer). Der Client hat eine eigene Instanz der Tafel,
  zeigt sie aber nicht. Das ist dieselbe Regel
  wie bei Pausemenü und Airdrop des Hosts: Der Host entscheidet über die Weltzeit. Die fehlende Tafel beim Client steht als
  `opt-boss-tafel-client` in der [TODO](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues).
- **[Belegt] Die Missionsuhr bleibt nach dem Bosstod bei beiden stehen** (`SecondsSinceMissionStart` 51 bei Host und Client über
  5 s), auch wenn die Welt wieder läuft. **[Vermutung]** Das ist natives Verhalten der Boss-Karte; ein Vergleich im Einzelspiel fehlt.
- **Ein dauerhafter Stillstand nur beim Client ließ sich nicht nachstellen.** In drei Bosstoden mit Tafel (Kugeleis direkt per
  `-Map`, Frankenstein an Tag 2 mit verwaister Anfrage, Ballerina an Tag 3 mit Fix) lief der Client weiter, sobald der Host seine
  Tafel geschlossen hatte. **[Vermutung]** Am 13.11. stand der Client während der Tafel des Hosts; ohne Gegner und ohne Eingabe am
  Client und bei stehender Uhr sah das danach weiter wie ein Stillstand aus. Offen bleibt der Widerspruch zum damaligen Bericht („Host
  spielt weiter“, „erst das Rundenende löst ihn“): Die Mod-Logs jenes Laufs liegen nicht mehr vor, die Weltzeit beider Seiten ließ
  sich nicht nachlesen. Die Aufgabe wartet darum auf einen Bestätigungstest über die echte Route bis zum Boss-Knoten.
- **Nebenbefunde.** Stirbt der Boss noch im Intro durch sehr hohen Testschaden (`!bossdmg 400000` kurz nach `!shop trigger`), bleibt
  er mit 0 HP stehen und die Tafel erscheint nicht. Öffnet eine Figur beim Bosstod eine Airdrop-Kiste, hält deren Auswahl die Pause;
  sie lässt sich ohne Eingabe nicht abschließen (`!shop confirm`: „Bestätigen ohne Wahl“), zwei Läufe endeten dort. Die Tabelle
  [Laden, Zeitanfragen und Busplatz](../OFFSETS.md#laden-zeitanfragen-und-busplatz-testumgebung) nennt für `ClearAllRequests` und
  `RequestTimescale` Adressen, die auf `26495302` nicht passen (`0x46A5980` liegt mitten in `RemoveRequest`).
- **Nicht geprüft:** zwei PCs, ein Run über acht Tage bis zum echten Boss-Knoten, Bosstod mit Tafel auf `26669225` (dort kam die
  Airdrop-Auswahl dazwischen), ein Fall, in dem die verwaiste Anfrage den Client sichtbar festhält, die Rückkehr in die MetaBase
  nach dem Run-Ende, Latenzprofil, Spielton (nicht stummgeschaltet, kein Ton geprüft).

### Phasen und Kampfstart der Boss-Leiste beim Client (`opt-boss-phasenleiste`)

Stand 21.11.2026, Build `26786272`, ein PC mit zwei Instanzen (Mod und Spike, Lobby über den Tunnel der Mod, Godmode), Kartenprofil
`MGP_Burger_Boss_Nature` per `DDCOOP_TEST_MAP_PROFILE` und `-Map /Game/Maps/DDDynamic_Map`. Alles ohne Maus und Tastatur: Kampf mit
`!shop trigger`, weitere Bosse mit `!bossfight <Name>`, Schaden mit `!bossdmg`, Werte aus dem Speicher beider Instanzen
(`tools/spike/boss_hp.py` zeigt jetzt Wert und Kennzeichen des Objectives und die Tags je Boss), Bilder per `Game-Input.ps1 shot`.
Offsets: [Phasenbezogene Boss-Leiste](../OFFSETS.md#phasenbezogene-boss-leiste-opt-boss-phasenleiste).

- **[Belegt] Der Befund.** Ballerina in Phase 1, dasselbe Bild beider Fenster: Host „148.650/150.000“, Client „298.650/300.000“.
  Beim SpikeBoss zeigen beide die vollen HP. `bUseAlternateBar` ist bei beiden Bossen gesetzt und nicht der Unterschied; die
  Vermutung aus `opt-endboss-leiste` (Rechnung über die `BossComponent` mit Zustand nur beim Host) trifft nicht zu.
- **[Belegt, Disassembly] Ursache.** `BossfightSpawnPoint::StartBossObjective` legt das Objective ohne Autostart an, kopiert sein Feld
  `IsObjectivePhaseBased` in ein nicht reflektiertes Byte des Objectives (`+0x98`), meldet dann den Boss an und startet es. Gemessen:
  Host-Objective der Ballerina und des Frankenstein `1`, des SpikeBoss `0`; das vom Client angelegte Objective hatte immer `0`. Mit
  dem Kennzeichen führt der Host im Objective die HP über der Untergrenze der laufenden Phase (`CurrentValue` 149.775 bei 299.775
  HP, `MaxHealth` bleibt 300.000), und die Anzeige rechnet den Nenner selbst aus den Marken.
- **[Belegt] Woher der Client das Kennzeichen bekommt.** Er hat keinen Spawnpunkt und keine Spawnpunkt-Klasse geladen, und
  `EnemyBase.Type` ist bei ihm leer (repliziert nicht). Die Tabelle `DA_BossSpawnLookup` und alle sechs `EnemyType`-Assets der
  Bosse sind bei ihm aber geladen. Jeder Eintrag (`FBossSpawnInfo`) nennt `BossEnemyType` und `SpawnPointClass`; der `EnemyType`
  nennt in `EnemyBlueprint` die Klasse des Bosses. Der Client sucht so zur Klasse des replizierten Bosses die Spawnpunkt-Klasse,
  lädt sie (nur die Klasse, kein Actor) und liest `IsObjectivePhaseBased` aus ihrem Vorgabeobjekt.
- **Umsetzung (`BossBarAdapter.cpp`, `BossBarPolicy.h`), alles lokal, keine Nachricht, kein Wire-Format.** Beim Anlegen setzt der
  Client das Kennzeichen wie der Host vor `AddBossEnemy`. Bei phasenbezogenen Bossen setzt er als Wert die HP über der Untergrenze
  der Phase (`PhaseOf`), die Phase folgt allein aus den replizierten HP und den `PhaseMarkers` des Objectives. Steht der Boss genau
  auf einer Marke, läuft schon die nächste Phase (der Host hält die HP beim Wechsel an der Marke fest), der Wert ist darum nie unter
  1. Findet der Client keinen Eintrag, bleibt es bei der Leiste über die vollen HP.
- **[Belegt] Kampfstart.** Der Boss trägt vor dem Kampf bei Host und Client die Tags `State.Pause`, `State.Invincible` und
  `GameplayCue.State.Invincible` (das ASC repliziert die Tags, aktive Effekte beim Client 0). 2 s nach `TriggerBossfight` kommt
  `State.AnimationInProgress` dazu, nach 6 s sind `State.Pause` und `State.Invincible` weg. Der Host legt sein Objective mit
  `TriggerBossfight` an, zeigt während der Intro-Kamera aber kein HUD. Der Client legt die Leiste jetzt erst an, wenn `State.Pause`
  fehlt oder der Boss schon Schaden hat (`BossFightStarted`); sind die Tags nicht lesbar, wie bisher sofort. Eine bestehende Leiste
  bleibt. Netz-RPCs gibt es an Boss, `BossComponent`, Spawnpunkt und GameState keine; `Actor.Children` des Bosses wechselt beim
  Trigger nur wegen eines Projektils (`BP_BarrageProjectile_C`).
- **[Belegt] Nachmessung, Wert des Objectives bei Host und Client je Schritt gleich** (Client folgt im Sekundentakt):

  | Boss | Kennzeichen | Schritte (HP → Wert bei Host und Client) |
  |---|---|---|
  | SpikeBoss (0,5) | nein | 80.000 → 80.000; 50.000 → 50.000; 40.000 → 40.000; Tod, Leiste entfernt |
  | Ballerina (0,5) | ja | 299.998 → 149.998; 269.968 → 119.968; 209.965 → 59.965; 179.965 → 29.965; 150.000 → 150.000; 120.000 → 120.000; Tod, Leiste entfernt |
  | Frankenstein (0,65) | ja | 120.000 → 42.000; 89.992 → 11.992; 78.000 → 78.000; 48.000 → 48.000 |

  Bilder beider Fenster: Ballerina Phase 1 „59.967/150.000“, Phase 2 „120.000/150.000“ bei Host und Client. In Phase 2 zeigt der
  Host also die HP über dem Umfang der Phase, nicht über dem Maximum. Vor dem Kampf zeigt der Client keine Leiste mehr (Log
  „Boss-Leiste: wartet, Boss da, Kampf läuft noch nicht (State.Pause)“), sie entstand bei Ballerina und Frankenstein je 9 s nach dem Erscheinen des Bosses (Zeit der Logzeilen).
  Bildfolge beim SpikeBoss ab `!shop trigger`: Host nach 3,7 s noch Intro-Kamera, nach 4,9 s Leiste (grau, unverwundbar), nach 6,0 s
  rot; Client nach 5,4 s ohne Leiste, nach 6,5 s mit Leiste (angelegt 5,2 s nach dem Trigger). Der Client folgt dem Host also um
  rund eine Sekunde (Sekundentakt des Adapters). Die graue Stufe zeigt er nicht, und bis zum ersten Wert steht rund 3 s „0/0“ über
  seiner Leiste (Wartezeit nach dem Anlegen aus `gegner-alle`, nicht verkürzt).
- **Nebenbefunde.** Das Laden der Spawnpunkt-Klasse verlängert das Anlegen von rund 17 auf rund 40 ms, einmal je Boss. Der
  Sekundentakt der Leiste meldet bei vielen Gegnern rund 8 ms („Takt: Boss-Leiste hielt den Frame … auf“), das stand schon vor dieser
  Änderung im Log (Lauf mit `main`). Der Host zeigt unter der Leiste einen zweiten, kleinen Balken, der beim Client fehlt (nicht
  untersucht). Ein Byte bei `+0xD8` des Objectives ist beim Host im Kampf 0, beim Client 1 (Bedeutung offen, kein sichtbarer
  Unterschied). `!bossdmg` traf bisher auch zerstörte Bosse, die im Objekt-Array stehen bleiben, und Schaden während eines
  Phasenwechsels verfällt; der Befehl überspringt zerstörte Bosse jetzt.
- **Nicht geprüft:** zwei PCs, der Boss über die Routenkarte, Beitritt mitten im Kampf (nur Unit-Tests: Phase aus den HP),
  BlobBall, LazyBoss und HQ-Endboss (zwei Marken, nur Unit-Tests), ein Boss ohne `State.Pause` vor dem Kampf, Latenzprofil,
  Spielton (keine Audiositzung der Spielprozesse gefunden, nichts stummzuschalten).

### Boss-Leiste aller Bosse beim Client (`opt-endboss-leiste`)

Auslöser: Im [Live-Test vom 17.11.](#live-test-auf-zwei-pcs-am-17112026-livetest-1711) hatte der Endboss (Log: `BP_BallerinaBoss_C`) beim
Client keine Leiste. Gemessen am 18.11.2026 auf einem PC mit zwei Instanzen, beide Builds (`26669225` über eine Worktree-eigene
`config/Local.props`, `26495302`), Kartenprofil `MGP_Burger_Boss_Nature` per `DDCOOP_TEST_MAP_PROFILE`. Der native Kampf startet mit dem
neuen Spike-Befehl `!shop trigger` (`TriggerBossfight` am vorhandenen Spawnpunkt, ein Teleport in die Startzone löst ihn nicht aus), weitere
Bosse mit `!bossfight <Name>`, Schaden mit `!bossdmg`. Werte mit dem neuen `tools/spike/boss_hp.py` (HP je Boss und Attributsatz,
Objectives), Bilder per `Game-Input.ps1 shot`.

- **[Belegt] Absturz beim zweiten Anlegen.** `BossBarAdapter::Create` suchte die Klasse mit `FindObject("DD_BaseBossObjective_C", "")`.
  Jede Objective-Instanz heißt ebenfalls so (nur mit Nummer). Ab dem zweiten Anlegen fand die Suche eine Instanz,
  `CreateAndStartObjective` bekam sie als Klasse und der Client stürzte ab: Lesen von `0xD8`, Stack `+163b33f`, `+58deda1`, `+56bac4b`
  (`26669225`), nachgestellt mit SpikeBoss und danach Ballerina. Derselbe Stack wie bei `boss-karte-absturz` (dort `26495302`,
  `+163b33f`, `+58de4b1`, `+56ba4bb`), siehe [Offsets](../OFFSETS.md#boss-leiste-aller-bosse-opt-endboss-leiste). Jetzt sucht der Adapter
  die Klasse nur im Paket `/Game/DDSurvivors/Blueprints/Objectives/DD_BaseBossObjective`; danach liefen auf `26669225` vier und auf
  `26495302` drei Leisten nacheinander ohne Absturz. **[Vermutung]** Das ist auch die Ursache von `boss-karte-absturz` (zweites „lege
  Objective an“ ohne „lokal angelegt“); dessen Abnahme (dreimal Boss-Karte über den normalen Kartenwechsel) ist nicht geprüft.
  **Nachtrag 21.11.2026:** per Gegenprobe auf `26786272` belegt und die Abnahme gemessen, siehe
  [Absturz beim Betreten der Boss-Karte](#absturz-beim-betreten-der-boss-karte-boss-karte-absturz).
- **[Belegt] Ein früheres eigenes Objective sperrte jede weitere Leiste.** Der Adapter merkte sich nur das zuletzt entfernte Objective;
  das vorletzte galt als „fremd“, und `TickBossBar` brach still ab (gemessen: nach SpikeBoss und Ballerina keine Leiste mehr für
  Frankenstein, Lazy und BlobBall). Jetzt merkt er sich alle eigenen Objectives, auch über das Zurücksetzen bei Reisen hinweg.
- **[Belegt] Mehrere Bosse gleichzeitig.** Auf `MGP_HQ8_Boss` steht der HQ-Endboss schon vor dem Kampf; ein zweiter Boss bekam dessen
  Leiste mit den eigenen HP (Phasenmarken des HQ-Bosses, Werte der Ballerina). Jetzt bleibt die Leiste bei ihrem Boss, und ohne Leiste
  wird ein lebender Boss mit Schaden bevorzugt (`PickBoss`). Der LazyBoss bleibt bei 0 HP als Actor stehen; vorher legte der Client
  dafür jede Sekunde eine neue Leiste an und entfernte sie wieder, jetzt zählen nur Bosse mit HP über 0.
- **[Belegt] Ergebnis je Boss** (Client-Leiste entsteht, Wert folgt den Boss-HP bis zum Tod, Leiste wird entfernt, kein Absturz):
  SpikeBoss nativ auf beiden Builds (80.000, 53.323, 40.000, 13.323, Tod; Objective-Wert von Host und Client bei jedem Schritt
  gleich), danach in derselben Sitzung auf `26669225` Ballerina (300.000 bis 49.990, Tod) und Frankenstein (120.000 bis 37.990, Tod),
  jeweils mit „Boss weg, Leiste entfernt“. HQ-Endboss auf `26669225`: Leiste mit 5.000.000, folgt den HP, kein Tod (`!bossdmg` wirkt
  dort kaum). Auf `26495302` nach dem SpikeBoss die Ballerina: Leiste mit 300.000, folgt den HP (299.998 bis 299.973); `!bossdmg` wirkte
  in diesem Lauf nicht, darum kein Tod. LazyBoss (`26495302`, 370.000 bis 0) und BlobBall (250.000) bekamen im Lauf vor dem letzten Fix
  je eine Leiste; die Wahl ohne Bosse mit 0 HP ist danach nur durch Unit-Tests belegt.
- **[Belegt] Die Zahl über der Leiste weicht bei manchen Bossen ab.** Der Host zeigt bei Ballerina, Frankenstein, BlobBall und HQ-Endboss
  in der ersten Phase nur die HP über der Phasenmarke (Ballerina 47.363/150.000 bei 197.363 von 300.000 HP, Frankenstein 42.000 bei
  120.000, HQ 999.460 bei 4.999.460), ab der nächsten Phase die vollen HP. Beim SpikeBoss zeigt er in beiden Phasen die vollen HP. Der
  Client zeigt immer die vollen HP über dem Maximum. Ein Aufruf von `DDBossObjective.OnPhaseChanged` beim Client und eine eigene
  Phasenrechnung aus `PhaseMarkers` änderten den Nenner der Anzeige nicht bzw. trafen den SpikeBoss falsch und wurden wieder entfernt.
  **[Vermutung]** Der Host rechnet den Wert über die `BossComponent` (etwa `CalculateMaxHealthForCurrentPhaseInterval`) mit Zustand,
  den nur er hat. Neue Aufgabe `opt-boss-phasenleiste`.
- **[Belegt] Die Leiste des Clients erscheint vor dem Kampf.** Sobald der Boss repliziert ist, legt der Client sie an; der Host erst mit
  `TriggerBossfight`. Ein repliziertes Merkmal für „Kampf läuft“ fand sich nicht (`BossComponent` und `DDEnemyAttributeSet.Phase` sind
  vor und nach dem Start gleich). Gehört zu `opt-boss-phasenleiste`.
- **[Belegt] Nebenbefund, ohne Mod-Rahmen:** einmal stürzte der Client beim Tod des LazyBoss bzw. Phasenwechsel des BlobBall ab
  (Ausführung an einer Adresse außerhalb der Exe, Stack `+12c751a`, `+12df24b`, `+5877d53`, …, `26669225`), nicht wiederholt.
- **Der Live-Befund selbst ist nicht nachgestellt.** Im Client-Log vom 17.11. steht keine einzige Zeile „Boss-Leiste:“, obwohl der
  Adapter lief. Er hat in dem Prozess also nie ein Objective angelegt; die drei Fehler oben (zweites Anlegen, altes eigenes Objective,
  mehrere Bosse) scheiden als Ursache dieses Befunds aus. Auf einem PC bekam die Ballerina auf beiden Builds eine Leiste. Übrig bleiben
  die stillen Ausstiege: ein fremdes Objective, nicht lesbare Boss-HP oder keine Anzeige mit Subsystem. Der Adapter meldet jetzt jeden
  davon einmal je Wechsel („Boss-Leiste: wartet, …“, „Klasse … erbt nicht von BP_BossEnemy_C“). Der nächste Live-Test muss diese Zeile
  aus dem Client-Log festhalten.
- **Nicht geprüft:** zwei PCs, der Boss über die Routenkarte, Join mitten im Kampf, Tod von HQ-Endboss, LazyBoss und BlobBall mit dem
  letzten Stand, Tod der Ballerina auf `26495302`, eine Boss-Leiste nach einer Reise in eine zweite Karte.

### Absturz beim Betreten der Boss-Karte (`boss-karte-absturz`)

Stand 21.11.2026, Build `26786272`, ein PC mit zwei Instanzen (Lobby über den Tunnel der Mod, Godmode), `main` `a2395e2`. Auslöser:
der Absturz des Clients im [Live-Test vom 13.11. abends](#live-test-auf-zwei-pcs-am-13112026-abends-livetest-1311-abend). Kartenprofil
`MGP_Burger_Boss_Nature` per `DDCOOP_TEST_MAP_PROFILE`, Run über die echte Route ohne Maus und Tastatur, siehe
[Gezielt in eine Karte](../TESTING.md#gezielt-in-eine-karte). Jeder Tag lädt so die Boss-Karte, der Boss (`BP_SpikeBoss_C`, 80.000 HP)
repliziert rund eine Sekunde nach der Karte. Werte mit `tools/spike/boss_hp.py`, Bilder per `Game-Input.ps1 shot`. Am Code der Mod
ändert diese Aufgabe nichts.

- **[Belegt] Ursache des Absturzes ist die Klassensuche, die [`opt-endboss-leiste`](#boss-leiste-aller-bosse-beim-client-opt-endboss-leiste)
  behoben hat.** Gegenprobe auf `26786272`: derselbe Ablauf mit der alten Zeile `FindObject("DD_BaseBossObjective_C", "")` (nur lokal
  gebaut, nicht im Repo). Erster Eintritt mit Leiste, beim zweiten Eintritt „Boss erkannt …, lege Objective an“ ohne „lokal angelegt“,
  dann `EXCEPTION_ACCESS_VIOLATION` beim Lesen von `0xD8`, Stack `+163b33f`, `+58e0221`, `+56bad7b`, `+1527c28`, `+160c55b`, darüber
  Rahmen aus `DDCoop.dll`. Das ist das Bild vom 13.11. (`26495302`: `+163b33f`, `+58de4b1`, `+56ba4bb`, `+1527c28`, `+160c55b`); die
  mittleren Adressen verschieben sich je Build, siehe [Offsets](../OFFSETS.md#boss-leiste-aller-bosse-opt-endboss-leiste). Der Absturz
  braucht nur ein zweites Anlegen im selben Prozess: Das erste Objective bleibt als Objekt liegen, die Suche ohne Paket findet es statt
  der Klasse.
- **[Belegt] Abnahme mit dem Stand von `main`:** Der Client betrat die Boss-Karte dreimal über den normalen Kartenwechsel im selben
  Prozess (MetaBase → Boss-Karte, dann zweimal Mission → Rundenende → Routenkarte → Boss-Karte). Je Eintritt genau eine Zeile „lege
  Objective an“ und eine „lokal angelegt (Maximum 80000, Anzeigen 2)“, 1,0 bis 1,6 s nach dem Weltwechsel, dazu „erste Werte 80000 von
  80000“. Im ganzen Log drei von drei, kein Absturzbericht, beide Prozesse liefen weiter. Die Leiste zeigte „Besiege den Boss!“ mit
  80.000/80.000 und nach `!shop trigger` und `!bossdmg 30000` 50.000/80.000, Boss-HP bei Host und Client gleich (geprüft in den
  Eintritten 1 und 2, Bild im Eintritt 3 vor dem Schaden). Vor dem zweiten und dritten Anlegen steht „Boss weg, Leiste entfernt“ für den
  Boss der alten Karte.
- **[Belegt] Dasselbe mit simulierter Latenz** (`-NetProfile Internet`, 120 ms ± 30, 2 % Verlust): drei Eintritte in einem Prozess,
  drei von drei Anlagen, 1,1 bis 1,9 s nach dem Weltwechsel, Leiste nach dem Testschaden in allen drei Eintritten 50.000/80.000, kein
  Absturz.
- **[Belegt] „Anzeigen 2“ ist beim Kartenwechsel der Normalfall,** auch aus der MetaBase: In allen sieben Eintritten (drei, drei mit
  Latenz, einer in der Gegenprobe) meldete der Adapter zwei Anzeigen mit Objective-Manager. Minuten nach dem Eintritt hielt nur noch
  eine `WI_ObjectiveDisplay_C` einen Manager (Outer `WP_UI_C` an der GameInstance); die einzige weitere Instanz war die Vorlage im
  `WidgetTree` der Klasse `WP_UI_C`, ohne Manager. **[Folgerung, zum Zeitpunkt des Anlegens nicht gelesen]** Die zweite Anzeige ist
  die der alten Welt, die kurz nach der Reise noch im Objekt-Array steht; der Adapter meldet das neue Objective dann auch ihr. Das
  blieb in allen sieben Eintritten ohne Folgen.
- **[Belegt] Die Objectives des Clients bleiben liegen.** `DDObjectiveSubsystem` gibt es einmal an der GameInstance, jedes angelegte
  `DD_BaseBossObjective_C` hängt daran und stand nach zwei weiteren Reisen noch im Objekt-Array (drei Objectives nach drei Eintritten,
  auch beim Host). Der Adapter merkt sie sich als eigene und legt je Boss ein neues an.
- **Offen: warum am 13.11. schon eine Sekunde nach dem ersten Anlegen ein zweites kam.** Im damaligen Code geht das nur, wenn die Suche
  das eben angelegte Objective nicht mehr findet. Das ließ sich nicht nachstellen: Hier blieb jedes Objective erhalten, mit und ohne
  Latenz. **[Vermutung]** Über das Internet lief am 13.11. etwas in anderer Reihenfolge ab (etwa ein Aufräumen des Subsystems beim
  Missionsstart nach dem Anlegen). Mit dem heutigen Code endet auch dieser Fall nicht im Absturz, sondern mit einem zweiten Objective
  und zwei Zeilen „lokal angelegt“; gemessen ist das nur mittelbar, über das zweite Anlegen nach jeder Reise.
- **Nebenbefund Testwerkzeug:** Liefen mehrere Worktrees mit `Start-Session.ps1 -Mod -Wait` hintereinander, startete die eigene
  Sitzung dreimal ohne Mod: `DDCoop.dll` war in keiner der beiden Instanzen geladen, im Spielordner lag nur noch `DDCoop\logs`, das
  Skript brach mit „Testkanal … antwortet nicht“ ab. Ein erneuter Start half jeweils. Umgekehrt fand das eigene `Stop-Session.ps1`
  beim Entfernen der Mod schon das Spiel der nächsten Sitzung vor („The game is running“). **[Vermutung]** `Stop-Session.ps1` beendet
  die Instanzen, wartet sechs Sekunden und entfernt erst dann die Mod; in der Zeit gilt die Sperre als frei, und das Entfernen trifft
  die Mod der nächsten Sitzung. Der Ablauf ist nicht nachgemessen.
  - **[Belegt, ohne Spiel]** Der Ablauf steht so im Skript, und `tests/test_session_lock.py` stellt ihn mit einer Kopie der Skripte und
    einer Attrappe für `Deploy-Mod.ps1` nach: Mit dem alten `Stop-Session.ps1` galt die Sperre beim Entfernen der Mod schon als frei
    (`Active: False`), und es entfernte die Mod auch dann, wenn eine fremde Sitzung die Sperre hielt. Eine wartende Sitzung fragt alle
    fünf Sekunden nach, bekommt die Sperre also innerhalb der sechs Sekunden; ob ihr Bauen und Installieren auch noch davor fertig
    wird, hängt von der Bauzeit ab.
  - **Behoben:** `Stop-Session.ps1` setzt die Sperre vor dem Beenden der Instanzen auf den Zustand „Sitzung startet“ mit dem eigenen
    Prozess (`Enter-StopLock` in `Common.ps1`) und gibt sie erst nach dem Entfernen frei. Hält eine fremde Sitzung die Sperre, bleibt
    die Mod liegen und gehört ihr. Ältere Skripte in anderen Worktrees achten diesen Zustand schon.
  - **[Folgerung]** Dass genau dieser Wettlauf die drei Starts ohne Mod verursacht hat, ist nicht gemessen. **Nicht geprüft:** eine
    echte Übergabe zwischen zwei Worktrees mit Spiel. Der Schutz wirkt erst, wenn der Worktree der endenden Sitzung den Stand hat.
- **Nicht geprüft:** zwei PCs und echtes Internet, ein Run über acht Tage bis zum echten Boss-Knoten (hier Tag 1 bis 3 mit
  Testschalter), andere Bosse als der SpikeBoss und die Karten `MGP_Burger_Boss_City` und `MGP_HQ8_Boss`, Bosstod und Sieg, ein
  Wiederbeitritt in die Boss-Karte, Spielton.

### Host-Absturz beim Rundenstart (`host-absturz-start`)

Stand 13.11.2026, Build `26495302`. Auslöser: Live-Test auf zwei PCs über das Internet am Abend des 13.11.2026 (Mod-Version 13,
`main` `82002dc`), dieser PC als Host. Werkzeuge: Mod-Log, Absturzbericht (nur lokal gelesen), Disassembly, Speicherlesen eigener
Testinstanzen. Offsets: [Kamera-Folger und Controller-Liste](../OFFSETS.md#kamera-folger-und-controller-liste-host-absturz-start).

- **[Belegt] Absturz:** 1,4 s nach dem Laden der ersten Missionskarte (`MGP_Residential`, Regen) stürzte der Host mit
  `EXCEPTION_ACCESS_VIOLATION` lesend an `0x1B8` ab, RIP `0x585AEC7`, Aufrufer `0x28138DF` (Komponenten-Tick über die vfunc `+0x400`),
  kein Rahmen der Mod. Letzte Logzeile: „Busplatz: 1 geschont, 0 Spielerfiguren ergänzt“.
- **[Belegt] Klasse und Funktion:** `0x585AEA0` ist `UAttachToCameraComponent::TickComponent` (Vtable `0x93A09D0`, Slot `0x400`).
  Belegt über die Registrierung: `GetPrivateStaticClass` `0x5655980` übergibt den Namen `AttachToCameraComponent` (`0x93A0EF0`),
  Größe `0xE0` und `InternalConstructor` `0x5658430`; dieser springt in den Konstruktor `0x5830DC0`, der die Vtable `0x93A09D0` setzt.
  Der Tick liest das Ziel bei `+0xD8`, dessen `RootComponent` (`+0x1B8`) und deren Ort (`+0x210`/`+0x220`), addiert den Versatz bei
  `+0xC0..0xD0` und setzt damit den Ort des eigenen Actors (`+0xA8`, Aufruf `0x25F3490`). Eine Nullprüfung fehlt.
- **[Belegt] Woher das Ziel kommt:** BeginPlay der Komponente (`0x583B2D0`, Vtable-Slot `0x3E8`) setzt `+0xD8` genau einmal auf
  `GetWorld()->GetFirstPlayerController()->PlayerCameraManager`. `0x31B9600` ist `UWorld::GetFirstPlayerController`: Platz 0 von
  `World+0x268` (`PlayerControllerList`, `TArray<TWeakObjectPtr<APlayerController>>`), `PlayerCameraManager` liegt bei `PC+0x360`.
  Ist der erste Controller einer ohne CameraManager, bleibt das Ziel für immer leer, und der erste Tick stürzt ab.
- **[Belegt] Unterschied zu den guten Starts:** In allen 14 früheren Rundenstarts mit Mod-Log (zehn am Vormittag des 13.11., vier im
  Testlauf vom 11.11.) tauschte der Host erst seinen eigenen Controller (`SpawnedPlayers: Quelle=swap … lokal`), wenige Zehntelsekunden
  später den des Clients (`Quelle=swap … remote`, dazu „Charakterwahl: … der Gegenseite angewendet (beim Spawn)“), und erst danach kam
  der Busplatz mit „1 Spielerfiguren ergänzt“. Beim Absturz fehlte der Tausch des Clients bis zuletzt: Der Client lud noch, seine Figur
  gab es noch nicht. „0 ergänzt“ heißt also nicht, dass die Figur am Busplatz zerstört wurde.
- **[Belegt mit Ersatz-Regen, siehe Nachstellen] Ursache:** Nach `servertravel` trägt die Engine die alten Controller in die neue Welt.
  Tauscht der Host seinen Controller, kommt der neue ans Ende der Liste und der alte fällt heraus. Lädt der Client später, steht sein
  alter Controller (ohne CameraManager aus der alten Welt) auf Platz 0, und `GetFirstPlayerController` liefert ihn. Im gewohnten
  Ablauf tauscht kurz darauf auch der Client, und der Host steht wieder vorn. Der Figurenwechsel des Hosts in der MetaBase und
  `max=1` (`CoopMaxLocalPlayers`) im Log „RemoteP2: P2 gebunden“ sind dafür nicht nötig; ihr Grund bleibt ungeklärt.
- **Umsetzung (`PlayerPatches.cpp`):** Der Host schiebt seinen lokalen Controller (Player gesetzt, ohne NetConnection) an Platz 0 der
  `PlayerControllerList`, direkt beim Controller-Tausch und in jedem Frame. Die Reihenfolge der übrigen bleibt. Rückfall:
  Ein Hook auf `0x585AEA0` setzt bei leerem Ziel den CameraManager des lokalen Controllers ein (Log „Kamera-Folger: Ziel fehlte …“)
  oder setzt den Tick aus, statt abzustürzen.
- **Wo die Komponente sitzt [belegt für die geladenen Klassen]:** Beim Durchsuchen aller Objekte einer Missionswelt hingen
  Instanzen nur an Wetter-Actors (`BP_Rain_C`, `BP_Snow_C`, `BP_BaseWeatherEffect_C`).
  Regen entsteht über den Generierungs-Tag `Rain` der Missionskarte, siehe [Client erzeugt die Host-Karte](#client-erzeugt-die-host-karte-karte-client). Darum stürzt nur ein
  Rundenstart mit Wetter ab, und eine bloße Reise nach `DDDynamic_Map` ohne Run bleibt heil.
- **Nachstellen auf einem PC (14.11.2026, `-Tunnel Lobby`):** Der Client wurde vor `servertravel` mit `NtSuspendProcess` angehalten
  und nach rund 10 s fortgesetzt. So lädt er spät, ohne dass es Eingaben braucht. Während der Haltezeit las ein Skript die
  `PlayerControllerList` des Hosts. Im Ladefenster wurde ein Regen-Actor als Ersatz für eine Regenkarte erzeugt (Spike `!load` auf `BP_Rain_C`, `!cheats`,
  `summon BP_Rain_C`).
  - **[Belegt] Alter Stand (`82002dc`):** Platz 0 war in allen 16 Abfragen von zwei Reisen der alte Client-Controller
    (`Player` ist die `IpConnection`, ohne CameraManager), Platz 1 der lokale. Mit Regen im Ladefenster stürzte der Host nach unter 2 s ab:
    `EXCEPTION_ACCESS_VIOLATION` lesend an `0x1B8`, RIP `exe+0x585AEC7`, Aufrufer `exe+0x28138E5`. Das ist derselbe Absturz wie im Live-Test.
  - **[Belegt] Mit Fix:** In 4 von 4 Reisen mit Regen im Ladefenster lief der Host weiter. Davon wurden in 3 Reisen Regen und Ziel
    geprüft: Die Komponente hing am CameraManager des lokalen Controllers. Log je Reise:
    „Controller-Liste: lokaler Controller von Platz 2 nach vorn, 3 Einträge (Tausch)“, danach Platz 0 lokal. Der Rückfall-Hook
    musste nie eingreifen („Kamera-Folger“ kam nie im Log vor). Nach dem späten Tausch des Clients waren beide Figuren auf beiden
    Seiten gleich (`players.py`: Rollen gleich, Hash gültig; Orte aus `check_round.py`). Die Remote-Figur stand etwa 1440 Einheiten
    neben der Host-Figur. Der Hook war gesetzt (54 statt 53 Patches).
  - **Fehlversuch:** In einer früheren Fix-Sitzung fehlte `!cheats`. Ohne CheatManager erzeugt `summon` nichts, die Runden zählen nicht.
    Eine Reise ohne Wetter (drei Runden alter Stand) stürzte nicht ab, obwohl der Client spät tauschte.
  - **[Belegt] Echte Rundenstarts mit Fix (`Run-Route.ps1 -Days 3 -Godmode`, Seed 20795):** Drei Missionstage über die Routenkarte
    liefen sauber, dazu jeweils „Busplatz: 1 geschont, 1 Spielerfiguren ergänzt“ und die Umstellung der Controller-Liste.
    `check_round.py` meldete beide Figuren am Bus, Inventare gleich.
  - **[Belegt] Später Client beim echten Missionsstart (Tag 4):** Der Client wurde vor dem Klick auf den Knoten der Routenkarte
    angehalten, dazu kam Regen im Ladefenster. Das ergab genau die Folge des Live-Tests: „Busplatz: 1 geschont, 0 Spielerfiguren
    ergänzt“, der Tausch des Clients 9 s später. Der Host lief weiter, der Regen hing am lokalen CameraManager. Danach standen beide
    Figuren bei Host und Client am Bus (Abstand 367, `check_round.py` ohne Befund). Die Remote-Figur bleibt also auch bei spätem
    Client am Busplatz. Vermutlich nimmt der Spawn beim Tausch die Startposition am Bus [Vermutung].
  - **[Belegt] Eigener Fehler, unabhängig vom Fix:** In drei Sitzungen, mit altem Stand und mit Fix, auch ohne Regen, stürzte der
    Client bei der dritten Reise ab (zweite Ankunft in `DDDynamic_Map` nach der `MetaBase`), kurz nach „Boss-Leiste: Boss erkannt“.
    `EXCEPTION_ACCESS_VIOLATION` lesend an `0xD8`, RIP `exe+0x163B33F`, Aufrufer `exe+0x58DE4B1`. Ob das Anhalten des Clients nötig
    ist, ist offen.

### Lager-Edit des Clients stabiler (`lager-edit-stabil`)

Stand 14.11.2026, Build `26495302`. Auslöser: Live-Test auf zwei PCs am 14.11.2026 mittags (Mod-Version 13, `main` `b2ba70b`) und
nachmittags (Mod-Version 14, `main` `92322c4`). Ausgewertet: Mod-Logs beider Seiten und ein Bild des Clients, nur lokal. Nutzerentscheidung
vom 14.11.2026: Der Schrott bleibt gemeinsam, das Inventar des Clients soll stabiler werden.

**1. Schrott-Wettlauf [Belegt, Logs beider Seiten].** Der Host war ab Rundenende im Lager und gab aus (88 zu 70, 58, 46, 28, 10), verkaufte
dann (22, 42, 50). Gleichzeitig bearbeitete der Client sein Lager: 2 Verkäufe, 5 Reparaturen, 1 Aufwertung, gerechnet mit 88. Der Host lehnte
mit „Schrott 50 reicht nicht“ ab. Ursache: `ApplyScrap` übernahm den Stand des Hosts während einer Bearbeitung gar nicht, der Client sah
bis zum Bestätigen den Stand von deren Beginn.

- **Lösung:** Während einer Bearbeitung folgt das Konto des Clients weiter dem Host: Anzeige = Stand des Hosts plus eigene vorläufige
  Erlöse minus Kosten (`ScrapView`, `Rebase` in `InventoryEditPlan.h`). Das Konto des Spiels klemmt bei 0 (`AddAmount`), darum merkt sich die
  Ansicht einen Fehlbetrag selbst. Beim Bestätigen im Lager prüft der Client vorab: Fehlt Schrott, bestätigt er nicht, die Bearbeitung
  bleibt offen und der Knopf wird nicht gelb (Log „Lager: Schrott reicht nach dem Stand des Hosts … nicht, es fehlen …“). Die Anzeige steht
  dann auf 0; der Spieler verkauft etwas und bestätigt erneut. Reicht es beim zweiten Bestätigen immer noch nicht, nimmt der Client die
  Bearbeitung lokal zurück wie nach einer Ablehnung (`OnLagerConfirm`): Reparaturen lassen sich im Panel nicht zurücknehmen, ohne
  Verkaufbares wäre der Client sonst nie bereit und der Host wartete. Die Vorprüfung entspricht `TradeBalance` des Hosts (erst
  Verkäufe, dann Kosten): Sie besteht genau dann, wenn kein Fehlbetrag bleibt. **Hinweis nur im Log:** Auf dem Bildschirm sieht der
  Spieler nur Schrott 0 und einen Knopf, der nicht gelb wird; eine eigene Meldung gibt es nicht.
- **Nach dem Edit:** Übernommen gilt das Konto als neuer Stand des Hosts, bis sein Stand kommt; abgelehnt oder abgebrochen gilt sofort der
  zuletzt empfangene Stand des Hosts, damit eine gleich danach beginnende Bearbeitung nicht mit der verworfenen Vorschau rechnet.
- **Keine Reservierung beim Host.** Der Host gibt nativ über sein eigenes Panel aus; Kosten des Clients festzuhalten hieße, das Ausgeben des
  Hosts abzufangen, und bräuchte eine neue Nachricht für die laufende Vorschau. Das wäre eine zweite Buchung desselben Kontos. Ohne
  Reservierung bleibt ein Fenster vom Bestätigen bis zur Prüfung beim Host (Stand des Hosts kommt höchstens alle 0,5 s, dazu der Ping) und
  `FreeRepairChance`, die nur das Panel des Clients würfelt. Dort bleibt die Ablehnung der Rückfall.
- **Geteilt, entscheidet:** Keine neue Nachricht, keine neue Bedeutung, `ModVersion` bleibt 14. Der Stand kommt wie bisher über `0x309`,
  der Host bleibt einzige Autorität.
- **Grenze:** Die Vorprüfung gilt im Lager. Stations-Bearbeitungen enden beim Schließen des Panels und Airdrop-Wahlen bestätigt der
  Spieler ohne Handel; dort zeigt das Konto den Stand des Hosts, ohne Sperre.

**2. Dauerhafte Abweichung nach einer Ablehnung [Belegt, Log; Ursache abgeleitet, ohne Gegenprobe].** **Grenze vorweg:** Behoben ist
nur der Weg über eine Ablehnung. Übernimmt der Host einen Edit, in dem der Client ein Item im Lager verschoben hat, bleibt dieselbe
Abweichung (Pivot außerhalb des Rucksacks) bis Spielende; auch eine Bearbeitung nach einer Ablehnung kann den Melder so wieder rot
machen. Das war `opt-desync-pivot`; seit dem 21.11.2026 zählt der Melder Position und Drehung außerhalb des Rucksacks nicht mehr. Nach „Host hat Edit abgelehnt“ meldete das
Zurückrollen `vollständig=true` (nach einem zweiten Durchgang), der Desync-Melder aber bei beiden „ABWEICHUNG Inventar“ bis Spielende.
Felder, Seltenheit, Schrott und Rucksackfelder waren gleich. Der Melder (`InventoryHash` in `DesyncAdapter.cpp`) zählt Pivot und Drehung
jedes Items, auch außerhalb des Rucksacks. Feuerzeug, Ratte und Revolver legte der Client während der Bearbeitung in den Rucksack (je rund
elfmal `SetZeroPivotTile` beim Ziehen), das Zurückrollen nahm sie wieder heraus. Der Plan und `ItemState` kennen Pivot und Drehung nur im
Rucksack, die neuen Werte blieben stehen. Der Host hatte sie nie geändert, und weil sich sein Wert nicht ändert, repliziert er ihn nicht
erneut.

- **Lösung:** Beim Beginn merkt sich der Client die rohe Lage jedes Items (`Loose`), beim Zurückrollen setzt er Pivot und Drehung der Items
  außerhalb des Rucksacks wieder darauf (`NeedsLooseRestore`, Log „Pivot und Drehung von … Item(s) außerhalb des Rucksacks auf den
  Ausgangsstand“). Kein vollständiges Inventarbild vom Host: Das wäre eine zweite Replikation, und der Host hatte nichts geändert.
- **Zweiter Durchgang:** Eine lokal reparierte, dann aufgewertete Pistole kam erst im zweiten Durchgang wieder kaputt. Der Plan setzte
  `Break` nur für Items, die schon vorhanden waren; jetzt auch nach `Add`.
- **Nicht geändert:** Nach einem übernommenen Edit bleibt die Lage im Lager, wie der Spieler sie gelegt hat (siehe Grenze oben). Sie
  beim Senden zurückzusetzen hätte die Anordnung des Spielers im offenen Panel sichtbar verschoben.

**3. Aufwertung am Host vorbei [Belegt, Log v13; Code v14].** Mod-Version 13: Client bestätigte im Lager (bereit, wartet auf den Host),
der Host übernahm den Edit, 2,6 s nach dem Bereit lief „Aufwertung beim Client außerhalb einer Bearbeitung (2 Eingaben), läuft nativ“.
Keine Zeile „wartet, der Stand des Hosts … noch nicht repliziert“, also nicht das Warten auf die Replikation, sondern das gehaltene
Bestätigen: `BeginPanelEdit` begann bei gehaltenem Bestätigen keine Bearbeitung. #244 nimmt das Bereit nur nach einer Ablehnung
zurück, dieser Fall war mit Mod-Version 14 also weiter offen.

- **Lösung:** Eine Aufwertung, ein Verkauf oder eine Reparatur nach dem Bereit nimmt es zurück und beginnt eine neue Bearbeitung
  (`ClientReopensLager` in `PatchPolicy.h`, Log „Lager: Aufwertung nach dem Bereit, Bereit zurückgenommen“). Der Spieler bestätigt erneut.
  Ziehen allein nimmt das Bereit nicht zurück.
- **Verwerfen geht nicht:** `InventoryPanel.UpgradeDroppedItem` nutzt die Ausgabe von `UpgradeItems` direkt weiter (Disassembly ab
  `0x5A9D723`: Ausgabe in ein Array, dann Aufrufe mit der Ausgabe als `this`, ohne Nullprüfung).
- **Grenze:** Der Host merkt sich „Client bereit“ für dieses Rundenende und nimmt es nicht zurück. Bestätigt der Host, nachdem der Client
  wieder bearbeitet, reist er; der Client rollt dann seine offene Bearbeitung beim Verlassen des Lagers zurück („Lager ohne Bestätigen
  verlassen“). Die Aufwertung geht so verloren, aber beide Seiten bleiben gleich. In den Fenstern, in denen keine Bearbeitung beginnen darf
  (Edit unterwegs, Stand des letzten Edits noch nicht repliziert, höchstens 3 s), läuft eine Aufwertung weiter nativ; im Log steht dann die
  Warnung.

**Testhilfen:** `!shop repair` (wie der Reparieren-Knopf: Preis lokal abziehen, `RepairItem`), `!shop pivot <x> <y>` (`SetZeroPivotTile`
am ersten Item außerhalb des Rucksacks, wie das Panel beim Ziehen), `DDCOOP_TEST_SKIP_SCRAP_CHECK=1` lässt die erste fehlgeschlagene
Vorprüfung aus, um eine Ablehnung zu erzwingen. Unit-Tests: `tests/GameTests/InventoryEditTests.cpp`, `tests/GameTests/PatchTests.cpp`.

**Geprüft** (14.11.2026, Build `26495302`, ein PC, Host und Client, `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Map
/Game/Maps/DDDynamic_Map -Godmode`, `DDCOOP_TEST_SKIP_SCRAP_CHECK=1`, bedient nur über Spike-Befehle, keine Maus- oder Tastatureingaben).
Kaputte Items und Revolver über `!give`, Schrott über `!scrap`, Rundenende über `!finish` und `!shop click ContinueButton`:

- **Wettlauf und erzwungene Ablehnung:** Client im Lager repariert ein Messer (12) und verschiebt einen Revolver im Lager (`!shop pivot`),
  der Host gibt gleichzeitig 95 aus. Client-Log „Schrott: Host 5 während der Bearbeitung, Anzeige 0 (eigene Vorschau -12), es fehlen 7“.
  Bestätigen mit ausgelassener Vorprüfung: Host lehnt ab („Schrott 5 reicht nicht“), der Client setzt den Pivot zurück („Pivot und Drehung
  von 1 Item(s) außerhalb des Rucksacks auf den Ausgangsstand“), `vollständig=true` im ersten Durchgang, Konto sofort wieder 5. Rund 5 s
  später bei Host und Client „Desync: OK … Inventar“, `inventory.py` vollständig und gleich.
- **Vorprüfung:** Host 40, Client repariert für 12, Host gibt 30 aus (Anzeige 0, es fehlen 2). Bestätigen bleibt aus („Schrott reicht nach
  dem Stand des Hosts (10) nicht, es fehlen 2; nicht bestätigt“). Host bekommt 10 dazu, Client sieht „Host 20 …, Anzeige 8“, bestätigt, Host
  bucht „Schrott 20 zu 8“, übernommen.
- **Aufwertung nach dem Bereit:** Client bereit und wartet auf den Host, dann `!shop upgrade` (zwei Revolver): „Aufwertung nach dem Bereit,
  Bereit zurückgenommen; neue Bearbeitung“. Erneut bestätigt, der Host prüft und führt die Aufwertung aus, `vollständig=true`. Danach
  Desync OK bei beiden, Inventare gleich. Host bestätigt, „Bestätigen nachgeholt (alle bereit)“, kein Absturz.

- **Ausweg bei Fehlbetrag** (zweite Sitzung, ohne Testschalter): Client repariert für 12, Host senkt auf 0. Erstes Bestätigen hält an
  („es fehlen 12 … Erneutes Bestätigen ohne genug Schrott nimmt die Bearbeitung zurück“), das zweite rollt zurück („vollständig=true“),
  das dritte macht den Client mit dem Ausgangsstand bereit. Desync OK, Inventare gleich, Host bestätigt, „Bestätigen nachgeholt“.
- **Nebenbefund [Belegt, eine Messung]:** Ein Item, das der Host erst im Lager per `!give` anlegt, kam beim Client nicht an, auch nicht
  in der Ansicht des Host-Inventars (`inventory.py` ungleich). Mit Items, die vor dem Rundenende vergeben wurden, war alles gleich.
  **Vermutung:** Die Replikation neu angelegter Items ruht im Lager; im normalen Spiel entstehen dort nur über Edits neue Items.

**Nicht geprüft:** Ausgeben des Hosts über sein natives Panel (im Test `!scrap`, derselbe Weg über `AddAmount` und `0x309`), echtes Ziehen im
Panel und zwei PCs mit Ping. Ob die dauerhafte Abweichung ohne die Korrektur im selben Ablauf bestehen bliebe, ist nicht gegengeprüft; die
Ursache ist aus dem Log vom 14.11. abgeleitet. Der Fall „Host bestätigt, nachdem der Client wieder bearbeitet“ lief nicht.

### Run-Ablauf auf Build 26786272 (`update-26786272-run`)

**[Belegt, Messung] 23.11.2026, ein PC, Host und Client, Build `26786272` (Patch 1.0.3), `main` `3adf005`, `Patches: 59 gesetzt` auf
beiden Seiten.** `Start-Session.ps1 -Build -Mod -Tunnel Lobby -Godmode` mit `DDCOOP_TEST_MAP_PROFILE` = `MGP_MerchantEvent` und
`DDCOOP_TEST_MAP_PROFILE_EVERY=2`: Tag 1 und 3 sind das Händler-Event, Tag 2 und 4 kommen vom Profil des Routenknotens. Bedient ohne Maus
und Tastatur, nur über Spike-Befehle wie unter [Mehrere Tage ohne echte Eingaben](../TESTING.md#gezielt-in-eine-karte): Run-Start über den
Startring, Knoten über `!shop callat`, Rundenende über `!finish`, Rundenübersicht und `!shop confirm` am Panel unter `WI_BusScreen_C`.
Nach jeder Ankunft `check_round.py --wait --settle 10`, `inventory.py` und `day_state.py`, dazu `inventory.py` nach jedem Schritt im
Händler und im Lager. `Run-Route.ps1` selbst lief nicht, es klickt die Knoten mit der echten Maus.

| Schritt | Ergebnis |
|---|---|
| MetaBase, Tag 1 (Knoten 0, Händler-Event), Tag 2 (Knoten 16), Tag 3 (Knoten 12, Händler-Event), Tag 4 (Knoten 17) | `check_round.py` je Ankunft sauber, 2/2 Spieler und Figuren auf beiden Seiten, Kacheln 20/20, 106/106, 20/20, 115/115 |
| Inventar an zwölf Messpunkten (jede Ankunft, nach Kauf, `!give` und Werkbank, vor jedem Rundenende, nach dem Lager an Tag 3; auf der Routenkarte nach Tag 1 und 2 nicht) | `inventory.py` jedes Mal vollständig und gleich, mit einer Ausnahme während der offenen Werkbank-Bearbeitung (gewollt, erst das Bestätigen bucht) |
| Client kauft beim Händler (Tag 1 Revolver und Rucksack, Tag 3 Medikit, Klick-Ereignis des Angebots) | Host prüft und bucht je Edit („Handel: Kauf … geprüft“, „gebucht … 1 von 1 gekauft“), Schrott 200 → 178 → 156, an Tag 3 144 → 120 |
| Client wertet an der Werkbank auf (zwei Revolver, Zurück-Knopf des Händlers öffnet das Inventar-Panel, dort `UpgradeItems`, dann Bestätigen dieses Panels) | Client „Aufwertung 1 lokal“, beim Schließen Edit mit 1 Aufwertung; Host „Aufwertung 1 des Edits … beim Host, Ausgabe true“, `vollständig=true`, Inventare gleich |
| Client repariert ein Messer (12) und wertet zwei Pistolen im Lager auf | Ein Edit beim Bestätigen; Host „1 Reparaturen … Schrott 156 wird 144“, „1 Eingabe(n) … vorher aus dem Rucksack genommen“, Aufwertung beim Host, `vollständig=true`, „Bestätigen nachgeholt (alle bereit)“ |
| Drei Rundenenden mit Bestätigen erst beim Host, dann beim Client | Jedes Mal Routenkarte bei beiden, nächste Reise angenommen |
| Nachladen und Schüsse, 45 s ohne Godmode an Tag 2 (`!fx`, `!fx dump`) | `weapon_Reload` 4 beim Host und 4 beim Client, `weapon_Pistol` 59 zu 58 |
| Lebensleisten | Hook läuft beim Client („Lebensleisten: erster Broadcast beim Client, 1 Empfänger“); im Bild nach 45 s ohne Godmode zeigen Host und Client über beiden Figuren dieselben zwei Leisten. Ob Schaden ankam und die Leisten ihn zeigen, belegt das nicht (kein Vergleichsbild, Lebenswerte nicht gelesen) |
| Logs und Abstürze | Kein `[ERROR]`, keine Meldung „ABWEICHUNG“ des Desync-Melders, keine Absturzberichte |

In diesem Ablauf zeigte sich keine Bruchstelle durch den Build-Wechsel, darum keine Codeänderung. Befunde:

- **[Belegt, Messung] Tank im Händler-Event beim Client doppelt.** `day_state.py` meldet an Tag 1 und Tag 3 (beide Händler-Event) durchgehend
  `FuelMeter.CurrentFuel` Host 120, Client 240 bei `MaxRequiredFuel` 120. Auf den normalen Karten (Tag 2 und 4) stand der Tank auf beiden
  Seiten gleich bei 0, die Abweichung endet also mit der Karte. **[Vermutung]** Das Händler-Event füllt den Tank beim Betreten auf jeder
  Seite selbst, und beim Client kommt der replizierte Wert des Hosts dazu. Ob das mit 1.0.3 neu ist und ob es vom Spiel oder von der
  Mod kommt, ist nicht geprüft. Das Verlassen des Events lief hier und im Test auf zwei PCs vom 21.11. normal. Kein Run-Hindernis, darum
  ohne eigene Aufgabe. Ob die Tankanzeige im HUD des Clients 240 zeigt, ist nicht angesehen.
- **[Belegt, Messung] Geldbörse für Meta-Währung ab Tag 2 verschieden** (Host 1, Client 0). Das ist gewollt: `MetaCurrencyWallet`
  repliziert nicht, und die Profilwährung des Clients bleibt unverändert, siehe
  [Sync-Bedarf](../SYNC_REQUIREMENTS.md).
- **[Belegt, Messung, nur über den Testbefehl erreichbar] Aufwertung ohne offenes Panel geht verloren.** Ein erstes `!shop upgrade` rief
  `UpgradeItems` beim Client, nachdem das Händler-Panel nach dem Kauf keine Bearbeitung mehr offen hatte („Aufwertung beim Client ohne
  offenes Panel … keine Bearbeitung“). Die Eingaben gingen nativ an den Host, die Ausgabe verwarf er 34 ms danach („AddToInventory ohne
  Item vom Client verworfen“, die einzige solche Zeile der Sitzung): beide Revolver weg, kein seltener Revolver, Inventare aber gleich. Im Spiel ruft nur das Rezept-Panel im offenen
  Inventar-Panel `UpgradeItems`, wie schon in [Händler und Werkbank](#händler-und-werkbank-im-händler-event-opt-haendler-client-opt-werkbank-station)
  beschrieben; mit offenem Panel stimmte alles (Tabelle oben).

**Nicht geprüft, braucht echte Eingabe oder zwei PCs:** `Run-Route.ps1 -Days 2` selbst (klickt mit der Maus), das Rezept-Panel mit
Ziehen und Klicken von Hand, Verkaufen im Lager (Maustaste halten; `UItemRepresentation.ConfirmSell` an einer unbestimmten Instanz zu rufen
war zu unsicher), Lebensleisten nach Schaden, Nachladesound nach Gehör, eine Sitzung nur mit Mod (`-NoSpike`) über mehrere Tage (ohne Spike kein `!finish`), die
Item-Abschaltung von 1.0.3 (`IsItemSwitchingOffItem`; welches Item ein anderes abschaltet, ist nicht bekannt) und der Lauf auf zwei PCs.
Bosse auf diesem Build: drei Boss-Tage am Stück unter [Absturz beim Betreten der Boss-Karte](#absturz-beim-betreten-der-boss-karte-boss-karte-absturz),
Route über sieben Karten mit Händler- und Labyrinth-Event zu zweit im [Live-Test vom 21.11.](#live-test-auf-zwei-pcs-am-21112026-livetest-2111).

## Systeme, die die Mod respektieren muss

- **[Belegt]** Bestenlisten und Erfolge: `PixelLeaderboards`, `DDLeaderboardSettings`, `PixelAchievements`, im Mod-Betrieb gesperrt, siehe unten
- **[Belegt]** Telemetrie und Berichte: `DDBalanceTelemetrySettings`, `DDCorruptedSaveAutoReportSettings`, `DDBugReportForm`, `PixelsplitFeedbackForm`, im Mod-Betrieb abgeschaltet, siehe unten
- **[Belegt]** Spielstände: `PixelsplitSaveSystem`, `LocalPlayerSaveGame`
- **[Belegt]** Zeitsteuerung: `PixelsplitTimescaleSystem`. Für Online-Spiel relevant, weil Pausen bei beiden gelten müssen.

### Erfolge und Bestenlisten (`online-sperren`)

Stand 04.11.2026, Build `26187885`, Steamworks-Laufzeit 1.64.

- **[Belegt]** Die Exe importiert `steam_api64.dll` nicht statisch. Das Online-Subsystem lädt sie zur Laufzeit und holt sich die Schnittstellen über ihre Versionsnamen, für Erfolge, Statistiken und Bestenlisten `STEAMUSERSTATS_INTERFACE_VERSION013`. Alle Schreibwege enden dort, die Methoden liegen in `steamclient64.dll`.
- **Mod:** `Core::SteamStats` sperrt die schreibenden Methoden von `ISteamUserStats`, unabhängig von Spiel-Offsets: `SetAchievement`, `IndicateAchievementProgress`, `SetStatInt32`, `SetStatFloat`, `UpdateAvgRateStat`, `StoreStats`, `UploadLeaderboardScore`, `AttachLeaderboardUGC`. Den vtable-Platz jeder Methode liest die Mod aus dem Code der flachen Exporte (`SteamAPI_ISteamUserStats_*`) und hängt sich mit MinHook an die Methode selbst. Lesen und Bestenlisten anzeigen bleibt erlaubt.
- **Zeitpunkt:** Die Mod hängt sich an `SteamInternal_FindOrCreateUserInterface`, über das das Spiel die Schnittstelle anfordert. Jede Statistik-Schnittstelle ist gesperrt, bevor das Spiel sie bekommt; scheitert das Sperren oder ist die Version unbekannt, bekommt das Spiel keine. Ist `steam_api64.dll` beim Start der Mod noch nicht geladen, richtet ein Hook auf `LoadLibraryExW` das beim Laden ein; scheitert es dort, schlägt das Laden fehl, das Spiel läuft dann ohne Steam. Gibt es die Schnittstelle schon, sperrt die Mod sie sofort. Steht die Sperre beim Start nicht, startet die Mod nicht (`Core::Protection`). Der Start von Steam wird nie aufgehalten.
- **Gescheiterter erster Ansatz:** Ein Hintergrund-Thread versuchte alle 50 ms, die Schnittstelle zu holen und zu sperren. Dazwischen hätten Schreibaufrufe durchrutschen können, und bei Fehlern lief die Mod ungeschützt weiter (Review zu #75). Der zwischengespeicherte Zugriff `SteamAPI_SteamUserStats_v013` blieb dabei einmal dauerhaft leer.
- **Test:** zwei Instanzen auf einem PC mit `Start-Session.ps1 -Mod`, Route mit Seed `20795` bis zum Rundenende an Tag 1. Auf beiden Seiten lud das Spiel `steam_api64.dll` rund 80 ms nach dem Start der Mod, die Sperre stand beim Laden. Der Host versuchte rund 7 s später, die Statistiken zu speichern (`StoreStats`), und wurde abgewiesen. Das Spiel lief normal, kein Absturz. Ob es vor dem Start der Mod Schreibversuche gab, ist nicht gemessen; die Mod sieht nur Aufrufe ab ihrer Sperre. Unit-Tests mit nachgebauter Steam-Laufzeit decken späten Steam-Start, den ersten Schreibaufruf, eine schon vorhandene Schnittstelle, gescheiterte Hooks, unbekannte Einsprünge und fremde Versionen ab.
- **Nicht geprüft:** ein echter Erfolg und ein Bestenlisten-Eintrag am Run-Ende. Absichtlich ausgelöst habe ich keinen: Wäre die Sperre unwirksam, stünde der Erfolg dauerhaft im Steam-Konto.
- **[Vermutung]** Das Spiel speichert seinen Erfolgsfortschritt auch im eigenen Spielstand (`AchievementSubsystem`, `PersistedAchievementData`). Läuft ein Mod-Run auf dem normalen Spielstand, könnte das Spiel solche Erfolge später ohne Mod nachmelden. Seit [`mod-saves`](#spielstände-der-mod-mod-saves) laufen Mod-Runs nur auf eigenen Ständen.
- **Gesperrt seit `weekly-sperre`:** die Weekly-Challenge über `ddrweekly.deadlydays.com`, wie Erfolge und Bestenlisten (Entscheidung `weeklymode`). Wie das Menü ohne Antwort reagiert, ist noch nicht im Spiel geprüft.

### Telemetrie und Berichte (`telemetrie-aus`)

Stand 04.11.2026, Build `26187885`. Neben dem Crash-Reporter (siehe [Crash-Reporter](../../research/spikes/a-connect/README.md#sperre-in-mod-und-spike-crash-reporter)) schickt das Spiel Daten über das eingebaute libcurl an diese Ziele:

| Weg | Ziel | Schalter |
|---|---|---|
| Balance-Telemetrie (`BalanceTelemetrySubsystem`, Bosskämpfe und Runden) | `ServerBaseURL` aus `DDBalanceTelemetrySettings`, im Spiel `pixelsplit.games` | `bEnabled`, `bAttachSaveFile` |
| Spielstand-Analytics | `https://pixelsplit.games/gamelytics/ddr/save_analytics.php` (POST) | – |
| Bug-Report-Formular (`DDBugReportForm`, `FeedbackManagerSubsystem`) | `https://api.codecks.io/user-report/v1/create-report` | – |
| Automatische Berichte über beschädigte Spielstände (`DDCorruptedSaveReportSubsystem`) | Codecks | `bEnableAutomaticCorruptedSaveReports` |

- **[Belegt]** Alle drei Schalter stehen ab Werk auf an.
- **[Belegt]** Die Mod schaltet sie am Klassen-Defaultobjekt ab (`Game::TelemetryAdapter`) und lässt zusätzlich die Namensauflösung für `codecks.io`, `pixelsplit.games`, `deadlydays.layerapps.com` und `ddrweekly.deadlydays.com` scheitern (`Core::ReportHosts`). Die zweite Schicht hängt nicht an Spiel-Offsets und deckt auch Analytics und Bug-Report-Formular ab, die keinen Schalter haben.
- **[Belegt]** Die HTTP-Anfragen des Spiels laufen über diese Namensauflösung: Im Menü fragt das Spiel `ddrweekly.deadlydays.com` an, und der Hook sieht es.
- **Nicht gesperrt:** Twitch-Anbindung (nur auf Wunsch des Spielers).
- **Gesperrt seit `layerapps-sperre` (04.11.2026):** `deadlydays.layerapps.com`.
  - **[Belegt]** Der Host fragt den Dienst direkt beim Run-Ende an, kurz vor `pixelsplit.games`. Gesehen beim Test zu `patches` nach einer Niederlage.
  - **Vermutung:** Das Spiel meldet dort das Run-Ergebnis. Was es sendet, ist nicht untersucht. Die Sperre folgt der Regel, dass Mod-Runs keine unnötigen Daten senden.
  - Gesperrt ist nur dieser Name samt Unternamen, nicht `layerapps.com` insgesamt.
  - **[Belegt]** Mit der Sperre lief das Run-Ende normal (Niederlage an Tag 1, „Zurück zur Basis“, beide in der MetaBase), danach startete ein neuer Run bis in die Mission.

Test: ein PC, zwei Instanzen mit `Start-Session.ps1 -Mod`, MetaBase und Tag 1 bis zum Rundenende. Auf beiden Seiten meldete die Mod den bestandenen Selbsttest (`api.codecks.io` scheitert ohne Netzanfrage) und die drei abgeschalteten Schalter. Weitere Anfragen gab es im Lauf nicht, das Spiel lief normal weiter, kein Absturz. Das Bug-Report-Formular habe ich bewusst nicht abgeschickt: Wäre die Sperre unwirksam, ginge ein Bericht an Pixelsplit.

### Spielstände der Mod (`mod-saves`)

Stand 07.11.2026, Build `26187885`, ein PC, Mod mit Spike über die Lobby, Godmode, Test-`UserDir` beider Instanzen.

- **[Belegt, Laufzeit]** Der Spielstand liegt im Ordner `<Saved>\SaveGames` (mit `-UserDir` darunter, sonst `%LOCALAPPDATA%\DDSurvivors\Saved`).
  Dateien: `Management_SaveSlot_0.sav`, `SaveSlot_DDR_<n>.sav` je Slot, `WeeklyChallenge.sav`, `EnhancedInputUserSettings.sav`, Sicherungen unter
  `Backups\<Name>_bak.sav`. Beim Start prüft der `UPixelSaveManager` je Stand `_tmp`, `_bak`, `_bak2`, `_bak3` und den Stand selbst.
  Gespeichert wird in Schritten: `_bak` schreiben, `_tmp` schreiben, den Stand löschen, `_tmp` auf den Stand verschieben. In den echten
  Ordner legt Steam `steam_autocloud.vdf`, er wird also über Steam Cloud abgeglichen.
- **[Belegt, Strings]** Der SaveManager baut Dateinamen teils selbst (`.sav`, `*.sav`, `%s__%s__%s.sav`, `SaveSlot_DDR_`) und arbeitet direkt mit
  Dateien, neben `UGameplayStatics`/`ISaveGameSystem` (`%sSaveGames/%s.sav`). Eine reine Slot-Umleitung (`SwitchToNamedSaveSlot`,
  `GetSaveSlotNameForIndex`) hätte Sicherungen und Archivkopien nicht erfasst.
- **Mod:** `Game::SaveRedirect` hängt sich an die Datei-APIs von Windows (`kernelbase`: `CreateFileW`, `CreateFile2`, `DeleteFileW`,
  `GetFileAttributes(Ex)W`, `SetFileAttributesW`, `FindFirstFile(Ex)W`, `CreateDirectoryW`, `RemoveDirectoryW`, `MoveFileExW`,
  `MoveFileWithProgressW`, `ReplaceFileW`, `CopyFileW`, `CopyFileExW`, `CopyFile2`; `kernel32`: `MoveFileW`). Diese Breitzeichen-Funktionen
  importiert die Exe; die CRT endet ebenfalls dort. Jeder Pfad unter `<Saved>\SaveGames` geht nach `<Saved>\SaveGames_DDCoop`, der Ordner selbst
  eingeschlossen. Keine Spiel-Offsets. Umgeleitet werden die Ordner aus `-UserDir`, aus `%LOCALAPPDATA%\DDSurvivors` und neben `Binaries`,
  damit mit Mod kein normaler Stand erreichbar bleibt. Pfadlogik in `SavePaths.h` mit Unit-Tests.
- **Sicherheit:** Die Umleitung sitzt direkt nach `Core::Hooks::Initialize`, vor allen anderen Teilen der Mod. Fehlt eine Umleitung, nimmt die Mod
  die übrigen zurück und startet nicht; das Spiel läuft dann normal auf dem normalen Stand. Lässt sich ein Pfad mit `SaveGames` nicht auflösen,
  lehnt die Mod den Aufruf ab (`ERROR_ACCESS_DENIED`), statt den normalen Stand zu berühren. Ohne Mod-DLL, mit `enabled=false` und bei
  unbekanntem Build gibt es keine Umleitung.
- **Erster Start:** Fehlt `SaveGames_DDCoop`, legt die Mod den Ordner an und kopiert die `.sav`-Dateien der obersten Ebene des normalen Ordners
  einmal hinein (`CopyFileW` ohne Überschreiben, vor den Hooks). Der Meta-Fortschritt bleibt so erhalten. Abschaltbar mit
  `copy_normal_saves=false`. Danach nutzt die Mod nur ihre eigenen Stände, auch allein gespielt. Mod-Runs landen nie im normalen Stand,
  das erledigt auch die Vermutung zu Erfolgen unter [Erfolge und Bestenlisten](#erfolge-und-bestenlisten-online-sperren).
- **[Belegt] Lauf:** Normale Stände beider Instanzen vorher und nachher mit Größe, Zeitstempel und SHA-256 festgehalten. Start mit
  `Start-Session.ps1 -Restart -Mod -Tunnel Lobby -Godmode -Brief`: beide kopierten 2 Stände. Die Hooks saßen rund 2 s vor dem ersten Zugriff des
  Spiels (Hooks 0,6 s nach dem Start der Mod). Alle Zugriffe des Spiels (prüfen, lesen, schreiben, löschen, verschieben) meldeten den
  Mod-Ordner, keiner einen fremden Ordner. `Run-Route.ps1 -Days 2 -StayLast`: Tag 1, Rundenende beim Client mit Rundenübersicht, Lager und
  Reise nach Tag 2, alle Prüfungen sauber, Inventare gleich. Beim Rundenende schrieb der Client `SaveSlot_DDR_0_bak.sav` und
  `SaveSlot_DDR_0_tmp.sav`, löschte `SaveSlot_DDR_0.sav` und verschob `_tmp` darauf, alles im Mod-Ordner (3093 → 7866 Bytes, wie der Befund
  unter [Rundenende](#rundenübersicht-und-lager-beim-client-rundenende-client), dort noch im normalen Stand). Der Host schrieb seinen Stand im
  Mod-Ordner (19228 → 26373 Bytes). Alle sechs normalen Dateien beider Instanzen blieben Byte für Byte gleich, mit unveränderten Zeitstempeln.
- **[Belegt] Wiederladen:** Zweiter Start mit Mod (nach dem Steam-Update aus der eingefrorenen Kopie, siehe [Spielversion](#unterstützte-spielversion)):
  beide meldeten „Mod-Ordner vorhanden“, kopierten nichts und lasen `Management_SaveSlot_0.sav`, `SaveSlot_DDR_0.sav` und
  `WeeklyChallenge.sav` nur aus dem Mod-Ordner, also die von der Mod geschriebenen Stände (Client 7866, Host 26373 Bytes). Kein Zugriff
  außerhalb, normale Dateien unverändert.
- **[Belegt] Ohne Mod:** `Start-Session.ps1 -Restart -Godmode -Brief` ohne `-Mod` (keine `DDCoop.dll`, kein `version.dll`, kein Mod-Log):
  Das Spiel schrieb wie im Original in den normalen Ordner (Host `SaveSlot_DDR_0.sav` 19228 → 19433 Bytes, Sicherungen rückten auf
  `_bak`/`_bak2`). Der Mod-Ordner blieb Byte für Byte gleich.
- **Nicht geprüft:** Rennen beim Start: Die Mod startet auf dem Thread des Loaders parallel zum Spiel. In allen Läufen saßen die Hooks rund
  2 s vor dem ersten Zugriff. Ein Lesen vor den Hooks wäre harmlos, ein Schreiben in den normalen Stand vor den Hooks ist nicht beobachtet
  und nicht ausgeschlossen. Solo-Spiel mit Mod nur über denselben Codeweg abgeleitet (die Umleitung kennt keine Rolle). Ein echter
  Spielstand unter `%LOCALAPPDATA%` wurde absichtlich nicht berührt.

## Allgemeines

- Entwickler laut SteamSpy: Pixelsplit. Version 1.0 mit fertigem Local-Coop erschien am 29.10.2026, also kurz vor Projektstart.
  Es ist mit weiteren Patches zu rechnen.
- Zu Mod-Support, Workshop oder offiziellem Online-Coop wurde nichts gefunden. Das heißt nicht, dass nichts geplant ist.
