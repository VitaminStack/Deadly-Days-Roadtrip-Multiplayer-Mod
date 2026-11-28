#pragma once

#include <bit>
#include <cmath>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "Game/TelegraphAdapter.h"
#include "Game/TelegraphPolicy.h"

// Host -> Client: Warnanzeige eines Gegnerangriffs (opt-gegner-indikatoren, Mod-Version 11). Nur der Auslöser, die Anzeige
// baut der Client mit dem nativen Niagara-System selbst auf. Siehe docs/CONTROL_PROTOCOL.md, Abschnitt Warnanzeigen der Gegner.
namespace Sync::Telegraph
{
inline constexpr uint16_t Type = 0x900;
// Art (1), Gegner (8), Ort (3 x 8), Delay, Lifetime, Size, Percentage (je 4), dann vier Texte mit je einem Längenbyte.
inline constexpr size_t FixedBytes = 1 + 8 + 24 + 16;
inline constexpr size_t MaxText = 200;
// Weltkoordinaten der Karten liegen weit darunter, die Grenze fängt nur kaputte Werte ab.
inline constexpr double MaxCoordinate = 1.0e7;
inline constexpr float MaxSeconds = 600.0f;

inline bool ValidText(const std::string& Text)
{
    if (Text.size() > MaxText)
        return false;
    for (const char Char : Text)
        if (Char < 0x20 || Char > 0x7E)
            return false;
    return true;
}

// Effect*: höchstens so viele Parameter je Nachricht.
inline constexpr size_t MaxParams = Game::TelegraphEffectParamsMax;

inline bool IsEffect(Game::TelegraphKind Kind)
{
    return Kind >= Game::TelegraphKind::EffectStart && Kind <= Game::TelegraphKind::EffectEnd;
}

inline unsigned ParamValues(Game::TelegraphParamType ParamType)
{
    using Game::TelegraphParamType;
    switch (ParamType)
    {
    case TelegraphParamType::Float:
    case TelegraphParamType::Int:
        return 1;
    case TelegraphParamType::Color:
        return 4;
    case TelegraphParamType::Vec3:
    case TelegraphParamType::Position:
        return 3;
    }
    return 0;
}

inline bool ValidEffect(const Game::EnemyTelegraph& Value)
{
    using Game::TelegraphKind;
    if (Value.Id == 0 || Value.LocationType > 3)
        return false;
    for (const double Coordinate : {Value.X, Value.Y, Value.Z})
        if (!std::isfinite(Coordinate) || std::abs(Coordinate) > MaxCoordinate)
            return false;
    for (const float Angle : {Value.Pitch, Value.Yaw, Value.Roll})
        if (!std::isfinite(Angle) || std::abs(Angle) > 720.0f)
            return false;
    if (!ValidText(Value.System) || !ValidText(Value.Component) || !ValidText(Value.Socket) || !ValidText(Value.Source) ||
        Value.Params.size() > MaxParams)
        return false;
    for (const auto& Param : Value.Params)
    {
        const unsigned Count = ParamValues(Param.Type);
        if (!Count || Param.Name.empty() || !ValidText(Param.Name))
            return false;
        for (unsigned i = 0; i < 4; ++i)
            if (!std::isfinite(Param.Value[i]) || std::abs(Param.Value[i]) > MaxCoordinate || (i >= Count && Param.Value[i] != 0))
                return false;
        if (Param.Type == Game::TelegraphParamType::Int && Param.Value[0] != std::trunc(Param.Value[0]))
            return false;
    }
    // Alte Felder des Kreises und des Strichs bleiben leer.
    if (Value.Delay != 0 || Value.Lifetime != 0 || Value.Size != 0 || Value.Percentage != 0 || !Value.SizeName.empty() ||
        !Value.LifetimeName.empty() || !Value.DelayName.empty())
        return false;
    switch (Value.Kind)
    {
    case TelegraphKind::EffectStart:
        // Angehängt nur an einen bekannten Actor, frei nur ohne Actor.
        return !Value.System.empty() && !Value.Source.empty() && !Value.Moved && Value.Attached == (Value.Enemy != 0) &&
               (Value.Attached || (Value.Component.empty() && Value.Socket.empty() && Value.LocationType == 0));
    case TelegraphKind::EffectUpdate:
        return Value.System.empty() && Value.Component.empty() && Value.Socket.empty() && Value.Source.empty() && Value.Enemy == 0 &&
               !Value.Attached && !Value.FromProjectile && Value.LocationType == 0 && (Value.Moved || !Value.Params.empty()) &&
               (Value.Moved || (Value.X == 0 && Value.Y == 0 && Value.Z == 0 && Value.Pitch == 0 && Value.Yaw == 0 && Value.Roll == 0));
    case TelegraphKind::EffectEnd:
        return Value.System.empty() && Value.Component.empty() && Value.Socket.empty() && Value.Source.empty() && Value.Enemy == 0 &&
               !Value.Attached && !Value.FromProjectile && !Value.Moved && Value.LocationType == 0 && Value.Params.empty() && Value.X == 0 && Value.Y == 0 && Value.Z == 0 &&
               Value.Pitch == 0 && Value.Yaw == 0 && Value.Roll == 0;
    default:
        return false;
    }
}

inline bool Valid(const Game::EnemyTelegraph& Value)
{
    using Game::TelegraphKind;
    if (Value.Kind < TelegraphKind::Circle || Value.Kind > TelegraphKind::EffectEnd)
        return false;
    if (IsEffect(Value.Kind))
        return ValidEffect(Value);
    // Kreis und Strich tragen keine Felder der Effect*-Arten.
    if (Value.Id || Value.Attached || Value.Moved || Value.FromProjectile || Value.LocationType || Value.Pitch != 0 || Value.Yaw != 0 || Value.Roll != 0 ||
        !Value.Component.empty() || !Value.Socket.empty() || !Value.Source.empty() || !Value.Params.empty())
        return false;
    for (const double Coordinate : {Value.X, Value.Y, Value.Z})
        if (!std::isfinite(Coordinate) || std::abs(Coordinate) > MaxCoordinate)
            return false;
    for (const float Number : {Value.Delay, Value.Lifetime, Value.Size, Value.Percentage})
        if (!std::isfinite(Number) || std::abs(Number) > MaxSeconds * 100.0f)
            return false;
    if (!ValidText(Value.System) || !ValidText(Value.SizeName) || !ValidText(Value.LifetimeName) || !ValidText(Value.DelayName))
        return false;
    if (Value.Kind == TelegraphKind::Circle)
        return !Value.System.empty() && Value.Delay >= 0 && Value.Delay <= MaxSeconds && Value.Lifetime >= 0 &&
               Value.Lifetime <= MaxSeconds;
    // Der Strich hängt am Gegner und trägt keine Texte.
    return Value.Enemy != 0 && Value.System.empty() && Value.SizeName.empty() && Value.LifetimeName.empty() &&
           Value.DelayName.empty();
}

namespace Detail
{
struct Writer
{
    std::vector<uint8_t> Out;
    void Put(uint64_t Bits, unsigned Bytes)
    {
        for (unsigned i = 0; i < Bytes; ++i)
            Out.push_back(static_cast<uint8_t>(Bits >> (8 * i)));
    }
    void Text(const std::string& Value)
    {
        Put(Value.size(), 1);
        Out.insert(Out.end(), Value.begin(), Value.end());
    }
    void Double(double Value) { Put(std::bit_cast<uint64_t>(Value), 8); }
    void Float(double Value) { Put(std::bit_cast<uint32_t>(static_cast<float>(Value)), 4); }
};

// Liest nur innerhalb der Eingabe; ein Lesefehler setzt Failed, alle weiteren Werte sind dann 0.
struct Reader
{
    std::span<const uint8_t> In;
    size_t At = 0;
    bool Failed = false;
    uint64_t Get(unsigned Bytes)
    {
        if (Failed || Bytes > In.size() - At)
        {
            Failed = true;
            return 0;
        }
        uint64_t Value = 0;
        for (unsigned i = 0; i < Bytes; ++i)
            Value |= uint64_t(In[At + i]) << (8 * i);
        At += Bytes;
        return Value;
    }
    std::string Text()
    {
        const size_t Length = static_cast<size_t>(Get(1));
        if (Failed || Length > In.size() - At)
        {
            Failed = true;
            return {};
        }
        std::string Value(reinterpret_cast<const char*>(In.data() + At), Length);
        At += Length;
        return Value;
    }
    double Double() { return std::bit_cast<double>(Get(8)); }
    double Float() { return std::bit_cast<float>(static_cast<uint32_t>(Get(4))); }
};
}

// Effect*: Art (1), Actor (8), Kennung (4), Marken (1: Bit 0 angehängt, Bit 1 Ort gilt, Bit 2 aus Projektil), EAttachLocation (1),
// Ort (3 x 8), Drehung (3 x 4), Texte System, Komponente, Socket, Quelle (je Längenbyte), Anzahl Parameter (1), je Parameter Typ (1), Name
// (Längenbyte), Werte: Float und Int 4, Farbe 4 x 4, Vec3 und Position 3 x 8.
inline std::vector<uint8_t> EncodeEffect(const Game::EnemyTelegraph& Value)
{
    Detail::Writer W;
    W.Put(static_cast<uint8_t>(Value.Kind), 1);
    W.Put(Value.Enemy, 8);
    W.Put(Value.Id, 4);
    W.Put((Value.Attached ? 1u : 0u) | (Value.Moved ? 2u : 0u) | (Value.FromProjectile ? 4u : 0u), 1);
    W.Put(Value.LocationType, 1);
    for (const double Coordinate : {Value.X, Value.Y, Value.Z})
        W.Double(Coordinate);
    for (const float Angle : {Value.Pitch, Value.Yaw, Value.Roll})
        W.Float(Angle);
    for (const std::string* Text : {&Value.System, &Value.Component, &Value.Socket, &Value.Source})
        W.Text(*Text);
    W.Put(Value.Params.size(), 1);
    for (const auto& Param : Value.Params)
    {
        W.Put(static_cast<uint8_t>(Param.Type), 1);
        W.Text(Param.Name);
        const unsigned Count = ParamValues(Param.Type);
        for (unsigned i = 0; i < Count; ++i)
        {
            if (Param.Type == Game::TelegraphParamType::Int)
                W.Put(static_cast<uint32_t>(static_cast<int32_t>(Param.Value[i])), 4);
            else if (Param.Type == Game::TelegraphParamType::Vec3 || Param.Type == Game::TelegraphParamType::Position)
                W.Double(Param.Value[i]);
            else
                W.Float(Param.Value[i]);
        }
    }
    return std::move(W.Out);
}

inline std::optional<Game::EnemyTelegraph> DecodeEffect(std::span<const uint8_t> In)
{
    Detail::Reader R{In};
    Game::EnemyTelegraph Value;
    Value.Kind = static_cast<Game::TelegraphKind>(R.Get(1));
    Value.Enemy = R.Get(8);
    Value.Id = static_cast<uint32_t>(R.Get(4));
    const uint64_t Flags = R.Get(1);
    if (Flags & ~7ull)
        return std::nullopt;
    Value.Attached = Flags & 1;
    Value.Moved = Flags & 2;
    Value.FromProjectile = Flags & 4;
    Value.LocationType = static_cast<uint8_t>(R.Get(1));
    Value.X = R.Double();
    Value.Y = R.Double();
    Value.Z = R.Double();
    Value.Pitch = static_cast<float>(R.Float());
    Value.Yaw = static_cast<float>(R.Float());
    Value.Roll = static_cast<float>(R.Float());
    Value.System = R.Text();
    Value.Component = R.Text();
    Value.Socket = R.Text();
    Value.Source = R.Text();
    const size_t Count = static_cast<size_t>(R.Get(1));
    if (R.Failed || Count > MaxParams)
        return std::nullopt;
    for (size_t p = 0; p < Count && !R.Failed; ++p)
    {
        Game::TelegraphParam Param;
        Param.Type = static_cast<Game::TelegraphParamType>(R.Get(1));
        Param.Name = R.Text();
        const unsigned Values = ParamValues(Param.Type);
        if (!Values)
            return std::nullopt;
        for (unsigned i = 0; i < Values; ++i)
        {
            if (Param.Type == Game::TelegraphParamType::Int)
                Param.Value[i] = static_cast<int32_t>(static_cast<uint32_t>(R.Get(4)));
            else if (Param.Type == Game::TelegraphParamType::Vec3 || Param.Type == Game::TelegraphParamType::Position)
                Param.Value[i] = R.Double();
            else
                Param.Value[i] = R.Float();
        }
        Value.Params.push_back(std::move(Param));
    }
    if (R.Failed || R.At != In.size())
        return std::nullopt;
    return Valid(Value) ? std::optional(Value) : std::nullopt;
}

inline std::vector<uint8_t> Encode(const Game::EnemyTelegraph& Value)
{
    if (!Valid(Value))
        return {};
    if (IsEffect(Value.Kind))
        return EncodeEffect(Value);
    Detail::Writer W;
    W.Put(static_cast<uint8_t>(Value.Kind), 1);
    W.Put(Value.Enemy, 8);
    for (const double Coordinate : {Value.X, Value.Y, Value.Z})
        W.Double(Coordinate);
    for (const float Number : {Value.Delay, Value.Lifetime, Value.Size, Value.Percentage})
        W.Put(std::bit_cast<uint32_t>(Number), 4);
    for (const std::string* Text : {&Value.System, &Value.SizeName, &Value.LifetimeName, &Value.DelayName})
        W.Text(*Text);
    return std::move(W.Out);
}

inline std::optional<Game::EnemyTelegraph> Decode(std::span<const uint8_t> In)
{
    if (In.empty())
        return std::nullopt;
    if (IsEffect(static_cast<Game::TelegraphKind>(In[0])))
        return DecodeEffect(In);
    if (In.size() < FixedBytes + 4)
        return std::nullopt;
    Detail::Reader R{In};
    Game::EnemyTelegraph Value;
    Value.Kind = static_cast<Game::TelegraphKind>(R.Get(1));
    Value.Enemy = R.Get(8);
    Value.X = R.Double();
    Value.Y = R.Double();
    Value.Z = R.Double();
    Value.Delay = std::bit_cast<float>(static_cast<uint32_t>(R.Get(4)));
    Value.Lifetime = std::bit_cast<float>(static_cast<uint32_t>(R.Get(4)));
    Value.Size = std::bit_cast<float>(static_cast<uint32_t>(R.Get(4)));
    Value.Percentage = std::bit_cast<float>(static_cast<uint32_t>(R.Get(4)));
    for (std::string* Text : {&Value.System, &Value.SizeName, &Value.LifetimeName, &Value.DelayName})
        *Text = R.Text();
    if (R.Failed || R.At != In.size())
        return std::nullopt;
    return Valid(Value) ? std::optional(Value) : std::nullopt;
}
}