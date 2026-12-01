// Client: Lebensleisten über den Figuren. Sie hängen an UCommonAttributeSet::OnHealthChanged und OnMaxHealthChanged,
// die das Spiel nur beim Host auslöst. Beim Client läuft für den replizierten Wert nur das OnRep, danach ruft der Hook
// die angemeldeten Empfänger auf. Aus Spike HealthBars.cpp.
// opt-ausdauerbalken: Dasselbe für den Ausdauerbalken (UDDCharacterAttributeSet::OnStaminaChanged und OnMaxStaminaChanged).
// opt-astronaut-ruestung: Dasselbe für die Rüstung (UCommonAttributeSet::OnArmorChanged und OnMaxArmorChanged), etwa beim Astronauten.
// Außerdem klemmt der Client die Rüstung nicht mehr selbst auf ein kurz gesunkenes MaxArmor (Missionswechsel), das tut der Host.
// lager-hp-abweichung: Beim OnRep_MaxHealth der fremden Figur behält der Client den replizierten aktuellen Wert des Hosts
// (AttributeReplicationPolicy.h) und klemmt ihre HP in diesem OnRep nicht selbst.
// client-raumanzug, Host: Schild-Symbole der Leiste über der Client-Figur nachbauen (ArmorPolicy.h), Rüstung lesen und setzen
// (ArmorAdapter.h).
#include <windows.h>

#include <atomic>
#include <map>
#include <string>
#include <vector>

#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/ArmorAdapter.h"
#include "Game/ArmorPolicy.h"
#include "Game/AttributeReplicationPolicy.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/RemoteP2Policy.h"

#ifdef DDCOOP_WITH_SDK
#pragma warning(push, 0)
#include <SDK/Engine_classes.hpp>
#include <SDK/DDSurvivors_classes.hpp>
#pragma warning(pop)
static_assert(offsetof(SDK::ADDPlayerState, HealthAttributeSet) == 0x380);
static_assert(offsetof(SDK::APlayerState, PlayerId) == 0x2AC);
static_assert(offsetof(SDK::APlayerState, PawnPrivate) == 0x320);
static_assert(offsetof(SDK::AActor, Role) == 0x168);
static_assert(offsetof(SDK::UCommonAttributeSet, Health) == 0xA0);
static_assert(offsetof(SDK::UCommonAttributeSet, MaxHealth) == 0x30);
static_assert(offsetof(SDK::FGameplayAttributeData, BaseValue) == 0x08);
static_assert(offsetof(SDK::ULevel, WorldSettings) == 0x2B8);
static_assert(offsetof(SDK::AWorldSettings, TimeDilation) == 0x3E0);
static_assert(offsetof(SDK::AWorldSettings, PauserPlayerState) == 0x4A8);
#endif

