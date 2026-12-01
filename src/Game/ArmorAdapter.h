#pragma once

#include <cstdint>
#include <optional>

// Rüstung eines Spielers beim Host (DDPlayerState.HealthAttributeSet). Nur auf dem Game Thread. Code in HealthBarPatches.cpp.
namespace Game::PlayerArmor
{
struct Values
{
    float Armor = 0;
    float Maximum = 0;
};

// Aktuelle Werte, nullopt, wenn der PlayerState oder sein Attributsatz fehlt.
std::optional<Values> Read(uintptr_t PlayerState);

// Setzt die Rüstungspunkte über FGameplayAttribute::SetNumericValueChecked, wie die Klemmung des Spiels, und meldet den Wert den
// Leisten des Hosts. Der Wert repliziert wie jeder andere. Falsch, wenn der Attributsatz fehlt oder die Signaturen nicht passen.
bool Set(uintptr_t PlayerState, float Value);
}
