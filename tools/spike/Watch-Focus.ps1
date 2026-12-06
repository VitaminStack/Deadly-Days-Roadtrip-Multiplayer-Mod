# Misst, ob Tests und Testskripte dem Nutzer Vordergrundfenster oder Maus nehmen (test-ohne-eingabe, uitests-fokus). Liest nur
# Fensterereignisse und die Mauslage, erzeugt selbst keine Eingabe und fasst kein Fenster an.
#   Watch-Focus.ps1 [-Seconds 600] [-IntervalMs 20] [-Forbid UITests,CoreTests,...] [-Out <datei>]
# Endet nach -Seconds oder sobald die Datei <Out>.stop existiert. Der Nutzer arbeitet waehrenddessen am selben PC, Vordergrund und
# Maus aendern sich also ohnehin. Erfasst wird:
#   - Jeder Wechsel des Vordergrundfensters per SetWinEventHook(EVENT_SYSTEM_FOREGROUND), auch einer von wenigen Millisekunden,
#     mit Prozess und Fensterklasse. Gezaehlt werden davon die auf ein Fenster des Spiels (ein Klick des Nutzers ins Spielfenster
#     zaehlt allerdings auch), die auf einen Prozess aus -Forbid (Testprogramme, nie erlaubt) und die auf einen Prozess, der erst
#     nach dem Start des Waechters entstand ("neu", etwa ein Kindprozess eines Tests) oder schon beendet ist ("?").
#   - Neue Fenster oberster Ebene neuer Prozesse (EVENT_OBJECT_CREATE): zeigt, dass ein Test ein Fenster hatte, auch wenn es nie
#     nach vorn kam.
#   - Spruenge der Maus von mindestens -JumpPixels zwischen zwei Proben (alle -IntervalMs) und davon die, die in einem Spielfenster
#     landen. Eine schnelle Handbewegung schafft das selten, ein SetCursorPos der Skripte immer.
# Exitcode 0: kein Wechsel auf ein Spielfenster, auf einen Prozess aus -Forbid oder auf einen neuen oder unbekannten Prozess und
# kein Sprung in ein Spielfenster, sonst 1.
param(
    [int]$Seconds = 600,
    [int]$IntervalMs = 20,
    [int]$JumpPixels = 150,
    [string[]]$Forbid = @('UITests', 'CoreTests', 'GameTests', 'NetTests'),
    [string]$Out
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
if (-not $Out) {
    New-Item -ItemType Directory -Force -Path $script:SessionDir | Out-Null
    $Out = Join-Path $script:SessionDir ("focus-{0:yyyyMMdd-HHmmss}.log" -f (Get-Date))
}
Add-Type @"
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Linq; using System.Runtime.InteropServices; using System.Text;
public static class FocusWatch {
    [StructLayout(LayoutKind.Sequential)] struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] struct MSG { public IntPtr Window; public uint Message; public IntPtr WParam, LParam; public uint Time; public POINT Point; }
    delegate void WinEventProc(IntPtr Hook, uint Event, IntPtr Window, int Object, int Child, uint Thread, uint Time);
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint Min, uint Max, IntPtr Module, WinEventProc Proc, uint Process, uint Thread, uint Flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr Hook);
    [DllImport("user32.dll")] static extern uint MsgWaitForMultipleObjects(uint Count, IntPtr[] Handles, bool All, uint Milliseconds, uint Mask);
    [DllImport("user32.dll")] static extern bool PeekMessageW(out MSG Message, IntPtr Window, uint Min, uint Max, uint Remove);
    [DllImport("user32.dll")] static extern bool TranslateMessage(ref MSG Message);
    [DllImport("user32.dll")] static extern IntPtr DispatchMessageW(ref MSG Message);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool GetCursorPos(out POINT Point);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr Window, out uint Process);
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(POINT Point);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr Window, uint Flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr Window, StringBuilder Name, int Size);
    [StructLayout(LayoutKind.Sequential)] struct LASTINPUTINFO { public uint Size, Time; }
    [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUTINFO Info);
    const uint EventForeground = 0x0003, EventCreate = 0x8000, OutOfContext = 0x0000, SkipOwnProcess = 0x0002;
    // Millisekunden seit der letzten Eingabe des Nutzers: zeigt, ob er beim Ereignis gerade gearbeitet hat.
    static long Idle() { var Info = new LASTINPUTINFO(); Info.Size = 8; return GetLastInputInfo(ref Info) ? (long)unchecked((uint)Environment.TickCount - Info.Time) : -1L; }
    static string NameOf(uint Process) { try { return Process == 0 ? "" : System.Diagnostics.Process.GetProcessById((int)Process).ProcessName; } catch { return "?"; } }
    static uint OwnerOf(IntPtr Window) { uint Process; GetWindowThreadProcessId(Window, out Process); return Process; }
    static string ClassOf(IntPtr Window) { var Name = new StringBuilder(128); return GetClassNameW(Window, Name, 128) > 0 ? Name.ToString() : "?"; }
    // Der Delegat bleibt in einem Feld, sonst raeumt der GC ihn waehrend des Hooks weg.
    static WinEventProc Callback;
    static Dictionary<uint, string> Names; static HashSet<uint> Before; static HashSet<string> Forbidden;
    static StreamWriter Log; static Stopwatch Clock; static string Game;
    static int Changes, GameChanges, ForbiddenChanges, NewChanges, Created;
    // Den Namen sofort beim Ereignis lesen und merken: kurzlebige Testprozesse sind spaeter schon beendet.
    static string Name(uint Id) { string Value; if (!Names.TryGetValue(Id, out Value) || Value == "?") { Value = NameOf(Id); Names[Id] = Value; } return Value; }
    static void OnEvent(IntPtr Hook, uint Event, IntPtr Window, int Object, int Child, uint Thread, uint Time) {
        if (Window == IntPtr.Zero || Object != 0 || Child != 0) return;
        uint Owner = OwnerOf(Window);
        bool New = Owner != 0 && !Before.Contains(Owner);
        if (Event == EventCreate) {
            // Nur Fenster oberster Ebene neuer Prozesse, sonst flutet jede Schaltflaeche das Protokoll.
            if (!New || GetAncestor(Window, 2) != Window) return; // GA_ROOT
            ++Created;
            Log.WriteLine("{0:F3} fenster_neu {1} pid={2} klasse={3}", Clock.Elapsed.TotalSeconds, Name(Owner), Owner, ClassOf(Window)); Log.Flush();
            return;
        }
        string Process = Name(Owner);
        bool IsGame = string.Equals(Process, Game, StringComparison.OrdinalIgnoreCase);
        bool IsForbidden = Forbidden.Contains(Process);
        bool Suspect = New || Process == "?";
        ++Changes; if (IsGame) ++GameChanges; if (IsForbidden) ++ForbiddenChanges; if (Suspect && !IsForbidden) ++NewChanges;
        Log.WriteLine("{0:F3} vordergrund {1} pid={2} klasse={3} nutzer_vor_ms={4}{5}{6}{7}", Clock.Elapsed.TotalSeconds, Process, Owner, ClassOf(Window), Idle(),
            IsGame ? " SPIEL" : "", IsForbidden ? " VERBOTEN" : "", Suspect ? " NEU" : ""); Log.Flush();
    }
    // Liefert: Proben, Vordergrundwechsel, davon Spiel, davon verboten, davon neu oder unbekannt, neue Fenster, Mausspruenge, davon ins Spiel.
    public static int[] Run(int Seconds, int IntervalMs, int JumpPixels, string GameName, string[] Forbid, string OutFile) {
        Names = new Dictionary<uint, string>(); Game = GameName;
        Forbidden = new HashSet<string>(Forbid, StringComparer.OrdinalIgnoreCase);
        Before = new HashSet<uint>(System.Diagnostics.Process.GetProcesses().Select(P => (uint)P.Id));
        Callback = OnEvent;
        int Samples = 0, Jumps = 0, GameJumps = 0;
        POINT Last; GetCursorPos(out Last);
        Clock = Stopwatch.StartNew();
        using (Log = new StreamWriter(OutFile, false)) {
            Log.WriteLine("0.000 start vordergrund={0} maus=({1},{2}) verboten={3}", Name(OwnerOf(GetForegroundWindow())), Last.X, Last.Y, string.Join(",", Forbid)); Log.Flush();
            IntPtr Foreground = SetWinEventHook(EventForeground, EventForeground, IntPtr.Zero, Callback, 0, 0, OutOfContext | SkipOwnProcess);
            IntPtr Create = SetWinEventHook(EventCreate, EventCreate, IntPtr.Zero, Callback, 0, 0, OutOfContext | SkipOwnProcess);
            if (Foreground == IntPtr.Zero || Create == IntPtr.Zero) throw new InvalidOperationException("SetWinEventHook fehlgeschlagen");
            try {
                long NextSample = IntervalMs;
                while (Clock.Elapsed.TotalSeconds < Seconds && !File.Exists(OutFile + ".stop")) {
                    long Wait = Math.Max(0, NextSample - Clock.ElapsedMilliseconds);
                    MsgWaitForMultipleObjects(0, null, false, (uint)Wait, 0x04FF); // QS_ALLINPUT: Hook-Ereignisse sofort ausliefern
                    MSG Message;
                    while (PeekMessageW(out Message, IntPtr.Zero, 0, 0, 1)) { TranslateMessage(ref Message); DispatchMessageW(ref Message); }
                    if (Clock.ElapsedMilliseconds < NextSample) continue;
                    NextSample = Clock.ElapsedMilliseconds + IntervalMs;
                    ++Samples;
                    POINT Point; GetCursorPos(out Point);
                    int Dx = Point.X - Last.X, Dy = Point.Y - Last.Y;
                    if (Math.Sqrt((double)Dx * Dx + (double)Dy * Dy) >= JumpPixels) {
                        IntPtr Under = GetAncestor(WindowFromPoint(Point), 2);
                        string Process = Name(OwnerOf(Under));
                        bool IsGame = string.Equals(Process, Game, StringComparison.OrdinalIgnoreCase);
                        ++Jumps; if (IsGame) ++GameJumps;
                        Log.WriteLine("{0:F3} maussprung ({1},{2}) -> ({3},{4}) ueber {5} nutzer_vor_ms={7}{6}", Clock.Elapsed.TotalSeconds, Last.X, Last.Y, Point.X, Point.Y, Process, IsGame ? " SPIEL" : "", Idle()); Log.Flush();
                    }
                    Last = Point;
                }
            } finally { UnhookWinEvent(Foreground); UnhookWinEvent(Create); }
            Log.WriteLine("{0:F3} ende proben={1} vordergrundwechsel={2} davon_spiel={3} davon_verboten={4} davon_neu={5} fenster_neu={6} maussprunge={7} davon_spiel={8}",
                Clock.Elapsed.TotalSeconds, Samples, Changes, GameChanges, ForbiddenChanges, NewChanges, Created, Jumps, GameJumps);
        }
        return new[] { Samples, Changes, GameChanges, ForbiddenChanges, NewChanges, Created, Jumps, GameJumps };
    }
}
"@
Remove-Item "$Out.stop" -Force -ErrorAction SilentlyContinue
$Result = [FocusWatch]::Run($Seconds, $IntervalMs, $JumpPixels, $script:GameProcess, $Forbid, [IO.Path]::GetFullPath($Out))
Remove-Item "$Out.stop" -Force -ErrorAction SilentlyContinue
"Vordergrundwechsel $($Result[1]), davon Spiel $($Result[2]), verboten $($Result[3]), neu oder unbekannt $($Result[4]) | neue Fenster $($Result[5]) | " +
    "Maussprunge ab $JumpPixels px: $($Result[6]), davon in ein Spielfenster $($Result[7]) (Proben $($Result[0]) alle $IntervalMs ms) | $Out"
if ($Result[2] -or $Result[3] -or $Result[4] -or $Result[7]) { exit 1 }
