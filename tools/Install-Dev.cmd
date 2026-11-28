@echo off
setlocal
rem One-click installation of the locally compiled Dev mod (Release with flight recorder, dev-flugschreiber) into the Steam game.
rem Only for live tests: writes DDCoop\logs\ddcoop-<pid>.rec.csv, F9 sets a mark. Never ship this build.
set "TOOLS=%~dp0"
if not exist "%TOOLS%Build-Mod.ps1" (
    echo Bitte Install-Dev.cmd in den tools-Ordner des Projekts kopieren.
    set "RESULT=2"
    goto failed
)

echo Baue die aktuelle DDCoop-Mod als Dev-Build mit Flugschreiber ...
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%TOOLS%Build-Mod.ps1" -Configuration Dev
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" goto failed

echo.
echo Installiere den Dev-Build in die Steam-Installation ...
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%TOOLS%installer\Install-DDCoop.ps1" -Source "%TOOLS%..\bin\Dev" %*
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" goto failed

echo.
echo DDCoop Dev mit Flugschreiber wurde installiert. Das Spiel jetzt normal ueber Steam starten.
echo Beim Fehler F9 druecken. Nach dem Spiel auf jedem PC tools\spike\Collect-Logs.ps1 ausfuehren.
echo Zurueck zum normalen Build: tools\Install-Release.cmd doppelklicken.
pause
exit /b 0

:failed
echo.
echo Build oder Installation fehlgeschlagen. Bitte die Meldungen oben pruefen.
pause
exit /b %RESULT%