namespace Game::Patches
{
namespace
{
constexpr uintptr_t OnRepHealth = 0x57DD950;
constexpr uintptr_t OnRepMaxHealth = 0x57DDFB0;
constexpr uintptr_t OnRepStamina = 0x57DEF80;
constexpr uintptr_t OnRepMaxStamina = 0x57DE1C0;
constexpr uintptr_t OnRepArmor = 0x57DCB80;
constexpr uintptr_t OnRepMaxArmor = 0x57DDEA0;
// UCommonAttributeSet::PostAttributeChange: Sinkt MaxArmor (oder MaxHealth) unter den aktuellen Wert, setzt dieser Aufruf
// FGameplayAttribute::SetNumericValueChecked den aktuellen Wert auf das neue Maximum (rcx Attribut, rdx &Wert, r8 Set).
constexpr uintptr_t ClampToMaxCall = 0x57E09DB;
constexpr uintptr_t SetNumericValueChecked = 0x4BDE5E0;
// UCommonAttributeSet::GetArmorAttribute, liefert einen Zeiger auf das statische FGameplayAttribute.
constexpr uintptr_t GetArmorAttribute = 0x57D59E0;
// FGameplayAttributeData: VTable, BaseValue, CurrentValue.
constexpr uintptr_t AttributeCurrentValue = 0xC;
constexpr uintptr_t MaxHealth = 0x30;
constexpr uintptr_t OnMaxHealthChanged = 0x40;
constexpr uintptr_t Health = 0xA0;
constexpr uintptr_t OnHealthChanged = 0xC0;
constexpr uintptr_t MaxArmor = 0x190;
constexpr uintptr_t OnMaxArmorChanged = 0x1A0;
constexpr uintptr_t Armor = 0x1B0;
constexpr uintptr_t OnArmorChanged = 0x1C0;
// UDDCharacterAttributeSet.
constexpr uintptr_t MaxStamina = 0x30;
constexpr uintptr_t OnMaxStaminaChanged = 0x40;
constexpr uintptr_t Stamina = 0x50;
constexpr uintptr_t OnStaminaChanged = 0x60;
constexpr uintptr_t ObjectItemSerial = 0x10;
// Besitzer des Attributsatzes: DDPlayerState (HealthAttributeSet +0x380), seine Figur und deren Rolle.
constexpr uintptr_t AttributeBaseValue = 0x8;
constexpr uintptr_t PlayerStatePlayerId = 0x2AC;
constexpr uintptr_t PlayerStatePawn = 0x320;
constexpr uintptr_t ActorRole = 0x168;

using OnRepFn = void(__fastcall*)(uintptr_t, const void*);
OnRepFn OriginalOnRepHealth = nullptr;
OnRepFn OriginalOnRepMaxHealth = nullptr;
OnRepFn OriginalOnRepStamina = nullptr;
OnRepFn OriginalOnRepMaxStamina = nullptr;
OnRepFn OriginalOnRepArmor = nullptr;
OnRepFn OriginalOnRepMaxArmor = nullptr;
using SetNumericValueCheckedFn = void(__fastcall*)(const void* Attribute, float* NewValue, uintptr_t Set);
using GetAttributeFn = const void*(__fastcall*)();

// FScriptDelegate: schwacher Zeiger (Index, Seriennummer), dann der FName der Funktion.
struct ScriptDelegate
{
    int32_t ObjectIndex;
    int32_t ObjectSerial;
    uint64_t FunctionName;
};

uintptr_t ResolveWeak(int32_t Index, int32_t Serial)
{
    if (Index <= 0 || Index >= Objects::Count())
        return 0;
    const auto Chunks = Memory::ReadPointer(At(Offsets::GObjects));
    const auto Chunk = Chunks ? Memory::ReadPointer(*Chunks + 8 * (Index / Offsets::ObjectArray::ElementsPerChunk)) : std::nullopt;
    const uintptr_t Item = Chunk ? *Chunk + (Index % Offsets::ObjectArray::ElementsPerChunk) * Offsets::ObjectArray::ItemSize : 0;
    if (!Item || Memory::Read<int32_t>(Item + ObjectItemSerial) != Serial)
        return 0;
    return Memory::ReadPointer(Item + Offsets::ObjectArray::ItemObject).value_or(0);
}

// UFunction mit diesem FName in der Klassenkette des Objekts.
uintptr_t FindFunction(uintptr_t Object, uint64_t Name)
{
    auto Class = Memory::ReadPointer(Object + Offsets::UObject::Class);
    for (int Depth = 0; Class && Depth < 64; ++Depth, Class = Memory::ReadPointer(*Class + Offsets::UStruct::SuperStruct))
    {
        auto Field = Memory::ReadPointer(*Class + Offsets::UStruct::Children);
        for (int Count = 0; Field && Count < 4096; ++Count, Field = Memory::ReadPointer(*Field + Offsets::UField::Next))
            if (Memory::Read<uint64_t>(*Field + Offsets::UObject::Name) == Name)
                return *Field;
    }
    return 0;
}

std::atomic<bool> Reported = false;
// Wahr, sobald die Signaturen von SetNumericValueChecked und GetArmorAttribute geprüft sind (Patch der Klemmung).
bool ArmorWriteReady = false;
std::atomic<bool> ReportedArmor = false;
std::atomic<bool> ReportedClamp = false;

// Wie ein Broadcast des Multicast-Delegates mit einem float. Die Liste wird vorher kopiert, ein Empfänger darf sie ändern.
// Gibt die Zahl der angemeldeten Empfänger zurück, Names erhält auf Wunsch Klasse und Funktion jedes Empfängers.
int32_t Broadcast(uintptr_t Set, uintptr_t DelegateOffset, float Value, std::string* Names = nullptr)
{
    const uintptr_t Data = Memory::ReadPointer(Set + DelegateOffset).value_or(0);
    const int32_t Num = Memory::Read<int32_t>(Set + DelegateOffset + 8).value_or(0);
    if (!Data || Num <= 0 || Num > 64)
        return 0;
    std::vector<ScriptDelegate> Bindings(static_cast<size_t>(Num));
    if (!Memory::ReadBytes(Data, Bindings.data(), Bindings.size() * sizeof(ScriptDelegate)))
        return 0;
    for (const ScriptDelegate& Binding : Bindings)
    {
        const uintptr_t Object = ResolveWeak(Binding.ObjectIndex, Binding.ObjectSerial);
        const uintptr_t Function = Object ? FindFunction(Object, Binding.FunctionName) : 0;
        if (!Function)
            continue;
        if (Names)
        {
            const auto Class = Memory::ReadPointer(Object + Offsets::UObject::Class);
            *Names += (Names->empty() ? "" : ", ") + (Class ? Memory::NameOf(*Class) : std::string("?")) + "." + Memory::NameOf(Function);
        }
        struct
        {
            float NewValue;
        } Params{Value};
        Objects::ProcessEvent(Object, Function, &Params);
    }
    if (CurrentRole() == NetRole::Client && !Reported.exchange(true))
        Core::Log::Info("Lebensleisten: erster Broadcast beim Client, {} Empfänger", Num);
    return Num;
}

// Gegentest: Mit DDCOOP_FOREIGN_HEALTH_NATIVE=1 bleibt das OnRep der fremden Figur nativ.
bool ForeignHealthNative()
{
    static const bool Native = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_FOREIGN_HEALTH_NATIVE", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    return Native;
}

struct AttributeOwner
{
    bool PlayerState = false, Foreign = false;
    int32_t PlayerId = -1;
};

AttributeOwner OwnerOf(uintptr_t Set)
{
    AttributeOwner Result;
    const uintptr_t Outer = Memory::ReadPointer(Set + Offsets::UObject::Outer).value_or(0);
    if (!Outer || !Objects::IsA(Outer, "PlayerState"))
        return Result;
    Result.PlayerState = true;
    Result.PlayerId = Memory::Read<int32_t>(Outer + PlayerStatePlayerId).value_or(-1);
    const uintptr_t Pawn = Memory::ReadPointer(Outer + PlayerStatePawn).value_or(0);
    Result.Foreign = ForeignAttributeOwner(true, Pawn ? Memory::Read<uint8_t>(Pawn + ActorRole).value_or(0) : 0);
    return Result;
}

// Spieler-Attributsatz, dessen OnRep_MaxHealth gerade läuft (nur Game Thread). Die Klemmung darin lässt ClampToMaxHook aus.
uintptr_t ForeignOnRepSet = 0;

// Diagnose: je Spieler und Attribut eine Zeile, wenn das native OnRep den replizierten aktuellen Wert ändert, höchstens 40.
void ReportOnRep(uintptr_t Set, const char* Name, uintptr_t Offset, std::optional<float> Replicated, bool Kept)
{
    static std::map<std::pair<int32_t, std::string>, float> Last;
    static int Lines = 0;
    const auto After = Memory::Read<float>(Set + Offset + AttributeCurrentValue);
    if (!Replicated || !After || *Replicated == *After || Lines >= 40)
        return;
    const AttributeOwner Owner = OwnerOf(Set);
    if (!Owner.PlayerState)
        return;
    const auto Key = std::make_pair(Owner.PlayerId, std::string(Name));
    if (const auto It = Last.find(Key); It != Last.end() && It->second == *Replicated)
        return;
    Last[Key] = *Replicated;
    ++Lines;
    Core::Log::Info("Attribut beim Client: {} von Spieler {} ({}), repliziert {}, nach dem OnRep {} (Basis {}){}", Name, Owner.PlayerId,
                    Owner.Foreign ? "fremd" : "eigen", *Replicated, *After,
                    Memory::Read<float>(Set + Offset + AttributeBaseValue).value_or(-1.0f),
                    Kept ? ", replizierter Wert behalten" : "");
}

void __fastcall OnRepHealthHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + Health + AttributeCurrentValue);
    OriginalOnRepHealth(Set, Old);
    ReportOnRep(Set, "Health", Health, Replicated, false);
    Broadcast(Set, OnHealthChanged, Memory::Read<float>(Set + Health + AttributeCurrentValue).value_or(0.0f));
}

