#include "Game/Objects.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

#include "Game/Memory.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/Reflection.h"

namespace Game::Objects
{
namespace
{
using AssetReference = std::array<uint8_t, 0x28>;

AssetReference MakeReference(std::string_view Path, uintptr_t Library, uintptr_t MakePath, uintptr_t ToReference)
{
    struct FString
    {
        const wchar_t* Data;
        int32_t Num;
        int32_t Max;
    };
    const std::wstring Wide(Path.begin(), Path.end());
    const int32_t Size = static_cast<int32_t>(Wide.size() + 1);
    struct
    {
        FString PathString;
        uint8_t ReturnValue[0x20];
    } MakeParams{{Wide.c_str(), Size, Size}, {}};
    ProcessEvent(Library, MakePath, &MakeParams);
    struct
    {
        uint8_t SoftObjectPath[0x20];
        AssetReference ReturnValue;
    } ReferenceParams{};
    memcpy(ReferenceParams.SoftObjectPath, MakeParams.ReturnValue, sizeof(MakeParams.ReturnValue));
    ProcessEvent(Library, ToReference, &ReferenceParams);
    return ReferenceParams.ReturnValue;
}
}

uintptr_t LoadAsset(std::string_view Path)
{
    const uintptr_t Library = FindNamed("Default__KismetSystemLibrary");
    const uintptr_t MakePath = FindObject("MakeSoftObjectPath", "KismetSystemLibrary");
    const uintptr_t ToReference = FindObject("Conv_SoftObjPathToSoftObjRef", "KismetSystemLibrary");
    const uintptr_t Load = FindObject("LoadAsset_Blocking", "KismetSystemLibrary");
    if (!Library || !MakePath || !ToReference || !Load)
        return 0;
    struct
    {
        AssetReference Asset;
        uintptr_t ReturnValue;
    } LoadParams{MakeReference(Path, Library, MakePath, ToReference), 0};
    ProcessEvent(Library, Load, &LoadParams);
    return LoadParams.ReturnValue;
}

bool RequestAsset(std::string_view Path, uintptr_t Library, uintptr_t World)
{
    const auto Class = Library ? Memory::ReadPointer(Library + Offsets::UObject::Class) : std::nullopt;
    if (!Class || !World)
        return false;
    const uintptr_t MakePath = Reflection::FindFunction(*Class, "MakeSoftObjectPath", Reflection::DefaultNames);
    const uintptr_t ToReference = Reflection::FindFunction(*Class, "Conv_SoftObjPathToSoftObjRef", Reflection::DefaultNames);
    const uintptr_t Load = Reflection::FindFunction(*Class, "LoadAsset", Reflection::DefaultNames);
    if (!MakePath || !ToReference || !Load)
        return false;

    // LoadAsset (26786272): Leeres Delegate und Linkage -1 unterdrücken den Blueprint-Rückruf.
    // Die Anfrage gehört zur aktuellen Welt; der Aufrufer wartet auf das Asset im Objekt-Array.
    struct Params
    {
        uintptr_t WorldContext;
        AssetReference Asset;
        std::array<uint8_t, 0x10> OnLoaded;
        int32_t Linkage;
        uint32_t Id;
        uint64_t ExecutionFunction;
        uintptr_t CallbackTarget;
    };
    const auto Asset = Reflection::FindField(Load, {{}, {}, "Asset", "SoftObjectProperty", 0x28}, Reflection::DefaultNames);
    const auto Delegate = Reflection::FindField(Load, {{}, {}, "OnLoaded", "DelegateProperty", 0x10}, Reflection::DefaultNames);
    const auto Latent = Reflection::FindField(Load, {{}, {}, "LatentInfo", "StructProperty", 0x18}, Reflection::DefaultNames);
    if (!Asset || Asset->Offset != offsetof(Params, Asset) || !Delegate || Delegate->Offset != offsetof(Params, OnLoaded) ||
        !Latent || Latent->Offset != offsetof(Params, Linkage))
        return false;
    static uint32_t NextId = 0x44444300;
    Params LoadParams{World, MakeReference(Path, Library, MakePath, ToReference), {}, -1, ++NextId, 0, World};
    ProcessEvent(Library, Load, &LoadParams);
    return true;
}

uintptr_t At(int32_t Index)
{
    if (Index < 0)
        return 0;
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    if (!Chunks)
        return 0;
    const auto Chunk = Memory::ReadPointer(*Chunks + 8 * (Index / Offsets::ObjectArray::ElementsPerChunk));
    if (!Chunk)
        return 0;
    const uintptr_t Item = *Chunk + (Index % Offsets::ObjectArray::ElementsPerChunk) * Offsets::ObjectArray::ItemSize;
    return Memory::ReadPointer(Item + Offsets::ObjectArray::ItemObject).value_or(0);
}

int32_t Count()
{
    const auto Value = Memory::Read<int32_t>(Memory::CachedRva<Offsets::GObjects>() + Offsets::ObjectArray::NumElements);
    return Value && *Value > 0 ? *Value : 0;
}

namespace
{
// Element des Objekt-Arrays an Index, 0 außerhalb oder bei Lesefehler.
uintptr_t ItemAt(int32_t Index)
{
    if (Index < 0 || Index >= Count())
        return 0;
    const auto Chunks = Memory::ReadPointer(Memory::CachedRva<Offsets::GObjects>());
    const auto Chunk = Chunks ? Memory::ReadPointer(*Chunks + 8 * (Index / Offsets::ObjectArray::ElementsPerChunk)) : std::nullopt;
    return Chunk && *Chunk ? *Chunk + (Index % Offsets::ObjectArray::ElementsPerChunk) * Offsets::ObjectArray::ItemSize : 0;
}
}

Ref RefTo(uintptr_t Object)
{
    const int32_t Index = Object ? Memory::Read<int32_t>(Object + Offsets::UObject::InternalIndex).value_or(-1) : -1;
    const uintptr_t Item = ItemAt(Index);
    if (!Item || Memory::ReadPointer(Item + Offsets::ObjectArray::ItemObject).value_or(0) != Object)
        return {};
    return {Object, Index, Memory::Read<uint32_t>(Item + Offsets::ObjectArray::ItemSerialNumber).value_or(0)};
}

bool IsLive(const Ref& Held)
{
    const uintptr_t Item = Held.Object ? ItemAt(Held.Index) : 0;
    if (!Item)
        return false;
    const uintptr_t InSlot = Memory::ReadPointer(Item + Offsets::ObjectArray::ItemObject).value_or(0);
    if (InSlot != Held.Object)
        return false; // Kopf des Objekts dann nicht mehr lesen, der Speicher kann schon frei sein
    const auto Serial = Memory::Read<uint32_t>(Item + Offsets::ObjectArray::ItemSerialNumber);
    const auto Internal = Memory::Read<uint32_t>(Item + Offsets::ObjectArray::ItemInternalFlags);
    const auto Flags = Memory::Read<uint32_t>(Held.Object + Offsets::UObject::Flags);
    return Serial && Internal && Flags && Patches::HeldObjectLive(Held.Object, InSlot, Held.Serial, *Serial, *Internal, *Flags);
}

namespace
{
bool WalkIsA(uintptr_t Class, std::string_view ClassName)
{
    // Die Kette ist kurz, die Grenze schützt nur vor einem kaputten Zeiger.
    std::optional<uintptr_t> Current = Class;
    for (int Depth = 0; Current && Depth < 64; ++Depth, Current = Memory::ReadPointer(*Current + Offsets::UStruct::SuperStruct))
        if (Memory::NameOf(*Current) == ClassName)
            return true;
    return false;
}

struct NameHash
{
    using is_transparent = void;
    size_t operator()(std::string_view Text) const { return std::hash<std::string_view>{}(Text); }
};

struct Verdict
{
    int32_t ClassName;
    bool Result;
};
}

bool IsA(uintptr_t Object, std::string_view ClassName)
{
    const auto Class = Memory::ReadPointer(Object + Offsets::UObject::Class);
    if (!Class)
        return false;
    const auto OwnName = Memory::Read<int32_t>(*Class + Offsets::UObject::Name);
    if (!OwnName)
        return false;
    // Suchen über alle Objekte fragen je Objekt die Klassenkette ab, mit Namen als Text sind das Millionen
    // Lesezugriffe pro Suche. Das Ergebnis je Klasse merken; der eigene Namensindex der Klasse erkennt eine
    // wiederverwendete Adresse. Je Thread, weil Hooks auch außerhalb des Game Threads fragen können.
    thread_local std::unordered_map<std::string, std::unordered_map<uintptr_t, Verdict>, NameHash, std::equal_to<>> Cache;
    auto Query = Cache.find(ClassName);
    if (Query == Cache.end())
        Query = Cache.emplace(std::string(ClassName), std::unordered_map<uintptr_t, Verdict>{}).first;
    auto& Known = Query->second;
    if (const auto Found = Known.find(*Class); Found != Known.end() && Found->second.ClassName == *OwnName)
        return Found->second.Result;
    const bool Result = WalkIsA(*Class, ClassName);
    Known[*Class] = {*OwnName, Result};
    return Result;
}

uintptr_t FindInstance(std::string_view ClassName, int32_t* Index)
{
    const int32_t Total = Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Object = At(i);
        if (!Object)
            continue;
        const auto Flags = Memory::Read<uint32_t>(Object + Offsets::UObject::Flags);
        if (!Flags || (*Flags & Offsets::UObject::ClassDefaultObjectFlag) || !IsA(Object, ClassName))
            continue;
        if (Index)
            *Index = i;
        return Object;
    }
    return 0;
}

