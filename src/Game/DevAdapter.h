#pragma once
#include <cstdint>
#include <optional>

// Entwickler-Werkzeuge des Overlay-Tabs "Dev". Entfernen vor dem Release (TODO `opt-dev-tab`).
// Nur der Host fuehrt aus; Client-Knoepfe kommen als Anfrage beim Host an. Nur Game Thread.
namespace Game
{
enum class DevAction : uint8_t
{
    SpawnXp = 1, // XP-Baelle (200) um die Figur des Spielers, ueber UExpSubsystem::RequestExpSpawning
    FullTank = 2, // Tank am Missions-GameState auf sein Maximum, repliziert zum Client
    ToggleGodmode = 3, // Unverwundbarkeit der Figur des Spielers umschalten (DDCharacter.DD_ToggleInvincible)
    SpawnZombies = 4, // Gegner am Bodenpunkt unter dem Cursor des Drueckenden (AEnemySpawner::TrySpawnFreshEnemy)
    SpawnRandomItem = 5, // Itemsack mit zufaelligem Item neben der Figur (SpawnSpecificItemLoot)
    ThreatUp = 6, // Bedrohungsstufe um DevPolicy::ThreatStep hoeher (DDCheatManager.DD_SetThreatLevel), nur beim Host
    ThreatDown = 7, // ebenso niedriger, nie unter 0
    ToggleAirdropPickup = 8, // Figur des Spielers oeffnet keine Airdrops mehr (OpenCrate beim Host gesperrt) bzw. wieder
    // Werte des Spielers (Tab "Stats"), je Wert hoch und runter, Stufen in DevPolicy::StatOf und NextStatValue.
    FireRateUp = 9, FireRateDown = 10, // CommonAttributeSet.AttackSpeedBuff
    DamageUp = 11, DamageDown = 12, // DDCharacterAttributeSet.RangedDamageMultiplier
    ProjectilesUp = 13, ProjectilesDown = 14, // WeaponData.ProjectileCount der ausgeruesteten Fernwaffen (je Waffentyp)
    XpGainUp = 15, XpGainDown = 16, // DDCharacterAttributeSet.ExperienceGainMultiplier
    LootRadiusUp = 17, LootRadiusDown = 18, // DDCharacterAttributeSet.LootRadius
};
inline constexpr uint8_t LastDevAction = static_cast<uint8_t>(DevAction::LootRadiusDown);

struct DevPosition { double X, Y, Z; };

// Wahr, wenn die Aktion beim Host ausgefuehrt wurde. Player: Controller des Clients (Game/RemotePlayers.h), 0 die eigene Figur.
// Target: Weltpunkt fuer SpawnZombies, von der drueckenden Seite ueber CursorGroundPosition bestimmt.
bool RunDevAction(DevAction Action, uintptr_t Player, std::optional<DevPosition> Target = {});

// Lokal auf jeder Seite: Bodenpunkt unter dem Mauszeiger auf Hoehe der eigenen Figur. Merkt sich den letzten
// gueltigen Wert, denn beim Klick im Overlay liegt der Zeiger nicht mehr ueber dem Spielbild. Jeden Takt aufrufen.
std::optional<DevPosition> CursorGroundPosition();

// Host, Hook RewardChest.OpenCrate: wahr, wenn der Dev-Schalter dieser Figur das Oeffnen von Airdrops sperrt. Nur Game Thread.
bool AirdropPickupBlocked(uintptr_t Character);

// Werte der eigenen Figur fuer den Tab "Stats", leer wenn nicht lesbar. Nur Game Thread. Die Projektile stehen in den
// Waffen der Figur, die nur der Host hat; beim Client bleiben sie leer.
struct DevStats
{
    std::optional<float> FireRate, Damage, XpGain, LootRadius;
    std::optional<int32_t> Projectiles;
};
DevStats ReadOwnStats();

// Eigene Figur (0 ohne Mission oder Figur), fuer den angezeigten Godmode-Stand. Nur Game Thread.
uintptr_t OwnPawn();
}
