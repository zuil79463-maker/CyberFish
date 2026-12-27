param([string]$Python='C:\Espressif\tools\python\v5.3.6\venv\Scripts\python.exe',[string]$Compiler='gcc')
$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
if (!(Test-Path $Python)) { $Python='python' }
New-Item -ItemType Directory -Force build-host | Out-Null
& $Python tools/models.py build-host/lab-models.c
if ($LASTEXITCODE) { throw 'model build failed' }
$common=@('-O2','-std=c11','-Wall','-Wextra','-Werror','-Imain','main/render/renderer.c','build-host/lab-models.c')
& $Compiler @common tools/fishlab_check.c -lgdi32 -o build-host/lab-check.exe
if ($LASTEXITCODE) { throw 'test build failed' }
& '.\build-host\lab-check.exe'
if ($LASTEXITCODE) { throw 'FishLab tests failed' }
& $Compiler @common tools/fishlab.c -mwindows -lgdi32 -static -o build-host/FishLab.exe
if ($LASTEXITCODE) { throw 'FishLab build failed' }
