@echo off
REM Builds an Android APK (arm64, data inside the APK) into Build\Packaged\Android
REM Requires Android Studio + SDK/NDK set up as described in README (Turnkey: "Platforms > Android > Install SDK").
REM Usage: Scripts\BuildAndroid.bat "C:\Program Files\Epic Games\UE_5.8"
setlocal
set UE_ROOT=%~1
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
set PROJECT=%~dp0..\DeadHour.uproject
REM Not Build\Android: UBT copies that folder (icons, res overrides) into every APK build
set OUT=%~dp0..\Build\Packaged\Android

if not exist "%UE_ROOT%\Engine\Binaries\Android" (
  echo The Android target platform is not installed for this engine.
  echo Epic Games Launcher: Unreal Engine 5.8 - Options - Target Platforms - Android.
  exit /b 1
)
if "%NDKROOT%"=="" (
  echo NDKROOT is not set. Run "%UE_ROOT%\Engine\Extras\Android\SetupAndroid.bat" once.
  exit /b 1
)

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="%PROJECT%" -noP4 -platform=Android -cookflavor=ASTC -clientconfig=Shipping ^
  -build -cook -stage -pak -package -archive ^
  -archivedirectory="%OUT%" -utf8output
if errorlevel 1 exit /b 1
echo.
echo Done: look for DeadHour-Android-Shipping-arm64.apk in %OUT%