void __fastcall OnRepMaxHealthHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + MaxHealth + AttributeCurrentValue);
    const AttributeOwner Owner = OwnerOf(Set);
    const bool Client = CurrentRole() == NetRole::Client;
    ForeignOnRepSet = Owner.Foreign ? Set : 0;
    OriginalOnRepMaxHealth(Set, Old);
    ForeignOnRepSet = 0;
    const auto Keep = ReplicatedValueToKeep(Client, Owner.Foreign, ForeignHealthNative(), Replicated,
                                            Memory::Read<float>(Set + MaxHealth + AttributeCurrentValue));
    // Bericht vor dem Zurückschreiben, damit er den nativen Wert nennt.
    ReportOnRep(Set, "MaxHealth", MaxHealth, Replicated, Keep.has_value());
    if (Keep)
        Memory::WriteBytes(Set + MaxHealth + AttributeCurrentValue, &*Keep, sizeof(*Keep));
    Broadcast(Set, OnMaxHealthChanged, Memory::Read<float>(Set + MaxHealth + AttributeCurrentValue).value_or(0.0f));
}

void __fastcall OnRepStaminaHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + Stamina + AttributeCurrentValue);
    OriginalOnRepStamina(Set, Old);
    ReportOnRep(Set, "Stamina", Stamina, Replicated, false);
    Broadcast(Set, OnStaminaChanged, Memory::Read<float>(Set + Stamina + AttributeCurrentValue).value_or(0.0f));
}

