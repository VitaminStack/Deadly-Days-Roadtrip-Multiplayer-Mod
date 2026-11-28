#pragma once

#include <cmath>
#include <string_view>
#include <vector>

#include "Game/TelegraphAdapter.h"

// gegner-warnkreise-client: Regeln für Warnanzeigen, die der Blueprint einer Gegnerfähigkeit oder eines Projektils direkt über die
// Niagara-Bibliothek anlegt. Ohne Spielzugriff und damit testbar. Befund: docs/faelle/gegner-warnkreise-client.md
namespace Game
{
// Höchstens so viele solcher Anzeigen verfolgt der Host gleichzeitig; mehr verwirft er. Die Münzkanone des Endbosses hielt bis zu
// rund 100 Kreise gleichzeitig (gemessen: 37 von 5973 mit 96 Plätzen verworfen).
inline constexpr size_t TelegraphEffectMax = 256;
// Höchstens so viele Parameter je Anzeige (Name und Typ), auch die Grenze des Formats.
inline constexpr size_t TelegraphEffectParamsMax = 16;
// Der Host gibt eine Anzeige auf, die nach so langer Zeit noch nicht aktiv ist, und beendet jede nach der Höchstdauer.
inline constexpr unsigned long long TelegraphEffectStartMs = 2000;
inline constexpr unsigned long long TelegraphEffectMaxMs = 60000;
// Der Client wartet so lange auf den Actor einer angehängten Anzeige (Projektil frisch aus dem Pool, noch nicht repliziert).
inline constexpr unsigned long long TelegraphEffectWaitMs = 1500;
// Der Client blendet eine Anzeige ohne Nachricht nach dieser Zeit selbst aus (Verlust des Endes, Weltwechsel beim Host).
inline constexpr unsigned long long TelegraphEffectTimeoutMs = 30000;
// Ab dieser Verschiebung (Einheiten) meldet der Host einen neuen Ort einer freien Anzeige.
inline constexpr double TelegraphEffectMoveMin = 1.0;

// Nur Warnanzeigen, keine Treffer- oder Laufeffekte: die Systeme „Telegraph_…“ (Kreise) und die Strich- und Laser-Anzeigen.
// Belegt in der Fallakte; der Sprint-Strich „LineTelegraph“ hängt fest am Gegner und kommt über den eigenen Weg.
inline bool IsLibraryTelegraph(std::string_view System)
{
    if (System.starts_with("Telegraph_"))
        return true;
    if (System == "LineTelegraph")
        return false;
    return System.find("LineTelegraph") != std::string_view::npos || System.find("LaserTelegraph") != std::string_view::npos;
}

// Merkt den zuletzt gesetzten Wert je Name und Typ; true, wenn er neu ist oder sich geändert hat.
inline bool UpsertTelegraphParam(std::vector<TelegraphParam>& Params, const TelegraphParam& Value, size_t Max)
{
    for (auto& Param : Params)
        if (Param.Name == Value.Name && Param.Type == Value.Type)
        {
            if (Param == Value)
                return false;
            Param = Value;
            return true;
        }
    if (Params.size() >= Max)
        return false;
    Params.push_back(Value);
    return true;
}

inline bool TelegraphMoved(const double (&Last)[3], const double (&Now)[3])
{
    const double Dx = Now[0] - Last[0], Dy = Now[1] - Last[1], Dz = Now[2] - Last[2];
    return std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz) >= TelegraphEffectMoveMin;
}

// Ab dieser Drehung (Grad je Achse) meldet der Host die neue Lage einer freien Anzeige.
inline constexpr float TelegraphEffectTurnMin = 0.5f;

inline bool TelegraphTurned(const float (&Last)[3], const float (&Now)[3])
{
    for (int i = 0; i < 3; ++i)
    {
        float Delta = std::fmod(std::abs(Now[i] - Last[i]), 360.0f);
        if (Delta > 180.0f)
            Delta = 360.0f - Delta;
        if (Delta >= TelegraphEffectTurnMin)
            return true;
    }
    return false;
}
}
