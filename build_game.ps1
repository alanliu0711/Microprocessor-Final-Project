param(
    [string]$Compiler = 'C:\Program Files\Microchip\xc8\v4.00\bin\xc8-cc.exe',
    [string]$Dfp = "$env:USERPROFILE\.mchp_packs\Microchip\PIC18Fxxxx_DFP\1.8.178\xc8"
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if (!(Test-Path -LiteralPath $Compiler)) { throw "Compiler missing: $Compiler" }
    if (!(Test-Path -LiteralPath $Dfp)) { throw "Device pack missing: $Dfp" }
    New-Item -ItemType Directory -Force 'build/game' | Out-Null
    foreach($extension in 'elf','hex') {
        $artifact=Join-Path $PSScriptRoot "build/game/recorder_game.$extension"
        if(Test-Path -LiteralPath $artifact) {Remove-Item -LiteralPath $artifact}
    }
    $sources = @('music_player.c','game_core.c','pitch_engine.c','audio_capture.c','score_display.c') |
        ForEach-Object { "firmware/music_player/$_" }
    $arguments = @('-mcpu=18F4520', "-mdfp=$Dfp", '-std=c99', '-O2',
                   '-Wl,-Map=build/game/recorder_game.map',
                   '-o', 'build/game/recorder_game.elf') + $sources
    "Compiler: $Compiler`nArguments: $arguments" | Set-Content 'build/game/build.log'
    & $Compiler @arguments 2>&1 | Tee-Object -FilePath 'build/game/build.log' -Append
    $compilerExit=$LASTEXITCODE
    "Compiler exit code: $compilerExit" | Add-Content 'build/game/build.log'
    if ($compilerExit -ne 0) {
        foreach($extension in 'elf','hex') {
            $artifact=Join-Path $PSScriptRoot "build/game/recorder_game.$extension"
            if(Test-Path -LiteralPath $artifact) {
                Move-Item -LiteralPath $artifact -Destination "$artifact.unverified" -Force
            }
        }
        throw 'XC8 failed. Outputs are marked .unverified; rerun in ordinary PowerShell or MPLAB. See build/game/build.log.'
    }
    if(!(Test-Path 'build/game/recorder_game.hex')) {throw 'Compiler returned success but HEX is missing.'}
    Write-Host 'Built build/game/recorder_game.hex'
} finally { Pop-Location }
