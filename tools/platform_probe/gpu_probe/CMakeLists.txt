# The GPU probe (tools/platform_probe/gpu_probe.cpp; stage S5a's 5E,
# docs/macos-round.md M0-g): SDL fetched at the game's tag (the one
# `GIT_TAG release-` line of the top CMakeLists.txt), static, with its GPU
# API and nothing of the game.
#
#   cmake -S tools/platform_probe/gpu_probe -B build-gpu-probe -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-gpu-probe
#   build-gpu-probe/gpu_probe OUT_DIR
cmake_minimum_required(VERSION 3.25)
project(bof3x_gpu_probe LANGUAGES C CXX)
get_filename_component(_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
file(STRINGS "${_root}/CMakeLists.txt" _tag_line REGEX "^  GIT_TAG release-[0-9.]+$")
list(LENGTH _tag_line _n)
if(NOT _n EQUAL 1)
  message(FATAL_ERROR "the top CMakeLists.txt has ${_n} lines '  GIT_TAG release-N.N.N', not one")
endif()
string(REGEX REPLACE "^  GIT_TAG " "" _sdl_tag "${_tag_line}")
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_GPU ON CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
foreach(_sub AUDIO CAMERA HAPTIC SENSOR POWER JOYSTICK OPENGL OPENGLES RENDER DIALOG)
  set(SDL_${_sub} OFF CACHE BOOL "" FORCE)
endforeach()
if(APPLE)
  set(SDL_METAL ON CACHE BOOL "" FORCE)
  set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
else()
  set(SDL_VULKAN ON CACHE BOOL "" FORCE)
  # The offscreen video driver gives SDL's Vulkan driver a device with no
  # window system (a runner, the WSL).
  set(SDL_OFFSCREEN ON CACHE BOOL "" FORCE)
endif()
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG ${_sdl_tag} GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)
target_compile_options(SDL3-static PRIVATE -w)
message(STATUS "gpu_probe: SDL ${_sdl_tag}")
add_executable(gpu_probe "${_root}/tools/platform_probe/gpu_probe.cpp")
set_target_properties(gpu_probe PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_include_directories(gpu_probe PRIVATE "${_root}/src")
target_compile_options(gpu_probe PRIVATE -Wall -Wextra -ffp-contract=off -fsigned-char)
target_link_libraries(gpu_probe PRIVATE SDL3::SDL3-static)
