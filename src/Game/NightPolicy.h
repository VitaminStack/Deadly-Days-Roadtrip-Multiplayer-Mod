#pragma once

#include <cstdint>

// coop-nacht-fehlt: Regeln für die Nacht beim Client, ohne Spielzugriff und damit testbar.
// Befund: docs/faelle/coop-nacht-fehlt.md
namespace Game
{
// Zustand der NightModeComponent: Tag, Übergang (Zeitgeber bis zur Nacht läuft) oder Nacht.
enum class NightPhase : uint8_t
{
    Day = 0,
    Transition = 1,
    Night = 2,
};

inline constexpr int32_t NightDayMax = 100000;
inline constexpr float NightSecondsMax = 3600.0f;
// Kleinste Restzeit für den Zeitgeber des Clients. Null würde den Zeitgeber nicht stellen; so beginnt die Nacht im nächsten Takt.
inline constexpr float NightMinDelay = 0.1f;
// Weicht die Restzeit des eigenen Übergangs um mehr als das von der des Hosts ab, stellt der Client ihn neu. Darunter liegen
// Laufzeit des Pakets und Lesetakt des Hosts.
inline constexpr float NightDriftMax = 1.0f;
// Der Host wiederholt den unveränderten Stand in diesem Abstand, für verlorene Pakete, späten Beitritt und eine Komponente,
// die beim Client noch fehlte.
inline constexpr uint64_t NightRepeatMs = 2000;

// Stand des Hosts: Tag (DayNum), Phase, Restzeit bis zur Nacht (nur im Übergang) und Startzeit der Nacht in Sekunden.
struct NightView
{
    int32_t Day = 0;
    NightPhase Phase = NightPhase::Day;
    float Remaining = 0;
    float StartSeconds = 0;
    constexpr bool operator==(const NightView&) const = default;
};

constexpr bool NightSecondsValid(float Seconds)
{
    return Seconds >= 0 && Seconds <= NightSecondsMax; // NaN fällt hier durch
}

constexpr bool NightViewValid(const NightView& View)
{
    return View.Day >= 0 && View.Day <= NightDayMax && static_cast<uint8_t>(View.Phase) <= 2 && NightSecondsValid(View.Remaining) &&
           NightSecondsValid(View.StartSeconds) && (View.Phase == NightPhase::Transition || View.Remaining == 0);
}

// Host: Stand senden, wenn Tag, Phase oder Startzeit neu sind oder die Wiederholung fällig wird. Die Restzeit allein löst nichts
// aus, sie sinkt ständig; die Wiederholung trägt sie mit.
constexpr bool NightSendDue(bool SentBefore, const NightView& Last, const NightView& Now, uint64_t LastSentMs, uint64_t NowMs)
{
    return !SentBefore || Last.Day != Now.Day || Last.Phase != Now.Phase || Last.StartSeconds != Now.StartSeconds || NowMs < LastSentMs ||
           NowMs - LastSentMs >= NightRepeatMs;
}

enum class NightAction : uint8_t
{
    None,
    StartTransition, // nativer Übergang mit Delay als Zeitgeber
    Restart,         // StopNightMode, dann Übergang mit Delay: eigener Zeitgeber weicht ab
    Stop,            // StopNightMode
};

struct NightStep
{
    NightAction Action = NightAction::None;
    float Delay = 0;
    constexpr bool operator==(const NightStep&) const = default;
};

// Client: Was die eigene Komponente für einen Stand des Hosts tun soll. LocalDay ist DayNum des eigenen GameState, Local die
// eigene Phase, LocalRemaining die Restzeit des eigenen Übergangs (negativ, wenn unbekannt). Ein Stand eines anderen Tags (etwa aus
// der alten Welt) wird verworfen. Läuft der eigene Übergang schon, gleicht der Client nur nach, wenn er mehr als NightDriftMax vom
// Host abweicht, auch wenn der Host schon Nacht hat; darunter wartet er, ein zweiter Start der Nacht wäre doppelt. Nach jeder
// Aktion passt die eigene Phase zum Host, ein wiederholter Stand tut dann nichts mehr.
constexpr NightStep ClientNightStep(const NightView& Host, int32_t LocalDay, NightPhase Local, float LocalRemaining = -1)
{
    if (!NightViewValid(Host) || Host.Day != LocalDay)
        return {};
    if (Host.Phase == NightPhase::Day)
        return Local == NightPhase::Day ? NightStep{} : NightStep{NightAction::Stop, 0};
    const float Delay = Host.Phase == NightPhase::Transition && Host.Remaining > NightMinDelay ? Host.Remaining : NightMinDelay;
    if (Local == NightPhase::Day)
        return {NightAction::StartTransition, Delay};
    if (Local == NightPhase::Night || LocalRemaining < 0)
        return {};
    const float Target = Host.Phase == NightPhase::Night ? 0 : Host.Remaining;
    const float Drift = LocalRemaining > Target ? LocalRemaining - Target : Target - LocalRemaining;
    return Drift > NightDriftMax ? NightStep{NightAction::Restart, Delay} : NightStep{};
}
}
