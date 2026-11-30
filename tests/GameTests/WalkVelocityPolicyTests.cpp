#include <doctest.h>

#include <cmath>

#include "Game/WalkVelocityPolicy.h"

using Game::WalkVelocity::Sample;
using Game::WalkVelocity::Settings;
using Game::WalkVelocity::State;
using Game::WalkVelocity::Vector;

namespace
{
double Length(const Vector& Value)
{
    return std::hypot(Value.X, Value.Y, Value.Z);
}

// Ort einer Figur mit 630 Einheiten je Sekunde, beim Host nur alle PacketMs neu (paketweise übernommen).
Vector PacketLocation(double NowMs, double PacketMs)
{
    const double Arrived = std::floor(NowMs / PacketMs) * PacketMs;
    return {0.63 * Arrived, 0, 0};
}
}

TEST_CASE("opt-schuss-animation: Tempo aus paketweisen Orten ist beim Laufen nie 0 und schwankt wenig")
{
    const Settings Limits;
    for (const double FrameMs : {6.0, 16.0})
    {
        State Value;
        double Min = 1e9;
        double Max = 0;
        for (double Now = 0; Now < 2000; Now += FrameMs)
        {
            const double Speed = Length(Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits));
            if (Now < 300)
                continue; // Anlauf: das Fenster füllt sich erst
            Min = std::min(Min, Speed);
            Max = std::max(Max, Speed);
        }
        CAPTURE(FrameMs);
        CHECK(Min > 630 * 0.75);
        CHECK(Max < 630 * 1.25);
    }
}

TEST_CASE("opt-schuss-animation: mehrfacher Aufruf im selben Bild ändert das Tempo nicht")
{
    const Settings Limits;
    State Value;
    Vector Last{};
    for (double Now = 0; Now < 1000; Now += 16)
    {
        const Vector First = Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits);
        Last = Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits);
        CHECK(Length(First) == doctest::Approx(Length(Last)));
    }
    CHECK(Length(Last) > 400);
}

TEST_CASE("opt-schuss-animation: nach dem Anhalten fällt das Tempo bald auf 0, die Richtung bleibt erhalten")
{
    const Settings Limits;
    State Value;
    double Now = 0;
    for (; Now < 1000; Now += 16)
        Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits);
    const Vector Moving = Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits);
    CHECK(Moving.X > 400);
    const Vector Stopped = PacketLocation(Now, 33);
    double ZeroAfter = -1;
    for (double Then = Now; Then < Now + 1000; Then += 16)
    {
        if (Length(Sample(Value, Then / 1000, Stopped, Limits)) == 0)
        {
            ZeroAfter = Then - Now;
            break;
        }
    }
    CHECK(ZeroAfter >= 0);
    CHECK(ZeroAfter <= 200);
}

TEST_CASE("opt-schuss-animation: Sprung in der Zeit oder Neubeginn misst nicht über die Lücke")
{
    const Settings Limits;
    State Value;
    for (double Now = 0; Now < 500; Now += 16)
        Sample(Value, Now / 1000, PacketLocation(Now, 33), Limits);
    // Zehn Sekunden später an einem ganz anderen Ort (Kartenwechsel, Pause): kein Riesentempo aus der alten Probe.
    const Vector Far{100000, 0, 0};
    CHECK(Length(Sample(Value, 10.5, Far, Limits)) == 0);
    CHECK(Length(Sample(Value, 10.516, Far, Limits)) == 0);
}
