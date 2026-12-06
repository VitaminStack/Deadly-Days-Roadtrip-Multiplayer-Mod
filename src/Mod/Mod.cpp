// Die eigentliche Mod-DLL. Bindet alle Module zusammen und startet sie in der richtigen Reihenfolge.
#include <windows.h>

#include <atomic>
#include <exception>
#include <filesystem>
#include <format>
#include <string>

#include "Core/Config.h"
#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Core/Protection.h"
#include "Core/ReleaseFeed.h"
#include "Core/Version.h"
#include "Game/DevPolicy.h"
#include "Game/FlightRecorder.h"
#include "Game/Game.h"
#include "Mod/Control.h"
#include "Mod/Lobby.h"
#include "Game/Patches.h"
#include "Game/SaveRedirect.h"
#include "Net/Net.h"
#include "Net/Protocol.h"
#include "Sync/Sync.h"
#include "UI/UI.h"

namespace
{
// Started: Game::Start läuft oder lief. Finished: ModStart ist zurück, mit oder ohne Start.
std::atomic<bool> Started = false;
std::atomic<bool> Finished = false;

std::filesystem::path OwnDirectory()
{
    HMODULE Self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&OwnDirectory), &Self);
    std::wstring Path(MAX_PATH, L'\0');
    const DWORD Length = GetModuleFileNameW(Self, Path.data(), static_cast<DWORD>(Path.size()));
    Path.resize(Length < Path.size() ? Length : 0);
    return std::filesystem::path(Path).parent_path();
}

void Start()
{
    const auto ModDirectory = OwnDirectory();
    const auto Config = Core::Config::Load(ModDirectory / "ddcoop.ini");

    // Host und Client laufen im Test aus demselben Ordner, deshalb je Prozess eine Datei.
    Core::Log::Open(ModDirectory / "logs" / std::format("ddcoop-{}.log", GetCurrentProcessId()));
    if (const auto Level = Core::Log::ParseLevel(Config.GetString("log_level", "info")))
        Core::Log::SetLevel(*Level);

    if (!Config.GetBool("enabled", true))
    {
        Core::Log::Info("In ddcoop.ini abgeschaltet, Mod bleibt aus");
        return;
    }
    const auto Build = Core::DetectSupportedBuild();
    if (!Build)
        return;
    if (!Core::Hooks::Initialize())
        return;
    // Zuerst, damit das Spiel nie mit Mod in den normalen Spielstand schreibt. Ohne Umleitung bleibt die Mod aus.
    if (!Game::SaveRedirect::Install(Config.GetBool("copy_normal_saves", true)))
        return;
    // Ohne alle Sperren gegen Berichte an den Hersteller bleibt die Mod aus, Game, Net, Sync und UI starten nicht.
    if (!Core::Protection::Install())
        return;

    // Die Lobby hängt einen Game-Thread-Tick an, das geht nur vor Game::Start.
    Mod::Lobby::Install();
    Mod::Control::Install();
    Sync::BindDevSource([] { return UI::Overlay().TakeDevRequests(); });
    static_assert(UI::DevStatCount == Game::DevPolicy::StatCount, "UI::DevStatNames folgt Game::DevPolicy::Stat");
    Sync::BindDevStatSource([]
    {
        std::vector<Sync::DevStatRequest> Out;
        for (const auto& Request : UI::Overlay().TakeStatRequests())
            Out.push_back({Request.Stat, Request.Value});
        return Out;
    });
    Sync::BindDevStatusSink([](Sync::DevStatus Status)
    {
        UI::Overlay().PublishDev({Status.Godmode, Status.AirdropPickupOff, Status.Threat, std::move(Status.Last), std::move(Status.StatValues)});
    });
    Sync::BindMarkSource([] { return UI::TakeMarks(); });
    Sync::BindNoticeSink([](std::string Text) { UI::Overlay().PublishNotice(std::move(Text)); });
    Sync::Start(Config, [](std::string Text) { UI::Overlay().PublishDiagnostics(std::move(Text)); });
    Started = true;
    Game::FlightRecorder::Start(ModDirectory / "logs");
    Game::Start();
    Net::Start();
    UI::Start();
    // Nur anbieten: Prüfung auf eigenem Thread, ohne Antwort bleibt der Update-Status unbekannt.
    Core::ReleaseFeed::Start({Net::Protocol::ModVersion, Net::Protocol::Version, *Build}, ModDirectory / "releasefeed.txt",
                             [](std::string Text) { UI::Overlay().PublishUpdate(std::move(Text)); });
    Core::Log::Info("Mod gestartet, Mod-Version {}, Spiel-Build {}", Net::Protocol::ModVersion, *Build);
}
}

// Für den Spike: 0 noch offen, 1 die Mod hat alle Patches gesetzt, 2 keinen, 3 nur einen Teil. Bei 1 und 3 setzt der
// Spike seine eigenen Fassungen nicht mehr. Ist die Mod abgeschaltet, bleibt es bei 2.
extern "C" __declspec(dllexport) int DDCoopPatchState()
{
    if (!Started)
        return Finished ? 2 : 0;
    return static_cast<int>(Game::Patches::CurrentState());
}

// Für den Spike: Rückruf nach jedem ProcessEvent, solange die Mod ProcessEvent hält. Falsch, wenn kein Platz frei ist.
extern "C" __declspec(dllexport) bool DDCoopObserveProcessEvent(Game::Patches::EventObserver Observer)
{
    return Game::Patches::AddEventObserver(Observer);
}

// Ruft der Loader einmal auf seinem eigenen Thread auf. Nichts darf von hier ins Spiel durchschlagen.
extern "C" __declspec(dllexport) void ModStart()
{
    try
    {
        Start();
    }
    catch (const std::exception& Failure)
    {
        Core::Log::Error("Start fehlgeschlagen, Mod bleibt aus: {}", Failure.what());
    }
    catch (...)
    {
        Core::Log::Error("Start fehlgeschlagen, Mod bleibt aus");
    }
    Finished = true;
}
