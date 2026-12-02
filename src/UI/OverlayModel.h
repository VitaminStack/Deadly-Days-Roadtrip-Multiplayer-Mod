#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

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
    ToggleAirdropPickup = 8, FireRateUp = 9, FireRateDown = 10, DamageUp = 11, DamageDown = 12, ProjectilesUp = 13,
    ProjectilesDown = 14, XpGainUp = 15, XpGainDown = 16, LootRadiusUp = 17, LootRadiusDown = 18
};
inline constexpr uint8_t LastDevButton = static_cast<uint8_t>(DevButton::LootRadiusDown);

// Stand für den Dev-Tab: Godmode und Airdrop-Sperre der eigenen Figur (wie angefordert), Bedrohungsstufe (-1 unbekannt) und
// die letzte Aktion.
struct DevView
{
    bool Godmode = false;
    bool AirdropPickupOff = false;
    int32_t Threat = -1;
    std::string Last;
    std::string Stats; // Tab "Stats": Werte der eigenen Figur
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
    // Dev-Tab, thread-sicher; Last höchstens 128 Bytes.
    void PublishDev(DevView View);
    OverlaySnapshot Snapshot() const;
    bool Submit(LobbyRequest Request);
    // Dev-Tab: merkt sich den Knopf (Bit 1 << Wert), nur im Zustand Playing. Gelesen wird im Game-Thread-Takt.
    bool RequestDev(DevButton Button);
    uint32_t TakeDevRequests();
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
