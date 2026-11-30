// client-ladeende, siehe LoadingEndAdapter.h.
#include "Game/LoadingEndAdapter.h"

#include <windows.h>

#include <string>
#include <vector>

#include "Core/Log.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"

namespace Game
{
namespace
{
constexpr std::string_view Package = "/Script/DDSurvivors";
// FScriptDelegate in der Aufrufliste: FWeakObjectPtr (Index, Serial), dann FName der Funktion (Index, Nummer).
constexpr size_t DelegateSize = 0x10;
constexpr uintptr_t DelegateFunctionName = 0x8;
constexpr int32_t MaxReceivers = 64;

uintptr_t World = 0;
ULONGLONG GameStateSince = 0; // erster Tick dieser Welt mit GameState, 0 bis dahin
bool Done = false;

struct Call
{
    uintptr_t Object;
    uintptr_t Function;
    std::string Class;
};
}

void TickClientLoadingEnd(NetRole Role)
{
    if (Role != NetRole::Client)
        return;
    const uintptr_t Current = Patches::CurrentWorld();
    const ULONGLONG Now = GetTickCount64();
    if (Current != World)
    {
        World = Current;
        GameStateSince = 0;
        Done = false;
    }
    const bool HasGameState = Current && Memory::ReadPointer(Current + Offsets::UWorld::GameState).value_or(0);
    if (HasGameState && !GameStateSince)
        GameStateSince = Now;
    if (!Patches::ClientLoadingEndDue(true, HasGameState, HasGameState ? Now - GameStateSince : 0, Done))
        return;
    Done = true;
    static const auto Delegate =
        Reflection::Property({Package, "LoadingSubSystem", "OnLoadingFinished", "MulticastInlineDelegateProperty", 16});
    const uintptr_t Subsystem = Delegate ? Objects::FindInstance("LoadingSubSystem") : 0;
    if (!Subsystem)
    {
        Core::Log::Warn("Ladeende Client: LoadingSubSystem oder OnLoadingFinished fehlt, nichts nachgeholt");
        return;
    }
    const uintptr_t Data = Memory::ReadPointer(Subsystem + Delegate->Offset).value_or(0);
    const int32_t Count = Memory::Read<int32_t>(Subsystem + Delegate->Offset + 8).value_or(0);
    // Die Handler melden sich selbst ab und ändern dabei die Liste, darum erst sammeln, dann rufen.
    std::vector<Call> Calls;
    for (int32_t i = 0; Data && i < Count && i < MaxReceivers; ++i)
    {
        const uintptr_t Entry = Data + DelegateSize * i;
        const int32_t Index = Memory::Read<int32_t>(Entry).value_or(-1);
        const uint32_t Serial = Memory::Read<uint32_t>(Entry + 4).value_or(0);
        const int32_t Name = Memory::Read<int32_t>(Entry + DelegateFunctionName).value_or(-1);
        const Objects::Ref Target{Objects::At(Index), Index, Serial};
        if (Name < 0 || !Objects::IsLive(Target))
            continue;
        // Die Funktion über die Klasse des Empfängers, auch Blueprint-Klassen ohne festen Paketnamen. Maßgeblich ist die
        // Klasse, die sie deklariert.
        const uintptr_t Class = Memory::ReadPointer(Target.Object + Offsets::UObject::Class).value_or(0);
        const std::string Function = Memory::NameFromIndex(Name);
        const uintptr_t Found = Reflection::FindFunction(Class, Function, &Reflection::DefaultNames);
        const std::string Owner = Found ? Memory::NameOf(Memory::ReadPointer(Found + Offsets::UObject::Outer).value_or(0)) : "";
        if (Found && Patches::ClientRunsLoadingEnd(Owner, Function))
            Calls.push_back({Target.Object, Found, Owner});
    }
    std::string Names;
    for (const Call& Each : Calls)
    {
        alignas(16) uint8_t Params[16]{};
        Objects::ProcessEvent(Each.Object, Each.Function, Params);
        Names += Names.empty() ? "" : ", ";
        Names += Each.Class;
    }
    if (!Calls.empty())
        Core::Log::Info("Ladeende Client: {} Empfänger nachgeholt ({}), {} gebunden", Calls.size(), Names, Count);
}
}