void __fastcall OnRepMaxStaminaHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + MaxStamina + AttributeCurrentValue);
    OriginalOnRepMaxStamina(Set, Old);
    ReportOnRep(Set, "MaxStamina", MaxStamina, Replicated, false);
    Broadcast(Set, OnMaxStaminaChanged, Memory::Read<float>(Set + MaxStamina + AttributeCurrentValue).value_or(0.0f));
}

void __fastcall OnRepArmorHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + Armor + AttributeCurrentValue);
    OriginalOnRepArmor(Set, Old);
    ReportOnRep(Set, "Armor", Armor, Replicated, false);
    const float Value = Memory::Read<float>(Set + Armor + AttributeCurrentValue).value_or(0.0f);
    std::string Names;
    const bool First = !ReportedArmor.load();
    const int32_t Num = Broadcast(Set, OnArmorChanged, Value, First ? &Names : nullptr);
    // Einmal je Start, auch ohne Empfänger: so zeigt das Log, ob der Hook lief und wer zuhört.
    if (First && !ReportedArmor.exchange(true))
        Core::Log::Info("Rüstung: erstes OnRep_Armor beim Client, Wert {}, {} Empfänger: {}", Value, Num, Names.empty() ? "-" : Names);
}

void __fastcall OnRepMaxArmorHook(uintptr_t Set, const void* Old)
{
    const auto Replicated = Memory::Read<float>(Set + MaxArmor + AttributeCurrentValue);
    OriginalOnRepMaxArmor(Set, Old);
    ReportOnRep(Set, "MaxArmor", MaxArmor, Replicated, false);
    Broadcast(Set, OnMaxArmorChanged, Memory::Read<float>(Set + MaxArmor + AttributeCurrentValue).value_or(0.0f));
}

