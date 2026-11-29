#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

// opt-haende-vorschau-items: Hände-Wirkungen der Items beim Client, ohne Spielzugriff, testbar.
//
// Hantel und Hand des Blutes (ItemEffectReduceRequiredHands) senken die Hände einer Waffe über einen Abzug je Rucksackfeld im
// Welt-Subsystem HandReductionTileSubsystem, die Plasmahand (BP_Effect_BuffOtherItems_IgnoreHandRequirements_C) über einen Buff an
// den anderen Items. Beides legt nur der Host an, wenn sein CharacterEffectManager die Itemwirkungen ausführt, und beides repliziert
// nicht. Der Client spiegelt es darum selbst: Ziel aus dem Rucksack-Stand, abgeglichen gegen den Stand im Subsystem und die eigenen
// Buffs. Verbindlich bleibt der Host, er bucht die belegten Hände.
namespace Game::HandEffect
{
struct TileKey
{
    uintptr_t Inventory = 0;
    int32_t X = 0, Y = 0;
    auto operator<=>(const TileKey&) const = default;
};

// Ein Item mit Feld-Abzug im Rucksack: seine Selektorfelder (GetSelectorTilePositions) im eigenen Inventar und der Abzug je Feld.
// Gemessen: Die Felder des Hosts (EffectedSpecifications) sind genau diese, auch nur im Inventar der Quelle.
struct Reducer
{
    uintptr_t Inventory = 0;
    std::vector<std::pair<int32_t, int32_t>> Tiles;
    int32_t Amount = 0;
};

// Amount > 0: AddReductionToTile, < 0: RemoveReductionFromTile mit -Amount.
struct ReductionStep
{
    TileKey At;
    int32_t Amount = 0;
};

// Value > 0: AddBuff mit diesem Wert, 0: RemoveBuff.
struct BuffStep
{
    uintptr_t Item = 0;
    float Value = 0;
};

// Ziel-Abzug je Feld: Summe aller Wirkungen auf das Feld.
inline std::map<TileKey, int32_t> TargetReductions(const std::vector<Reducer>& Reducers)
{
    std::map<TileKey, int32_t> Target;
    for (const Reducer& Source : Reducers)
        if (Source.Amount > 0)
            for (const auto& [X, Y] : Source.Tiles)
                Target[{Source.Inventory, X, Y}] += Source.Amount;
    return Target;
}

// Schritte vom Stand zum Ziel. Current enthält den gelesenen Stand für alle Felder, die Ziel sind oder zuletzt Ziel waren. Idempotent:
// Ist das Ziel erreicht, gibt es keine Schritte; ein zweiter Durchlauf zählt nichts doppelt.
inline std::vector<ReductionStep> ReductionSteps(const std::map<TileKey, int32_t>& Target, const std::map<TileKey, int32_t>& Current)
{
    std::map<TileKey, int32_t> Delta;
    for (const auto& [At, Amount] : Target)
        Delta[At] += Amount;
    for (const auto& [At, Amount] : Current)
        Delta[At] -= Amount;
    std::vector<ReductionStep> Steps;
    for (const auto& [At, Amount] : Delta)
        if (Amount != 0)
            Steps.push_back({At, Amount});
    return Steps;
}

// Ziel-Buff "Hände ignorieren": Jede Quelle wirkt auf jedes andere Item in allen Rucksäcken (Bereich AllActivePlayerBackpacks, keine
// Selektorfelder; gemessen auf den Waffen beider Spieler). Mehrere Quellen addieren sich wie Buffs verschiedener Auslöser.
inline std::map<uintptr_t, float> TargetBuffs(const std::vector<uintptr_t>& BackpackItems, const std::vector<std::pair<uintptr_t, float>>& Sources)
{
    std::map<uintptr_t, float> Target;
    for (const auto& [Source, Value] : Sources)
        if (Value > 0)
            for (const uintptr_t Item : BackpackItems)
                if (Item != Source)
                    Target[Item] += Value;
    return Target;
}

// Schritte vom eigenen Stand (Owned: zuletzt gesetzte Werte) zum Ziel.
inline std::vector<BuffStep> BuffSteps(const std::map<uintptr_t, float>& Target, const std::map<uintptr_t, float>& Owned)
{
    std::vector<BuffStep> Steps;
    for (const auto& [Item, Value] : Target)
        if (const auto It = Owned.find(Item); It == Owned.end() || It->second != Value)
            Steps.push_back({Item, Value});
    for (const auto& [Item, Value] : Owned)
        if (!Target.contains(Item))
            Steps.push_back({Item, 0.0f});
    std::sort(Steps.begin(), Steps.end(), [](const BuffStep& A, const BuffStep& B) { return A.Item < B.Item; });
    return Steps;
}
}
