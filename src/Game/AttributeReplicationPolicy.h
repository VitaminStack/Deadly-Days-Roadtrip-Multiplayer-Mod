#pragma once

#include <cmath>
#include <cstdint>
#include <optional>

// lager-hp-abweichung, Client: Der Host repliziert die GameplayEffects einer Figur nur an ihren eigenen Client (Modus Mixed).
// Beim OnRep_MaxHealth der fremden Figur rechnet das Spiel den aktuellen Wert aus dem replizierten Basiswert neu, ohne die
// Effekte des Hosts, und überschreibt den replizierten aktuellen Wert (gemessen: Host 200, Client danach 100). Der Host bucht
// das Attribut, darum gilt beim Client sein replizierter Wert. Regeln ohne Spiel, getestet in tests/GameTests.
namespace Game::Patches
{
constexpr uint8_t AttributeRoleAutonomousProxy = 2;

// Fremd ist jede Figur, die der Client nicht selbst steuert, auch wenn sie noch fehlt (Role 0): Ihre Effekte kennt er nicht.
constexpr bool ForeignAttributeOwner(bool IsPlayerState, uint8_t PawnRole)
{
    return IsPlayerState && PawnRole != AttributeRoleAutonomousProxy;
}

// Nach dem nativen OnRep: der Wert, den der Client wieder einsetzt, sonst keiner. Native schaltet die Korrektur ab (Gegentest).
inline std::optional<float> ReplicatedValueToKeep(bool Client, bool Foreign, bool Native, std::optional<float> Replicated,
                                                  std::optional<float> AfterOnRep)
{
    if (!Client || !Foreign || Native || !Replicated || !AfterOnRep)
        return std::nullopt;
    if (!std::isfinite(*Replicated) || *Replicated < 0.0f || *Replicated >= 1e8f || *Replicated == *AfterOnRep)
        return std::nullopt;
    return *Replicated;
}

// Während dieses OnRep sinkt das Maximum lokal kurz; die native Klemmung setzte dann die HP der fremden Figur auf den falschen
// Wert, und nichts stellte sie wieder her. Der Host klemmt selbst und repliziert das Ergebnis.
constexpr bool SkipClampDuringForeignOnRep(bool Client, bool InForeignOnRep, bool Native)
{
    return Client && InForeignOnRep && !Native;
}

// Host: In der Pause (Lager, Routenkarte) repliziert der PlayerState nur, wenn etwas ihn anstößt (gemessen: ein neuer Effekt ja,
// eine reine Änderung des Attributs nein). Klemmt das Spiel die HP auf ein gesunkenes Maximum, sah der Client die alten HP bis
// zur nächsten Reise. Ändern sich HP oder MaxHP eines Spielers in der Pause, stößt die Mod darum die Replikation an (ForceNetUpdate).
constexpr bool NudgeHealthReplication(bool Host, bool Paused, bool Changed, bool Native)
{
    return Host && Paused && Changed && !Native;
}
}
