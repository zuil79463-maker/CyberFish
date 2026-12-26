param([string]$Python='C:\Espressif\tools\python\v5.3.6\venv\Scripts\python.exe',[string]$Compiler='gcc')
$ErrorActionPreference='Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
if (!(Test-Path $Python)) { $Python='python' }
New-Item -ItemType Directory -Force build-host | Out-Null
& $Python tools/models.py build-host/models.c
if ($LASTEXITCODE) { throw 'models failed' }
$common=@('-O2','-std=c11','-Wall','-Wextra','-Werror','-Imain','-Itools','main/aquarium.c','main/viewer.c','main/render/renderer.c','main/game.c','build-host/models.c')
& $Compiler @common -DCYBERFISH_TEST tools/cyber.c -mwindows -lgdi32 -lmsimg32 -static -o build-host/CyberFishTest.exe
if ($LASTEXITCODE) { throw 'CyberFishTest failed' }
& $Compiler @common tools/cyber.c -mwindows -lgdi32 -lmsimg32 -static -o build-host/CyberFish.exe
if ($LASTEXITCODE) { throw 'CyberFish failed' }
foreach ($test in @('ui_check','paint_check')) {
 & $Compiler @common "tests/$test.c" -lgdi32 -lmsimg32 -o "build-host/$test.exe"
 if ($LASTEXITCODE) {throw "$test compile failed"}
 & ".\build-host\$test.exe"
 if ($LASTEXITCODE) {throw "$test failed"}
}
foreach ($test in @('game_check','check','forage')) {
 & $Compiler @common "tests/$test.c" -o "build-host/$test.exe"
 if ($LASTEXITCODE) {throw "$test compile failed"}
 & ".\build-host\$test.exe"
 if ($LASTEXITCODE) {throw "$test failed"}
}