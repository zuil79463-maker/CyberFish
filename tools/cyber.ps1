param([string]$Python='C:\Espressif\tools\python\v5.3.6\venv\Scripts\python.exe',[string]$Compiler='gcc',[switch]$KeepArtifacts)
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'host-build.psm1') -Force
Invoke-HostBuild -Python $Python -Compiler $Compiler -KeepArtifacts:$KeepArtifacts -Lab:$false
