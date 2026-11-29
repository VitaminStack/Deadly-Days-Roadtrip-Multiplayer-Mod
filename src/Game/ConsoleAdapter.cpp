#include "Game/ConsoleAdapter.h"

#include <cstdint>
#include <cstring>
#include <string>

#include "Core/Dispatcher.h"
#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/Reflection.h"

namespace Game
{
namespace
{
// Parameterlayout von UKismetSystemLibrary::ExecuteConsoleCommand, wie im Spike (research/spikes/a-connect/Core.cpp).
struct FString
{
    const wchar_t* Data;
    int32_t Num;
    int32_t Max;
};

struct ExecuteConsoleCommandParams
{
    uintptr_t WorldContext;
    FString Command;
    uintptr_t SpecificPlayer;
};
}

bool ExecuteConsoleCommand(std::wstring_view Command)
{
    if (!Core::GameThread().IsDrainThread())
    {
        Core::Log::Error("Konsole: nicht auf dem Game Thread aufgerufen");
        return false;
    }
    static uintptr_t Function = 0;
    static uintptr_t Library = 0;
    if (!Function)
        Function = Objects::FindObject("ExecuteConsoleCommand", "KismetSystemLibrary");
    if (!Library)
        Library = Objects::FindObject("Default__KismetSystemLibrary", "");
    const auto World = Memory::ReadPointer(Memory::Rva(Offsets::GWorld));
    if (!Function || !Library || !World)
    {
        Core::Log::Warn("Konsole: Funktion, Bibliothek oder Welt fehlt");
        return false;
    }
    const std::wstring Text(Command);
    ExecuteConsoleCommandParams Params{};
    Params.WorldContext = *World;
    Params.Command = {Text.c_str(), static_cast<int32_t>(Text.size() + 1), static_cast<int32_t>(Text.size() + 1)};
    Objects::ProcessEvent(Library, Function, &Params);
    return true;
}

bool TravelWithLoading(std::string_view Level)
{
    if (!Core::GameThread().IsDrainThread())
        return false;
    constexpr std::string_view Package = "/Script/DDSurvivors";
    const uintptr_t Travel = Reflection::Function(Package, "LoadingSubSystem", "SeamlessTravelToLevel");
    const uintptr_t MakePath = Objects::FindObject("MakeSoftObjectPath", "KismetSystemLibrary");
    const uintptr_t Library = Objects::FindNamed("Default__KismetSystemLibrary");
    const uintptr_t Subsystem = Travel ? Objects::FindInstance("LoadingSubSystem") : 0;
    // FLoadLevelSettings: Ladebild, Eingabe sperren, Leistung, PCG in der Pause, Level (TSoftObjectPtr: FWeakObjectPtr, dann
    // FSoftObjectPath), Verzögerung. Größe und Lage aus der Reflexion, die Parameter sind genau diese Struktur.
    const auto Field = [&](std::string_view Name, std::string_view Type, int32_t Size) {
        return Reflection::Property({Package, "LoadLevelSettings", Name, Type, Size});
    };
    const auto Screen = Field("UseLoadingScreen", "BoolProperty", 1);
    const auto Input = Field("BlockInput", "BoolProperty", 1);
    const auto Faster = Field("AdjustPerformanceForFasterLoading", "BoolProperty", 1);
    const auto Pcg = Field("UpdatePCGSubsystemWhilePaused", "BoolProperty", 1);
    const auto Delay = Field("StartLoadingDelay", "FloatProperty", 4);
    const auto Target = Field("Level", "SoftObjectProperty", 0x28);
    const int32_t Size = Travel ? Memory::Read<int32_t>(Travel + Offsets::UStruct::PropertiesSize).value_or(0) : 0;
    if (!Subsystem || !MakePath || !Library || !Screen || !Input || !Faster || !Pcg || !Target || !Delay || Size <= 0 || Size > 0x40)
    {
        Core::Log::Warn("Reise: SeamlessTravelToLevel nicht aufrufbar, Testkanal nimmt servertravel");
        return false;
    }
    const std::wstring Wide(Level.begin(), Level.end());
    const int32_t Length = static_cast<int32_t>(Wide.size() + 1);
    struct
    {
        FString PathString;
        uint8_t ReturnValue[0x20];
    } MakeParams{{Wide.c_str(), Length, Length}, {}};
    Objects::ProcessEvent(Library, MakePath, &MakeParams);
    alignas(16) uint8_t Settings[0x40]{};
    // Wie die Reise über die Routenkarte (gemessen 29.11.2026): alle vier Schalter an, 0,5 s Verzögerung.
    Settings[Screen->Offset] = 1;
    Settings[Input->Offset] = 1;
    Settings[Faster->Offset] = 1;
    Settings[Pcg->Offset] = 1;
    const float StartDelay = 0.5f;
    std::memcpy(Settings + Delay->Offset, &StartDelay, sizeof(StartDelay));
    std::memcpy(Settings + Target->Offset + 8, MakeParams.ReturnValue, sizeof(MakeParams.ReturnValue)); // nach FWeakObjectPtr
    Core::Log::Info("Testkanal: Reise wie das Spiel nach {}", std::string(Level));
    Objects::ProcessEvent(Subsystem, Travel, Settings);
    return true;
}
}
