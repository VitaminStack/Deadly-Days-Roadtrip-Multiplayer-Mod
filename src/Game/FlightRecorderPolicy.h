#pragma once

#include <cmath>
#include <cstdint>

// dev-flugschreiber: Regeln, nach denen der Flugschreiber Auffälligkeiten meldet, ohne Spielzugriff und damit testbar.
// Der Flugschreiber selbst ist nur im Dev-Build enthalten (DDCOOP_DIAGNOSTICS), siehe Game/FlightRecorder.h.
namespace Game::FlightRecorder
{
struct Point
{
    double X = 0, Y = 0;
};

// Grenzen in Einheiten (1 m = 100). Back: Schritt gegen die Richtung des letzten Schritts ab dieser Länge.
// Large: Schritt in einer Probe ab dieser Länge (ein Dodge kommt mit Tempo 6500 auf rund 105 je 16 ms).
struct Limits
{
    double Back = 0, Large = 0;
};
inline constexpr Limits FigureLimits{30, 250};
// Der Blickort ist von der Kamera geglättet, schon eine kleine Umkehr ist sichtbar.
inline constexpr Limits ViewLimits{3, 250};

// Eine Folge von Orten, etwa eine Figur oder der Blickort. Neu anlegen, wenn die Folge abreißt (Kartenwechsel, neue Figur).
struct Track
{
    bool HasLast = false;
    Point Last;
    bool HasStep = false;
    Point LastStep;
};

enum class StepKind : uint8_t
{
    Quiet,  // erster Ort oder Bewegung unter einer Einheit
    Normal,
    Back,   // Rücksprung gegen die letzte Richtung
    Large,  // großer Sprung in einer Probe
};

// Ordnet den neuen Ort ein und merkt ihn sich. Ein Rücksprung braucht eine bekannte Richtung: Nach Stillstand gilt der erste
// Schritt als neue Richtung, nicht als Umkehr.
inline StepKind Step(Track& State, Point Now, const Limits& Limit)
{
    if (!State.HasLast)
    {
        State.HasLast = true;
        State.Last = Now;
        return StepKind::Quiet;
    }
    const Point Delta{Now.X - State.Last.X, Now.Y - State.Last.Y};
    State.Last = Now;
    const double Size = std::hypot(Delta.X, Delta.Y);
    if (Size < 1)
    {
        State.HasStep = false;
        return StepKind::Quiet;
    }
    StepKind Kind = StepKind::Normal;
    const double LastSize = State.HasStep ? std::hypot(State.LastStep.X, State.LastStep.Y) : 0;
    const double Dot = Delta.X * State.LastStep.X + Delta.Y * State.LastStep.Y;
    if (State.HasStep && Size >= Limit.Back && Dot < -0.5 * Size * LastSize)
        Kind = StepKind::Back;
    else if (Size >= Limit.Large)
        Kind = StepKind::Large;
    State.HasStep = true;
    State.LastStep = Delta;
    return Kind;
}

// Ein Takt kommt sonst alle rund 16 ms. Länger heißt: Das Spiel hing, die Kamera holt danach in einem Schritt auf.
inline constexpr double GapMs = 60;
constexpr bool IsGap(double IntervalMs)
{
    return IntervalMs > GapMs;
}

// Höchstens so viele Ereigniszeilen je Minute im Log; die Aufzeichnung selbst enthält alle.
inline constexpr int MaxEventsPerMinute = 30;
struct EventBudget
{
    uint64_t WindowStartMs = 0;
    int Used = 0;
    int Dropped = 0;
    bool Take(uint64_t NowMs)
    {
        if (Used == 0 || NowMs - WindowStartMs >= 60000)
        {
            WindowStartMs = NowMs;
            Used = 0;
        }
        if (Used >= MaxEventsPerMinute)
        {
            ++Dropped;
            return false;
        }
        ++Used;
        return true;
    }
};
}