// Ziel des umgelenkten CALL in PostAttributeChange. Beim Netz-Client wechselt MaxArmor nach dem Missionswechsel kurz auf
// den Basiswert 0, solange GE_IncreaseMaxArmor des Anzugs noch nicht wieder aufgerechnet ist. Die native Klemmung setzte dann
// die eigene Rüstung lokal auf 0, und nichts stellte sie wieder her. Der Host klemmt selbst und repliziert das Ergebnis,
// beim Client bleibt der replizierte Wert also stehen. Andere Attribute (MaxHealth) laufen unverändert, außer im OnRep_MaxHealth
// der fremden Figur (lager-hp-abweichung): Dort sinkt das Maximum nur lokal, die HP blieben sonst auf dem falschen Maximum.
void __fastcall ClampToMaxHook(const void* Attribute, float* NewValue, uintptr_t Set)
{
    static const auto Original = reinterpret_cast<SetNumericValueCheckedFn>(At(SetNumericValueChecked));
    static const auto ArmorAttribute = reinterpret_cast<GetAttributeFn>(At(GetArmorAttribute));
    static std::atomic<bool> ReportedForeign = false;
    if (SkipClampDuringForeignOnRep(CurrentRole() == NetRole::Client, ForeignOnRepSet && ForeignOnRepSet == Set, ForeignHealthNative()))
    {
        if (!ReportedForeign.exchange(true))
            Core::Log::Info("Attribut beim Client: Klemmung im OnRep_MaxHealth der fremden Figur ausgelassen (HP {}, lokales Maximum {})",
                            Memory::Read<float>(Set + Health + AttributeCurrentValue).value_or(0.0f), NewValue ? *NewValue : 0.0f);
        return;
    }
    if (CurrentRole() == NetRole::Client && Attribute == ArmorAttribute())
    {
        if (!ReportedClamp.exchange(true))
            Core::Log::Info("Rüstung: lokale Klemmung beim Client ausgelassen (Rüstung {}, neues Maximum {}), der Host entscheidet",
                            Memory::Read<float>(Set + Armor + AttributeCurrentValue).value_or(0.0f), NewValue ? *NewValue : 0.0f);
        return;
    }
    Original(Attribute, NewValue, Set);
}

bool CheckHealthBars()
{
    return Code::Expect(At(OnRepHealth), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_Health") &&
           Code::Expect(At(OnRepMaxHealth), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_MaxHealth") &&
           Code::Expect(At(OnRepStamina), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_Stamina") &&
           Code::Expect(At(OnRepMaxStamina), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_MaxStamina");
}

bool CheckArmorBars()
{
    return Code::Expect(At(OnRepArmor), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_Armor") &&
           Code::Expect(At(OnRepMaxArmor), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "OnRep_MaxArmor");
}

// mov r8,rbp; lea rdx,[rsp+30h]; mov rcx,rbx direkt vor dem CALL (Attribut, &Maximum, Set).
bool CheckArmorClamp()
{
    return Code::Expect(At(ClampToMaxCall) - 11, {0x4C, 0x8B, 0xC5, 0x48, 0x8D, 0x54, 0x24, 0x30, 0x48, 0x8B, 0xCB}, "Klemmung in PostAttributeChange") &&
           ExpectBranch(At(ClampToMaxCall), CallRel32, SetNumericValueChecked, "SetNumericValueChecked in PostAttributeChange") &&
           At(GetArmorAttribute) != 0;
}

// Beim Host laufen die OnRep-Funktionen nicht, der Patch wirkt also nur beim Client.
bool ApplyHealthBars(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepHealth)), reinterpret_cast<void*>(&OnRepHealthHook),
                                reinterpret_cast<void**>(&OriginalOnRepHealth)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepMaxHealth)), reinterpret_cast<void*>(&OnRepMaxHealthHook),
                                reinterpret_cast<void**>(&OriginalOnRepMaxHealth)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepStamina)), reinterpret_cast<void*>(&OnRepStaminaHook),
                                reinterpret_cast<void**>(&OriginalOnRepStamina)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepMaxStamina)), reinterpret_cast<void*>(&OnRepMaxStaminaHook),
                                reinterpret_cast<void**>(&OriginalOnRepMaxStamina));
}

