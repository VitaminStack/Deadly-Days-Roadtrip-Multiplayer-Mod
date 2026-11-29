#pragma once

#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "Game/NightPolicy.h"

// coop-nacht-fehlt, Host -> Client: Nachtzustand der Mission als Stand, nicht als Ereignis. Nutzlast genau 14 Bytes, Little-Endian:
// Tag (int32), Phase (uint8), Restzeit bis zur Nacht (float), Startzeit der Nacht (float), Ladeablauf des Hosts fertig (uint8, 0/1).
// Der Host sendet bei jeder Änderung und wiederholt den Stand alle 2 s. Siehe docs/CONTROL_PROTOCOL.md, Abschnitt Nacht.
namespace Sync::Night
{
inline constexpr uint16_t StateType = 0xF00;
inline constexpr size_t PayloadSize = 14;

namespace Detail
{
inline void Put(std::vector<uint8_t>& Out, uint32_t Bits)
{
    for (unsigned i = 0; i < 4; ++i)
        Out.push_back(static_cast<uint8_t>(Bits >> (8 * i)));
}

inline uint32_t Get(std::span<const uint8_t> In, size_t At)
{
    uint32_t Bits = 0;
    for (unsigned i = 0; i < 4; ++i)
        Bits |= uint32_t(In[At + i]) << (8 * i);
    return Bits;
}
}

// Leer, wenn der Stand ungültig ist.
inline std::vector<uint8_t> Encode(const Game::NightView& View)
{
    if (!Game::NightViewValid(View))
        return {};
    std::vector<uint8_t> Out;
    Detail::Put(Out, static_cast<uint32_t>(View.Day));
    Out.push_back(static_cast<uint8_t>(View.Phase));
    Detail::Put(Out, std::bit_cast<uint32_t>(View.Remaining));
    Detail::Put(Out, std::bit_cast<uint32_t>(View.StartSeconds));
    Out.push_back(View.Loaded ? 1 : 0);
    return Out;
}

inline std::optional<Game::NightView> Decode(std::span<const uint8_t> In)
{
    if (In.size() != PayloadSize || In[4] > 2 || In[13] > 1)
        return std::nullopt;
    const Game::NightView View{static_cast<int32_t>(Detail::Get(In, 0)), static_cast<Game::NightPhase>(In[4]),
                               std::bit_cast<float>(Detail::Get(In, 5)), std::bit_cast<float>(Detail::Get(In, 9)), In[13] == 1};
    return Game::NightViewValid(View) ? std::optional<Game::NightView>(View) : std::nullopt;
}
}
