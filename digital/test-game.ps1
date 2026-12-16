$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $build = Join-Path $env:TEMP 'pic24-game-tests'
    New-Item -ItemType Directory -Force -Path $build | Out-Null
    $flags = @('-std=c99','-Icore/include')
    $library = 'game_logic','game_physics','demo_course','physics','collision','fp_math','audio'
    foreach ($test in Get-ChildItem core/tests/test_*.c) {
        $sources = $library | ForEach-Object { "core/src/$_.c" }
        if ($test.BaseName -eq 'test_game_frame') {
            $sources = (Get-ChildItem core/src/*.c).FullName
        } elseif ($test.BaseName -ne 'test_level') {
            $sources = $sources | Where-Object { $_ -ne 'core/src/audio.c' }
        }
        $exe = Join-Path $build ($test.BaseName + '.exe')
        & gcc @flags $test.FullName @sources -o $exe
        if ($LASTEXITCODE) { throw "Build failed for $test" }
        & $exe
        if ($LASTEXITCODE) { throw "Test failed for $test" }
        Write-Output "PASS $($test.BaseName)"
    }
} finally {
    Pop-Location
}
