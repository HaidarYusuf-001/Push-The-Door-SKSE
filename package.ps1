# Membuat ZIP siap pasang untuk MO2/Vortex. Jalankan setelah build Release.
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$stage = Join-Path $root "build\package"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage "SKSE\Plugins") | Out-Null
Copy-Item (Join-Path $root "build\Release\SmartDoorDirection.dll") (Join-Path $stage "SKSE\Plugins")
Copy-Item (Join-Path $root "dist\SKSE\Plugins\SmartDoorDirection.ini") (Join-Path $stage "SKSE\Plugins")
$zip = Join-Path $root "SmartDoorDirection-0.1.0.zip"
Compress-Archive -Path (Join-Path $stage "SKSE") -DestinationPath $zip -Force
Write-Host "Selesai: $zip"
