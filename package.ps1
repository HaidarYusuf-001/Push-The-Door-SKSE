# Creates an install-ready ZIP for MO2/Vortex. Run after a Release build.
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$stage = Join-Path $root "build\package"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage "SKSE\Plugins") | Out-Null
Copy-Item (Join-Path $root "build\Release\PushTheDoor.dll") (Join-Path $stage "SKSE\Plugins")
Copy-Item (Join-Path $root "dist\SKSE\Plugins\PushTheDoor.ini") (Join-Path $stage "SKSE\Plugins")
$zip = Join-Path $root "PushTheDoor-0.2.0.zip"
Compress-Archive -Path (Join-Path $stage "SKSE") -DestinationPath $zip -Force
Write-Host "Done: $zip"
