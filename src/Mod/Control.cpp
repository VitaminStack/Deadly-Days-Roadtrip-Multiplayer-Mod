#include "Mod/Control.h"

#include <windows.h>
#include <sddl.h>

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

#include "Core/Dispatcher.h"
#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Mod/Lobby.h"
#include "Net/ControlProtocol.h"

#pragma comment(lib, "advapi32.lib")

namespace Mod::Control
{
namespace
{
// Läuft der Game Thread nicht (Ladebildschirm, Pause), antwortet der Kanal mit Fehler statt zu hängen.
constexpr auto kReplyTimeout = std::chrono::seconds(10);

// Liest bis zum Zeilenende. Falsch, wenn der Client trennt, ohne etwas zu senden.
bool ReadLine(HANDLE Pipe, std::string& Line, bool& TooLong)
{
    Line.clear();
    TooLong = false;
    char Buffer[128];
    for (;;)
    {
        DWORD Read = 0;
        if (!ReadFile(Pipe, Buffer, sizeof(Buffer), &Read, nullptr) || Read == 0)
            return !Line.empty();
        for (DWORD Index = 0; Index < Read; ++Index)
        {
            if (Buffer[Index] == '\n')
                return true;
            if (Line.size() > Net::Control::kMaxLine + 2)
                TooLong = true;
            else
                Line.push_back(Buffer[Index]);
        }
    }
}

std::string Handle(const std::string& Line, bool TooLong)
{
    if (TooLong)
        return Net::Control::ErrorReply("Anfrage zu lang");
    std::string Error;
    const auto Command = Net::Control::ParseCommand(Line, &Error);
    if (!Command)
        return Net::Control::ErrorReply(Error);
    // Spielobjekte nur auf dem Game Thread. Die Zusage liegt im shared_ptr, damit eine zu spät fertige Aufgabe nicht ins Leere schreibt.
    auto Reply = std::make_shared<std::promise<std::string>>();
    auto Future = Reply->get_future();
    Core::GameThread().Post([Reply, Command = *Command] {
        try
        {
            Reply->set_value(Lobby::Execute(Command));
        }
        catch (...)
        {
            Reply->set_value(Net::Control::ErrorReply("Befehl fehlgeschlagen"));
        }
    });
    if (Future.wait_for(kReplyTimeout) != std::future_status::ready)
        return Net::Control::ErrorReply("Zeitüberschreitung, Game Thread antwortet nicht");
    return Future.get();
}

void Serve(std::wstring Name)
{
    // Nur der eigene Benutzer (Owner Rights), kein Zugriff von anderen Konten.
    SECURITY_ATTRIBUTES Security{sizeof(Security), nullptr, FALSE};
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;OW)", SDDL_REVISION_1, &Security.lpSecurityDescriptor, nullptr);
    for (;;)
    {
        const HANDLE Pipe = CreateNamedPipeW(Name.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1,
                                             8192, 8192, 0, &Security);
        if (Pipe == INVALID_HANDLE_VALUE)
        {
            Core::Log::Error("Testkanal: Pipe nicht angelegt (Fehler {}), Kanal aus", GetLastError());
            return;
        }
        if (ConnectNamedPipe(Pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED)
        {
            std::string Line;
            bool TooLong = false;
            if (ReadLine(Pipe, Line, TooLong))
            {
                const std::string Reply = Handle(Line, TooLong) + "\n";
                DWORD Written = 0;
                WriteFile(Pipe, Reply.data(), static_cast<DWORD>(Reply.size()), &Written, nullptr);
                FlushFileBuffers(Pipe);
            }
        }
        DisconnectNamedPipe(Pipe);
        CloseHandle(Pipe);
    }
}
}

namespace
{
// -ddcoop_nofocus (test-ohne-eingabe): Das Spiel holt sich beim Start und nach dem Laden selbst den Vordergrund. In Testsitzungen
// arbeitet der Nutzer am selben PC weiter, darum aktiviert das Spiel sein Fenster dann nie von sich aus. Solange ein Fenster dieses
// Prozesses schon im Vordergrund ist (der Nutzer hat hineingeklickt), bleibt alles unveraendert; Klicken und Alt-Tab gehen weiter.
BOOL(WINAPI* OriginalSetForegroundWindow)(HWND) = nullptr;
BOOL(WINAPI* OriginalBringWindowToTop)(HWND) = nullptr;
BOOL(WINAPI* OriginalShowWindow)(HWND, int) = nullptr;
BOOL(WINAPI* OriginalSetWindowPos)(HWND, HWND, int, int, int, int, UINT) = nullptr;
HWND(WINAPI* OriginalSetActiveWindow)(HWND) = nullptr;

bool OwnForeground()
{
    DWORD Process = 0;
    if (const HWND Foreground = GetForegroundWindow())
        GetWindowThreadProcessId(Foreground, &Process);
    return Process == GetCurrentProcessId();
}

BOOL WINAPI QuietSetForegroundWindow(HWND Window)
{
    return OwnForeground() ? OriginalSetForegroundWindow(Window) : TRUE;
}

BOOL WINAPI QuietBringWindowToTop(HWND Window)
{
    return OwnForeground() ? OriginalBringWindowToTop(Window) : TRUE;
}

HWND WINAPI QuietSetActiveWindow(HWND Window)
{
    return OwnForeground() ? OriginalSetActiveWindow(Window) : GetActiveWindow();
}

BOOL WINAPI QuietShowWindow(HWND Window, int Command)
{
    if (!OwnForeground())
    {
        if (Command == SW_SHOW)
            Command = SW_SHOWNA;
        else if (Command == SW_SHOWNORMAL || Command == SW_SHOWDEFAULT || Command == SW_RESTORE)
            Command = SW_SHOWNOACTIVATE;
    }
    return OriginalShowWindow(Window, Command);
}

BOOL WINAPI QuietSetWindowPos(HWND Window, HWND After, int X, int Y, int Width, int Height, UINT Flags)
{
    if (!OwnForeground())
    {
        Flags |= SWP_NOACTIVATE;
        // Nach vorn sortieren waere ohne Aktivierung ein Fenster ueber der Arbeit des Nutzers.
        if (After == HWND_TOP)
            Flags |= SWP_NOZORDER;
    }
    return OriginalSetWindowPos(Window, After, X, Y, Width, Height, Flags);
}

// Die Hooks oben fangen nur Aufrufe ueber user32 ab; im Test am 29.11.2026 kam das Fenster trotzdem nach vorn. Der CBT-Hook
// sieht jede Aktivierung eines Fensters dieses Threads, egal ueber welchen Weg, und lehnt sie ab. Durchgelassen wird nur, was
// vom Nutzer kommt: ein Mausklick ins Fenster, oder der Nutzer bedient gerade die Windows-Shell (Taskleiste, Alt-Tab: das
// Vordergrundfenster gehoert dann explorer.exe) und hat in den letzten Sekundenbruchteilen etwas eingegeben. Tippt der Nutzer
// in einem anderen Programm, bleibt die Aktivierung also gesperrt.
HWND(WINAPI* OriginalCreateWindowExW)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) = nullptr;
constexpr DWORD kUserInputWindowMs = 700;

bool ShellForeground()
{
    DWORD Process = 0;
    const HWND Foreground = GetForegroundWindow();
    if (!Foreground || !GetWindowThreadProcessId(Foreground, &Process) || !Process)
        return false;
    wchar_t Path[MAX_PATH]{};
    DWORD Size = MAX_PATH;
    const HANDLE Handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, Process);
    const bool Read = Handle && QueryFullProcessImageNameW(Handle, 0, Path, &Size);
    if (Handle)
        CloseHandle(Handle);
    const std::wstring_view Name(Path, Read ? Size : 0);
    constexpr std::wstring_view Shell = L"\\explorer.exe";
    return Name.size() >= Shell.size() && _wcsicmp(Name.substr(Name.size() - Shell.size()).data(), Shell.data()) == 0;
}

