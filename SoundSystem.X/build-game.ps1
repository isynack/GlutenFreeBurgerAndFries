param([string]$Bin = 'C:/Program Files/Microchip/xc16/v2.10/bin')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $base = '../digital'
    & "$Bin/xc16-gcc.exe" -mcpu=24FJ64GA002 -Wall main.c "$base/core/src/game_logic.c" "$base/platform/pic24/game_effects.c" '-Wl,--script=p24FJ64GA002.gld' -o gamebench.elf
    if ($LASTEXITCODE) { throw 'PIC24 compilation or link failed' }
    & "$Bin/xc16-bin2hex.exe" gamebench.elf
    if ($LASTEXITCODE) { throw 'HEX conversion failed' }
    Get-Item gamebench.hex
} finally {
    Pop-Location
}
