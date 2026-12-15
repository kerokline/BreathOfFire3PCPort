# The Android build (docs/android-round.md, wave N0, unit N0-b; seam 11).
# CMakeLists.txt includes this file and returns when ANDROID is set (the NDK's
# toolchain sets it), before anything of the desktop builds is configured.
# What this makes is what SDL's activity (org.libsdl.app.SDLActivity,
# android/app) loads by name: libSDL3.so and libmain.so, whose SDL_main is one
# of the small programs under android/native or, with BOF3X_ANDROID_MAIN=game
# (wave N2; android/app's game flavour), the game itself: seam 2, made by
# cmake/android_game.cmake.
#
# Two roads reach this file, the same both ways:
#   Gradle's externalNativeBuild (android/app/build.gradle, SDL's own road,
#     docs/README-android.md of SDL's source): the Android Gradle plugin
#     passes the NDK's toolchain, ANDROID_ABI and ANDROID_PLATFORM, and
#     FETCHCONTENT_SOURCE_DIR_SDL3 names the SDL tree whose Java sources the
#     APK holds, so the C and the Java of SDL are one checkout.
#   cmake --preset android-arm64-v8a / android-x86_64 (cmake/android-ndk.cmake):
#     the libraries alone, with SDL fetched as the desktop builds fetch it.

if(NOT ANDROID)
  message(FATAL_ERROR "cmake/android_target.cmake is the Android build's: ANDROID is not set (no NDK toolchain)")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "The Android build is 64-bit only (arm64-v8a, x86_64): ANDROID_ABI is ${ANDROID_ABI}")
endif()
# The least Android version is API 26 until the owner says otherwise
# (docs/android-round.md section 6, call 9). The NDK's toolchain sets
# ANDROID_PLATFORM_LEVEL from ANDROID_PLATFORM.
if(NOT ANDROID_PLATFORM_LEVEL OR ANDROID_PLATFORM_LEVEL LESS 26)
  message(FATAL_ERROR "The Android build's least version is API 26; ANDROID_PLATFORM is '${ANDROID_PLATFORM}'")
endif()

# SDL's version has one source: the GIT_TAG line of CMakeLists.txt's
# FetchContent_Declare(SDL3 ...), which build.yml's caches read the same way.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../CMakeLists.txt" _bof3x_sdl_tag_line REGEX "^  GIT_TAG release-[0-9.]+$")
list(LENGTH _bof3x_sdl_tag_line _bof3x_sdl_tag_count)
if(NOT _bof3x_sdl_tag_count EQUAL 1)
  message(FATAL_ERROR "cmake/android_target.cmake: CMakeLists.txt has ${_bof3x_sdl_tag_count} lines '  GIT_TAG release-N.N.N', not one")
endif()
string(REGEX REPLACE "^  GIT_TAG " "" BOF3X_SDL_TAG "${_bof3x_sdl_tag_line}")

# 16 KB pages: a device with 16 KB pages does not load a library whose LOAD
# segments are aligned to less (tools/platform_probe/android_build.sh links
# the probe's library the same way). Every shared
# library here, SDL's included: a directory's link options reach the targets
# made after them, and SDL's are made by FetchContent_MakeAvailable below.
# NDK r28 links 16 KB-aligned by default (measured for this build: the
# hand-back of N0-b); the option says so for any NDK.
add_link_options(-Wl,-z,max-page-size=16384)

# SDL as a shared library: SDLActivity loads libSDL3.so by name before
# libmain.so. The GPU API with its Vulkan driver, which is the game's renderer
# (docs/android-round.md, "Calls that already stand"); the 2D renderer with
# OpenGL ES behind it, which the GPU and pad probe writes its answers with.
include(FetchContent)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_ANDROID_JAR OFF CACHE BOOL "" FORCE)   # the Java is Gradle's to compile (android/app/build.gradle)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_AUDIO ON CACHE BOOL "" FORCE)
set(SDL_RENDER ON CACHE BOOL "" FORCE)
set(SDL_GPU ON CACHE BOOL "" FORCE)
set(SDL_VULKAN ON CACHE BOOL "" FORCE)
set(SDL_OPENGLES ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG ${BOF3X_SDL_TAG}
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)
# SDL's own sources compile without warnings, as in CMakeLists.txt.
foreach(_sdl_target SDL3-shared SDL3-static SDL3_test SDL_uclibc)
  if(TARGET ${_sdl_target})
    target_compile_options(${_sdl_target} PRIVATE -w)
  endif()
endforeach()
foreach(_sdl_out SDL_GPU_VULKAN SDL_VIDEO_VULKAN)
  get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION ${_sdl_out})
  if(NOT _sdl_value)
    message(FATAL_ERROR "The Android build's SDL was configured without ${_sdl_out}: the game's renderer is SDL's GPU API on Vulkan")
  endif()
endforeach()
# The tree FETCHCONTENT_SOURCE_DIR_SDL3 names is the tag's, or the Java of one
# SDL and the C of another would meet in one APK.
file(STRINGS "${SDL3_SOURCE_DIR}/include/SDL3/SDL_version.h" _bof3x_sdl_version_lines
     REGEX "^#define SDL_(MAJOR|MINOR|MICRO)_VERSION +[0-9]+")
string(REGEX REPLACE "[^0-9]*([0-9]+)[^0-9]+([0-9]+)[^0-9]+([0-9]+).*" "release-\\1.\\2.\\3" _bof3x_sdl_have
       "${_bof3x_sdl_version_lines}")
if(NOT _bof3x_sdl_have STREQUAL BOF3X_SDL_TAG)
  message(FATAL_ERROR "The SDL tree at ${SDL3_SOURCE_DIR} is ${_bof3x_sdl_have}; CMakeLists.txt pins ${BOF3X_SDL_TAG}")
