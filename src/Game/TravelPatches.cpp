// Host: Die lokale Reise des Spiels wird servertravel, damit der Client mitkommt. Aus Spike Travel.cpp. Der Ladeablauf des Spiels
// (Pause, Ladebild, OnLoadingStarted, OnLoadingFinished) läuft dabei nativ, nur sein innerer Reiseschritt wird umgeleitet
// (coop-nacht-fehlt, docs/faelle/coop-nacht-fehlt.md).
#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>

#include "Core/Dispatcher.h"
#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Game/CodeCave.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t SetClientTravel = 0x3262A00;
constexpr uintptr_t SeamlessTravelToLevel = 0x597D860;
constexpr uintptr_t LevelTravel = 0x5983540; // ULoadingSubSystem, innerer Schritt: reist lokal (UWorld::SeamlessTravel)
constexpr uintptr_t LoadSettingsPackage = 0x10;
constexpr uintptr_t LoadSettingsDelay = 0x30; // FLoadLevelSettings::StartLoadingDelay
constexpr uintptr_t SoftPathPackage = 0x8; // FSoftObjectPath, Paket-FName nach dem ersten Feld
// trennen-weltleck: Der Weltleck-Bericht nach dem GC ruft hier den Logger der Engine mit „Old %s not cleaned up by GC! %s:“ und
// der Referenzkette in der nächsten Zeile
// (Objekt, Kurzdiagnose, Referenzkette), danach folgt der Absturz. Das Shipping-Spiel schreibt kein Log, also liest die Mod mit.
constexpr uintptr_t WorldLeakLogCall = 0x15E8AC6;
constexpr uintptr_t EngineLogf = 0x13FA5E0;
constexpr size_t WorldLeakTextLimit = 0x10000; // Zeichen je Zeichenkette

using SetClientTravelFn = void(__fastcall*)(uintptr_t, uintptr_t, const wchar_t*, uint32_t);
using SeamlessTravelFn = void(__fastcall*)(uintptr_t, uintptr_t);
SetClientTravelFn OriginalSetClientTravel = nullptr;
SeamlessTravelFn OriginalSeamlessTravel = nullptr;
SeamlessTravelFn OriginalLevelTravel = nullptr;

struct FString
{
    const wchar_t* Data;
    int32_t Num;
    int32_t Max;
};

void RunConsoleCommand(const std::wstring& Command)
{
    const uintptr_t Library = Objects::FindNamed("Default__KismetSystemLibrary");
    const uintptr_t Function = Objects::FindObject("ExecuteConsoleCommand", "KismetSystemLibrary");
    const uintptr_t World = CurrentWorld();
    if (!Library || !Function || !World)
    {
        Core::Log::Error("Reise: Konsolenbefehl nicht ausführbar");
        return;
    }
    struct
    {
        uintptr_t WorldContext;
        FString Command;
        uintptr_t SpecificPlayer;
    } Params{World, {Command.c_str(), static_cast<int32_t>(Command.size() + 1), static_cast<int32_t>(Command.size() + 1)}, 0};
    Objects::ProcessEvent(Library, Function, &Params);
}

// Nicht aus dem Hook heraus reisen, sondern im nächsten Takt, wie ein eingegebener Befehl.
void QueueServerTravel(const std::string& Target)
{
    Core::Log::Info("Reise umgeleitet: {}", Target);
    Core::GameThread().Post([Target] { RunConsoleCommand(L"servertravel " + std::wstring(Target.begin(), Target.end()) + L"?listen"); });
}

std::string Narrow(const wchar_t* Text)
{
    std::string Result;
    for (; Text && *Text; ++Text)
        Result += *Text < 0x80 ? static_cast<char>(*Text) : '?';
    return Result;
}

// Der Spielablauf reist per SetClientTravel, das nimmt den Client nicht mit.
void __fastcall SetClientTravelHook(uintptr_t Engine, uintptr_t World, const wchar_t* Url, uint32_t Type)
{
    const std::string Target = Narrow(Url);
    if (!ShouldRedirectTravel(CurrentRole(), Target))
    {
        OriginalSetClientTravel(Engine, World, Url, Type);
        return;
    }
    QueueServerTravel(Target);
}

// Missionen laufen über SeamlessTravelToLevel. Settings: Paketname als FName bei +0x10. Der Client startet keine eigene Reise,
// sonst läuft das Original: Es setzt den Ladezustand, fordert seine Pause an, räumt die Zeitanfragen ab (auch die Pause aus
// FinishMission), meldet OnLoadingStarted und ruft dann LevelTravel. Nach der Ankunft meldet es OnLoadingFinished, das unter anderem
// den Übergang zur Nacht startet. Ohne diesen Ablauf wurde es im Coop nie Nacht.
void __fastcall SeamlessTravelHook(uintptr_t Subsystem, uintptr_t Settings)
{
    const std::string Package = Memory::NameFromIndex(Memory::Read<int32_t>(Settings + LoadSettingsPackage).value_or(-1));
    if (!ClientMayStartTravel(CurrentRole() == NetRole::Client, Package))
    {
        // Etwa ein Klick auf die eigene Routenkarte nach dem Rundenende. Der Host wählt den Tag (rundenende-client).
        Core::Log::Info("Reise: Client wollte selbst nach {} reisen, unterdrückt, der Host wählt", Package);
        return;
    }
    uint8_t Flags[4]{};
    Memory::ReadBytes(Settings, Flags, sizeof(Flags));
    Core::Log::Info("Reise: Ladeablauf nach {} (Ladebild {}, Eingabe gesperrt {}, Leistung {}, PCG in der Pause {}, Verzögerung {:.1f} s)", Package,
                    Flags[0], Flags[1], Flags[2], Flags[3], Memory::Read<float>(Settings + LoadSettingsDelay).value_or(-1));
    OriginalSeamlessTravel(Subsystem, Settings);
}

