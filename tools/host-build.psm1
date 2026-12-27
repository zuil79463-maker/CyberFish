# Shared by the simulator and the standalone model viewer.
function Invoke-HostBuild {
    param([string]$Python, [string]$Compiler, [switch]$Lab, [switch]$KeepArtifacts)
    $ErrorActionPreference='Stop'
    $root=Split-Path -Parent $PSScriptRoot
    Push-Location -LiteralPath $root
    try {
        if (!(Test-Path -LiteralPath $Python)) { $Python='python' }
        $output=(New-Item -ItemType Directory -Force -Path 'build-host').FullName
        $work=Join-Path $output ('.work-'+[guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Path $work | Out-Null
        $artifacts=$output
        if (!$KeepArtifacts) {
            $artifacts=(New-Item -ItemType Directory -Path (Join-Path $work 'build-host')).FullName
            $fixture=Join-Path $output 'legacy-check.dat'
            if (!$Lab -and (Test-Path -LiteralPath $fixture)) {
                Copy-Item -LiteralPath $fixture -Destination $artifacts
            }
        }
        $modelName=if ($Lab) {'lab-models.c'} else {'models.c'}
        $model=Join-Path $artifacts $modelName
        & $Python tools/models.py $model
        if ($LASTEXITCODE) { throw 'Model generation failed' }

        # Compile each shared translation unit just once, even for the seven simulator targets.
        $flags=@('-O2','-std=c11','-Wall','-Wextra','-Werror','-Imain','-Itools')
        $sources=@('main/render/renderer.c',$model)
        if (!$Lab) { $sources+=@('main/aquarium.c','main/viewer.c','main/game.c') }
        $objects=@()
        foreach ($source in $sources) {
            $obj=Join-Path $work ([IO.Path]::GetFileNameWithoutExtension($source)+'.o')
            & $Compiler @flags -c $source -o $obj
            if ($LASTEXITCODE) { throw "Compilation failed for $source" }
            $objects+=$obj
        }
        $tests=@('ui_check','paint_check','game_check','check','forage')
        if ($Lab) { $tests=@('lab-check') }
        foreach ($test in $tests) {
            $src=if ($Lab) {'tools/fishlab_check.c'} else {"tests/$test.c"}
            $exe=Join-Path $artifacts "$test.exe"
            $options=@()
            if ($test -in 'ui_check','paint_check','lab-check') { $options+='-lgdi32' }
            if ($test -in 'ui_check','paint_check') { $options+='-lmsimg32' }
            if ($KeepArtifacts) { $options+='-DCAPTURE_FRAMES' }
            & $Compiler @flags @objects $src @options -o $exe
            if ($LASTEXITCODE) { throw "$test compilation failed" }
            # The tests use relative build-host paths for their own saves and screenshots.
            Push-Location -LiteralPath (Split-Path -Parent $artifacts)
            try {
                & $exe
                if ($LASTEXITCODE) { throw "$test failed" }
            } finally { Pop-Location }
        }

        $targets=if ($Lab) { 'FishLab' } else { 'CyberFishTest','CyberFish' }
        foreach ($target in $targets) {
            $src=if ($Lab) {'tools/fishlab.c'} else {'tools/cyber.c'}
            $options=@('-mwindows','-lgdi32','-static')
            if (!$Lab) { $options+='-lmsimg32' }
            if ($target -eq 'CyberFishTest') { $options+='-DCYBERFISH_TEST' }
            & $Compiler @flags @objects $src @options -o (Join-Path $work "$target.exe")
            if ($LASTEXITCODE) { throw "$target compilation failed" }
        }
        foreach ($target in $targets) {
            Copy-Item -LiteralPath (Join-Path $work "$target.exe") -Destination $output -Force
        }
    } finally {
        Pop-Location
        if ($work -and (Test-Path -LiteralPath $work)) {
            $dir=Get-Item -LiteralPath $work -Force
            if ($dir.Parent.FullName -ne $output -or $dir.Name -notmatch '^\.work-[a-f0-9]{32}$' -or
                ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Unexpected temporary build path' }
            Remove-Item -LiteralPath $dir.FullName -Recurse -Force
        }
    }
}
Export-ModuleMember -Function Invoke-HostBuild
