# live-protokoll: Sammelt nach einem Live-Test alles, was die Auswertung braucht, in einen Ordner und ein Zip unter research\local\livetest (oder -OutDir).
# Mod-Logs der letzten Stunden, Absturzberichte der Testinstanzen (Saved\Crashes) und Absturzereignisse ohne Bericht (Windows-Ereignis 1000).
# Jeder Tester ruft es auf seinem PC auf und schickt das Zip. Nichts davon ins Repo: Logs und Berichte koennen IDs und Pfade enthalten.
#   Collect-Logs.ps1              die letzten 12 Stunden
#   Collect-Logs.ps1 -Hours 3     kuerzerer Zeitraum
#   Collect-Logs.ps1 -OutDir <ordner>   Ordner und Zip dort statt unter research\local\livetest
param([int]$Hours = 12, [string]$OutDir)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
$Since = (Get-Date).AddHours(-$Hours)
if (-not $OutDir) { $OutDir = Join-Path $script:RepoRoot 'research\local\livetest' }
$Target = Join-Path $OutDir (Get-Date -Format 'yyyyMMdd-HHmm')
New-Item -ItemType Directory -Force -Path (Join-Path $Target 'logs'), (Join-Path $Target 'crashes') | Out-Null

$LogDir = Join-Path (Split-Path (Get-GameExe)) 'DDCoop\logs'
$Logs = @(Get-ChildItem -LiteralPath $LogDir -Filter 'ddcoop-*.log' -ErrorAction SilentlyContinue | Where-Object LastWriteTime -ge $Since)
$Logs | Copy-Item -Destination (Join-Path $Target 'logs')
# Kurzfassung je Log fuer die Auswertung: zuerst *.summary.txt lesen, das volle Log nur abschnittsweise.
# Python schreibt die Datei selbst: ueber die Pipe liest Windows PowerShell 5.1 die Ausgabe in der OEM-Codepage und
# verfaelscht Umlaute und das Wiederholungszeichen.
foreach ($Log in $Logs) {
    $Copy = Join-Path (Join-Path $Target 'logs') $Log.Name
    & py -B (Join-Path $script:RepoRoot 'tools\log_summary.py') $Copy --out "$Copy.summary.txt"
    if ($LASTEXITCODE -ne 0) { Write-Warning "Kurzfassung fuer $($Log.Name) fehlgeschlagen" }
}
# Nur der Dev-Build schreibt Flugschreiber-Aufzeichnungen (dev-flugschreiber). Die Kurzfassung gilt fuer diesen PC; mit den
# ausgepackten Zips beider PCs gleicht tools\live_analyze.py beide Seiten ab.
$Recordings = @(Get-ChildItem -LiteralPath $LogDir -Filter 'ddcoop-*.rec.csv' -ErrorAction SilentlyContinue | Where-Object LastWriteTime -ge $Since)
$Recordings | Copy-Item -Destination (Join-Path $Target 'logs')
if ($Recordings) {
    & py -B (Join-Path $script:RepoRoot 'tools\live_analyze.py') (Join-Path $Target 'logs') --out (Join-Path $Target 'flugschreiber.summary.txt')
}

$Crashes = @(Get-ChildItem -Path (Join-Path $script:SessionDir 'ud_*\Saved\Crashes\*') -Directory -ErrorAction SilentlyContinue |
    Where-Object LastWriteTime -ge $Since)
foreach ($Crash in $Crashes) {
    # ...\ud_<rolle>\Saved\Crashes\<bericht>
    $Role = (Split-Path -Leaf $Crash.Parent.Parent.Parent.FullName) -replace '^ud_', ''
    Copy-Item -LiteralPath $Crash.FullName -Destination (Join-Path $Target "crashes\$Role-$($Crash.Name)") -Recurse
}

# Manche Abstuerze legen keinen Bericht an; Adresse und Modul stehen dann nur im Ereignisprotokoll.
$Events = @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000; StartTime = $Since } -ErrorAction SilentlyContinue |
    Where-Object { $_.Message -match 'DDSurvivors' })
if ($Events) { $Events | Format-List TimeCreated, Message | Out-File -Encoding utf8 (Join-Path $Target 'crash-events.txt') }

$Zip = "$Target.zip"
Compress-Archive -Path (Join-Path $Target '*') -DestinationPath $Zip -Force
"{0} Log(s), {1} Aufzeichnung(en), {2} Absturzbericht(e), {3} Absturzereignis(se) seit {4:HH:mm}" -f $Logs.Count, $Recordings.Count, $Crashes.Count, $Events.Count, $Since
if ($PSBoundParameters.ContainsKey('OutDir')) { "Zip: $Zip" } else { "Zip: research\local\livetest\$(Split-Path $Zip -Leaf)" }
