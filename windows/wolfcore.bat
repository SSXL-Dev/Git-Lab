@echo off
rem WolfCore Engine for Windows: starts a game, or the launcher window when no game is named.
rem Lives in bin\ next to the engines. WolfCore-Engine.exe in the root calls it.
rem   wolfcore.bat               open the launcher window
rem   wolfcore.bat sp|mp|coop    start single player, multiplayer or co-op (extra arguments go to the engine)
setlocal EnableDelayedExpansion
cd /d "%~dp0.."
set "WOLFCORE_DIR=%CD%"

if "%~1"=="" (
  start "" powershell -NoProfile -ExecutionPolicy Bypass -STA -WindowStyle Hidden -File "%CD%\platform\launcher.ps1"
  exit /b 0
)

set "game=%~1"
set "rest="
:collect
shift
if "%~1"=="" goto run
set rest=%rest% %1
goto collect

:run
set "exe="
set "need="
if /i "%game%"=="sp"   ( for %%f in (bin\iowolfsp*.exe) do set "exe=%%f" & set "need=pak0.pk3" )
if /i "%game%"=="mp"   ( for %%f in (bin\iowolfmp*.exe) do set "exe=%%f" & set "need=mp_pak0.pk3" )
if /i "%game%"=="coop" ( for %%f in (bin\rtcwcoop*.exe) do set "exe=%%f" & set "need=pak0.pk3" )
if not defined exe ( echo Unknown game or engine missing: %game% & exit /b 1 )
if not exist "main\%need%" ( echo Missing %need% in %CD%\main. Copy your own RTCW game files into that folder. & pause & exit /b 3 )

rem if main or coopmain was replaced by another copy, put the game libraries back
if not exist main mkdir main
if not exist coopmain mkdir coopmain
for %%d in (main coopmain) do (
  for %%f in ("bin\backup\%%d\*") do if not exist "%%d\%%~nxf" copy "%%f" "%%d\" >nul
)

set "pure="
if /i not "%game%"=="sp" set "pure=+set sv_pure 0"
rem sv_pure 0: the game libraries are loaded from the folder, not from a signed pk3 (as in the Android app)
"%exe%" +set fs_basepath "%CD%" %pure% %rest%
exit /b %errorlevel%
