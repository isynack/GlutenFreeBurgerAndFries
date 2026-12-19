cmake_minimum_required(VERSION 3.21)
project(gfbaf C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS OFF)

find_package(SDL3 REQUIRED CONFIG)

# Shared game core, not linked to SDL3
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS core/src/*.c)
add_library(gfbaf_core STATIC ${CORE_SOURCES})
target_include_directories(gfbaf_core PUBLIC core/include)

if(MSVC)
    target_compile_options(gfbaf_core PRIVATE /W4 /WX)
else()
    target_compile_options(gfbaf_core PRIVATE
      -Wall -Wextra -Werror -Wconversion -Wsign-conversion -fsanitize=address)
    add_link_options(-fsanitize=address)
endif()

# AUTOPLAY=<mode> [AUTOSEED=<n>] ./gfbaf_sdl lets the sweep's steering policy play the SDL build
option(GFBAF_AUTOPLAY "Enable the AUTOPLAY env var in the host build" OFF)
if(GFBAF_AUTOPLAY)
    target_compile_definitions(gfbaf_core PRIVATE GFBAF_AUTOPLAY)
endif()

# SDL3 platform layer to emulate PIC display, inputs, ticks, and audio
file(GLOB SDL_SOURCES CONFIGURE_DEPENDS platform/sdl/*.c)
add_executable(gfbaf_sdl ${SDL_SOURCES})
target_link_libraries(gfbaf_sdl PRIVATE gfbaf_core SDL3::SDL3)

# Copy SDL3.dll next to .exe so it runs from build folder
if(WIN32)
    add_custom_command(TARGET gfbaf_sdl POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3>
            $<TARGET_FILE_DIR:gfbaf_sdl>
    COMMAND_EXPAND_LISTS)
endif()

# All tests setup
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS core/tests/*.c)
foreach(TEST_SRC ${TEST_SOURCES})
    get_filename_component(TEST_NAME ${TEST_SRC} NAME_WE)
    add_executable(${TEST_NAME} ${TEST_SRC})
    target_link_libraries(${TEST_NAME} PRIVATE gfbaf_core)
    if(NOT MSVC)
        target_link_libraries(${TEST_NAME} PRIVATE m)
    endif()
endforeach()
