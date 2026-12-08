#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "Game/Patches.h"
#include "Game/WorldAdapter.h"

// Gemeinsames der Patch-Dateien. Nur innerhalb von src/Game benutzen.
namespace Game::Patches
{
// Absolute Adresse zu einer RVA des Referenz-Builds, für den laufenden Build umgerechnet. 0, wenn unbekannt.
uintptr_t At(uintptr_t Rva);
// Wie At(Rva) plus Offset, etwa ein vtable-Eintrag. 0, wenn Rva unbekannt ist.
uintptr_t At(uintptr_t Rva, uintptr_t Offset);

constexpr uint8_t CallRel32 = 0xE8;
constexpr uint8_t JumpRel32 = 0xE9;
// Wahr, wenn an Site ein call/jmp rel32 (Opcode) auf At(TargetRva) steht. Statt fester rel32-Bytes in Code::Expect, die sich
// mit jedem Spiel-Build verschieben. Protokolliert sonst wie Code::Expect.
bool ExpectBranch(uintptr_t Site, uint8_t Opcode, uintptr_t TargetRva, std::string_view Where);

// Aktuelle Welt und Rolle, auch aus Hooks heraus, also ohne Prüfung auf den Drain-Thread. Lesen ist abgesichert.
uintptr_t CurrentWorld();
NetRole CurrentRole();

// Klasse von Object heißt ClassName oder erbt davon.
bool IsA(uintptr_t Object, const char* ClassName);

// Patchlisten und Ticks je Datei.
std::span<const Patch> PlayerPatches();
std::span<const Patch> ClientPatches();
std::span<const Patch> CameraPatches();
std::span<const Patch> InventoryPatches();
// opt-powerups-client, in der Liste Inventory: Power-up-Slots löst der Host aus (PowerUpAdapter.h).
Patch PowerUpSlotPatch();
// client-powerup-taste, in der Liste Inventory: Power-up-Tasten beim Client nachbinden (PowerUpAdapter.h).
Patch PowerUpInputPatch();
std::span<const Patch> TravelPatches();
std::span<const Patch> WidgetPatches();
std::span<const Patch> HealthBarPatches();
std::span<const Patch> AirdropPatches();
std::span<const Patch> ExpPatches();
// coop-schwierigkeit, in der Liste Exp: Gefahrstufe und XP-Schwelle nach Spielerzahl beim Host (CoopScalingPolicy.h).
Patch CoopScalingPatch();
// coop-schwierigkeit, ebenfalls in der Liste Exp: „Max. Gefahrenlevel“ bucht beim Host das Maximum des Tages.
Patch DayEndThreatPatch();
// Host: Spielerzahl mit Frist halten und den Aufschlag der Gefahrstufe setzen. Aus Tick, je Sekunde.
void TickCoopScaling(NetRole Role, bool Second);
std::span<const Patch> RemoteP2Patches();
std::span<const Patch> RewardPatches();
// Stellen der Liste Reward, ohne die Rewards::Tick auskommt, siehe PatchList::TickOptional.
std::span<const uintptr_t> RewardTickOptionalSites();
std::span<const Patch> MapPatches();
// opt-ergebnis-werte, in der Liste Map: Werte der Rundenübersicht lesen und setzen (RoundStatsAdapter.h). TickMap kommt ohne
// diese Stellen aus, darum zählen sie dort als TickOptional.
Patch RoundStatsPatch();
// opt-rundenstempel, ebenfalls in der Liste Map: Tagesstempel der Rundenübersicht beim Client wie beim Host (RoundStatsAdapter.h).
Patch RoundStampsPatch();
// werte-je-spieler, ebenfalls in der Liste Map: Host bucht zu zweit je Spieler, die Übersicht zeigt jedem seine eigenen Werte.
Patch PlayerStatsPatch();
// Host: Buchen je Spieler an, solange der Remote als P2 gebunden ist (RoundStatsPolicy.h, BookPerPlayer). Aus TickMap je Sekunde.
void TickPlayerStats(NetRole Role);
std::span<const uintptr_t> RoundStatsTickOptionalSites();
std::span<const Patch> LocalDevicePatches();
std::span<const Patch> CharacterPatches();
std::span<const Patch> BodyPartPatches();
// opt-gegner-indikatoren: Warnanzeigen der Gegnerangriffe, Host meldet, Client zeigt lokal.
std::span<const Patch> EnemyTelegraphPatches();
// opt-schadenszahlen: Host merkt Treffer am Schadenszahl-Handler, Client ruft ihn selbst auf (DamageNumberAdapter.h).
std::span<const Patch> DamageNumberPatches();
// client-treffer-blut, in der Liste DamageNumber: Hook am VFX-Spawner der Gegner, Host markiert Treffer-Blut (BloodAdapter.h).
Patch HitBloodPatch();
// Stellen von HitBloodPatch: Der Tick der Liste DamageNumber (Gegnersounds) braucht sie nicht, siehe PatchList::TickOptional.
std::span<const uintptr_t> HitBloodTickOptionalSites();
// opt-waffen-sound: Host meldet seine Nachladesounds, Client startet Schuss- und Nachladesound lokal (WeaponSoundAdapter.h).
std::span<const Patch> WeaponSoundPatches();
// opt-routenkarte: Routenkarte des Hosts beim Client (RouteMapAdapter.h).
std::span<const Patch> RouteMapPatches();
std::span<const Patch> WalkAnimationPatches();
// opt-schuss-animation: Client übernimmt das replizierte Tempo der Projektile (ProjectilePatches.cpp).
std::span<const Patch> ProjectilePatches();
// opt-kopie-ruhe-ruecksprung: Host lässt den Rückstoß an der Client-Figur aus (MovementPatches.cpp).
std::span<const Patch> MovementPatches();
// Host: Figur, die bei RewardChest.OpenAirdropChoices die native Auswahl bekommt (die des Hosts statt des Remote-P2).
uintptr_t RewardCharacter(uintptr_t Character);
// Client: Wahr, wenn ProcessEvent einen Server-RPC mit einer lokalen Anzeige-Instanz der Airdrop-Auswahl nicht senden soll.
bool FilterRewardEvent(uintptr_t Object, uintptr_t Function, void* Params);

// Host mit vollständiger P2-Bindung des Remote-Spielers: Coop-Subsystem, lokaler und Remote-Controller.
bool BoundRemoteP2(uintptr_t& Coop, uintptr_t& Host, uintptr_t& Remote);
// Host, aus ProcessEvent: Wahr, wenn das Ereignis Betreten oder Verlassen eines MetaBase-POI durch die Remote-Figur ist und
// nicht laufen soll (charakter-wahl).
bool FilterRemotePoiOverlap(uintptr_t Function, void* Params);

void TickPlayers(NetRole Role, bool Second);
void TickCamera(NetRole Role, bool Second);
// opt-busbalken, Client: Ladebalken der Busabfahrt aus replizierten Daten.
void TickBusBar(NetRole Role);
// lager-hp-abweichung, HealthBarPatches.cpp: Host stößt in der Pause die Replikation geänderter Spieler-HP an.
void TickHealthReplication(NetRole Role);
// opt-lootbalken, Client: Fortschrittsbalken der Lootstellen aus dem replizierten Wert.
void TickLootBar(NetRole Role);
// opt-dash-aufprall, aus CrateSoundPatches.cpp: Client spielt den Bruchton der Power-up-Kiste bei ShowEffect selbst. Nur Game Thread.
void TickCrateSound(NetRole Role);
// opt-blut, Client: Blut und Fleisch beim Tod eines Gegners aus dem nativen Multi_OnDie.
void TickBlood(NetRole Role);
// opt-blut, Client: Weitere Anzeige beim Gegnertod (etwa opt-koerperteile) ohne eigenen ProcessEvent-Beobachter. Der Aufruf kommt
// nach den nativen Tod-Effekten, auf dem Game Thread, nur fuer lebende Gegner. Zwei Plaetze.
using EnemyDeathListener = void (*)(uintptr_t Enemy);
bool AddEnemyDeathListener(EnemyDeathListener Listener);
// opt-koerperteile, Client: Zerfall sterbender Gegner lokal aus dem replizierten Multi_OnDie.
void TickBodyParts(NetRole Role);
// opt-blickrichtung-client, Client: Blickwinkel der Hände aus ihrer replizierten Drehung, damit das Richtungs-Mesh sich dreht.
void TickFacing(NetRole Role, bool Second);
// opt-item-sound: Liste der beim Client gespielten Aufsammel-Objekte je Welt, Zähler im Log (InventoryPatches.cpp).
void TickLootSound(NetRole Role);
// Client, aus ProcessEvent: Wahr, wenn ein empfangenes LootBase.Client_PlaySound ein schon gespieltes Objekt doppeln würde.
bool FilterLootSoundEvent(uintptr_t Object, uintptr_t Function);
// opt-waffen-sound, Client: Schusssound lokal aus dem replizierten Multicast der Waffe.
void TickWeaponSounds(NetRole Role);
// opt-gegner-sound: Host löst die Projektilfelder für die Treffermarke auf, Client spielt Treffer- und Angriffssounds lokal.
void TickEnemySounds(NetRole Role);
void TickWidgets(NetRole Role);
void TickProjectiles(NetRole Role, bool Second);
// client-items-wirkung, Host: Item-Fähigkeiten (Granate, Heil-Kit) laufen beim Host für alle Figuren (ItemAbilityPatches.cpp).
void TickItemAbilities(NetRole Role, bool Second);
// opt-haende-vorschau-items, Client: Hände-Wirkungen von Hantel, Hand des Blutes und Plasmahand gespiegelt (HandEffects.cpp).
void TickHandEffects(NetRole Role, bool Second);
// Aus ProcessEvent, vor dem Original: stellt die Fähigkeitsklassen eines Items um, bevor das Spiel sie vergibt.
void PrepareItemAbilities(uintptr_t Function, void* Params);
// Aus ProcessEvent, vor dem Original: holt beim Host SetupAbility für Fähigkeiten mit Zustand der Client-Figur nach.
void PrepareRemoteAbilityState(uintptr_t Object, uintptr_t Function);
void TickMovement(NetRole Role, bool Second);
// opt-gegner-spawnverzug, Host: Netzrate je Client über den Unreal-Standard anheben (NetRatePatches.cpp).
void TickNetRate(NetRole Role, bool Second);
// opt-laufanimation-client, Host: Tempo der Client-Figur fuer ihre Laufanimation aus ihrem Ort messen lassen.
void TickWalkAnimation(NetRole Role, bool Second);
void TickRemoteP2(NetRole Role);
void TickMap(NetRole Role, bool Second);
// spawn-nach-kartenaufbau, Client, aus der Freiräumung am Busplatz: Ort der eigenen Figur ins Log. Der Generator hat sie
// da schon an den Bus gesetzt, wenn es sie gab.
void NoteBusPlacement();
// busplatz-ohne-boden, Host und Client, aus der Freiräumung am Busplatz, vor (false) und nach (true) dem Original: Boden am
// Busort prüfen, ins Log schreiben und die eigene Figur halten, solange die Weltzeit steht oder dort kein Boden ist (BusFloorPatches.cpp).
void NoteBusFloor(bool AfterClear);
// busplatz-ohne-boden, aus der Freiräumung direkt vor und nach dem Original: Ort und Kugel der geschonten Actors ins Log, danach
// die Zahl der zerstörten Actors je Klasse.
void NoteBusClearStart(const uintptr_t* Keep, size_t Num);
void NoteBusClearEnd();
// busplatz-ohne-boden: Spielerfigur nahe an einem Actor der Schonliste des Spiels (KeepFigureAtBus). Ferne Figuren schont die Mod
// nicht, sonst räumt die Freiräumung auch um sie herum.
bool FigureNearBusKeep(uintptr_t Figure, const uintptr_t* Keep, int32_t Num);
// busplatz-vor-figur, Client, aus der Freiräumung am Busplatz vor jeder Prüfung: Schonliste und Bus ins Log. Num -1 ohne Liste.
void NoteBusKeep(const uintptr_t* Keep, int32_t Num, bool GameState);
// busplatz-ohne-boden, Host und Client, jeden Frame: Messung, Halten, Loslassen und Auffangen nach dem Busplatz; beim Client
// auch die Testschalter für späten Boden.
void TickBusFloor(NetRole Role);
// hotjoin-spawn-host, Host, aus MapPatches.cpp: Alter der eigenen Karte in der aktuellen Welt, nullopt ohne.
std::optional<uint64_t> HostMapAgeMs();
// hotjoin-spawn-host, Client, aus MapPatches.cpp: Id der Host-Karte, die der Client in dieser Welt übernommen hat (0 ohne), und ob
// seine Kartenerzeugung in dieser Welt fertig ist.
uint64_t ClientUsedMapId();
bool ClientMapReady();
// hotjoin-spawn-host, Host, aus der Controller-Registrierung (PlayerPatches.cpp): ein Remote-Controller kam dazu. Nach der eigenen
// Karte ist das ein Beitritt in die laufende Mission, dann sucht der Host einen Platz neben seiner Figur (BusFloorPatches.cpp).
void NoteRemoteRegistration(uintptr_t Controller);
// hotjoin-spawn-host, Client, aus der Freiräumung am Busplatz: wahr, wenn ein Platz des Hosts für diese Karte wartet. Dann räumt der
// Client am Bus nicht frei, die Figur kommt nach der Erzeugung neben den Host.
bool SkipBusClearForJoin();
void TickCharacters(NetRole Role, bool Second);
// opt-gegner-indikatoren, Client: Striche ohne Nachricht und abgelaufene Kreise ausblenden.
void TickEnemyTelegraphs(NetRole Role);

// rundenende-client, aus MapPatches.cpp: Host merkt sich sein Rundenende in der aktuellen Welt, run-ende: Lost bei einer Niederlage.
void NoteHostRoundEnd(bool Lost = false);
// run-ende, Host, aus MapPatches.cpp: Das gemerkte Rundenende der aktuellen Welt ist der Sieg am letzten Tag. Auch nach dem Senden:
// Der Host schickt das geänderte Rundenende sofort erneut (client-sieg-ohne-kennung).
void NoteHostRunWon();
// client-buspfeil, Client, aus ClientPatches.cpp: meldet den nach einem Wiederbeitritt behaltenen Tank des Hosts noch einmal, sobald
// die Anzeigen der HUD daran gebunden sind.
void TickFuelAnnouncement(NetRole Role);
// Client, aus ClientPatches.cpp: lokales FinishMission wie beim Bus, damit Rundenübersicht, Lager und Routenkarte beim
// Client selbst aufgehen. Falsch ohne Missions-GameState. Nur Game Thread.
bool FollowHostRoundEnd();
// run-ende, Client, aus ClientPatches.cpp: Schaltet die offene Rundenübersicht auf den nativen Bildschirm des Run-Endes um. Bei einer
// Niederlage blendet er ihre Knöpfe aus, der Host entscheidet die Rückkehr. Beim Sieg bleiben sie, Fortsetzen führt wie bisher ins
// Lager, falls der Host den Endlosmodus startet. Falsch, solange keine Übersicht offen ist. Nur Game Thread.
bool ShowRunEndPanel(bool Won);
// run-ende, Client: Das Spiel zeigt die Knöpfe der Übersicht nach ihrer Animation wieder an, darum solange erneut ausblenden.
void KeepRunLossButtonsHidden();
// opt-ergebnis-werte, Client am Sieg: Zeigt der Blueprint „Zurück zur Basis“ und Endlosmodus, auf „Fortsetzen“ zurückstellen. Wahr,
// wenn umgestellt wurde. Nur Game Thread.
bool KeepRunWinContinueOnly();
// client-sieg-ohne-kennung, Client: Merkt sich die offene Rundenübersicht für KeepRunWinContinueOnly, ohne sie zu ändern. Falsch ohne
// offene Übersicht. Durchsucht die Objektliste, darum höchstens einmal je Sekunde. Nur Game Thread.
bool FindRoundStatsPanel();
// Wahr, solange die gemerkte Rundenübersicht noch lebt.
bool RoundStatsPanelKnown();
// Für das Log: Sichtbarkeit der gemerkten Übersicht und ihrer Knöpfe „Zurück zur Basis“ und Endlosmodus.
std::string RunWinButtonsText();

// Diagnose für inventar-transaktion: Mit der Umgebungsvariable DDCOOP_TRACE_INVENTORY=1 protokolliert jeder Aufruf einer
// Inventar-, Item-, Rucksackfeld- oder Inventar-Panel-Funktion eine Logzeile. Sonst ohne Wirkung.
void TraceInventoryEvent(uintptr_t Object, uintptr_t Function, void* Params);
// Host: Wahr, wenn die Aktivierung eines Client-Dodges auf seine gemeldete Richtung wartet; dann nicht weiterreichen.
bool PrepareRemoteDash(uintptr_t Object, uintptr_t Function, void* Params);

// Server-RPC beim Client lokal ausführen statt senden (inventar-lokal), aus WidgetPatches.cpp. Nur Game Thread.
void ProcessEventLocal(uintptr_t Object, uintptr_t Function, void* Params);

// Beobachter nach jedem ProcessEvent, aus WidgetPatches.cpp.
void NotifyEventObservers(uintptr_t Object, uintptr_t Function, void* Params);
}
