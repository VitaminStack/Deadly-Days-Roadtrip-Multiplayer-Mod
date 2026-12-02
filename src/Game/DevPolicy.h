#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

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

// Stand eines Schalters der eigenen Figur (Godmode, Airdrop-Aufnahme), wie ihn diese Seite ausgelöst hat. Das Spiel meldet ihn
// nicht zurück, und eine neue Figur (nach jeder Reise) beginnt ohne. Der Stand ist darum „angefordert“, nicht gelesen.
struct ToggleMark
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

// Host: Figuren, die keine Airdrops öffnen (Dev-Schalter je Spieler). Life unterscheidet eine neue Figur an derselben Adresse
// (Platz und Serial im Objekt-Array); so gilt der Schalter wie ToggleMark nur bis zur nächsten Figur.
struct BlockedPawns
{
    struct Entry
    {
        uintptr_t Pawn;
        uint64_t Life;
    };
    std::vector<Entry> Entries;

    // Neuer Stand für diese Figur: true, wenn sie jetzt gesperrt ist. Alte Einträge derselben Adresse fallen weg.
    bool Toggle(uintptr_t Pawn, uint64_t Life)
    {
        if (!Pawn || !Life)
            return false;
        const bool Was = Contains(Pawn, Life);
        std::erase_if(Entries, [Pawn](const Entry& Item) { return Item.Pawn == Pawn; });
        if (!Was)
            Entries.push_back({Pawn, Life});
        return !Was;
    }

    bool Contains(uintptr_t Pawn, uint64_t Life) const
    {
        return Pawn && Life && std::any_of(Entries.begin(), Entries.end(),
            [&](const Entry& Item) { return Item.Pawn == Pawn && Item.Life == Life; });
    }
};
}
