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
// Der Host wiederholt den unveränderten Stand in diesem Abstand, für verlorene Pakete, späten Beitritt und eine Komponente,
// die beim Client noch fehlte.
inline constexpr uint64_t NightRepeatMs = 2000;

// Stand des Hosts: Tag (DayNum), Phase, Restzeit bis zur Nacht (nur im Übergang), Startzeit der Nacht in Sekunden und ob sein
// Ladeablauf für diese Welt fertig ist (LoadingSubSystem.IsLoading falsch).
struct NightView
{
    int32_t Day = 0;
    NightPhase Phase = NightPhase::Day;
    float Remaining = 0;
    float StartSeconds = 0;
    bool Loaded = false;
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

// Host: Stand senden, wenn Tag, Phase, Startzeit oder Ladezustand neu sind oder die Wiederholung fällig wird. Die Restzeit allein
// löst nichts aus, sie sinkt ständig; die Wiederholung trägt sie mit.
constexpr bool NightSendDue(bool SentBefore, const NightView& Last, const NightView& Now, uint64_t LastSentMs, uint64_t NowMs)
{
    return !SentBefore || Last.Day != Now.Day || Last.Phase != Now.Phase || Last.StartSeconds != Now.StartSeconds ||
           Last.Loaded != Now.Loaded || NowMs < LastSentMs || NowMs - LastSentMs >= NightRepeatMs;
}

enum class NightAction : uint8_t
{
    None,
    StartTransition, // nativer Übergang mit Delay als Zeitgeber
    Stop,            // StopNightMode
};

struct NightStep
{
    NightAction Action = NightAction::None;
    float Delay = 0;
    constexpr bool operator==(const NightStep&) const = default;
};

// Client: Was die eigene Komponente für einen Stand des Hosts tun soll. LocalDay ist DayNum des eigenen GameState, Local die
// eigene Phase. Jede Aktion ändert die eigene Phase, ein wiederholter Stand tut danach nichts mehr. Ein Stand eines anderen Tags
// (etwa aus der alten Welt) wird verworfen. Läuft der eigene Übergang schon, wartet der Client auch dann, wenn der Host schon Nacht
// hat: Der eigene Zeitgeber ist höchstens um die Laufzeit des Pakets später, ein zweiter Start der Nacht wäre doppelt.
constexpr NightStep ClientNightStep(const NightView& Host, int32_t LocalDay, NightPhase Local)
{
    if (!NightViewValid(Host) || Host.Day != LocalDay)
        return {};
    if (Host.Phase == NightPhase::Day)
        return Local == NightPhase::Day ? NightStep{} : NightStep{NightAction::Stop, 0};
    if (Local != NightPhase::Day)
        return {};
    const float Delay = Host.Phase == NightPhase::Transition && Host.Remaining > NightMinDelay ? Host.Remaining : NightMinDelay;
    return {NightAction::StartTransition, Delay};
}

// Client: Seine Haupt-UI bekommt FinishedLoading, wie beim Host aus dem Ladeablauf, einmal je Welt und erst, wenn der Host für diese
// Mission fertig geladen hat. Kurz nach der Ankunft haben beide Seiten noch Tag 0; ohne den Ladezustand passte dann ein Stand des
// Hosts, bevor dessen Welt bereit war, und die UI band sich zu früh (Währungsanzeigen fehlten).
constexpr bool ClientUiLoadingDue(const NightView& Host, int32_t LocalDay, bool AlreadyForWorld)
{
    return !AlreadyForWorld && NightViewValid(Host) && Host.Loaded && Host.Day == LocalDay;
}
}
