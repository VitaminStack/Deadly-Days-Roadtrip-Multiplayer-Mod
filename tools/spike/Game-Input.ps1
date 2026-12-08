# Bild und Farbprobe aus den Fenstern der Testinstanzen (Client2 und Client3 mit Start-Session.ps1 -Clients), ohne Maus, Tastatur
# und Fensterfokus anzufassen. Andere Fenster werden weder gelesen noch angefasst.
#   Game-Input.ps1 Host shot [datei.png]     Bild des Fensterinhalts, ohne Bildschirmaufnahme des Desktops
#   Game-Input.ps1 Host pixel <x> <y>        Farbe eines Punkts im Fensterinhalt als RRGGBB
# Gesperrt, weil sie Maus, Tastatur und Vordergrundfenster des Nutzers uebernehmen (test-ohne-eingabe):
#   Game-Input.ps1 Host click <x> <y>        Klick in Fensterkoordinaten (800 x 450)
#   Game-Input.ps1 Host key <taste> [sek]    Taste druecken oder halten, etwa A, Esc, Enter oder einen VK-Code
#   Game-Input.ps1 Host drag <x> <y> <ziel-x> <ziel-y>  Inventargegenstand ablegen
#   Game-Input.ps1 Host hold <x> <y> [left|right] [sek]  Maustaste halten, im Lager links reparieren, rechts verkaufen
#   Game-Input.ps1 Host move <x> <y> <ziel-x> <ziel-y>  Maus ohne Taste hinfuehren und liegen lassen, etwa Hover ueber einem Item
# Stattdessen den Testkanal der Mod nehmen (Sitzung mit -Mod): Invoke-RunFlow in Common.ps1, also 'run start', 'run node <n>',
# 'run continue', 'run confirm' und fuer jeden anderen Spielknopf 'ui buttons' und 'ui press <x> <y>', siehe docs\TESTING.md.
# Nur mit -AllowRealInput laufen click, key, drag, hold und move wie frueher: Fenster nach vorn, echte Maus und Tastatur. Das darf ein
# Agent nur nach ausdruecklicher Zusage des Nutzers fuer genau diesen Schritt setzen, nie von sich aus und nie in einem anderen Skript.
param(
    [Parameter(Mandatory)][ValidateSet('Host', 'Client', 'Client2', 'Client3')][string]$Role,
    [Parameter(Mandatory)][ValidateSet('shot', 'click', 'key', 'pixel', 'drag', 'hold', 'move')][string]$Action,
    [string]$Arg1,
    [string]$Arg2,
    [string]$Arg3,
    [string]$Arg4,
    # Erlaubt click, key, drag, hold und move mit echter Maus, Tastatur und Fensterwechsel. Nur nach Rueckfrage beim Nutzer.
    [switch]$AllowRealInput
)
$ErrorActionPreference = 'Stop'
if ($Action -in 'click', 'key', 'drag', 'hold', 'move' -and -not $AllowRealInput) {
    throw ("Game-Input.ps1 ${Action}: echte Eingabe ist gesperrt, sie uebernimmt Maus, Tastatur und Vordergrundfenster des Nutzers. " +
        "Testkanal der Mod nehmen (Sitzung mit -Mod; 'run start', 'run node <n>', 'run continue', 'run confirm', 'ui press <x> <y>', " +
        "siehe docs\TESTING.md). Nur nach ausdruecklicher Zusage des Nutzers: -AllowRealInput.")
}
. (Join-Path $PSScriptRoot 'Common.ps1')
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Drawing; using System.Runtime.InteropServices; using System.Threading;
public static class SpikeInput {
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] struct POINT { public int X, Y; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr Window, out RECT Rect);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr Window, ref POINT Point);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr Window, int Command);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr Window);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr Window);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int X, int Y);
    [DllImport("user32.dll")] static extern void mouse_event(uint Flags, int X, int Y, uint Data, UIntPtr Extra);
    [DllImport("user32.dll")] static extern void keybd_event(byte Key, byte Scan, uint Flags, UIntPtr Extra);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint Code, uint Type);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr Window, IntPtr Dc, uint Flags);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr Window, out RECT Rect);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr Window, IntPtr After, int X, int Y, int Width, int Height, uint Flags);

    // Alle Koordinaten gelten fuer 800 x 450. Das Spiel oeffnet sich trotz -ResX/-ResY manchmal groesser, etwa
    // 1215 x 683 im Zwei-PC-Test; dann Klicks und Farbproben daneben. Darum vorher auf diese Groesse zuruecksetzen.
    public static void Fit(IntPtr Window) {
        RECT Client; GetClientRect(Window, out Client);
        if (Client.Right == 800 && Client.Bottom == 450) return;
        RECT Outer; GetWindowRect(Window, out Outer);
        int Width = 800 + (Outer.Right - Outer.Left) - Client.Right, Height = 450 + (Outer.Bottom - Outer.Top) - Client.Bottom;
        // SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE: Groesse setzen, ohne das Fenster nach vorn zu holen.
        SetWindowPos(Window, IntPtr.Zero, 0, 0, Width, Height, 0x2 | 0x4 | 0x10);
        Thread.Sleep(1000);
    }

    // Nur mit -AllowRealInput. Windows erlaubt den Fensterwechsel nur nach einer Tastatureingabe, Alt reicht dafuer.
    public static void Focus(IntPtr Window) {
        if (IsIconic(Window)) ShowWindow(Window, 9);
        Fit(Window);
        keybd_event(0x12, 0, 0, UIntPtr.Zero); keybd_event(0x12, 0, 2, UIntPtr.Zero);
        SetForegroundWindow(Window); Thread.Sleep(250);
    }
    public static void Click(IntPtr Window, int X, int Y) {
        Focus(Window);
        POINT Point; Point.X = X; Point.Y = Y; ClientToScreen(Window, ref Point);
        SetCursorPos(Point.X, Point.Y); Thread.Sleep(80);
        mouse_event(2, 0, 0, 0, UIntPtr.Zero); Thread.Sleep(60); mouse_event(4, 0, 0, 0, UIntPtr.Zero);
    }
    // Maustaste auf einer Stelle halten, etwa fuer Reparieren (links) und Verkaufen (rechts) im Lager.
    public static void Hold(IntPtr Window, int X, int Y, bool Right, int Milliseconds) {
        Focus(Window);
        POINT Point; Point.X = X; Point.Y = Y; ClientToScreen(Window, ref Point);
        SetCursorPos(Point.X, Point.Y); Thread.Sleep(300);
        mouse_event(Right ? 8u : 2u, 0, 0, 0, UIntPtr.Zero);
        try { Thread.Sleep(Milliseconds); }
        finally { mouse_event(Right ? 16u : 4u, 0, 0, 0, UIntPtr.Zero); }
    }
    public static void Drag(IntPtr Window, int X, int Y, int ToX, int ToY) {
        Focus(Window);
        POINT Start; Start.X = X; Start.Y = Y; ClientToScreen(Window, ref Start);
        POINT End; End.X = ToX; End.Y = ToY; ClientToScreen(Window, ref End);
        SetCursorPos(Start.X, Start.Y); Thread.Sleep(100);
        mouse_event(2, 0, 0, 0, UIntPtr.Zero);
        try {
            for (int Step = 1; Step <= 16; ++Step) {
                SetCursorPos(Start.X + (End.X - Start.X) * Step / 16, Start.Y + (End.Y - Start.Y) * Step / 16);
                Thread.Sleep(25);
            }
        }
        finally { mouse_event(4, 0, 0, 0, UIntPtr.Zero); }
    }
    // Maus ohne Taste in Schritten auf eine Stelle fuehren und dort lassen, etwa fuer den Hover ueber einem Item im Inventar.
    public static void Move(IntPtr Window, int X, int Y, int ToX, int ToY) {
        Focus(Window);
        POINT Start; Start.X = X; Start.Y = Y; ClientToScreen(Window, ref Start);
        POINT End; End.X = ToX; End.Y = ToY; ClientToScreen(Window, ref End);
        for (int Step = 0; Step <= 16; ++Step) {
            SetCursorPos(Start.X + (End.X - Start.X) * Step / 16, Start.Y + (End.Y - Start.Y) * Step / 16);
            Thread.Sleep(25);
        }
    }
    public static string Pixel(IntPtr Window, int X, int Y) {
        if (IsIconic(Window)) { ShowWindow(Window, 4); Thread.Sleep(300); }
        Fit(Window);
        RECT Rect; GetClientRect(Window, out Rect);
        using (var Image = new Bitmap(Rect.Right, Rect.Bottom))
        using (var Graphics = System.Drawing.Graphics.FromImage(Image)) {
            IntPtr Dc = Graphics.GetHdc(); PrintWindow(Window, Dc, 3); Graphics.ReleaseHdc(Dc);
            Color C = Image.GetPixel(X, Y);
            return C.R.ToString("X2") + C.G.ToString("X2") + C.B.ToString("X2");
        }
    }
    // Mit Scancode, sonst ignoriert die Engine die Taste.
    public static void Key(IntPtr Window, byte Key, int Milliseconds) {
        Focus(Window);
        byte Scan = (byte)MapVirtualKey(Key, 0);
        keybd_event(Key, Scan, 0, UIntPtr.Zero); Thread.Sleep(Milliseconds); keybd_event(Key, Scan, 2, UIntPtr.Zero);
    }
    // PrintWindow mit PW_CLIENTONLY | PW_RENDERFULLCONTENT liest nur dieses Fenster, auch wenn es verdeckt ist.
    public static void Shot(IntPtr Window, string Path) {
        if (IsIconic(Window)) { ShowWindow(Window, 4); Thread.Sleep(300); }
        Fit(Window);
        RECT Rect; GetClientRect(Window, out Rect);
        using (var Image = new Bitmap(Rect.Right, Rect.Bottom))
        using (var Graphics = System.Drawing.Graphics.FromImage(Image)) {
            IntPtr Dc = Graphics.GetHdc(); PrintWindow(Window, Dc, 3); Graphics.ReleaseHdc(Dc);
            Image.Save(Path, System.Drawing.Imaging.ImageFormat.Png);
        }
    }
}
"@

