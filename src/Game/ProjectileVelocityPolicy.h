#pragma once

// opt-schuss-animation: Projektile beim Client. Sie kommen aus einem Pool; die Bewegungskomponente des Clients fliegt nach dem
// Wiederverwenden mit dem Tempo des vorigen Schusses weiter und dreht das Projektil danach (bRotationFollowsVelocity). Die
// Replikation setzt Ort und Drehung nur ab und zu richtig, das Projektil springt zwischen zwei Bahnen und zeigt falsch.
// Der Client übernimmt darum das replizierte Tempo in die Bewegungskomponente. Reine Logik, getestet in
// tests/GameTests/ProjectileVelocityPolicyTests.cpp.
namespace Game::ProjectileVelocity
{
struct Vector
{
    double X = 0;
    double Y = 0;
    double Z = 0;
};

// Wahr, wenn der Client Replicated in die Bewegungskomponente schreiben soll, die gerade Current hat. Tempo 0 heißt geparkt
// im Pool oder angehalten; dann bleibt die Komponente, wie sie ist.
constexpr bool ShouldAdopt(bool Client, bool Projectile, const Vector& Replicated, const Vector& Current)
{
    if (!Client || !Projectile)
        return false;
    if (Replicated.X == 0 && Replicated.Y == 0 && Replicated.Z == 0)
        return false;
    return Replicated.X != Current.X || Replicated.Y != Current.Y || Replicated.Z != Current.Z;
}
}
