pic24 := `pwd` + "/digital/platform/pic24"
ipecmd := "/opt/microchip/mplabx/v6.35/mplab_platform/mplab_ipe/ipecmd.sh"

# Programmer for ipecmd
tool := "SNAP"

# Configure, build, and run the SDL3 binary
run:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    ln -sf digital/build/compile_commands.json compile_commands.json
    cmake --build digital/build -j $(nproc)
    ./digital/build/gfbaf_sdl

# Watch the game play itself with the sweep's steering policy. mode: 0 good, 1 worst edge, 2 never steer, 3 reckless. seed: replay a sweep seed
autoplay mode="1" seed="":
    #!/usr/bin/env bash
    set -eu
    mkdir -p digital/build/auto
    cmake -S digital -B digital/build/auto -DCMAKE_BUILD_TYPE=Release -DGFBAF_AUTOPLAY=ON
    cmake --build digital/build/auto --target gfbaf_sdl -j "$(nproc)"
    export AUTOPLAY={{mode}}
    [ -z "{{seed}}" ] || export AUTOSEED={{seed}}
    ./digital/build/auto/gfbaf_sdl

# Debugging! Recommended: Zed LLDB debugger
debug:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Debug
    cmake --build digital/build -j $(nproc)
    ./digital/build/gfbaf_sdl

# Build the PIC24 firmware (core + platform/pic24) with xc16
pic:
    make -C {{pic24}} -f xc16.mk

# Remove the PIC24 build output
pic-clean:
    make -C {{pic24}} -f xc16.mk clean

# Build, then program the PIC24 and release it from reset
flash: pic
    #!/usr/bin/env bash
    set -eu
    hex="{{pic24}}/build/xc16/gfbaf.hex"
    programmer="{{ipecmd}}"
    if [[ ! -x "$programmer" ]] && command -v wslpath >/dev/null; then
        programmer="/mnt/c/Program Files/Microchip/MPLABX/v6.35/mplab_platform/mplab_ipe/ipecmd.exe"
        hex="$(wslpath -w "$hex")"
    fi
    "$programmer" -TP{{tool}} -P24FJ64GA002 "-F$hex" -OV -M -Y -OL

# Test a specific test binary must be added to the CMakeLists.txt file in digital/
test name:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    ln -sf digital/build/compile_commands.json compile_commands.json
    cmake --build digital/build --target {{ name }} -j $(nproc)
    ./digital/build/{{ name }}

# Shortcut for physics tests
test_physics: (test "test_physics")