LRESULT CALLBACK QuietCbt(int Code, WPARAM WParam, LPARAM LParam)
{
    if (Code == HCBT_ACTIVATE && !OwnForeground())
    {
        const auto* Info = reinterpret_cast<const CBTACTIVATESTRUCT*>(LParam);
        LASTINPUTINFO Last{sizeof(Last), 0};
        const DWORD IdleMs = GetLastInputInfo(&Last) ? GetTickCount() - Last.dwTime : MAXDWORD;
        const bool Mouse = Info && Info->fMouse;
        const bool Shell = !Mouse && IdleMs < kUserInputWindowMs && ShellForeground();
        // Jede Entscheidung ins Log, damit eine Messung zeigt, welcher Fall auftrat. Begrenzt, falls das Spiel es oft versucht.
        static std::atomic<int> Logged = 0;
        if (Logged.fetch_add(1) < 200)
            Core::Log::Info("Testsitzung: Fensteraktivierung {} (Nutzer zuletzt vor {} ms aktiv)",
                            Mouse ? "durch Mausklick zugelassen" : Shell ? "ueber die Windows-Shell zugelassen" : "abgelehnt", IdleMs);
        if (!Mouse && !Shell)
            return 1;
    }
    return CallNextHookEx(nullptr, Code, WParam, LParam);
}