endif()
message(STATUS "bof3x Android: ${ANDROID_ABI}, API ${ANDROID_PLATFORM_LEVEL}, SDL ${BOF3X_SDL_TAG} from ${SDL3_SOURCE_DIR}")

# libmain.so: which small program is SDL_main. "empty" is the build's own
# check (N0-b); "gpu_pad_probe" is the SDL GPU and gamepad probe (N0-p's
# second half; docs/sdl-gpu-s4-s5-round.md 5E). Nothing else is built until
# the game is a library.
# "game" is the game itself (wave N2; cmake/android_game.cmake).
set(BOF3X_ANDROID_MAIN "empty" CACHE STRING "Android: the SDL_main libmain.so holds (empty, gpu_pad_probe, app_life_probe, paths_fence_probe, start_probe, game)")
set_property(CACHE BOF3X_ANDROID_MAIN PROPERTY STRINGS empty gpu_pad_probe app_life_probe paths_fence_probe start_probe game)
if(BOF3X_ANDROID_MAIN STREQUAL "empty")
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../android/native/sdl_main_empty.cpp")
elseif(BOF3X_ANDROID_MAIN STREQUAL "gpu_pad_probe")
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../android/native/gpu_pad_probe.cpp")
elseif(BOF3X_ANDROID_MAIN STREQUAL "app_life_probe")
  # The app's life probe (N1-a): the game's app_life.h and sdlgpu_surface.h
  # around a small SDL GPU loop.
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../android/native/app_life_probe.cpp")
elseif(BOF3X_ANDROID_MAIN STREQUAL "paths_fence_probe")
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../android/native/paths_fence_probe.cpp")
elseif(BOF3X_ANDROID_MAIN STREQUAL "start_probe")
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../android/native/start_probe.cpp")
elseif(BOF3X_ANDROID_MAIN STREQUAL "game")
  # The game: its SDL_main is the one-process start (docs/android-round.md 8.4).
  set(_bof3x_main_source "${CMAKE_CURRENT_LIST_DIR}/../src/hook/android_start.cpp")
else()
  message(FATAL_ERROR "BOF3X_ANDROID_MAIN is '${BOF3X_ANDROID_MAIN}': it is empty, gpu_pad_probe, app_life_probe, paths_fence_probe, start_probe or game")
endif()
add_library(main SHARED "${_bof3x_main_source}")
target_compile_options(main PRIVATE -Wall -Wextra -Werror=return-type)
target_link_libraries(main PRIVATE SDL3::SDL3-shared log)
if(BOF3X_ANDROID_MAIN STREQUAL "gpu_pad_probe" OR BOF3X_ANDROID_MAIN STREQUAL "app_life_probe")
  # Headers of src/ and nothing else of it: the SDL GPU backend's committed
  # SPIR-V (src/render/shaders_spirv.h), the pad's Android mappings
  # (src/input/pad_android.h), the app's life (src/game/platform/app_life.h,
  # src/render/sdlgpu_surface.h).
  target_include_directories(main PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../src")
endif()

# The paths and fence probe (N1-f; seams 7 and 8): the tree's own files for
# the fence, /proc, the module, the file move, the home and the log, compiled
# as the game will compile them, and nothing else of src/.
if(BOF3X_ANDROID_MAIN STREQUAL "paths_fence_probe")
  set(_bof3x_src "${CMAKE_CURRENT_LIST_DIR}/../src")
  target_sources(main PRIVATE
    ${_bof3x_src}/common/home.cpp ${_bof3x_src}/common/sha256.cpp ${_bof3x_src}/hook/log.cpp
    ${_bof3x_src}/os/file.cpp
    ${_bof3x_src}/os/posix/addr_window.cpp ${_bof3x_src}/os/posix/case_fold.cpp ${_bof3x_src}/os/posix/clock.cpp
    ${_bof3x_src}/os/posix/dialog.cpp ${_bof3x_src}/os/posix/env.cpp ${_bof3x_src}/os/posix/event.cpp
    ${_bof3x_src}/os/posix/file.cpp ${_bof3x_src}/os/posix/file_move.cpp ${_bof3x_src}/os/posix/find.cpp
    ${_bof3x_src}/os/posix/memory.cpp ${_bof3x_src}/os/posix/module.cpp ${_bof3x_src}/os/posix/narrow_open.cpp
    ${_bof3x_src}/os/posix/out_file.cpp ${_bof3x_src}/os/posix/path_file.cpp ${_bof3x_src}/os/posix/process.cpp
    ${_bof3x_src}/os/posix/running.cpp ${_bof3x_src}/os/posix/stream.cpp ${_bof3x_src}/os/posix/thread_start.cpp
    ${_bof3x_src}/os/posix/wide_file.cpp ${_bof3x_src}/os/posix/wide_text.cpp)
  target_include_directories(main PRIVATE "${_bof3x_src}")
  target_compile_features(main PRIVATE cxx_std_20)
endif()
if(BOF3X_ANDROID_MAIN STREQUAL "start_probe")
  # The game's start without the game (unit N1-so): cmake/android_start_probe.cmake.
  include("${CMAKE_CURRENT_LIST_DIR}/android_start_probe.cmake")
endif()
if(BOF3X_ANDROID_MAIN STREQUAL "game")
  # The game (wave N2): cmake/android_game.cmake.
  include("${CMAKE_CURRENT_LIST_DIR}/android_game.cmake")
  # The importer's interpreter, for Bof3xSetup's setup process (docs/android-install-round.md, I1-i).
  include("${CMAKE_CURRENT_LIST_DIR}/android_python.cmake")
endif()
