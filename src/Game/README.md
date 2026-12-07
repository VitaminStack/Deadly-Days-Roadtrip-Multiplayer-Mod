# Game

Einzige Schicht mit Spielzugriff. Enthält Adapter auf Spielklassen und später die Hook-Definitionen, je Spielsystem eine Datei
(zum Beispiel `PlayerAdapter`, `EnemyAdapter`, `InventoryAdapter`). Bei einem Spiel-Update wird vor allem dieser Ordner angepasst. Darf `Core` nutzen.

## Bausteine

| Datei | Aufgabe |
|---|---|
| `Game.h` | `Game::Start` registriert die Adapter-Ticks und startet den Takt, aufgerufen von `Mod.cpp` |
| `GameThread.h` | Takt auf dem Game Thread, siehe unten |
| `Offsets.h` | Alle Offsets und RVAs als Konstanten, Herkunft in [docs/OFFSETS.md](../../docs/OFFSETS.md) |
| `Memory.h` | Geschützte Lesezugriffe (`Read<T>`, `ReadPointer`), Schreiben von Werten (`WriteBytes`) und Objektnamen (`NameOf`) |
| `SdkChecks.cpp` | Prüft `Offsets.h` beim Bauen gegen das Dumper-7-SDK, ohne SDK leer |
| `Reflection.h` | Löst Felder (`FProperty`: Offset, Größe, Typ) und Funktionen (`UFunction`) von Spielklassen zur Laufzeit über die Engine-Reflexion auf, einmal je Start gecacht |
| `WorldAdapter.h` | Muster-Adapter: Karte, Rolle (allein, Host, Client) und Spielerzahl |
| `DesyncAdapter.h` / `DesyncSnapshot.h` | Lesende Diagnosebilder, kanonische HP-/Inventar-Hashes, explizit unbekannte Felder; [Messumfang und offene Abnahme](../../docs/DESYNC.md) |
| `Objects.h` | Suche im Objekt-Array (`FindInstance`, `FindObject`, `IsA`) und Aufruf über `ProcessEvent` |
| `TutorialAdapter.h` | Schaltet die Tutorial-Hinweise als Host und Client ab, Prüfung einmal je Sekunde |
| `ThreatAdapter.h` / `ThreatPolicy.h` | `opt-bedrohung-sound`: Host liest die Bedrohungsstufe, Client zeigt sie über das Ereignis seiner Stoppuhr (Zahl, Animation, Sound nativ); reine Regeln ohne Spiel getestet. Siehe [Bedrohungsstufe](../../docs/archive/GAME_ANALYSIS.md#bedrohungsstufe-beim-client-opt-bedrohung-sound) |
| `TelemetryAdapter.h` | Schaltet im Mod-Betrieb Balance-Telemetrie und automatische Berichte über beschädigte Spielstände ab und sperrt die Telemetrie-Adresse über `Core::ReportHosts` |
| `SaveRedirect.h` / `SavePaths.h` | Trennt die Spielstände: Datei-APIs von Windows leiten alles unter `Saved\SaveGames` nach `Saved\SaveGames_DDCoop` um, ohne Spiel-Offsets; reine Pfadlogik in `SavePaths.h`, ohne Spiel getestet. Siehe [Spielstände](../../docs/archive/GAME_ANALYSIS.md#spielstände-der-mod-mod-saves) |
| `Patches.h` | Die Spielfehler-Fixes für eine Mission zu zweit, siehe [Patches](#patches) |
| `FmodSound.h` | Startet einen FMOD-Sound lokal über `FMODBlueprintStatics.PlayEventAtLocation`, am Actor oder an einem Weltort |
| `CodeCave.h` | Werkzeuge für Patches mitten in Funktionen: Code-Höhle nahe der Exe, Bytes prüfen, Sprünge und vtable-Einträge schreiben |
| `LocalDevicePolicy.h` | Reine Regeln für `LocalDevicePatches.cpp`: welche Gerätezuordnung und welcher lokale Spawn im Netzwerkspiel abgelehnt wird, ohne Spiel getestet |
| `RemoteP2Policy.h` | Reine Logik für den Remote-Spieler als P2: `ActivePlayers`-Map prüfen und aufräumen, Geräte-Wächter, ohne Spiel getestet |
| `EnemySoundAdapter.h` / `EnemySoundPolicy.h` | `opt-gegner-sound`: Treffer- und Angriffssound der Gegner beim Client (`EnemySoundPatches.cpp`), reine Regeln ohne Spiel getestet. Siehe [Gegner-Sounds](../../docs/archive/GAME_ANALYSIS.md#gegner-sounds-beim-client-opt-gegner-sound) |
| `PatchPolicy.h` | Reine Regeln der Patches (SpawnedPlayers-Menge, Wächter-Code, Reise, Busplatz), ohne Spiel getestet |

## Game Thread

`GameThread::Start` sucht im Hintergrund das `UnrealWindow` des eigenen Prozesses, hängt sich in dessen Fensterprozedur und setzt dort einen
Timer (16 ms). Unreal pumpt diese Nachrichten auf dem Game Thread zwischen zwei Frames. In jedem Takt laufen erst
`Core::GameThread().Drain()`, dann die mit `AddTick` registrierten Ticks. Ein Tick, der selbst Nachrichten pumpt, löst keinen zweiten aus.
Mit Host und Client geprüft; der Spike hängt am selben Fenster. Steht der Takt 8 s, loggt ein Wächter Stapelproben (`StallPolicy.h`).

## SDK

Das Dumper-7-SDK liegt nie im Repo. Ist `Dumper7SdkRoot` in `config/Local.props` gesetzt und vorhanden, definiert `Game.vcxproj`
`DDCOOP_WITH_SDK` und bindet die SDK-Header als externe Includes ohne Warnungen ein. Genutzt werden nur Header, keine SDK-Quellen.
`SdkChecks.cpp` vergleicht dann jeden Wert aus `Offsets.h` per `static_assert` mit `offsetof` im SDK. Ein falscher Wert bricht den Build.
Die CI und Mitwirkende ohne SDK bauen dieselbe Mod, nur ohne diese Prüfung. Beim Start steht im Log, welcher Fall gilt.

Warum keine SDK-Typen im Laufzeitcode: Die Mod muss überall bauen, auch in der CI. Und gegen ein SDK eines anderen Builds würde sie still
falsche Layouts verwenden, statt laut zu scheitern.

## Muster für neue Adapter

1. Header ohne SDK- und Windows-Typen, mit einfachen Structs wie `WorldInfo`. So können `Sync` und Tests ihn nutzen.
2. **Neue Feldzugriffe auf Spielklassen über den Helfer `Reflection::Property`**, neue Funktionssuchen über `Reflection::Function`,
   nicht über feste Offsets oder eine eigene Suche im Objekt-Array. Die `FieldSpec` nennt Paket, Klasse, Feldname, den erwarteten
   `FProperty`-Typ (etwa `IntProperty`, `BoolProperty`, `StrProperty`) und die Größe. Liefert der Helfer nichts, bleibt nur der
   betroffene Adapter oder Patch aus, der Helfer hat das einmal geloggt. Nie auf einen festen Wert zurückfallen. Ein Bitfeld-`bool`,
   ein statisches Array oder ein Offset außerhalb der Klasse gilt als unpassend. Beispiele: `TutorialAdapter`, `TelemetryAdapter`.
   Feste Offsets in `Offsets.h` bleiben für Engine-Grundlayouts (Objekt-Array, Namen, `UObject`, `UStruct`, `FField`, `FProperty`),
   heiße Pfade, Felder ohne Reflexionsdaten (etwa in Blueprint-Structs oder Engine-Interna) und bestehenden Code. Solche Werte in
   `docs/OFFSETS.md` belegen und in `SdkChecks.cpp` gegen das SDK prüfen.
3. Spielspeicher nur über `Memory::Read`/`ReadPointer` lesen. Ein Lesefehler liefert `nullopt`, nie einen Absturz.
4. Nur auf dem Game Thread aufrufen. Lesefunktionen prüfen `Core::GameThread().IsDrainThread()`. Andere Threads reichen Arbeit mit
   `Core::GameThread().Post` herein.
5. Laufende Beobachtung als Tick über `GameThread::AddTick` in `Game::Start` registrieren. Logs nur bei Änderungen, nicht in jedem Takt.
6. Reine Logik (wie `RoleFrom`) als freie Funktion herausziehen und in `tests/GameTests` ohne Spiel testen.

Schreibende Zugriffe und Hooks folgen demselben Muster, siehe [Patches](#patches).

## Patches

Die Fixes, ohne die keine Mission zu zweit läuft, kommen aus dem Spike (Aufgabe `patches`). Herkunft und Belege jeder Stelle stehen in
der [Patch-Tabelle des Spikes](../../research/spikes/a-connect/README.md#patches). Die RVAs stehen als Konstanten am Anfang der jeweiligen Datei.

Alle RVAs im Quelltext gelten für den Referenz-Build `26786272` (Patch 1.0.3, seit `spiel-update-26786272`, siehe
[Offsets](../../docs/archive/OFFSETS-ALTE-BUILDS.md#referenz-build-26786272-spiel-update-26786272)). Die Mod unterstützt nur diesen Build. `At(Rva)` und
`Memory::Rva` liefern die RVA dort unverändert; auf jedem anderen Build liefern sie 0 und protokollieren das einmal, die Byte-Prüfungen
schlagen dann fehl und kein Patch wird gesetzt. `AddressMap` kann während eines Umstiegs eine Tabelle `RvaMap<build>.inc` aus
[`tools/rva_map.py`](../../tools/README.md#rva_mappy) aufnehmen; gemergt wird nur der umgeschriebene Quelltext. Feld-Offsets (`Offsets.h`
und die Konstanten der Patch-Dateien) gelten ebenfalls nur für den Referenz-Build.
Eine Stelle im Abstand zu einer Adresse immer als `At(Rva, Abstand)` schreiben, nie `At(Rva + Abstand)`: Die Summe steht in keiner Tabelle.

**Teilinstallation.** Nur während eines Umstiegs von Belang, derzeit gibt es keinen weiteren Build: Auf einem weiteren Build mit eigener Tabelle setzt die
Mod von selbst jede Patch-Liste (eine `*Patches.cpp`) für sich ganz oder gar nicht und lässt einzelne Patches mit fehlender Adresse aus; Ticks
laufen nur für vollständige Listen; Stellen aus `PatchList::TickOptional` zählen dabei nicht (`rundenende-1-0-2`: Der Tick der Liste Reward
holt das zurückgehaltene Bestätigen des Hosts nach und läuft darum auch ohne die Adresse des Händlerkaufs). Auf einem Build ohne Tabelle nur mit `DDCOOP_PARTIAL_PATCHES=1` (`Start-Session.ps1 -PartialPatches`). Das Log
nennt gesetzte (`Liste … gesetzt`) und ausgelassene Listen (`Liste … ausgelassen`) und die Summe. Hooks einer gesetzten Liste können Code einer
ausgelassenen erreichen; fehlen die Kernlisten Player oder Client, sperrt `CoopBlocked` Lobby erstellen und beitreten. Im Referenz-Build bleibt es
bei allen Patches oder keinem.

| Datei | Seite | Inhalt |
|---|---|---|
| `PlayerPatches.cpp` | Host | Spawn und Spielerindex ohne `LocalPlayer`, Loot- und Gegner-Spawner ohne Spieler, `SpawnedPlayers` bei Registrierung und Controller-Tausch, Abgleich je Sekunde als Rückfall, Client-Position annehmen, Busplatz schont nur Figuren am Bus, Run-Ende ohne `LocalPlayer` |
| `ClientPatches.cpp` | Client | Refresh, Attribut-Tick, AttributeSet-Suche, Kartengenerator-Schritt, Figurenkomponente und ThreatLevel ohne Host-Objekte; Exp-Aggregation wartet auf AttributeSets; Blockaden nur beim Host; NetGUID-Pfade bleiben; SneakApproach wartet auf Mesh und PlayerState; keine lokale PowerUp-Kopie; `UReaperComponent.BeginPlay` bindet ohne GameMode nicht und der `AReaperSpawner` des Clients erzeugt keinen eigenen Sensenmann (Sensenmann des Hosts beim Client, [Befund](../../docs/archive/GAME_ANALYSIS.md#client-absturz-am-sensenmann-karte-nach-labyrinth-absturz)); Niederlage entscheidet der Host (`run-ende`), Client schaltet seine Rundenübersicht auf das Run-Ende um; der Run-Stand gehört dem Host, ein Netz-Client führt `URunPersistencyManager.OnRoundChanged` und `ResavePersistable` nicht aus (`client-runstand-abbruch`); Nacht ohne Gefahr |
| `MovementPatches.cpp` | beide | Client: eigene Figur übernimmt das Lauftempo aus dem replizierten Attribut `MovementSpeed` und dodgt bei HP 0 nicht ([Tod des Clients](../../docs/archive/GAME_ANALYSIS.md#tod-des-clients-tod-client)), eigene Figur bekommt nach haengendem Dodge Reibung und Schwerkraft zurueck, fremde Figur folgt dem replizierten Ort bei unbekannter Unterlage oder fehlendem Modus. Host: Richtung des Client-Dodges aus der Meldung des Clients (`0x500`, Schlüssel der Aktivierung), Schätzung nur als Rückfall; Hook auf `LaunchCharacter` der Spielerfigur lässt den Rückstoß an der Client-Figur aus ([Themen-Datei](../../docs/themen/SPIELER_UND_KAMERA.md)); [Dodge](../../docs/archive/GAME_ANALYSIS.md#dodge-des-clients-beim-host-ausweichen-client), [Zwei-PC-Befund und Fix](../../docs/archive/GAME_ANALYSIS.md#dodge-im-zwei-pc-test-dodge-client-live) |
| `CameraPatches.cpp` | Client | Kamera-Spieler aus der `PlayerArray` statt aus dem GameMode, Bodenfix, gemeinsame Kamera als ViewTarget je Sekunde; Bewegungs-Restrictor ohne GameState stürzt nicht ab und bekommt ihn nachgetragen, siehe [Restrictor](../../docs/archive/GAME_ANALYSIS.md#client-absturz-im-restrictor-tick-absturz) |
| `InventoryPatches.cpp` | beide | Inventar-Unterobjekte über den klassischen Replikationspfad, Timer des Achievement-Detektors beim `EndPlay` löschen, Kartengenerator-Schritt nur für die aktuelle Welt; [Itemsack-Vergabe](../../research/spikes/itemsack-absturz/README.md) nur auf Authority außerhalb einer Client-Welt, beim Host [für alle Spieler](README-HANDEL.md#itemsack-für-alle-spieler); abschaltbare Inventar-Diagnose in `RewardPatches.cpp` |
| `MapPatches.cpp` | beide | Gleiche Karte: Der Host meldet Seed, Profil, Größe, Tags und PCG-Graph seiner Erzeugung, der Kontrollkanal bringt sie zum Client (`Sync/World/MapSync.cpp`), dessen Erzeugung wartet darauf; lokale Kopien replizierter Child Actors unterdrückt, gleiche Seeds der PCG-Instanzen. Siehe [Gleiche Karte in der Mod](../../docs/archive/GAME_ANALYSIS.md#gleiche-karte-in-der-mod-missionsstart) |
| `TravelPatches.cpp` | Host | Reiseschritt des Ladeablaufs als `servertravel`; allein und ins Hauptmenü wie gewohnt |
| `WidgetPatches.cpp` | Client | `WP_UI` wartet auf den GameState; Zielanzeige ordnet Markierungen nur am lebenden Widget; Beobachter nach jedem `ProcessEvent` |
| `RemoteP2Patches.cpp` | Host | Remote-Spieler als P2 in `ActivePlayers` des Coop-Subsystems, ohne zweiten `LocalPlayer`; beim Verlassen nur die eigene Bindung entfernen; lokale P2-Gerätepflicht nur bei vollständiger Bindung ausnehmen. Koop-Modus erst nach `AllowRemoteCoop()`, siehe [Remote-Spieler](#remote-spieler-als-p2) |
| `HealthBarPatches.cpp` | Client | Lebensleisten nach repliziertem `OnRep_Health` und `OnRep_MaxHealth` |
| `EnemyTelegraphPatches.cpp` | beide | Warnanzeigen der Gegnerangriffe: Host meldet Kreise (`SpawnCircleTelegraph`) und Sprint-Striche (`UTackleAbilityExecution`) über `0x900`, der Client zeigt dasselbe Niagara-System bzw. treibt die eigene Komponente des Gegners; siehe [Warnanzeigen](../../docs/archive/GAME_ANALYSIS.md#warnanzeigen-der-gegner-beim-client-opt-gegner-indikatoren) |
| `LocalDevicePatches.cpp` | beide | Im Netzwerkspiel bleiben lokale Geräte bei Spieler 0: keine Gerätezuordnung oder kein Entwurf für P2, kein zweiter `LocalPlayer`; ohne Netzwerk unverändert, siehe [Eingaben getrennt](../../docs/archive/GAME_ANALYSIS.md#eingaben-getrennt-eingaben) |

Weitere Patch-Listen ergänzen beim Client, was nur beim Host läuft (Darstellung, Ton, Werte), oder regeln Host-Werte für den Koop. Die Befunde nennt der Kopfkommentar jeder Datei.

| Datei | Seite | Inhalt |
|---|---|---|
| `Patches.cpp` | beide | `Patches::Install` und `Patches::Tick`: Reihenfolge der Listen, Prüfen vor dem Setzen, `DDCoopPatchState` |
| `AirdropPatches.cpp` | beide | Öffnen und Rewards eines Airdrops (`RewardChest.OpenCrate`, `OpenAirdropChoices`) nur beim Host, nie in der Client-Welt; Dev-Schalter lässt eine Figur ohne Auswahl durch ([Airdrop-Auswahl](README-AUSWAHL.md#airdrop-auswahl)) |
| `BloodPatches.cpp` | beide | `opt-blut`: Client ruft beim Multicast `Multi_OnDie` das native `ActivateDeathVFX` des Gegners; `client-treffer-blut`: Host markiert Treffer mit Blut in der Schadenszahl-Nachricht `0xA00`, Client ruft denselben VFX-Spawner |
| `BodyPartPatches.cpp` | Client | `opt-koerperteile`: Bei `Multi_OnDie` führt der Client den Chaos-Zerlegungs-Cue des Gegners lokal und nicht repliziert aus |
| `BusBarPatches.cpp` | Client | `opt-busbalken`: Ladebalken der Busabfahrt aus replizierten Daten (Tank voll, alle Figuren im Busbereich); Abfahrt entscheidet der Host |
| `BusFloorPatches.cpp` | beide | `busplatz-ohne-boden`: Jede Seite hält ihre eigene Figur am Busplatz, bis Weltzeit läuft und Boden da ist, und fängt sie beim Durchfallen auf; Regeln in `BusFloorPolicy.h` |
| `CharacterPatches.cpp` | beide | `charakter-wahl`: Figur der Gegenseite mit deren Wahl (`Sync/Players/CharacterSync.cpp`), Host spielt Client-Figuren mit deren Definition; `client-raumanzug`: Host führt den Ausrüstungsschritt mit der Wahl des Clients aus; Regeln in `CharacterPolicy.h` |
| `CoopScalingPatches.cpp` | Host | `coop-schwierigkeit`: Spielerzahl für Gefahrstufe und XP-Schwelle (Hook auf `GetSharedPlayerCount`, an der Rücksprungadresse erkannt), Aufschlag ab drei Spielern, Tagesmaximum der Gefahr; Regeln in `CoopScalingPolicy.h` |
| `CrateSoundPatches.cpp` | Client | `opt-dash-aufprall`: Bei jedem `ShowEffect` der Power-up-Kiste spielt der Client deren Bruchton am Kistenort |
| `DamageNumberPatches.cpp` | beide | `opt-schadenszahlen`: Host merkt je Treffer Ziel, Betrag und Flags (`0xA00`), Client ruft denselben Handler an seinem Controller |
| `ExpPatches.cpp` | beide | XP-Bälle: Host zeichnet jede native Spawn-Anfrage auf, Client spielt sie nur zur Anzeige nach; `ReceiveExp` beim Client gesperrt, XP-Stand kommt vom Host |
| `FacingPatches.cpp` | Client | `opt-blickrichtung-client`: Gierwinkel der replizierten Hände-Drehung als Blickwinkel des Richtungs-Meshs |
| `LootBarPatches.cpp` | Client | `opt-lootbalken`: replizierten Fortschritt der Lootstelle an das native Widget weiterreichen |
| `NetRatePatches.cpp` | Host | `opt-gegner-spawnverzug`: Netzrate je Client anheben (`MaxClientRate`, `CurrentNetSpeed`), jede Sekunde; `DDCOOP_TEST_NET_RATE` nur zum Messen |
| `PowerUpPatches.cpp` | beide | `opt-powerups-client`: Host stellt lokal vorhergesagte Fähigkeiten auf `ServerOnly`; Client lässt das native Auslösen laufen und meldet geleerte Slots, der Host löst sie an der Client-Figur aus; `DDCOOP_POWERUPS_NATIVE=1` zum Vergleich |
| `ProjectilePatches.cpp` | beide | Host schaltet Bewegungs- und Root-Komponenten-Replikation der Projektile ein (Ort, Größe); Client schreibt nach `OnRep_ReplicatedMovement` das replizierte Tempo in die Projektilbewegung (`ProjectileVelocityPolicy.h`) |
| `RoundStatsPatches.cpp` | beide | `opt-ergebnis-werte`: Client setzt die Werte der Rundenübersicht auf den Stand des Hosts, vor dem Rundenende und nach seiner eigenen Tagesbuchung; beim Run-Ende zeigt er die Summen des Hosts |
| `RouteMapPatches.cpp` | Client | `opt-routenkarte`: Client übernimmt Seed, Wahl, Kennungen und Fortschritt der Route vom Host und erzeugt die Karte selbst; `UBusPanel::OpenPanel` bekommt für diesen Aufruf die Authority-Rolle |
| `WalkAnimationPatches.cpp` | Host, alle | `opt-laufanimation-client`: manueller Modus des Tempo-Providers für die Client-Figur, geglättetes Tempo (`WalkVelocityPolicy.h`); `beitritt-absturz-0x150`: Anim-Instanz-Suche nur mit `PaperZDAnimationComponent` |
| `WeaponSoundPatches.cpp` | beide | `opt-waffen-sound`: Client spielt den Schusssound bei jedem `TriggerWeaponShotFX`; Host meldet Nachladen (`0xB00`), Client ruft `PlayReloadSound` an seinen Händen |

**Alle oder keiner.** `Patches::Install` läuft in `Game::Start` vor dem ersten Takt. Es prüft zuerst jede Stelle (Bytes, vtable-Einträge)
und setzt erst dann alle Patches. Passt eine Stelle nicht oder fehlt Platz für Code-Höhlen, setzt es keinen; Spiel wie ohne Mod, Coop gesperrt.
Ganze Funktionen hängt `Core::Hooks` (MinHook) ein, Stellen mitten in einer Funktion springen in Code-Höhlen aus `CodeCave.h`.
Was Spielobjekte braucht (`Default__DDMissionGameMode`, Funktionsnamen), holt `Patches::Tick` auf dem Game Thread nach.

**Mod und Spike.** Die Mod exportiert `DDCoopPatchState` (0 offen, 1 alle gesetzt, 2 keiner, 3 ein Teil). Findet der Spike die Mod mit 1 oder 3,
setzt er seine eigenen Fassungen nicht und meldet seinen Phasenbeobachter über `DDCoopObserveProcessEvent` an. Seit `missionsstart`
gilt das auch für Karte und PCG (`MapGen.cpp`, `Pcg.cpp`). Testhilfen und Messung bleiben im Spike.

### Remote-Spieler als P2

Aus der Spike-Probe [`remote-p2`](../../research/spikes/a-connect/RemoteP2.md), Aufgabe `remote-spieler`. Der Host trägt in jedem Takt den
aktuellen lokalen und den Remote-Controller als Schlüssel 0 und 1 in `ULocalCoopSubsystem::ActivePlayers` ein, mit dem nativen Map-Add und
schwachen Verweisen. Danach liefert `GetPlayerController(1)` den Remote-Controller und `GetActivePlayerCount()` 2. Nur beim Listen-Host mit
genau einem `LocalPlayer` und höchstens zwei aktuellen Controllern, sonst ändert die Mod nichts. `Patches::RemoteP2Bound()` meldet den Zustand.

**Koop-Modus bleibt aus.** `SetCoopEnabled(true)` und die native Beitrittsmeldung `OnPlayerJoined(1, …)` laufen erst, wenn
`Patches::AllowRemoteCoop()` gerufen wurde. Mit Koop-Modus wartet das Lager am Tagesende auf „Bestätigen & Wechseln“ von P2 und hängt, und
die Airdrop-Auswahl wartet auf den Claim von P2. Gelöst wurde beides ohne Koop-Modus (`inventar-lokal`, `bestaetigen-alle`,
`rundenende-client`), der Modus bleibt deshalb aus. Zurückschalten ist nicht vorgesehen: `SetCoopEnabled(false)` entfernt laut Analyse vorher einen vorhandenen P2.

**Geprüft** (05.11.2026, Build `26187885`, `Start-Session.ps1 -Build -Mod -Tunnel Lobby`, Seed `20795`, ein PC):

- Ohne Koop-Modus: In MetaBase und an Tag 1 bis 3 nach jedem Wechsel `p1=true p2=true aktiv=2`. Lager, Routenkarte und ein Level-up-Airdrop,
  vom Nutzer eingesammelt, liefen wie ohne Mod. Inventare gleich, kein Absturz.
- Mit Koop-Modus (Gegenprobe): Grüne P2-Markierung über der Client-Figur, kein Controller-Fenster. `Test-NetEnd.ps1 -Cases b,d`: Bindung
  beim Verlassen und beim harten Abbruch entfernt (`aktiv=1`, `reconnect=0`), nach dem Neubeitritt neu gesetzt. Das Lager am Ende von
  Tag 1 hing mit beiden Rucksäcken bei „Bestätigen & Wechseln“, deshalb der Standard aus.
- Wegfall ohne Abmeldung (`opt-host-absturz-trennung`): Der Host merkt sich die Figur des Remote-Spielers. Ist sie abgebaut, nimmt
  `TickReaperPlayers` sie im selben Tick aus `UReaperComponent::Players`, sonst liest der Zeitgeber des Sensenmanns nach der
  nächsten Garbage Collection am Nullzeiger und der Host stürzt ab. Belege und Läufe:
  [Host-Absturz nach hartem Wegfall des Clients](../../docs/archive/GAME_ANALYSIS.md#host-absturz-nach-hartem-wegfall-des-clients-opt-host-absturz-trennung).

**Geprüft** (04.11.2026, Build `26187885`, `Start-Session.ps1 -Build -Mod`, Seed `20795`): MetaBase, dann Tag 1 bis 5 über die echte Route,
danach Niederlage und „Zurück zur Basis“. Kein Absturz, die Inventare waren nach jedem Wechsel gleich. `SpawnedPlayers` kam bei jedem Wechsel
über Registrierung und Tausch in Ordnung, der Abgleich je Sekunde hatte nichts zu tun. Gegriffen haben im Log: Reise, Zeitanfragen, Busplatz,
Controller-Tausch, Client-Position, Kamera, PowerUp, Lebensleisten. Die übrigen Schutzstellen (HUD, Exp, Blockade, alter Kartengenerator)
wurden in diesem Lauf nicht gebraucht; ihre Logik ist mit `tests/GameTests/PatchTests.cpp` und aus den Spike-Läufen belegt.

## Spike

Die Mod braucht den Spike im Spiel nicht. Spieltest ohne Spike am 24.11.2026 auf Build `26786272`, ein PC, zwei Instanzen:
Tag 1 bis zum Rundenende, Rundenübersicht, Lager und Routenkarte beim Client, Reise an Tag 2, kein Absturz.
Der Spike (`research/spikes/a-connect`) bleibt nur als Testwerkzeug für Befehle wie `!finish`, Godmode, `!wave` und feste Seeds, die `Travel-Day.ps1`, `Run-Route.ps1` und die `Test-*.ps1` nutzen.
Seine eigenen Fassungen der Spielfehler-Fixes lässt er aus, sobald die Mod läuft. Neue Fixes gehören nur in die Mod.
Früherer Stand: [Archiv](../../docs/archive/OHNE-SPIKE.md).
