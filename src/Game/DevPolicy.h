#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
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
// Er gilt über Runden: Für eine neue Figur meldet Observe, dass der Schalter erneut auszulösen ist.
struct ToggleMark
{
    uintptr_t Pawn = 0;
    bool On = false;

    // Jeden Takt mit der eigenen Figur (0 ohne). true: neue Figur bei eingeschaltetem Stand, der Aufrufer löst den Schalter für
    // sie erneut aus. Bis dahin ist der Stand aus, das erneute Toggle setzt ihn wieder.
    bool Observe(uintptr_t Current)
    {
        if (Current == Pawn)
            return false;
        Pawn = Current;
        if (!Current || !On)
            return false;
        On = false;
        return true;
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

// Spielerwerte des Tabs "Stats": je Wert ein absoluter neuer Wert (Aktion SetStat). Reihenfolge wie UI::DevStatNames.
enum class Stat : uint8_t
{
    FireRate, Damage, Projectiles, CritChance, CritDamage, ReloadTime, MeleeDamage, MeleeSpeed, XpGain, LootRadius,
    AttractionSpeed, ScrapGain, Luck, PowerupCooldown, ClipSize, WeaponSlots, Health, MaxHealth
};
inline constexpr uint8_t StatCount = 18;
inline constexpr float MaxStatValue = 1000000.f;
inline constexpr int32_t MaxProjectiles = 64, MaxClipSize = 10000, MaxWeaponSlots = 16;

// Projektile und Magazin stehen im Waffendaten-Asset, nicht in einem Attribut.
constexpr bool WeaponStat(Stat Which)
{
    return Which == Stat::Projectiles || Which == Stat::ClipSize;
}

// Leben und maximales Leben stehen im CommonAttributeSet. Unter 1 nie: Ein roh geschriebenes Leben 0 löst keinen Tod aus.
constexpr bool HealthStat(Stat Which)
{
    return Which == Stat::Health || Which == Stat::MaxHealth;
}

// Wert, den der Host für Which übernimmt: endlich, 0 bis MaxStatValue. Ganzzahlig: Projektile 1 bis MaxProjectiles, Magazin
// 1 bis MaxClipSize, zusätzliche Waffenslots (ExtraHands) 0 bis MaxWeaponSlots. Leben und maximales Leben ab 1.
constexpr bool ValidStatValue(uint8_t Which, float Value)
{
    if (Which >= StatCount || !(Value >= 0) || !(Value <= MaxStatValue))
        return false;
    const auto Kind = static_cast<Stat>(Which);
    if (HealthStat(Kind))
        return Value >= 1;
    const int32_t Min = Kind == Stat::WeaponSlots ? 0 : 1;
    const int32_t Max = Kind == Stat::Projectiles ? MaxProjectiles : Kind == Stat::ClipSize ? MaxClipSize : MaxWeaponSlots;
    if (!WeaponStat(Kind) && Kind != Stat::WeaponSlots)
        return true;
    return Value >= Min && Value <= Max && static_cast<float>(static_cast<int32_t>(Value)) == Value;
}

// Vermutet: Anteil des Lebens beim Tod (BP_DD_Character_C.MaxHealthOnDeath), mit dem die Wiederbelebung die Figur heilt
// (BP_DD_Character_C.RevivalPercentage). Das Spiel setzt ihn nur auf seinen eigenen Wiederbelebungswegen; ohne gesetzten Anteil
// (0, ungültig) heilt der Dev-Knopf voll. Ein gültiger Anteil (0 bis 1) bleibt.
constexpr float ReviveShare(float Current)
{
    return Current > 0 && Current <= 1 ? Current : 1.f;
}

inline bool ReviveSucceeded(std::optional<float> Health, std::optional<bool> Downed)
{
    return Health && std::isfinite(*Health) && *Health > 0 && Downed == false;
}

// Anzeige eines gelesenen Werts, "?" wenn er nicht lesbar ist.
inline std::string StatText(std::optional<float> Value)
{
    return Value ? std::format("{:g}", *Value) : std::string("?");
}
}
