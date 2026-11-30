#pragma once

#include <array>
#include <cstddef>

// opt-schuss-animation: Tempo der Client-Figur beim Host für Laufanimation und Blickrichtung. Der Host übernimmt ihren Ort nur
// paketweise (etwa 30-mal je Sekunde bei 60 Bildern), das native Messen je Bild liefert darum abwechselnd 0 und das doppelte Tempo;
// die Figur zittert und wirkt doppelt. Hier zählt der Weg zwischen den Ortswechseln im Fenster durch die Zeit zwischen ihnen.
// Reine Logik, getestet in tests/GameTests/WalkVelocityPolicyTests.cpp.
namespace Game::WalkVelocity
{
struct Vector
{
    double X = 0;
    double Y = 0;
    double Z = 0;
};

struct Settings
{
    // Fenster über die letzten Ortswechsel. Mit `-NetProfile Internet` nachgerechnet (30.11.2026): 150 ms lassen 12 % Streuung,
    // 300 ms 7 %; länger verkürzt in Kurven das Tempo merklich.
    double WindowSeconds = 0.3;
    // Ohne neuen Ort so lange gilt die Figur als stehend. Größer als die gemessenen Lücken beim Laufen (bis etwa 75 ms).
    double StopSeconds = 0.15;
};

struct Change
{
    double Time = 0;
    Vector Location;
};

struct State
{
    static constexpr size_t Capacity = 64;
    std::array<Change, Capacity> Changes{};
    size_t First = 0; // ältester Eintrag im Ring
    size_t Count = 0;

    const Change& At(size_t Index) const
    {
        return Changes[(First + Index) % Capacity];
    }
};

inline bool SameLocation(const Vector& A, const Vector& B)
{
    return A.X == B.X && A.Y == B.Y && A.Z == B.Z;
}

// Je Aufruf mit der Zeit in Sekunden und dem aktuellen Ort. Mehrere Aufrufe im selben Bild ändern nichts.
inline Vector Sample(State& Value, double Now, const Vector& Location, const Settings& Limits)
{
    if (Value.Count == 0 || !SameLocation(Value.At(Value.Count - 1).Location, Location))
    {
        if (Value.Count == State::Capacity)
        {
            Value.First = (Value.First + 1) % State::Capacity;
            --Value.Count;
        }
        Value.Changes[(Value.First + Value.Count) % State::Capacity] = {Now, Location};
        ++Value.Count;
    }
    const Change& Newest = Value.At(Value.Count - 1);
    while (Value.Count > 1 && Value.At(0).Time < Newest.Time - Limits.WindowSeconds)
    {
        Value.First = (Value.First + 1) % State::Capacity;
        --Value.Count;
    }
    const Change& Oldest = Value.At(0);
    const double Span = Newest.Time - Oldest.Time;
    if (Value.Count < 2 || Span <= 0 || Now - Newest.Time > Limits.StopSeconds)
        return {};
    return {(Newest.Location.X - Oldest.Location.X) / Span, (Newest.Location.Y - Oldest.Location.Y) / Span,
            (Newest.Location.Z - Oldest.Location.Z) / Span};
}
}
