# Startet aus der MetaBase einen Run bis zur Routenkarte, ohne Maus, Tastatur und Fensterfokus: Die Mod loest den Startring links
# neben dem Bus ueber ihren Testkanal aus ('run start'), die Figur des Hosts bleibt stehen. Braucht eine Sitzung mit -Mod.
# Gilt fuer ein UserDir ohne Tutorial-Dialoge, siehe docs\TESTING.md. Optional vorher einen festen Seed setzen.
#   Start-Run.ps1 [-Seed 20795] [-Brief]
param(
    [int]$Seed,
    # Nur eine Zeile: Routenkarte offen oder nicht.
    [switch]$Brief
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
Assert-RunFlow 'Start-Run.ps1'
$GameInput = Join-Path $PSScriptRoot 'Game-Input.ps1'
$HostId = Get-RolePid 'Host'
if ($Seed) { Send-GameConsole $HostId "DD_SetCurrentRunSeed $Seed" }

# Auch ein direkter Missionsstart zaehlt: Ein frischer Spielstand faehrt nach "So wird gespielt" ohne Routenkarte los.
# Die Karte zaehlt erst, wenn sie zwei Abfragen im Abstand von einer Sekunde haelt: Nach 'run start' steht sie bei einem frischen
# Spielstand rund 0,1 s offen, dann verdeckt sie "So wird gespielt" (gemessen, start-run-routenkarte).
function Wait-RouteMap([int]$Seconds) {
    $Seen = $false
    for ($Wait = 0; $Wait -lt $Seconds; $Wait++) {
        Start-Sleep -Seconds 1
        if (Test-HostInMission) { return $true }
        $Open = Test-RouteMap
        if ($Open -and $Seen) { return $true }
        $Seen = $Open
    }
    $false
}

# Kurz nach dem Laden der MetaBase ist der Bus-POI manchmal noch nicht benutzbar, darum bis zu drei Anlaeufe.
for ($Attempt = 1; $Attempt -le 3; $Attempt++) {
    $Reply = Invoke-RunFlow $HostId 'run start'
    if (-not $Reply.ok -and -not $Brief) { Write-Host "run start: $($Reply.error)" }
    if (Wait-RouteMap 8) { break }
    # Bei einem frischen Spielstand kommt vorher die Seite "So wird gespielt" mit einem Knopf unten in der Mitte, nach einem
    # beendeten Run nicht. Erst druecken, wenn die Karte ausbleibt. Der Druck geht im Prozess an den Spielknopf an dieser Stelle.
    $Reply = Invoke-RunFlow $HostId 'ui press 398 417'
    if (-not $Reply.ok -and -not $Brief) { Write-Host "ui press 398 417: $($Reply.error)" }
    if (Wait-RouteMap 6) { break }
}
if (Test-HostInMission) {
    'Mission direkt gestartet (frischer Spielstand, keine Routenkarte)'
    return
}
$Shot = & $GameInput Host shot (Join-Path $script:SessionDir 'route.png')
if (-not (Test-RouteMap)) { throw 'Routenkarte nicht offen, siehe research\local\session\route.png.' }
if ($Brief) { 'Routenkarte offen, Bild: research\local\session\route.png' } else { $Shot }
