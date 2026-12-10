param(
    [string]$Compiler = 'C:\Program Files\Microchip\xc8\v4.00\bin\xc8-cc.exe',
    [string]$Dfp = 'C:\Users\alanl\.mchp_packs\Microchip\PIC18Fxxxx_DFP\1.8.178\xc8',
    [ValidateSet('all','player','controller')][string]$Role = 'all'
)
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath $Compiler)) { throw "找不到 XC8：$Compiler" }
if (!(Test-Path -LiteralPath "$Dfp\pic\include\proc\pic18f4520.h")) { throw "找不到 PIC18F4520 DFP：$Dfp" }
Push-Location $PSScriptRoot
try {
    $roles = if ($Role -eq 'all') { @('player','controller') } else { @($Role) }
    # Invalidate old loadable files before starting, even if the first role fails.
    foreach ($target in $roles) {
        foreach ($extension in @('hex','elf')) {
            $artifact = Join-Path $PSScriptRoot "build\$target\$target.$extension"
            if (Test-Path -LiteralPath $artifact) { Remove-Item -LiteralPath $artifact }
        }
    }
    foreach ($target in $roles) {
        $out = Join-Path $PSScriptRoot "build\$target"
        New-Item -ItemType Directory -Force -Path $out | Out-Null
        $sources = @('firmware/common/board.c','firmware/common/protocol.c','firmware/common/notes.c',"firmware/$target/main.c")
        if ($target -eq 'controller') { $sources += @('firmware/common/pitch.c','firmware/common/game.c','firmware/controller/lcd.c') }
        $arguments = @('-mcpu=18F4520',"-mdfp=$Dfp",'-std=c99','-O2',"-obuild/$target/$target.elf") + $sources
        & $Compiler @arguments 2>&1 | Tee-Object -FilePath "$out\build.log"
        if ($LASTEXITCODE -ne 0) { throw "$target 建置失敗 ($LASTEXITCODE)，請查看 $out\build.log；若沒有診斷，請在一般 PowerShell 執行以排除沙箱限制。" }
        if (!(Test-Path -LiteralPath "$out\$target.hex")) { throw "$target 未產生 HEX" }
        Write-Host "完成：$out\$target.hex"
    }
} finally { Pop-Location }