// Eigener Eintrag, damit eine fehlende Rüstungs-Signatur nicht auch Lebens- und Ausdauerleisten abschaltet.
bool ApplyArmorBars(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepArmor)), reinterpret_cast<void*>(&OnRepArmorHook),
                                reinterpret_cast<void**>(&OriginalOnRepArmor)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(OnRepMaxArmor)), reinterpret_cast<void*>(&OnRepMaxArmorHook),
                                reinterpret_cast<void**>(&OriginalOnRepMaxArmor));
}

// Der CALL bleibt, nur sein Ziel ändert sich. So stimmt die Rücksprungadresse.
bool ApplyArmorClamp(Code::Writer& Code)
{
    uint8_t* Stub = Code.EmitAbsoluteJump(reinterpret_cast<uintptr_t>(&ClampToMaxHook));
    const auto Delta = Code::Rel32(At(ClampToMaxCall) + 5, reinterpret_cast<uintptr_t>(Stub));
    if (Code.Failed() || !Delta)
        return false;
    ArmorWriteReady = Code::WriteCode(At(ClampToMaxCall) + 1, &*Delta, sizeof(*Delta));
    return ArmorWriteReady;
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t HealthBarsSites[] = {OnRepHealth, OnRepMaxHealth, OnRepMaxStamina, OnRepStamina};
constexpr uintptr_t ArmorBarsSites[] = {OnRepArmor, OnRepMaxArmor};
constexpr uintptr_t ArmorClampSites[] = {ClampToMaxCall, SetNumericValueChecked, GetArmorAttribute};
const Patch List[] = {
    {"Lebens- und Ausdauerleisten beim Client", &CheckHealthBars, &ApplyHealthBars, HealthBarsSites},
    {"Rüstungsleisten beim Client", &CheckArmorBars, &ApplyArmorBars, ArmorBarsSites},
    {"Rüstung beim Client nicht lokal klemmen", &CheckArmorClamp, &ApplyArmorClamp, ArmorClampSites},
};

constexpr uintptr_t PlayerStateHealthSetOffset = 0x380; // DDPlayerState.HealthAttributeSet
}

std::span<const Patch> HealthBarPatches()
{
    return List;
}

