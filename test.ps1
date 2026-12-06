$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    python -m unittest discover -s tests -p 'test_*.py' -v
    if ($LASTEXITCODE -ne 0) { throw 'MIDI 測試失敗' }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (!(Test-Path -LiteralPath $vswhere)) { throw '需要 Visual Studio C++ Build Tools 執行 C 核心測試' }
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw '找不到 Visual Studio C++ 工具鏈' }
    New-Item -ItemType Directory -Force 'build\tests' | Out-Null
    $command = 'call "{0}\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cl /nologo /W4 /WX /TC /Fe:build\tests\core_test.exe /Fo:build\tests\ tests\core_test.c firmware\common\protocol.c firmware\common\notes.c firmware\common\pitch.c firmware\common\game.c && build\tests\core_test.exe' -f $vs
    & cmd.exe /d /c $command
    if ($LASTEXITCODE -ne 0) { throw 'C 核心測試失敗' }
} finally { Pop-Location }
