#pragma once

#include <cstdint>
#include <string_view>

// client-levelzahl: Levelzahl im HUD des Clients, ohne Spielzugriff und damit testbar.
// Die Zahl zeigt WP_PlayerOverlay_C.DisplayLevel (Bindung von LevelText). Das Spiel setzt sie beim Client auch selbst, aus
// seinem lokalen Levelsystem, das dort auf Level 1 steht. Die Mod prüft darum den angezeigten Text, nicht nur ihren letzten Wert.
namespace Game
{
// DisplayLevel (ohne Nullzeichen) zeigt genau Level als Dezimalzahl.
constexpr bool LevelTextShows(std::u16string_view Shown, int32_t Level)
{
    if (Level < 0)
        return false;
    char16_t Digits[12] = {};
    size_t Count = 0;
    do
    {
        Digits[Count++] = char16_t(u'0' + Level % 10);
        Level /= 10;
    } while (Level && Count < 12);
    if (Shown.size() != Count)
        return false;
    for (size_t Index = 0; Index < Count; ++Index)
        if (Shown[Index] != Digits[Count - 1 - Index])
            return false;
    return true;
}
}