// client-raumanzug, Host: Leiste über der Figur (WP_World_Player_HealthBar_C, am OnMaxArmorChanged des Attributsatzes angemeldet).
// Ihre Schildleiste (WBP_Base_ShieldBar_C) merkt sich die Zahl der Schilde; während des Ladens erzeugt ihr SetNumberOfShields
// aber keine Symbole (gemessen: kein WidgetBlueprintLibrary.Create, eine Sekunde später schon). Die Rüstung der Client-Figur
// entsteht beim Host genau dann. Fehlen die Symbole, ruft der Host die Funktionen der Leiste noch einmal: erst 0, weil
// SetNumberOfShields nur aufbaut, was über die gemerkte Zahl hinausgeht, dann die Zahl und die aktiven Schilde.
void RebuildShieldBars(uintptr_t Set)
{
    constexpr Reflection::FieldSpec BarSpec{"", "WP_World_Player_HealthBar_C", "WBP_MiniShieldBar", "ObjectProperty", 8};
    constexpr Reflection::FieldSpec ChildrenSpec{"", "WBP_Base_ShieldBar_C", "ShieldChildren", "ArrayProperty", 16};
    constexpr Reflection::FieldSpec ActiveSpec{"", "WBP_Base_ShieldBar_C", "CurrentNumberActiveShields", "IntProperty", 4};
    constexpr Reflection::FieldSpec NumberSpec{"", "WBP_Base_ShieldBar_C", "CurrentShieldNumber", "IntProperty", 4};
    const uintptr_t Data = Memory::ReadPointer(Set + OnMaxArmorChanged).value_or(0);
    const int32_t Num = Memory::Read<int32_t>(Set + OnMaxArmorChanged + 8).value_or(0);
    for (int32_t i = 0; Data && i < Num && i < 8; ++i)
    {
        const auto Binding = Memory::Read<ScriptDelegate>(Data + sizeof(ScriptDelegate) * i);
        const uintptr_t Bar = Binding ? ResolveWeak(Binding->ObjectIndex, Binding->ObjectSerial) : 0;
        if (!Bar || !Objects::IsA(Bar, "WP_World_Player_HealthBar_C"))
            continue;
        const auto BarField = Reflection::Property(BarSpec);
        const uintptr_t Shield = BarField ? Memory::ReadPointer(Bar + BarField->Offset).value_or(0) : 0;
        if (!Shield || !Objects::IsA(Shield, "WBP_Base_ShieldBar_C"))
            continue;
        const auto Children = Reflection::Property(ChildrenSpec), Lit = Reflection::Property(ActiveSpec), Shields = Reflection::Property(NumberSpec);
        if (!Children || !Lit || !Shields)
            continue;
        const int32_t Number = Memory::Read<int32_t>(Shield + Shields->Offset).value_or(0);
        const int32_t Active = Memory::Read<int32_t>(Shield + Lit->Offset).value_or(0);
        if (!RebuildShieldBar(Number, Memory::Read<int32_t>(Shield + Children->Offset + 8).value_or(-1)))
            continue;
        static const uintptr_t SetNumber = Reflection::Function("", "WBP_Base_ShieldBar_C", "SetNumberOfShields");
        static const uintptr_t SetActive = Reflection::Function("", "WBP_Base_ShieldBar_C", "SetNumberActiveShields");
        if (!SetNumber || !SetActive)
            continue;
        struct
        {
            int32_t Value;
        } None{0}, Count{Number}, Shown{Active};
        Objects::ProcessEvent(Shield, SetNumber, &None);
        Objects::ProcessEvent(Shield, SetNumber, &Count);
        Objects::ProcessEvent(Shield, SetActive, &Shown);
        const int32_t Built = Memory::Read<int32_t>(Shield + Children->Offset + 8).value_or(0);
        static int Reports = 0;
        if (Built > 0 && Reports < 5 && ++Reports)
            Core::Log::Info("Rüstung: Leiste über der Figur hatte {} Schilde ohne Symbole, beim Host nachgebaut ({} Symbole)", Number, Built);
    }
}

