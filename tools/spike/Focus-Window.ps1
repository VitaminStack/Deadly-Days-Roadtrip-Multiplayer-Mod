# Holt das Fenster einer Instanz nach vorn. Gesperrt (test-ohne-eingabe): Das nimmt dem Nutzer den Fensterfokus und erzeugt
# einen Alt-Tastendruck. Tests brauchen kein Fenster im Vordergrund, sie laufen ueber den Testkanal der Mod (docs\TESTING.md).
# Nur mit -AllowRealInput und nur nach ausdruecklicher Zusage des Nutzers fuer genau diesen Schritt.
param(
    [Parameter(Mandatory)][ValidateSet('Host', 'Client')][string]$Role,
    [switch]$AllowRealInput
)
$ErrorActionPreference = 'Stop'
if (-not $AllowRealInput) {
    throw ('Focus-Window.ps1: gesperrt, es nimmt dem Nutzer den Fensterfokus und erzeugt einen Tastendruck. Tests laufen ueber den ' +
        'Testkanal der Mod, siehe docs\TESTING.md. Nur nach ausdruecklicher Zusage des Nutzers: -AllowRealInput.')
}
. (Join-Path $PSScriptRoot 'Common.ps1')
Add-Type @"
using System; using System.Runtime.InteropServices;
public class SpikeWindow {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr Handle);
    [DllImport("user32.dll")] public static extern void keybd_event(byte Key, byte Scan, uint Flags, UIntPtr Extra);
}
"@
$Handle = (Get-Process -Id (Get-RolePid $Role)).MainWindowHandle
# Windows erlaubt den Fensterwechsel nur nach einer Tastatureingabe, Alt reicht dafuer.
[SpikeWindow]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero)
[SpikeWindow]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
[SpikeWindow]::SetForegroundWindow($Handle) | Out-Null
