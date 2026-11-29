# Misst, ob Testskripte dem Nutzer Vordergrundfenster oder Maus nehmen (test-ohne-eingabe). Liest nur: GetForegroundWindow und
# GetCursorPos alle -IntervalMs, erzeugt selbst keine Eingabe und fasst kein Fenster an.
#   Watch-Focus.ps1 [-Seconds 600] [-IntervalMs 20] [-Out <datei>]
# Endet nach -Seconds oder sobald die Datei <Out>.stop existiert. Der Nutzer arbeitet waehrenddessen am selben PC, Vordergrund und
# Maus aendern sich also ohnehin. Gezaehlt wird deshalb getrennt:
#   - Wechsel des Vordergrundfensters insgesamt und davon die auf ein Fenster des Spiels (Prozessname des Spiels). Nur die zweiten
#     koennen von den Testskripten stammen; ein Klick des Nutzers ins Spielfenster zaehlt allerdings auch.
#   - Spruenge der Maus von mindestens -JumpPixels zwischen zwei Proben und davon die, die in einem Spielfenster landen. Eine
#     schnelle Handbewegung schafft das selten, ein SetCursorPos der Skripte immer.
# Exitcode 0: kein Wechsel auf ein Spielfenster und kein Sprung in ein Spielfenster, sonst 1.
param(
    [int]$Seconds = 600,
    [int]$IntervalMs = 20,
    [int]$JumpPixels = 150,
    [string]$Out
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
if (-not $Out) {
    New-Item -ItemType Directory -Force -Path $script:SessionDir | Out-Null
    $Out = Join-Path $script:SessionDir ("focus-{0:yyyyMMdd-HHmmss}.log" -f (Get-Date))
}
Add-Type @"
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Runtime.InteropServices; using System.Threading;
public static class FocusWatch {
    [StructLayout(LayoutKind.Sequential)] struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool GetCursorPos(out POINT Point);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr Window, out uint Process);
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(POINT Point);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr Window, uint Flags);
    [StructLayout(LayoutKind.Sequential)] struct LASTINPUTINFO { public uint Size, Time; }
    [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUTINFO Info);
    // Millisekunden seit der letzten Eingabe des Nutzers: zeigt, ob er beim Ereignis gerade gearbeitet hat.
    static long Idle() { var Info = new LASTINPUTINFO(); Info.Size = 8; return GetLastInputInfo(ref Info) ? (long)unchecked((uint)Environment.TickCount - Info.Time) : -1L; }
    static string NameOf(uint Process) { try { return Process == 0 ? "" : System.Diagnostics.Process.GetProcessById((int)Process).ProcessName; } catch { return "?"; } }
    static uint OwnerOf(IntPtr Window) { uint Process; GetWindowThreadProcessId(Window, out Process); return Process; }
    // Liefert: Proben, Vordergrundwechsel, davon auf das Spiel, Maussprünge, davon in ein Spielfenster.
    public static int[] Run(int Seconds, int IntervalMs, int JumpPixels, string Game, string OutFile) {
        var Names = new Dictionary<uint, string>();
        Func<uint, string> Name = Id => { string Value; if (!Names.TryGetValue(Id, out Value)) { Value = NameOf(Id); Names[Id] = Value; } return Value; };
        int Samples = 0, Changes = 0, GameChanges = 0, Jumps = 0, GameJumps = 0;
        IntPtr LastWindow = GetForegroundWindow(); POINT Last; GetCursorPos(out Last);
        var Clock = Stopwatch.StartNew();
        using (var Log = new StreamWriter(OutFile, false)) {
            Log.WriteLine("0.000 start vordergrund={0} maus=({1},{2})", Name(OwnerOf(LastWindow)), Last.X, Last.Y); Log.Flush();
            while (Clock.Elapsed.TotalSeconds < Seconds && !File.Exists(OutFile + ".stop")) {
                Thread.Sleep(IntervalMs);
                ++Samples;
                IntPtr Window = GetForegroundWindow(); POINT Point; GetCursorPos(out Point);
                if (Window != LastWindow) {
                    uint Owner = OwnerOf(Window); string Process = Name(Owner);
                    bool IsGame = string.Equals(Process, Game, StringComparison.OrdinalIgnoreCase);
                    ++Changes; if (IsGame) ++GameChanges;
                    Log.WriteLine("{0:F3} vordergrund {1} pid={2} nutzer_vor_ms={4}{3}", Clock.Elapsed.TotalSeconds, Process, Owner, IsGame ? " SPIEL" : "", Idle()); Log.Flush();
                    LastWindow = Window;
                }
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
            Log.WriteLine("{0:F3} ende proben={1} vordergrundwechsel={2} davon_spiel={3} maussprunge={4} davon_spiel={5}", Clock.Elapsed.TotalSeconds, Samples, Changes, GameChanges, Jumps, GameJumps);
        }
        return new[] { Samples, Changes, GameChanges, Jumps, GameJumps };
    }
}
"@
Remove-Item "$Out.stop" -Force -ErrorAction SilentlyContinue
$Result = [FocusWatch]::Run($Seconds, $IntervalMs, $JumpPixels, $script:GameProcess, [IO.Path]::GetFullPath($Out))
Remove-Item "$Out.stop" -Force -ErrorAction SilentlyContinue
"Proben $($Result[0]) alle $IntervalMs ms | Vordergrundwechsel $($Result[1]), davon auf ein Spielfenster $($Result[2]) | Maussprunge ab $JumpPixels px: $($Result[3]), davon in ein Spielfenster $($Result[4]) | $Out"
if ($Result[2] -or $Result[4]) { exit 1 }