uintptr_t FindObject(std::string_view Name, std::string_view OuterName)
{
    const int32_t Total = Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Object = At(i);
        if (!Object || Memory::NameOf(Object) != Name)
            continue;
        if (OuterName.empty())
            return Object;
        if (const auto Outer = Memory::ReadPointer(Object + Offsets::UObject::Outer); Outer && Memory::NameOf(*Outer) == OuterName)
            return Object;
    }
    return 0;
}

void ForEachLevelActor(uintptr_t Level, const std::function<void(uintptr_t)>& Visit)
{
    const uintptr_t Data = Level ? Memory::ReadPointer(Level + Offsets::ULevel::Actors).value_or(0) : 0;
    const int32_t Total = Data ? Memory::Read<int32_t>(Level + Offsets::ULevel::Actors + 8).value_or(-1) : -1;
    if (Total < 0 || Total > Offsets::ULevel::MaxActors)
        return;
    for (int32_t Index = 0; Index < Total; ++Index)
        if (const uintptr_t Actor = Memory::ReadPointer(Data + Index * sizeof(uintptr_t)).value_or(0))
            Visit(Actor);
}

uintptr_t FindNamed(std::string_view Name)
{
    const int32_t Total = Count();
    for (int32_t i = 0; i < Total; ++i)
        if (const uintptr_t Object = At(i); Object && Memory::NameOf(Object) == Name)
            return Object;
    return 0;
}

void ProcessEvent(uintptr_t Object, uintptr_t Function, void* Params)
{
    using ProcessEventFn = void(__fastcall*)(uintptr_t, uintptr_t, void*);
    const auto VTable = Memory::ReadPointer(Object);
    if (!VTable)
        return;
    const auto Target = Memory::ReadPointer(*VTable + 8 * Offsets::ProcessEventIndex);
    if (Target)
        reinterpret_cast<ProcessEventFn>(*Target)(Object, Function, Params);
}
}
