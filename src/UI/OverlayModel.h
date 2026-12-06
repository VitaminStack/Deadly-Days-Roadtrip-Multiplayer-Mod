#pragma once

#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "Core/Dispatcher.h"
#include "Net/CoopMode.h"

namespace UI
{
enum class SessionState { Unavailable, Offline, Connecting, Lobby, Playing, Failed };
enum class SessionRole { None, Host, Client };
enum class LobbyAction { Create, Join, Invite, Leave, SetMode };
// Dev-Tab (Entwicklerwerkzeug, vor dem Release entfernen). Werte entsprechen Game::DevAction.
enum class DevButton : uint8_t
{
    SpawnXp = 1, FullTank = 2, ToggleGodmode = 3, SpawnZombies = 4, SpawnRandomItem = 5, ThreatUp = 6, ThreatDown = 7,
    ToggleAirdropPickup = 8, Revive = 10 // 9 ist SetStat (Tab "Stats"), kein Knopf
};
inline constexpr uint8_t LastDevButton = static_cast<uint8_t>(DevButton::Revive);

// Numpad-Taste eines Dev-Knopfes: Numpad 1 bis 8 wie der Wert, Revive auf Numpad 9; 0 ohne Knopf (9).
constexpr int DevHotkey(uint8_t Button)
{
    constexpr int Numpad0 = 0x60; // VK_NUMPAD0
    return Button >= 1 && Button <= 8 ? Numpad0 + Button : Button == static_cast<uint8_t>(DevButton::Revive) ? Numpad0 + 9 : 0;
}

// Tab "Stats": Namen der Spielerwerte, Index wie Game::DevPolicy::Stat (dort geprüft, siehe DevStatusSink in Mod.cpp).
inline constexpr const char* DevStatNames[] = { "Fire rate", "Ranged damage", "Projectiles", "Crit chance", "Crit damage",
    "Reload time", "Melee damage", "Melee speed", "XP gain", "Loot radius", "Attraction speed", "Scrap gain", "Luck",
    "Powerup cooldown", "Clip size", "Extra weapon slots", "Health", "Max health" };
inline constexpr uint8_t DevStatCount = static_cast<uint8_t>(std::size(DevStatNames));
struct DevStatRequest
{
    uint8_t Stat = 0;
    float Value = 0;
};

// Stand für den Dev-Tab: Godmode und Airdrop-Sperre der eigenen Figur (wie angefordert), Bedrohungsstufe (-1 unbekannt) und
// die letzte Aktion.
struct DevView
{
    bool Godmode = false;
    bool AirdropPickupOff = false;
    int32_t Threat = -1;
    std::string Last;
    std::vector<std::string> StatValues; // Tab "Stats": Werte der eigenen Figur, Index wie DevStatNames
};

struct OverlayStatus
{
    SessionState State = SessionState::Unavailable;
    SessionRole Role = SessionRole::None;
    std::string Message = "Steam lobby and transport are not connected yet.";
    uint64_t LobbyId = 0;
    unsigned Players = 0;
    unsigned PingMs = 0;
    bool HasPing = false;
    bool CanCreate = false;
    bool CanJoin = false;
    bool CanInvite = false;
    bool CanLeave = false;
    // coop-modus-wahl: Modus der Sitzung oder die Wahl für die nächste Lobby; fest, solange die Sitzung läuft. Wählen nur, wenn
    // CanChooseMode (ohne Sitzung, außerhalb eines Runs).
    Net::CoopMode Mode = Net::CoopMode::Own;
    bool ModeLocked = false;
    bool CanChooseMode = false;
};

struct LobbyRequest
{
    LobbyAction Action;
    uint64_t LobbyId = 0;
    // Nur für SetMode.
    Net::CoopMode Mode = Net::CoopMode::Own;
};

struct OverlaySnapshot
{
    OverlayStatus Status;
    bool HasBackend = false;
    bool Pending = false;
    std::string Diagnostics = "Desync: waiting for control channel/mission world";
    // Hinweis über dem Spielbild, unabhängig von F8. Leer: kein Hinweis.
    std::string Notice;
    DevView Dev;
    // Ergebnis des Release-Feeds für die Statuszeile, etwa "update v35" oder "withdrawn". Leer: nichts zu melden.
    std::string Update;
};

// No SDK or engine pointers. Producer publishes copied values; actions only run in Dispatcher::Drain.
class OverlayModel
{
public:
    using ActionHandler = std::function<void(LobbyRequest)>;
    explicit OverlayModel(Core::Dispatcher& Dispatcher = Core::GameThread());
    void Bind(ActionHandler Handler);
    void Publish(OverlayStatus Status);
    void PublishDiagnostics(std::string Text);
    // Thread-sicher, höchstens 256 Bytes. Der Hinweis hängt weder an Lobby-Updates noch an der Sichtbarkeit des Statusfensters.
    void PublishNotice(std::string Text);
    // Thread-sicher, höchstens 64 Bytes.
    void PublishUpdate(std::string Text);
    // Dev-Tab, thread-sicher; Last höchstens 128 Bytes.
    void PublishDev(DevView View);
    OverlaySnapshot Snapshot() const;
    bool Submit(LobbyRequest Request);
    // Dev-Tab: merkt sich den Knopf (Bit 1 << Wert), nur im Zustand Playing. Gelesen wird im Game-Thread-Takt.
    bool RequestDev(DevButton Button);
    uint32_t TakeDevRequests();
    // Tab "Stats": neuer Wert für einen Spielerwert, nur im Zustand Playing, höchstens 32 offen. Geprüft wird beim Host.
    bool RequestStat(DevStatRequest Request);
    std::vector<DevStatRequest> TakeStatRequests();
    static bool CanDev(const OverlaySnapshot& Snapshot);
    // Je Knopf: Die Bedrohungsstufe bucht nur der Host, beim Client bleiben ihre Knöpfe aus.
    static bool CanDevButton(const OverlaySnapshot& Snapshot, DevButton Button);
    static bool CanSubmit(const OverlaySnapshot& Snapshot, LobbyRequest Request);
    static bool ParseLobbyId(const std::wstring& Text, uint64_t& Value);

private:
    struct SharedState;
    std::shared_ptr<SharedState> State;
    Core::Dispatcher& Dispatcher;
};
}
