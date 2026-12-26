param(
    [ValidateSet('build','flash','monitor','menuconfig','size')][string]$Action='build',
    [string]$Port='COM11',
    [int]$Jobs=2,
    [string]$IdfPath='E:\ESP32\v5.3.6\esp-idf',
    [string]$ToolsPath='C:\Espressif'
)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
# Reuse installed tools only. This script never installs or downloads packages.
$pythonPath=Join-Path $ToolsPath 'tools\python\v5.3.6\venv\Scripts\python.exe'
$compiler=Join-Path $ToolsPath 'tools\riscv32-esp-elf\esp-13.2.0_20250707\riscv32-esp-elf\bin'
$cmake=Join-Path $ToolsPath 'tools\cmake\3.30.2\bin'
$ninja=Join-Path $ToolsPath 'tools\ninja\1.12.1'
foreach($required in @($pythonPath,$compiler,$cmake,$ninja,(Join-Path $IdfPath 'tools\idf.py'))) {
    if(-not (Test-Path -LiteralPath $required)){throw "Existing tool missing: $required. No installation performed."}
}
$env:IDF_PATH=$IdfPath
$env:IDF_TOOLS_PATH=Join-Path $ToolsPath 'tools'
$env:ESP_ROM_ELF_DIR=Join-Path $ToolsPath 'tools\esp-rom-elfs\20240305'
$env:IDF_PYTHON_ENV_PATH=Split-Path -Parent (Split-Path -Parent $pythonPath)
$env:IDF_TARGET='esp32c3'
$env:IDF_COMPONENT_MANAGER='0'
$env:PYTHONUTF8='1'
$env:IDF_PY_BUILD_JOBS="$Jobs"
$env:PATH="$compiler;$cmake;$ninja;$(Split-Path -Parent $pythonPath);$env:PATH"
$idfArgs=@()
if($Action -eq 'flash' -or $Action -eq 'monitor'){$idfArgs+=@('-p',$Port)}
$idfArgs+=$Action
& $pythonPath (Join-Path $IdfPath 'tools\idf.py') @idfArgs
exit $LASTEXITCODE
