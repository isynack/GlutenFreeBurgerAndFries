# Configure, build, and run the SDL3 binary
run:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    ln -sf digital/build/compile_commands.json compile_commands.json
    cmake --build digital/build -j $(nproc)
    ./digital/build/gfbaf_sdl

# Debugging! Recommended: Zed LLDB debugger
debug:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Debug
    cmake --build digital/build -j $(nproc)
    ./digital/build/gfbaf_sdl

# test a specific test binary must be added to the CMakeLists.txt file in digital/
test name:
    mkdir -p digital/build
    cmake -S digital -B digital/build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    ln -sf digital/build/compile_commands.json compile_commands.json
    cmake --build digital/build --target {{ name }} -j $(nproc)
    ./digital/build/{{ name }}

# Shortcut for physics tests
test_physics: (test "test_physics")