function ConvertTo-VirtualKey([string]$Name) {
    $Names = @{ Esc = 27; Escape = 27; Enter = 13; Space = 32; Tab = 9; Back = 8; Up = 38; Down = 40; Left = 37; Right = 39 }
    if ($Names.ContainsKey($Name)) { return [byte]$Names[$Name] }
    if ($Name -match '^\d+$') { return [byte][int]$Name }
    if ($Name -match '^[A-Za-z0-9]$') { return [byte][char]$Name.ToUpper() }
    throw "Unbekannte Taste: $Name"
}

$ProcessId = Get-RolePid $Role
if (-not (Test-GameProcess $ProcessId)) { throw "$Role ($ProcessId) laeuft nicht." }
$Slot = Get-RoleSlot $Role
Move-GameWindow $ProcessId $Slot.X $Slot.Y
$Window = (Get-Process -Id $ProcessId).MainWindowHandle
switch ($Action) {
    'shot' {
        $Path = if ($Arg1) { $Arg1 } else {
            $Dir = Join-Path $script:SessionDir 'shots'
            New-Item -ItemType Directory -Force -Path $Dir | Out-Null
            Join-Path $Dir ("{0}-{1:HHmmss}.png" -f $Role.ToLower(), (Get-Date))
        }
        [SpikeInput]::Shot($Window, [IO.Path]::GetFullPath($Path))
        Write-Output $Path
    }
    'pixel' { [SpikeInput]::Pixel($Window, [int]$Arg1, [int]$Arg2) }
    'click' { [SpikeInput]::Click($Window, [int]$Arg1, [int]$Arg2) }
    'drag' {
        if (-not $Arg1 -or -not $Arg2 -or -not $Arg3 -or -not $Arg4) { throw 'drag braucht vier Koordinaten.' }
        [SpikeInput]::Drag($Window, [int]$Arg1, [int]$Arg2, [int]$Arg3, [int]$Arg4)
    }
    'move' {
        if (-not $Arg1 -or -not $Arg2 -or -not $Arg3 -or -not $Arg4) { throw 'move braucht vier Koordinaten.' }
        [SpikeInput]::Move($Window, [int]$Arg1, [int]$Arg2, [int]$Arg3, [int]$Arg4)
    }
    'hold' {
        if (-not $Arg1 -or -not $Arg2) { throw 'hold braucht zwei Koordinaten.' }
        $Seconds = if ($Arg4) { [double]$Arg4 } else { 2 }
        [SpikeInput]::Hold($Window, [int]$Arg1, [int]$Arg2, $Arg3 -eq 'right', [int]($Seconds * 1000))
    }
    'key' {
        $Seconds = if ($Arg2) { [double]$Arg2 } else { 0.1 }
        [SpikeInput]::Key($Window, (ConvertTo-VirtualKey $Arg1), [int]($Seconds * 1000))
    }
}
