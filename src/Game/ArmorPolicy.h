#pragma once

// client-raumanzug: Regeln zur Rüstung der Client-Figur beim Host, ohne Spielzugriff und damit testbar.
namespace Game
{
// Die Schildleiste über einer Figur merkt sich die Zahl ihrer Schilde, erzeugt die Symbole während des Ladens aber nicht. Der
// Host baut sie nach, wenn eine Zahl da ist und kein einziges Symbol. Children < 0: nicht lesbar.
constexpr bool RebuildShieldBar(int Number, int Children)
{
    return Number > 0 && Number <= 64 && Children == 0;
}

// wiedereintritt-inventar: Die neue Figur beginnt mit der Rüstung ihrer Startausrüstung. Das gemerkte Inventar bringt weitere
// Rüstungs-Items zurück und damit nur das Maximum (ein Item mitten in der Mission füllt nicht auf, gemessen mit
// ItemData_BodyArmor). Der Host gibt darum die Punkte zurück, die beim Trennen da waren: nie über das Maximum, nie mehr als
// MaxArmorGiven auf einmal, und er nimmt nichts weg.
inline constexpr int MaxArmorGiven = 32;

constexpr int ArmorToGive(float Saved, float Current, float Maximum)
{
    if (!(Saved > 0.0f) || !(Maximum > 0.0f) || !(Current >= 0.0f)) // auch NaN
        return 0;
    const float Target = Saved < Maximum ? Saved : Maximum;
    const float Missing = Target - Current;
    if (!(Missing >= 1.0f))
        return 0;
    return Missing > static_cast<float>(MaxArmorGiven) ? MaxArmorGiven : static_cast<int>(Missing);
}
}