// Innerer Reiseschritt des Ladeablaufs, auch nach einer Blende über den Zeitgeber. Path ist ein FSoftObjectPath. Beim Host
// servertravel statt der lokalen Reise, damit der Client mitkommt; der Ladezustand bleibt gesetzt und endet nach der Ankunft nativ.
void __fastcall LevelTravelHook(uintptr_t Subsystem, uintptr_t Path)
{
    const std::string Package = Memory::NameFromIndex(Memory::Read<int32_t>(Path + SoftPathPackage).value_or(-1));
    if (!ShouldRedirectTravel(CurrentRole(), Package))
    {
        OriginalLevelTravel(Subsystem, Path);
        return;
    }
    QueueServerTravel(Package);
}

std::string ReadWide(uintptr_t Text)
{
    std::string Result;
    for (size_t Index = 0; Text && Index < WorldLeakTextLimit; ++Index)
    {
        const auto Char = Memory::Read<uint16_t>(Text + Index * 2);
        if (!Char || !*Char)
            break;
        Result += *Char < 0x80 ? static_cast<char>(*Char) : '?';
    }
    return Result;
}

// Aus der Höhle am Log-Aufruf, auf dem Game Thread kurz vor dem Absturz. Das Log schreibt jede Zeile sofort.
void NoteWorldLeak(uintptr_t Object, uintptr_t Detail, uintptr_t Chain)
{
    Core::Log::Error("Weltleck: Old {} not cleaned up by GC! {}", ReadWide(Object), ReadWide(Detail));
    const std::string Text = ReadWide(Chain);
    for (size_t Start = 0; Start < Text.size();)
    {
        const size_t End = std::min(Text.find('\n', Start), Text.size());
        std::string_view Line(Text.data() + Start, End - Start);
        if (!Line.empty() && Line.back() == '\r')
            Line.remove_suffix(1);
        if (!Line.empty())
            Core::Log::Error("Weltleck:   {}", Line);
        Start = End + 1;
    }
}

bool CheckWorldLeakLog()
{
    return ExpectBranch(At(WorldLeakLogCall), CallRel32, EngineLogf, "Log-Aufruf im Weltleck-Bericht");
}

bool ApplyWorldLeakLog(Code::Writer& Code)
{
    const uintptr_t Site = At(WorldLeakLogCall);
    const uint8_t* Cave = Code::EmitStackArgsObserver(Code, &NoteWorldLeak, At(EngineLogf));
    const auto Rel = Cave ? Code::Rel32(Site + 5, reinterpret_cast<uintptr_t>(Cave)) : std::nullopt;
    if (!Rel)
        return false;
    uint8_t Call[5] = {CallRel32};
    std::memcpy(Call + 1, &*Rel, 4);
    return Code::WriteCode(Site, Call, sizeof(Call));
}

bool CheckTravel()
{
    return Code::Expect(At(SetClientTravel), {0x48, 0x89, 0x5C, 0x24, 0x08}, "in SetClientTravel") &&
           Code::Expect(At(SeamlessTravelToLevel), {0x48, 0x89, 0x5C, 0x24, 0x18}, "in SeamlessTravelToLevel") &&
           Code::Expect(At(LevelTravel), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18}, "im Reiseschritt des Ladeablaufs") &&
           ExpectBranch(At(SeamlessTravelToLevel, 0x14A), CallRel32, LevelTravel, "Reiseschritt aus SeamlessTravelToLevel");
}

bool ApplyTravel(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(SetClientTravel)), reinterpret_cast<void*>(&SetClientTravelHook),
                                reinterpret_cast<void**>(&OriginalSetClientTravel)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(SeamlessTravelToLevel)), reinterpret_cast<void*>(&SeamlessTravelHook),
                                reinterpret_cast<void**>(&OriginalSeamlessTravel)) &&
           Core::Hooks::Install(reinterpret_cast<void*>(At(LevelTravel)), reinterpret_cast<void*>(&LevelTravelHook),
                                reinterpret_cast<void**>(&OriginalLevelTravel));
}

// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t TravelSites[] = {SetClientTravel, SeamlessTravelToLevel, LevelTravel};
constexpr uintptr_t WorldLeakLogSites[] = {WorldLeakLogCall, EngineLogf};
const Patch List[] = {
    {"Reise des Hosts als servertravel", &CheckTravel, &ApplyTravel, TravelSites},
    {"Weltleck-Bericht ins Mod-Log", &CheckWorldLeakLog, &ApplyWorldLeakLog, WorldLeakLogSites},
};
}

std::span<const Patch> TravelPatches()
{
    return List;
}
}
