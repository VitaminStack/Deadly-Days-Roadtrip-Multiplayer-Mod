#pragma once

#include <cmath>
#include <cstring>
#include <optional>
#include <span>
#include <vector>
#include "Game/DevAdapter.h"
#include "Game/DevPolicy.h"

// Client -> Host: Anfrage eines Dev-Knopfes (Overlay-Tab "Dev"). Die Aktion, bei SpawnZombies dazu der Bodenpunkt
// unter dem Cursor des Clients (lokal bestimmt), bei SetStat Nummer des Werts (1 Byte) und neuer Wert (float, 4 Byte).
// Der Host entscheidet und fuehrt aus.
// Entwicklerwerkzeug, vor dem Release entfernen (TODO `opt-dev-tab`).
namespace Sync::Dev
{
inline constexpr uint16_t Request = 0x600;

struct Message
{
    Game::DevAction Action;
    std::optional<Game::DevPosition> Target;
    std::optional<Game::DevStatValue> Value;
};

inline std::vector<uint8_t> Encode(const Message& In)
{
    std::vector<uint8_t> Out{static_cast<uint8_t>(In.Action)};
    if (In.Target)
    {
        Out.resize(1 + sizeof(Game::DevPosition));
        std::memcpy(Out.data() + 1, &*In.Target, sizeof(Game::DevPosition));
    }
    else if (In.Value)
    {
        Out.resize(6);
        Out[1] = In.Value->Stat;
        std::memcpy(Out.data() + 2, &In.Value->Value, sizeof(float));
    }
    return Out;
}

inline std::optional<Message> Decode(std::span<const uint8_t> In)
{
    // Die Bedrohung bucht nur der Host; jede andere Aktion darf ein Client anfragen.
    if (In.empty() || In[0] < 1 || In[0] > Game::LastDevAction || Game::DevPolicy::HostOnly(static_cast<Game::DevAction>(In[0])))
        return std::nullopt;
    Message Out{static_cast<Game::DevAction>(In[0]), std::nullopt, std::nullopt};
    const bool NeedsTarget = Out.Action == Game::DevAction::SpawnZombies;
    const bool NeedsValue = Out.Action == Game::DevAction::SetStat;
    if (In.size() != (NeedsTarget ? 1 + sizeof(Game::DevPosition) : NeedsValue ? 6 : 1))
        return std::nullopt;
    if (NeedsValue)
    {
        Game::DevStatValue Value{In[1], 0};
        std::memcpy(&Value.Value, In.data() + 2, sizeof(float));
        if (!Game::DevPolicy::ValidStatValue(Value.Stat, Value.Value))
            return std::nullopt;
        Out.Value = Value;
    }
    if (NeedsTarget)
    {
        Game::DevPosition Target;
        std::memcpy(&Target, In.data() + 1, sizeof(Target));
        if (!std::isfinite(Target.X) || !std::isfinite(Target.Y) || !std::isfinite(Target.Z))
            return std::nullopt;
        Out.Target = Target;
    }
    return Out;
}
}
