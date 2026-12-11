@echo off
REM Builds a packaged Windows game (DeadHour.exe) into Build\Windows
REM Usage: Scripts\BuildWindows.bat "C:\Program Files\Epic Games\UE_5.8"
setlocal
set UE_ROOT=%~1
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
set PROJECT=%~dp0..\DeadHour.uproject
set OUT=%~dp0..\Build\Packaged\Windows

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=Shipping ^
  -build -cook -stage -pak -iostore -prereqs -package -archive ^
  -archivedirectory="%OUT%" -utf8output
if errorlevel 1 exit /b 1
echo.
echo Done: %OUT%\Windows\DeadHour.exe
