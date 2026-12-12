param(
    [string]$Compiler = 'C:\Program Files\Microchip\xc8\v4.00\bin\xc8-cc.exe',
    [string]$Dfp = "$env:USERPROFILE\.mchp_packs\Microchip\PIC18Fxxxx_DFP\1.8.178\xc8"
)
$ErrorActionPreference = 'Stop'
& python (Join-Path $PSScriptRoot 'tools\build_pic18.py') --compiler $Compiler --dfp $Dfp
exit $LASTEXITCODE
