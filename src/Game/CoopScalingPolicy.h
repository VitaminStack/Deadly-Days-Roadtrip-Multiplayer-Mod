#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Game/RemoteP2Policy.h"
#include "Game/WorldAdapter.h"

// coop-schwierigkeit: Schwierigkeit nach Spielerzahl wie im lokalen Koop, Regeln in docs/themen/GEGNER_UND_BOSSE.md.
// Das Spiel skaliert über UDDBlueprintFunctions::GetSharedPlayerCount, das ohne Koop-Modus 1 liefert. Die Mod ersetzt den Wert nur
// an den Aufrufstellen der Gefahrstufe und der XP-Schwelle, nur beim Host. Ohne Spielzugriff, damit testbar.
namespace Game::CoopScaling
{
inline constexpr uint64_t LeaveDelayMs = 10'000;

enum class Site : uint8_t
{
    None,
    Threat,
    Xp,
};

constexpr int32_t ThreatPlayers(int32_t Players)
{
    return std::clamp<int32_t>(Players, 1, MaxPlayers);
}

// Lokaler Koop: XP-Schwelle mal N. Hier nach Vorgabe des Nutzers ab zwei Spielern fest x2.
constexpr int32_t XpFactor(int32_t Players)
{
    return Players >= 2 ? 2 : 1;
}

// Wert, den die Aufrufstelle statt GetSharedPlayerCount bekommt. Native ist der Wert des Spiels. Players ist die gehaltene Zahl.
constexpr int32_t SharedPlayerCount(Site At, NetRole Role, int32_t Players, int32_t Native)
{
    if (Role != NetRole::Host || Players < 2)
        return Native;
    switch (At)
    {
    case Site::Threat:
        return ThreatPlayers(Players);
    case Site::Xp:
        return XpFactor(Players);
    default:
        return Native;
    }
}

// Aufschlag auf die ganze Gefahrstufe ab drei Spielern: +10 % je Spieler über zwei, gerundet. Base ohne den Aufschlag selbst.
inline int32_t ThreatSurcharge(int32_t Base, int32_t Players)
{
    const int32_t Extra = ThreatPlayers(Players) - 2;
    if (Base <= 0 || Extra <= 0)
        return 0;
    return static_cast<int32_t>(std::lround(Base * 0.1 * Extra));
}

// Tagesend-Buchung von MaxThreatLevel: Das Spiel bucht die Stufe zum Tagesende. Sinkt sie vorher, weil ein Spieler ging, bucht der Host
// stattdessen die höchste Stufe dieses Tages. Seen gilt nur für dieselbe Komponente (Tag), sonst bleibt die aktuelle Stufe.
constexpr int32_t DayEndThreat(NetRole Role, int32_t Current, bool SameDay, int32_t Seen)
{
    return Role == NetRole::Host && SameDay ? std::max(Current, Seen) : Current;
}

// Spielerzahl mit Frist: Ein Beitritt zählt sofort, ein Verlassen erst, wenn die Zahl 10 s lang darunter blieb. Je Stufe eine Frist,
// damit zwei Abgänge kurz nacheinander je 10 s nach ihrem eigenen Abgang zählen.
struct PlayerHold
{
    int32_t Players = 1;
    uint64_t BelowSince[MaxPlayers + 1]{}; // je Stufe k: seit wann weniger als k gesehen, 0 ohne
};

inline int32_t HeldPlayers(PlayerHold& Hold, int32_t Seen, uint64_t NowMs)
{
    Seen = ThreatPlayers(Seen);
    int32_t Players = Seen;
    for (int32_t Level = 2; Level <= MaxPlayers; ++Level)
    {
        uint64_t& Since = Hold.BelowSince[Level];
        if (Seen >= Level)
            Since = 0;
        else if (!Since && Hold.Players >= Level)
            Since = NowMs ? NowMs : 1;
        if (Since && NowMs - Since < LeaveDelayMs)
            Players = std::max(Players, Level);
    }
    return Hold.Players = Players;
}
}
