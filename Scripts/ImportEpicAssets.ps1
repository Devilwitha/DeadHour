# Copies the art Dead Hour uses into Content/ (Content/ is not in git, see README) and
# prepares it with Scripts/SetupAssets.py.
#
#   powershell -ExecutionPolicy Bypass -File Scripts\ImportEpicAssets.ps1 [-EngineDir "C:\Program Files\Epic Games\UE_5.8"]
#
# Sources:
#   - UE 5.8 template resources (mannequin, vehicles), shipped with the engine
#   - Fab library packs in the Epic Games Launcher vault cache (download them once via
#     Fab > My Library > "Add to project" or the launcher's vault so the cache exists)
param(
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8",
    [string]$VaultDir = "C:\ProgramData\Epic\EpicGamesLauncher\VaultCache"
)
$ErrorActionPreference = "Stop"
$Project = Split-Path -Parent $PSScriptRoot
$Content = Join-Path $Project "Content"
New-Item -ItemType Directory -Force $Content | Out-Null

function Copy-Pack([string]$From, [string]$To, [string]$Label) {
    if (-not (Test-Path $From)) { Write-Warning "$Label not found at $From (skipped)"; return }
    $Dest = Join-Path $Content $To
    if (Test-Path $Dest) { Write-Output "$Label already in Content/$To"; return }
    New-Item -ItemType Directory -Force (Split-Path -Parent $Dest) | Out-Null
    Copy-Item -Recurse $From $Dest
    Write-Output "Copied $Label -> Content/$To"
}

$Templates = Join-Path $EngineDir "Templates\TemplateResources"
Copy-Pack (Join-Path $Templates "High\Characters\Content\Mannequins") "Characters\Mannequins" "UE mannequin"
Copy-Pack (Join-Path $Templates "Standard\Vehicles\Content") "Vehicles" "UE vehicles"

# FPS Multiplayer Template 6 is a project template: take it from the vault cache or a project created from it
$Fps = Get-ChildItem $VaultDir -Directory -Filter "FPSMulti*" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($Fps) { Copy-Pack (Join-Path $Fps.FullName "data\Content\FPS") "FPS" "FPS Multiplayer Template 6" }
else      { Copy-Pack (Join-Path $env:USERPROFILE "Documents\Unreal Projects\FPSMultiplayerTemplate6\Content\FPS") "FPS" "FPS Multiplayer Template 6" }
Copy-Pack (Join-Path $VaultDir "FPSWeaponPackVol2\data\Content\FPSWeaponPackVol2") "FPSWeaponPackVol2" "FPS Weapon Pack Vol 2"

# Zombie and survivor voices: synthesized with a normal Python that has numpy (SetupAssets.py imports them)
$Py = Get-Command python -ErrorAction SilentlyContinue
if ($Py) { & $Py.Source -I (Join-Path $PSScriptRoot "GenerateSounds.py") | Select-Object -Last 1 }
else     { Write-Warning "No python found: run Scripts/GenerateSounds.py (needs numpy), then Scripts/SetupAssets.py again" }

# Montage, material usage flags, ...
$Cmd = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$UProject = Join-Path $Project "DeadHour.uproject"
$Script = Join-Path $PSScriptRoot "SetupAssets.py"
& $Cmd $UProject -run=pythonscript -script="$Script" -unattended -nop4 -nosplash -stdout | Select-String "DHSetup"
