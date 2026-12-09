@echo off
REM Builds an Android APK (arm64, data inside the APK) into Build\Android
REM Requires Android Studio + SDK/NDK set up as described in README (Turnkey: "Platforms > Android > Install SDK").
REM Usage: Scripts\BuildAndroid.bat "C:\Program Files\Epic Games\UE_5.8"
setlocal
set UE_ROOT=%~1
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
set PROJECT=%~dp0..\DeadHour.uproject
set OUT=%~dp0..\Build\Android

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="%PROJECT%" -noP4 -platform=Android -cookflavor=ASTC -clientconfig=Shipping ^
  -build -cook -stage -pak -package -archive ^
  -archivedirectory="%OUT%" -utf8output
if errorlevel 1 exit /b 1
echo.
echo Done: look for DeadHour-arm64.apk in %OUT%
