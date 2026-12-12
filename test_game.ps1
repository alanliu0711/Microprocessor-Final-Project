$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vs) {throw 'Visual Studio C++ build tools are required.'}
    New-Item -ItemType Directory -Force 'build/tests' | Out-Null
    foreach($median in 0,1) {
        $command='call "{0}\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cl /nologo /W4 /WX /TC /D_CRT_SECURE_NO_WARNINGS /DGAME_MEDIAN_UPPER={1} /Ifirmware\music_player /Fe:build\tests\core_{1}.exe /Fo:build\tests\ tests\game_core_test.c firmware\music_player\game_core.c firmware\music_player\pitch_engine.c && build\tests\core_{1}.exe' -f $vs,$median
        & cmd.exe /d /c $command
        if($LASTEXITCODE -ne 0) {throw "Core tests failed (median=$median)"}
    }
    $command='call "{0}\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cl /nologo /W4 /WX /TC /D_CRT_SECURE_NO_WARNINGS /DGAME_TEMPO_PERCENT=200 /Ifirmware\music_player /Fe:build\tests\slow.exe /Fo:build\tests\ tests\game_core_test.c firmware\music_player\game_core.c firmware\music_player\pitch_engine.c && build\tests\slow.exe' -f $vs
    & cmd.exe /d /c $command
    if($LASTEXITCODE -ne 0) {throw 'Slow tempo tests failed'}
    $command='call "{0}\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cl /nologo /W4 /WX /TC /LD /Ifirmware\music_player /Fe:build\tests\gamecore.dll /Fo:build\tests\ tests\game_bridge.c firmware\music_player\game_core.c' -f $vs
    & cmd.exe /d /c $command
    if($LASTEXITCODE -ne 0) {throw 'Test bridge build failed'}
    $command='call "{0}\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul && cl /nologo /W4 /WX /TC /Ifirmware\music_player /Fe:build\tests\receive.exe /Fo:build\tests\ tests\receive_test.c firmware\music_player\game_core.c && build\tests\receive.exe' -f $vs
    & cmd.exe /d /c $command
    if($LASTEXITCODE -ne 0) {throw 'Receiver protocol checks failed'}
    python -m unittest discover -s tests -p 'test_*.py' -v
    if($LASTEXITCODE -ne 0) {throw 'Song replay tests failed'}
} finally {Pop-Location}
