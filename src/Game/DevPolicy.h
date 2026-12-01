#pragma once

#include <cstdint>

#include "Game/DevAdapter.h"

// Reine Logik des Overlay-Tabs "Dev" (Entwicklerwerkzeug, vor dem Release entfernen, TODO `opt-dev-tab`). Getestet in
// tests/GameTests/DevPolicyTests.cpp.
namespace Game::DevPolicy
{
inline constexpr int32_t ThreatStep = 5;
inline constexpr int32_t MaxThreat = 999;

// Neue Bedrohungsstufe nach einem Knopf: ein Schritt hoch oder runter, nie unter 0. Ohne bekannte Stufe ab 0.
constexpr int32_t NextThreatLevel(int32_t Current, bool Up)
{
    const int32_t Base = Current < 0 ? 0 : Current;
    const int32_t Next = Up ? Base + ThreatStep : Base - ThreatStep;
    return Next < 0 ? 0 : Next > MaxThreat ? MaxThreat : Next;
}

// Die Bedrohungsstufe ist ein gemeinsamer Wert, den nur der Host bucht; ein Client fragt sie nicht an.
constexpr bool HostOnly(DevAction Action)
{
    return Action == DevAction::ThreatUp || Action == DevAction::ThreatDown;
}

// Godmode-Stand der eigenen Figur, wie ihn diese Seite ausgelöst hat. Das Spiel schaltet die Unverwundbarkeit nur beim Host und
// meldet sie nicht zurück; eine neue Figur (nach jeder Reise) beginnt ohne. Der Stand ist darum „angefordert“, nicht gelesen.
struct GodmodeMark
{
    uintptr_t Pawn = 0;
    bool On = false;

    // Jeden Takt mit der eigenen Figur (0 ohne). Eine andere Figur setzt den Stand zurück.
    void Observe(uintptr_t Current)
    {
        if (Current != Pawn)
        {
            Pawn = Current;
            On = false;
        }
    }

    // Nach einem ausgeführten (Host) oder gesendeten (Client) Umschalten der eigenen Figur.
    void Toggle()
    {
        if (Pawn)
            On = !On;
    }
};
}
