#pragma once
#include <cstdint>
#include <string>
#include <vector>

// opt-gegner-indikatoren: Warnanzeigen der Gegnerangriffe (Telegraphs) beim Client. Die Angriffsfähigkeiten der Gegner
// laufen nur beim Host, ihre Niagara-Anzeigen entstehen dort lokal und replizieren nicht. Der Host meldet je Anzeige nur den
// Auslöser, der Client zeigt dasselbe Niagara-System selbst an. Schaden, Ziel und Zeitpunkt entscheidet weiter der Host.
// gegner-warnkreise-client: Anzeigen, die der Blueprint einer Fähigkeit oder eines Projektils direkt über die Niagara-Bibliothek
// anlegt (etwa der Kreis unter der Note des Yodlers), kommen als Effect* mit Systempfad, Ort oder Anhängepunkt und den gesetzten
// Parametern. Befund: docs/faelle/gegner-warnkreise-client.md. Nur Game Thread.
namespace Game
{
enum class TelegraphKind : uint8_t
{
    Circle = 1,       // UEnemyAttackAbility::SpawnCircleTelegraph: Kreis am Boden (Spucken; vermutlich auch Sprünge und Bosse)
    LineStart = 2,    // UTackleAbilityExecution::ActivateLineTelegraph: Strich vor dem Sprint
    LineUpdate = 3,   // UTackleAbilityExecution::CalculateLineTelegraphEndPoint: Ziel und Anteil des Strichs
    LineEnd = 4,      // UTackleAbilityExecution::ExecuteTackle oder EndTackle: Strich aus
    EffectStart = 5,  // NiagaraFunctionLibrary.SpawnSystemAtLocation/SpawnSystemAttached aus dem Blueprint: Anzeige an
    EffectUpdate = 6, // neue Parameter oder neuer Ort derselben Anzeige
    EffectEnd = 7,    // Anzeige beim Host nicht mehr aktiv
};

// Parameter, den der Blueprint an der Anzeige setzt (UNiagaraComponent::SetVariable*).
enum class TelegraphParamType : uint8_t
{
    Float = 1,    // Value[0]
    Int = 2,      // Value[0], ganzzahlig
    Color = 3,    // Value[0..3] = R, G, B, A
    Vec3 = 4,     // Value[0..2]
    Position = 5, // Value[0..2], Weltposition
};

struct TelegraphParam
{
    TelegraphParamType Type = TelegraphParamType::Float;
    std::string Name;
    double Value[4] = {};
    bool operator==(const TelegraphParam&) const = default;
};

struct EnemyTelegraph
{
    TelegraphKind Kind = TelegraphKind::Circle;
    // NetGUID des Gegners für den Strich, für Effect* der Actor, an dem die Anzeige hängt (0: frei am Weltort).
    // Der Kreis kommt an seinem Weltort, ohne Gegner.
    uint64_t Enemy = 0;
    // Kreis: Mitte. LineUpdate: Ziel des Strichs. Effect*: Weltort, angehängt der Abstand zum Anhängepunkt.
    double X = 0, Y = 0, Z = 0;
    // Kreis: Parameter des Niagara-Systems. LineUpdate: Percentage = Anteil des Strichs.
    float Delay = 0, Lifetime = 0, Size = 0, Percentage = 0;
    // Kreis und EffectStart: Pfad des Niagara-Systems („/Game/…/NS_X.NS_X“). Kreis: Namen der Parameter aus der Fähigkeit des Hosts.
    std::string System, SizeName, LifetimeName, DelayName;
    // Effect*: Kennung des Hosts je Anzeige, Drehung (Pitch, Yaw, Roll), angehängt mit Komponente und Socket des Actors.
    uint32_t Id = 0;
    bool Attached = false;
    bool Moved = false;          // EffectUpdate: X, Y, Z gelten
    bool FromProjectile = false; // EffectStart: Quelle ist ein Projektil, dessen Blueprint auch beim Client laufen kann
    uint8_t LocationType = 0;    // EAttachLocation
    float Pitch = 0, Yaw = 0, Roll = 0;
    // EffectStart: Klasse der Quelle (Fähigkeit oder Projektil), damit der Client erkennt, was er selbst anzeigt.
    std::string Component, Socket, Source;
    std::vector<TelegraphParam> Params;
    bool operator==(const EnemyTelegraph&) const = default;
};

// Host: seit dem letzten Aufruf entstandene Anzeigen, höchstens 64 je Abruf, ältere verfallen.
std::vector<EnemyTelegraph> TakeEnemyTelegraphs();
// Client: Anzeige des Hosts lokal zeigen. Unbekannte Gegner oder Systeme werden übersprungen.
void ReceiveEnemyTelegraph(const EnemyTelegraph& Value);
}