// Je Thread, der ein Fenster anlegt, einmal: vor dem ersten Fenster, damit keine Aktivierung durchrutscht.
HWND WINAPI QuietCreateWindowExW(DWORD ExStyle, LPCWSTR Class, LPCWSTR Title, DWORD Style, int X, int Y, int Width, int Height, HWND Parent, HMENU Menu,
                                 HINSTANCE Instance, LPVOID Param)
{
    thread_local bool Hooked = false;
    if (!Hooked)
    {
        Hooked = true;
        if (!SetWindowsHookExW(WH_CBT, &QuietCbt, nullptr, GetCurrentThreadId()))
            Core::Log::Error("Testsitzung: CBT-Hook fuer Thread {} nicht gesetzt (Fehler {})", GetCurrentThreadId(), GetLastError());
    }
    return OriginalCreateWindowExW(ExStyle, Class, Title, Style, X, Y, Width, Height, Parent, Menu, Instance, Param);
}

void InstallQuietWindows()
{
    const bool Ok = Core::Hooks::Install(&CreateWindowExW, &QuietCreateWindowExW, &OriginalCreateWindowExW) &&
                    Core::Hooks::Install(&SetForegroundWindow, &QuietSetForegroundWindow, &OriginalSetForegroundWindow) &&
                    Core::Hooks::Install(&BringWindowToTop, &QuietBringWindowToTop, &OriginalBringWindowToTop) &&
                    Core::Hooks::Install(&SetActiveWindow, &QuietSetActiveWindow, &OriginalSetActiveWindow) &&
                    Core::Hooks::Install(&ShowWindow, &QuietShowWindow, &OriginalShowWindow) &&
                    Core::Hooks::Install(&SetWindowPos, &QuietSetWindowPos, &OriginalSetWindowPos);
    if (Ok)
        Core::Log::Warn("Testsitzung: Spiel aktiviert sein Fenster nicht von selbst (-ddcoop_nofocus), nur fuer Tests");
    else
        Core::Log::Error("Testsitzung: Fenster-Hooks fuer -ddcoop_nofocus nicht gesetzt");
}
}

void Install()
{
    const std::wstring CommandLine = GetCommandLineW();
    if (CommandLine.find(L"-ddcoop_nofocus") != std::wstring::npos)
        InstallQuietWindows();
    if (CommandLine.find(L"-ddcoop_control") == std::wstring::npos)
        return;
    const std::wstring Name = L"\\\\.\\pipe\\ddcoop-ctl-" + std::to_wstring(GetCurrentProcessId());
    Core::Log::Warn("Testkanal: Pipe ddcoop-ctl-{} aktiv (-ddcoop_control), nur für Tests", GetCurrentProcessId());
    std::thread(Serve, Name).detach();
}
}