// lager-hp-abweichung, Host: HP und MaxHP jedes Spielers (DDPlayerState.HealthAttributeSet) je Takt; ändern sie sich in der Pause,
// ForceNetUpdate am PlayerState. Das bucht nichts, es schickt nur den Wert, den der Host ohnehin hat.
void TickHealthReplication(NetRole Role)
{
    constexpr uintptr_t PlayerStateHealthSet = 0x380, LevelWorldSettings = 0x2B8, WorldSettingsDilation = 0x3E0,
                        WorldSettingsPauser = 0x4A8;
    static std::map<uintptr_t, std::pair<float, float>> Seen;
    static uintptr_t SeenWorld = 0, ForceNetUpdate = 0;
    const uintptr_t World = Role == NetRole::Host ? CurrentWorld() : 0;
    if (World != SeenWorld)
    {
        Seen.clear();
        SeenWorld = World;
    }
    if (!World)
        return;
    const uintptr_t Level = Memory::ReadPointer(World + Offsets::UWorld::PersistentLevel).value_or(0);
    const uintptr_t Settings = Level ? Memory::ReadPointer(Level + LevelWorldSettings).value_or(0) : 0;
    const auto Dilation = Settings ? Memory::Read<float>(Settings + WorldSettingsDilation) : std::nullopt;
    const bool Paused = Settings && (Memory::ReadPointer(Settings + WorldSettingsPauser).value_or(0) || (Dilation && *Dilation < 0.01f));
    const uintptr_t State = Memory::ReadPointer(World + Offsets::UWorld::GameState).value_or(0);
    const uintptr_t Players = State ? Memory::ReadPointer(State + Offsets::AGameStateBase::PlayerArray).value_or(0) : 0;
    const int32_t Count = State ? Memory::Read<int32_t>(State + Offsets::AGameStateBase::PlayerArray + 8).value_or(0) : 0;
    static uint64_t NextShieldCheck = 0;
    const uint64_t NowMs = GetTickCount64();
    const bool ShieldCheck = NowMs >= NextShieldCheck;
    if (ShieldCheck)
        NextShieldCheck = NowMs + 1000;
    for (int32_t i = 0; Players && i < Count && i < MaxPlayers; ++i)
    {
        const uintptr_t Player = Memory::ReadPointer(Players + 8 * i).value_or(0);
        const uintptr_t Set = Player ? Memory::ReadPointer(Player + PlayerStateHealthSet).value_or(0) : 0;
        const auto Hp = Set ? Memory::Read<float>(Set + Health + AttributeCurrentValue) : std::nullopt;
        const auto Max = Set ? Memory::Read<float>(Set + MaxHealth + AttributeCurrentValue) : std::nullopt;
        if (!Hp || !Max)
            continue;
        if (ShieldCheck)
            RebuildShieldBars(Set);
        const auto It = Seen.find(Player);
        const bool Changed = It != Seen.end() && It->second != std::make_pair(*Hp, *Max);
        Seen[Player] = {*Hp, *Max};
        if (!NudgeHealthReplication(true, Paused, Changed, ForeignHealthNative()))
            continue;
        if (!ForceNetUpdate)
            ForceNetUpdate = Objects::FindObject("ForceNetUpdate", "Actor");
        uint8_t Params[8]{};
        if (ForceNetUpdate)
            Objects::ProcessEvent(Player, ForceNetUpdate, Params);
        static int Reports = 0;
        if (Reports < 20 && ++Reports)
            Core::Log::Info("Attribut beim Host: Spieler {} in der Pause HP {} von {}, Replikation angestoßen{}",
                            Memory::Read<int32_t>(Player + PlayerStatePlayerId).value_or(-1), *Hp, *Max,
                            ForceNetUpdate ? "" : " (ForceNetUpdate fehlt)");
    }
}
}

namespace Game::PlayerArmor
{
std::optional<Values> Read(uintptr_t PlayerState)
{
    using namespace Game::Patches;
    const uintptr_t Set = PlayerState ? Memory::ReadPointer(PlayerState + PlayerStateHealthSetOffset).value_or(0) : 0;
    const auto Now = Set ? Memory::Read<float>(Set + Armor + AttributeCurrentValue) : std::nullopt;
    const auto Max = Set ? Memory::Read<float>(Set + MaxArmor + AttributeCurrentValue) : std::nullopt;
    if (!Now || !Max)
        return std::nullopt;
    return Values{*Now, *Max};
}

bool Set(uintptr_t PlayerState, float Value)
{
    using namespace Game::Patches;
    const uintptr_t Attributes = PlayerState ? Memory::ReadPointer(PlayerState + PlayerStateHealthSetOffset).value_or(0) : 0;
    if (!ArmorWriteReady || !Attributes || !(Value >= 0.0f))
        return false;
    // Basis direkt, dann der aktuelle Wert auf dem Weg der Klemmung des Spiels in PostAttributeChange (meldet die Änderung für die
    // Replikation). SetNumericValueChecked allein setzt nur den aktuellen Wert (gemessen: Rüstung 4, Basis 3); der nächste Treffer
    // rechnete dann von der alten Basis. Die Rüstung hat keinen Aggregator, den ein Effekt mit Dauer anlegen würde.
    Memory::WriteBytes(Attributes + Armor + AttributeBaseValue, &Value, sizeof(Value));
    reinterpret_cast<SetNumericValueCheckedFn>(At(SetNumericValueChecked))(reinterpret_cast<GetAttributeFn>(At(GetArmorAttribute))(), &Value, Attributes);
    // Die Leisten des Hosts hängen am Delegate, den nur ein GameplayEffect auslöst.
    Broadcast(Attributes, OnArmorChanged, Memory::Read<float>(Attributes + Armor + AttributeCurrentValue).value_or(Value));
    return true;
}
}
