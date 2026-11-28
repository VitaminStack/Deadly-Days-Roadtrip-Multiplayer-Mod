#include <doctest.h>
#include <limits>
#include "Sync/Enemies/TelegraphState.h"

using namespace Sync::Telegraph;
using Game::EnemyTelegraph;
using Game::TelegraphKind;

namespace
{
EnemyTelegraph Circle()
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::Circle;
    Value.X = 1234.5;
    Value.Y = -987.25;
    Value.Z = 40.0;
    Value.Delay = 0.25f;
    Value.Lifetime = 1.5f;
    Value.Size = 220.0f;
    Value.System = "/Game/VFX/NS_CircleTelegraph.NS_CircleTelegraph";
    Value.SizeName = "Size";
    Value.LifetimeName = "Lifetime";
    Value.DelayName = "Delay";
    return Value;
}

EnemyTelegraph Line(TelegraphKind Kind)
{
    EnemyTelegraph Value;
    Value.Kind = Kind;
    Value.Enemy = 0x123456789ull;
    Value.X = 10.0;
    Value.Percentage = Kind == TelegraphKind::LineUpdate ? 0.6f : 0.0f;
    return Value;
}

// Kreis unter der Note des Yodlers: angehängt an das Projektil, mit zwei Parametern.
EnemyTelegraph EffectStart()
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectStart;
    Value.Enemy = 0x2345ull;
    Value.Id = 7;
    Value.Attached = true;
    Value.LocationType = 1;
    Value.Z = -40.0;
    Value.Yaw = 90.0f;
    Value.System = "/Game/VFX/Telegraph_Circle_Local.Telegraph_Circle_Local";
    Value.Component = "Sphere";
    Value.Source = "BP_MusicNote_Projectile_C";
    Value.FromProjectile = true;
    Value.Params = {{Game::TelegraphParamType::Float, "Size", {150.0}},
                    {Game::TelegraphParamType::Int, "Count", {-3.0}},
                    {Game::TelegraphParamType::Color, "Color", {1.0, 0.5, 0.25, 1.0}},
                    {Game::TelegraphParamType::Vec3, "End", {1000.25, -2000.5, 30.0}},
                    {Game::TelegraphParamType::Position, "Start", {-5.5, 6.0, 7.0}}};
    return Value;
}

EnemyTelegraph EffectFree()
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectStart;
    Value.Id = 8;
    Value.X = 4000.5;
    Value.Y = -3000.0;
    Value.System = "/Game/VFX/NS_LineTelegraph_Timed.NS_LineTelegraph_Timed";
    Value.Source = "GA_Farmer_Stab_C";
    return Value;
}

EnemyTelegraph EffectUpdate()
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectUpdate;
    Value.Id = 8;
    Value.Moved = true;
    Value.X = 4010.0;
    Value.Params = {{Game::TelegraphParamType::Float, "Lifetime", {0.5}}};
    return Value;
}

EnemyTelegraph EffectEnd()
{
    EnemyTelegraph Value;
    Value.Kind = TelegraphKind::EffectEnd;
    Value.Id = 8;
    return Value;
}
}

TEST_CASE("Warnanzeigen: Anzeigen aus der Niagara-Bibliothek kommen unverändert an")
{
    for (const EnemyTelegraph& Value : {EffectStart(), EffectFree(), EffectUpdate(), EffectEnd()})
    {
        const auto Bytes = Encode(Value);
        REQUIRE_FALSE(Bytes.empty());
        const auto Back = Decode(Bytes);
        REQUIRE(Back);
        CHECK(*Back == Value);
        for (size_t Size = 0; Size < Bytes.size(); ++Size)
            CHECK_FALSE(Decode(std::span(Bytes).first(Size)));
        auto Extra = Bytes;
        Extra.push_back(0);
        CHECK_FALSE(Decode(Extra));
    }
}

