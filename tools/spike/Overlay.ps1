# Bedient das Overlay der Mod (F8) einer Testinstanz ohne Maus: Knoepfe per WM_COMMAND, Zustand aus den Texten.
# Das Fenster muss nicht sichtbar sein. Nur Instanzen der eigenen Sitzung, keine fremden Fenster.
#   Overlay.ps1 Host status           Zustand, Meldung, Rolle, Lobby-ID, Ping, freie Knoepfe
#   Overlay.ps1 Host create           Lobby erstellen, gibt die Lobby-ID aus
#   Overlay.ps1 Client join [<id>]    Beitreten, ohne ID der Lobby des Hosts dieser Sitzung
#   Overlay.ps1 Client leave          Verlassen
#   Overlay.ps1 Host invite           Freundesliste im Steam-Overlay oeffnen
#   Overlay.ps1 Host mode -Mode Shared  Koop-Modus fuer die naechste Lobby (nur ohne Sitzung, ausserhalb eines Runs), ueber den Testkanal
#   Overlay.ps1 Host dev -Button Pickup Knopf im Dev-Tab (Xp, Tank, Godmode, Zombies, Item, ThreatUp, ThreatDown, Pickup)
#                                       oder im Stats-Tab (FireRateUp, FireRateDown, ... LootRadiusDown)
param(
    [Parameter(Mandatory)][ValidateSet('Host', 'Client')][string]$Role,
    [Parameter(Mandatory)][ValidateSet('status', 'create', 'join', 'leave', 'invite', 'mode', 'dev')][string]$Action,
    [string]$LobbyId,
    [ValidateSet('Own', 'Shared')][string]$Mode,
    [ValidateSet('Xp', 'Tank', 'Godmode', 'Zombies', 'Item', 'ThreatUp', 'ThreatDown', 'Pickup',
        'FireRateUp', 'FireRateDown', 'DamageUp', 'DamageDown', 'ProjectilesUp', 'ProjectilesDown', 'XpGainUp', 'XpGainDown', 'LootRadiusUp', 'LootRadiusDown')][string]$Button,
    [switch]$Json
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
$ProcessId = Get-RolePid $Role
switch ($Action) {
    'status' {
        $State = Get-OverlayState $ProcessId
        if ($Json) { $State | ConvertTo-Json -Compress } else { $State }
    }
    'create' { New-OverlayLobby $ProcessId }
    'join' {
        if (-not $LobbyId) { $LobbyId = (Get-OverlayState (Get-RolePid 'Host')).LobbyId }
        if (-not $LobbyId) { throw 'Keine Lobby-ID: Der Host hat keine Lobby, vorher "Overlay.ps1 Host create".' }
        $State = Join-OverlayLobby $ProcessId $LobbyId
        if ($Json) { $State | ConvertTo-Json -Compress } else { $State }
        if ($State.State -ne 'In game') { exit 1 }
    }
    'leave' { Invoke-OverlayAction $ProcessId Leave; 'Verlassen ausgeloest' }
    'invite' { Invoke-OverlayAction $ProcessId Invite; 'Einladen ausgeloest' }
    'dev' {
        if (-not $Button) { throw 'dev braucht -Button.' }
        # Ids wie in src/UI/UI.cpp. Wie ein Klick, ohne Maus; das Ergebnis steht im Log ("Dev: ...").
        $Ids = @{ Xp = 110; Tank = 111; Godmode = 112; Zombies = 113; Item = 114; ThreatUp = 115; ThreatDown = 116; Pickup = 118
            FireRateUp = 120; FireRateDown = 121; DamageUp = 122; DamageDown = 123; ProjectilesUp = 124; ProjectilesDown = 125
            XpGainUp = 126; XpGainDown = 127; LootRadiusUp = 128; LootRadiusDown = 129 }
        [DDCoopOverlay]::Click((Get-OverlayWindow $ProcessId 5), $Ids[$Button])
        "Dev-Knopf $Button ausgeloest"
    }
    'mode' {
        if (-not $Mode) { throw 'mode braucht -Mode Own oder Shared.' }
        if (-not (Test-ModControl)) { throw 'mode braucht den Testkanal der Mod (-Mod).' }
        # Lehnt die Mod ab (Sitzung oder Run laeuft), bricht Send-ModControl mit ihrem Grund ab.
        $Reply = Send-ModControl $ProcessId "lobby mode $($Mode.ToLower())"
        "Koop-Modus: $($Reply.coopMode), fest: $($Reply.coopModeLocked)"
    }
}