TEST_CASE("Warnanzeigen: kaputte Anzeigen aus der Niagara-Bibliothek werden abgelehnt")
{
    auto NoId = EffectStart();
    NoId.Id = 0;
    CHECK(Encode(NoId).empty());
    auto NoSystem = EffectStart();
    NoSystem.System.clear();
    CHECK(Encode(NoSystem).empty());
    auto AttachedWithoutActor = EffectStart();
    AttachedWithoutActor.Enemy = 0;
    CHECK(Encode(AttachedWithoutActor).empty());
    auto FreeWithComponent = EffectFree();
    FreeWithComponent.Component = "Root";
    CHECK(Encode(FreeWithComponent).empty());
    auto TooMany = EffectStart();
    TooMany.Params.assign(MaxParams + 1, {Game::TelegraphParamType::Float, "A", {1.0}});
    CHECK(Encode(TooMany).empty());
    auto FloatWithExtra = EffectStart();
    FloatWithExtra.Params[0].Value[1] = 2.0;
    CHECK(Encode(FloatWithExtra).empty());
    auto IntFraction = EffectStart();
    IntFraction.Params[1].Value[0] = 1.5;
    CHECK(Encode(IntFraction).empty());
    auto NaN = EffectStart();
    NaN.Params[3].Value[1] = std::numeric_limits<double>::quiet_NaN();
    CHECK(Encode(NaN).empty());
    auto EmptyUpdate = EffectUpdate();
    EmptyUpdate.Moved = false;
    EmptyUpdate.X = 0;
    EmptyUpdate.Params.clear();
    CHECK(Encode(EmptyUpdate).empty());
    auto NoSource = EffectFree();
    NoSource.Source.clear();
    CHECK(Encode(NoSource).empty());
    auto UpdateFromProjectile = EffectUpdate();
    UpdateFromProjectile.FromProjectile = true;
    CHECK(Encode(UpdateFromProjectile).empty());
    auto EndWithSystem = EffectEnd();
    EndWithSystem.System = "/Game/X.X";
    CHECK(Encode(EndWithSystem).empty());
    auto CircleWithParams = Circle();
    CircleWithParams.Params = EffectStart().Params;
    CHECK(Encode(CircleWithParams).empty());

    auto Bytes = Encode(EffectStart());
    Bytes[13] = 0x08; // unbekannte Marke, nach Art, Actor und Kennung
    CHECK_FALSE(Decode(Bytes));
    Bytes = Encode(EffectStart());
    Bytes[Bytes.size() - 1 - 3 * 8 - 6] = 9; // unbekannter Parametertyp beim letzten Parameter
    CHECK_FALSE(Decode(Bytes));
}

TEST_CASE("Warnanzeigen: Kreis und Strich kommen unverändert an")
{
    for (const EnemyTelegraph& Value : {Circle(), Line(TelegraphKind::LineStart), Line(TelegraphKind::LineUpdate), Line(TelegraphKind::LineEnd)})
    {
        const auto Bytes = Encode(Value);
        REQUIRE_FALSE(Bytes.empty());
        const auto Back = Decode(Bytes);
        REQUIRE(Back);
        CHECK(*Back == Value);
        for (size_t Size = 0; Size < Bytes.size(); ++Size)
            CHECK_FALSE(Decode(std::span(Bytes).first(Size)));
        auto Extra = Bytes;
        Extra.push_back(0);
        CHECK_FALSE(Decode(Extra));
    }
    CHECK(Encode(Line(TelegraphKind::LineEnd)).size() == FixedBytes + 4);
}

TEST_CASE("Warnanzeigen: kaputte oder unpassende Werte werden abgelehnt")
{
    auto NoSystem = Circle();
    NoSystem.System.clear();
    CHECK(Encode(NoSystem).empty());
    auto Long = Circle();
    Long.System.assign(MaxText + 1, 'a');
    CHECK(Encode(Long).empty());
    auto Control = Circle();
    Control.SizeName = "Si\nze";
    CHECK(Encode(Control).empty());
    auto Far = Circle();
    Far.X = MaxCoordinate * 2;
    CHECK(Encode(Far).empty());
    auto NaN = Circle();
    NaN.Lifetime = std::numeric_limits<float>::quiet_NaN();
    CHECK(Encode(NaN).empty());
    auto Negative = Circle();
    Negative.Delay = -1.0f;
    CHECK(Encode(Negative).empty());
    auto NoEnemy = Line(TelegraphKind::LineStart);
    NoEnemy.Enemy = 0;
    CHECK(Encode(NoEnemy).empty());
    auto LineWithText = Line(TelegraphKind::LineUpdate);
    LineWithText.System = "/Game/X.X";
    CHECK(Encode(LineWithText).empty());

    auto Bytes = Encode(Circle());
    Bytes[0] = 9; // unbekannte Art
    CHECK_FALSE(Decode(Bytes));
    Bytes[0] = 0;
    CHECK_FALSE(Decode(Bytes));
}
