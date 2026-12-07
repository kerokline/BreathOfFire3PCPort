cmake_minimum_required(VERSION 3.25)
project(bof3x VERSION 0.1.2 LANGUAGES CXX)
# The resource compiler is Windows' alone: the version resources, the icon and
# the launchers' manifest. The Linux build (--preset linux-x86_64,
# cmake/linux_target.cmake) has no .rc file to compile.
if(WIN32)
  enable_language(RC)
endif()
# Android (the NDK's toolchain; docs/android-round.md, unit N0-b): SDL's
# activity and its libmain.so alone, before anything below. No game code is
# built for Android yet.
if(ANDROID)
  include(cmake/android_target.cmake)
  return()
endif()

# The version every binary carries (src/version.rc, tools/make_exe.py):
# project(VERSION) above is the number; the tag is the release's name, which
# the release workflow passes (-DBOF3X_VERSION_TAG=v0.1.0-alpha.2, or
# latest-<sha> for a push to main) and a local build leaves at v<number>.
set(BOF3X_VERSION_TAG "v${PROJECT_VERSION}" CACHE STRING "The release tag stamped into the binaries' ProductVersion")

# Phase 0 scaffolding (docs/SCAFFOLDING.md): a launcher that starts the player's
# own BOF3.exe suspended and loads our DLL into it, and the DLL, which redirects
# individual original functions to our reimplementations.
#
# No game data is read at build time and none is produced.

# Two widths (docs/x64-build-round.md 3 "XA4"). BOF3X_WIDTH is 32 or 64:
#   32  --preset i686: everything - the DLL in both its modes (hosted inside
#       BOF3.exe, an i386 image, and the exe host), the shadow fuzz, both
#       launchers, bof3x.exe as a PE32. The player's build and the oracle
#       (round doc section 2).
#   64  --preset x86_64: the exe host alone - bof3x.dll without the fuzz
#       files, bof3x.exe as the based PE32+ (make_exe.py --based), the
#       player's launcher. Nothing that loads into BOF3.exe.
#       BOF3X_HOSTED_BUILD is the switch below. The based image on both
#       systems since stage D (BOF3X_BASED, below): there is no narrow
#       64-bit build.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set(BOF3X_WIDTH 32)
  set(BOF3X_HOSTED_BUILD ON)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(BOF3X_WIDTH 64)
  set(BOF3X_HOSTED_BUILD OFF)
else()
  message(FATAL_ERROR
    "bof3x is built 32-bit (--preset i686, cmake/i686-llvm-mingw.cmake: the hosted build inside "
    "BOF3.exe, an i386 image) or 64-bit (--preset x86_64, cmake/x86_64-llvm-mingw.cmake: the exe "
    "host alone); CMAKE_SIZEOF_VOID_P is ${CMAKE_SIZEOF_VOID_P}.")
endif()
message(STATUS "bof3x: ${BOF3X_WIDTH}-bit build, hosted mode and fuzz ${BOF3X_HOSTED_BUILD}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# -falign-functions: the OFF direction of a detour writes five bytes over the
# start of OUR function, so none of ours may be shorter than that before the
# next one begins.
# -fno-strict-aliasing: the game's memory is read and written through whatever
# type the 2001 source liked, and a reimplementation has to alias the same way.
# Without it the optimiser may reorder a short* read past a long* write to the
# same bytes - which hid a deliberately wrong Gte_ApplyMatrix from its own
# differential fuzz (docs/psx-library-layer.md section 2).
# -fno-auto-import: every binary here links statically and takes no data from a DLL, so a global
# another file defines is read directly, not through a `.refptr.<name>` stub the compiler lays in
# case the linker must auto-import it. With the stubs a function reads a global of its own file
# and one of another file by different code, so moving a function between files changed it
# (docs/source-layout-round.md, the `refptr` class, 1,400 gate exceptions; IDEAS I60). The linker
# is told the same (--disable-auto-import), so a data import that is ever needed fails the link
# instead of being patched at load, where on x86-64 a 32-bit reach may not hold.
add_compile_options(-Wall -Wextra -Werror=return-type -falign-functions=16 -fno-strict-aliasing)
# Auto-import is a PE linker's: clang refuses -fno-auto-import for an ELF
# target, and an ELF has no `.refptr` stubs to avoid.
if(WIN32)
  add_compile_options(-fno-auto-import)
  add_link_options(-Wl,--disable-auto-import)
  # The DLL is injected by path into a process whose DLL search order we do not
  # control, so it may not depend on libc++.dll / libunwind.dll sitting nearby.
  # (The Linux ELF links glibc and libstdc++ as shared libraries: a static
  # glibc cannot load DXVK-native's libraries or Vulkan's.)
  add_link_options(-static)
endif()

# --- symbols.toml -> bof3/symbols.gen.h -------------------------------------
# Anaconda's `python` on this machine; any 3.11+ works (tomllib).
find_program(BOF3X_PYTHON NAMES python python3 REQUIRED)
set(_gen_dir "${CMAKE_BINARY_DIR}/gen")
configure_file(src/version.h.in "${_gen_dir}/version.gen.h" @ONLY)
set(_gen_hdr "${_gen_dir}/bof3/symbols.gen.h")
# bind.gen.h beside it: the bind table src/hook/bind.cpp alone includes
# (docs/relocatable-image-design.md 4.1).
set(_bind_hdr "${_gen_dir}/bof3/bind.gen.h")
# region_table.gen.h beside it: the region table (tools/region_table.py,
# docs/region-table.md), which src/hook/region_table.cpp checks at start-up.
# gen_symbols.py writes it on every run, from the files below as well.
set(_region_hdr "${_gen_dir}/bof3/region_table.gen.h")
add_custom_command(
  OUTPUT "${_gen_hdr}" "${_bind_hdr}" "${_region_hdr}"
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/gen_symbols.py"
          --toml "${CMAKE_SOURCE_DIR}/symbols.toml" --out "${_gen_hdr}" --bind-out "${_bind_hdr}"
  DEPENDS "${CMAKE_SOURCE_DIR}/symbols.toml"
          "${CMAKE_SOURCE_DIR}/tools/gen_symbols.py"
          "${CMAKE_SOURCE_DIR}/tools/record_sizes.py"
          "${CMAKE_SOURCE_DIR}/src/game/records.h"
          "${CMAKE_SOURCE_DIR}/src/game/records_effect.h"
          "${CMAKE_SOURCE_DIR}/src/game/records_gpu.h"
          "${CMAKE_SOURCE_DIR}/tools/region_table.py"
          "${CMAKE_SOURCE_DIR}/tools/region_classes.txt"
          "${CMAKE_SOURCE_DIR}/tools/statehash_skip.txt"
          "${CMAKE_SOURCE_DIR}/src/hook/snapshot.cpp"
          "${CMAKE_SOURCE_DIR}/src/hook/exe_layout.h"
  COMMENT "Generating bof3/symbols.gen.h from symbols.toml"
  VERBATIM)
add_custom_target(bof3x_symbols DEPENDS "${_gen_hdr}" "${_bind_hdr}" "${_region_hdr}")

# --- recipes/exe-pointers.tsv -> bof3/rebase.gen.h ----------------------------
# The pointer words of .data the exe host moves with the image when bof3x.exe
# lies at another base (docs/relocatable-image-design.md 3): addresses and
# counts only, as symbols.gen.h.
set(_rebase_hdr "${_gen_dir}/bof3/rebase.gen.h")
add_custom_command(
  OUTPUT "${_rebase_hdr}"
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/gen_rebase.py"
          --pointers "${CMAKE_SOURCE_DIR}/recipes/exe-pointers.tsv" --out "${_rebase_hdr}"
  DEPENDS "${CMAKE_SOURCE_DIR}/recipes/exe-pointers.tsv"
          "${CMAKE_SOURCE_DIR}/tools/gen_rebase.py"
  COMMENT "Generating bof3/rebase.gen.h from recipes/exe-pointers.tsv"
  VERBATIM)
add_custom_target(bof3x_rebase DEPENDS "${_rebase_hdr}")

# --- recipes/suites.toml -> launcher/suites.gen.h ----------------------------
# The launcher's three suites (docs/launcher-suites.md): the catalogue, checked
# against recipes/opt.toml and fixtures.toml, as C++ constants.
set(_suites_hdr "${_gen_dir}/launcher/suites.gen.h")
add_custom_command(
  OUTPUT "${_suites_hdr}"
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/suites.py" gen --out "${_suites_hdr}"
  DEPENDS "${CMAKE_SOURCE_DIR}/recipes/suites.toml"
          "${CMAKE_SOURCE_DIR}/recipes/opt.toml"
          "${CMAKE_SOURCE_DIR}/recipes/psp-layers.toml"
          "${CMAKE_SOURCE_DIR}/fixtures.toml"
          "${CMAKE_SOURCE_DIR}/tools/suites.py"
  COMMENT "Generating launcher/suites.gen.h from recipes/suites.toml"
  VERBATIM)
add_custom_target(bof3x_suites DEPENDS "${_suites_hdr}")

# --- SDL3, for the pad (DIV-0050, docs/controls.md) and the sound output
# (DIV-0201, src/audio/sound_sdl.cpp) ------------------------------------------
# Fetched at configure time and built static into the DLL: the joystick and
# gamepad layers, the audio subsystem (WASAPI on Windows) and the video
# subsystem for the game's window; no render. zlib licence (docs/THIRD_PARTY.md section 2). Pinned to a release
# tag; the first configure needs the network.
include(FetchContent)
# Static on Windows; shared off Windows (docs/linux-round.md, "Wave B,
# staged", the owner's call 3 of 2026-11-20): DXVK-native opens SDL3 by name
# (LoadLibraryA("libSDL3.so.0"), its wsi_platform_sdl3.cpp), so a static SDL3
# in the ELF would give the process two copies and DXVK's surface would be
# made from the other copy's window. The Linux build copies libSDL3.so.0
# beside bof3x (cmake/linux_target.cmake). BOF3X_SDL names the target to link.
if(WIN32)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(BOF3X_SDL SDL3::SDL3-static)
else()
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(BOF3X_SDL SDL3::SDL3-shared)
endif()
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO ON CACHE BOOL "" FORCE)
# The video subsystem since the Linux round's R6: the game's window is SDL's
# (src/game/platform/game_window.h). The game's picture is Direct3D 11's and
# the game creates no SDL renderer.
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
# SDL's 2D renderer and its file dialog since stage P1 of
# docs/launcher-portable.md: the drawn launcher (src/launcher/ui) is drawn by
# the renderer and picks a file with the dialog. On Windows the renderer is
# SDL's Direct3D 11 one, with its software one behind it (measured 2026-11-20:
# the software one alone costs 12 to 15 ms a frame at 640 x 480 and 30 to 44 ms
# at 1280 x 960); off Windows its Vulkan one, with the software one behind it.
set(SDL_RENDER ON CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
foreach(_sub GPU CAMERA HAPTIC SENSOR POWER OPENGL OPENGLES VULKAN DIRECTX)
  set(SDL_${_sub} OFF CACHE BOOL "" FORCE)
endforeach()
if(WIN32)
  # The Direct3D 11 renderer needs SDL_DIRECTX, which would also add SDL's
  # DirectSound output and DirectInput pad driver to the game's sound and pad
  # (DIV-0201, DIV-0050) and its Direct3D 9 and 12 renderers. SDL adds each
  # only when its header is found, and takes a HAVE_ answer that is in the
  # cache already: answered here, the four are not looked for. The check after
  # FetchContent_MakeAvailable reads SDL's own configuration and stops the
  # build when a later SDL takes one in by another road.
  set(SDL_DIRECTX ON CACHE BOOL "" FORCE)
  set(SDL_RENDER_D3D OFF CACHE BOOL "" FORCE)
  set(SDL_RENDER_D3D12 OFF CACHE BOOL "" FORCE)
  foreach(_header DSOUND DINPUT DDRAW D3D9)
    set(HAVE_${_header}_H 0 CACHE INTERNAL "answered by CMakeLists.txt: not looked for")
  endforeach()
endif()
# Off Windows the picture is DXVK-native's, which makes its Vulkan surface
# from SDL's window (SDL_Vulkan_CreateSurface): SDL's Vulkan support stays in.
if(NOT WIN32)
  set(SDL_VULKAN ON CACHE BOOL "" FORCE)
  # SDL refuses to configure for Linux without the X11 or Wayland headers (it
  # loads both at run time, but compiles against their headers). A sysroot
  # without them - this machine's WSL has none, and no sudo to add them - can
  # still build every object and measure the link with this switch, which is
  # SDL's own way past the check. An ELF built so opens no window: the
  # switch is for the measure, never for a player's build.
  option(BOF3X_SDL_NO_DESKTOP "Build SDL3 without X11 and Wayland (SDL_UNIX_CONSOLE_BUILD): a link measure only" OFF)
  if(BOF3X_SDL_NO_DESKTOP)
    set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
  endif()
endif()
# The SDL GPU render backend (src/render/render_sdlgpu.cpp,
# docs/sdl-gpu-round.md; IDEAS I63), behind one switch: the backend's source,
# the name BOF3X_RENDER_API=sdlgpu, and SDL's GPU API in the SDL this build
# makes. On everywhere since stage S4 (docs/sdl-gpu-s4-s5-round.md 2.1): the
# launcher's Graphics API box offers it, and the launcher asks the same SDL
# which driver can start. Off Windows SDL's driver is its Vulkan one; on
# Windows SDL adds its Direct3D 12 driver when it finds dxgi1_6.h and its
# Vulkan driver with SDL_VULKAN (the second switch below).
# -DBOF3X_SDLGPU=OFF is the build of before, with Direct3D 11 alone. SDL's 2D
# renderer does not take the GPU API as a driver: the launcher keeps the
# drivers it was measured on.
option(BOF3X_SDLGPU "Build the SDL GPU render backend (BOF3X_RENDER_API=sdlgpu)" ON)
if(BOF3X_SDLGPU)
  set(SDL_GPU ON CACHE BOOL "" FORCE)
  set(BOF3X_SDLGPU_DEFINE BOF3X_SDLGPU=1)
else()
  set(SDL_GPU OFF CACHE BOOL "" FORCE)
  set(BOF3X_SDLGPU_DEFINE BOF3X_SDLGPU=0)
endif()
set(SDL_RENDER_GPU OFF CACHE BOOL "" FORCE)
# A build with no Direct3D 11 (docs/sdl-gpu-s4-s5-round.md 5A; docs/android-round.md 1.3, seam 1): OFF takes no
# DXVK header, builds and links no DXVK-native, and compiles neither render_d3d11.cpp nor the HLSL's holders
# (tools/linux_probe/linux_tree.py's D3D11_ONLY; satpixie.cpp's Direct3D 11 half is under #if BOF3X_D3D11). The
# SDL GPU backend is then the game's one renderer and its default; BOF3X_RENDER_API=d3d11 stops by name
# (render_backend.cpp), and the launcher greys Direct3D 11 ("This build has no Direct3D 11.", gpu_probe.cpp).
# ON, the default, is every build of before. Off Windows only: Android has no DXVK, and macOS later. On Windows
# Direct3D 11 is Microsoft's and OFF is refused.
option(BOF3X_D3D11 "The Direct3D 11 render backend (OFF: no DXVK; the SDL GPU backend alone; not on Windows)" ON)
if(BOF3X_D3D11)
  set(BOF3X_D3D11_DEFINE "")
else()
  if(WIN32)
    message(FATAL_ERROR "BOF3X_D3D11=OFF: a Windows build always has Direct3D 11 (Microsoft's); the option is for "
      "systems with no DXVK (docs/sdl-gpu-s4-s5-round.md 5A)")
  endif()
  if(NOT BOF3X_SDLGPU)
    message(FATAL_ERROR "BOF3X_D3D11=OFF needs BOF3X_SDLGPU: a build with neither has no renderer")
  endif()
  set(BOF3X_D3D11_DEFINE BOF3X_D3D11=0)
endif()
# Windows: SDL's Vulkan GPU driver beside its Direct3D 12 one, a second switch
# (SDL's Vulkan support is off there otherwise), on where the first is. SDL's
# 2D renderer does not take Vulkan as a driver either
# (docs/sdl-gpu-round.md 6b.1).
if(WIN32)
  option(BOF3X_SDLGPU_VULKAN "Windows: SDL3's GPU API with its Vulkan driver too (needs BOF3X_SDLGPU)" ${BOF3X_SDLGPU})
  if(BOF3X_SDLGPU_VULKAN AND NOT BOF3X_SDLGPU)
    message(FATAL_ERROR "BOF3X_SDLGPU_VULKAN needs BOF3X_SDLGPU")
  endif()
  if(BOF3X_SDLGPU_VULKAN)
    set(SDL_VULKAN ON CACHE BOOL "" FORCE)
    set(SDL_RENDER_VULKAN OFF CACHE BOOL "" FORCE)
  endif()
endif()
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.16
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)
if(WIN32)
  # SDL's own answer to the block above: the names its build file set for its
  # configuration header (the header itself is written when the build files
  # are, after this line).
  foreach(_sdl_out SDL_AUDIO_DRIVER_DSOUND SDL_JOYSTICK_DINPUT SDL_VIDEO_RENDER_D3D SDL_VIDEO_RENDER_D3D12)
    get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION ${_sdl_out})
    if(_sdl_value)
      message(FATAL_ERROR "SDL was configured with ${_sdl_out}, which this build keeps out: "
        "see the SDL_DIRECTX block above")
    endif()
  endforeach()
  get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION SDL_VIDEO_RENDER_D3D11)
  if(NOT _sdl_value)
    message(FATAL_ERROR "SDL was configured without its Direct3D 11 renderer: see the SDL_DIRECTX block above")
  endif()
  # The GPU API asked for and what SDL made of it (SDL_GPU_D3D12 is set only
  # when dxgi1_6.h was found), and the 2D renderer's drivers left as they were.
  foreach(_sdl_out SDL_VIDEO_RENDER_GPU SDL_VIDEO_RENDER_VULKAN)
    get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION ${_sdl_out})
    if(_sdl_value)
      message(FATAL_ERROR "SDL was configured with ${_sdl_out}, which this build keeps out of the launcher's renderer")
    endif()
  endforeach()
  get_directory_property(_sdl_gpu_d3d12 DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION SDL_GPU_D3D12)
  get_directory_property(_sdl_gpu_vulkan DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION SDL_GPU_VULKAN)
  if(BOF3X_SDLGPU AND NOT _sdl_gpu_d3d12)
    message(FATAL_ERROR "BOF3X_SDLGPU: SDL found no dxgi1_6.h, so its Direct3D 12 GPU backend is not in the build")
  endif()
  if(BOF3X_SDLGPU_VULKAN AND NOT _sdl_gpu_vulkan)
    message(FATAL_ERROR "BOF3X_SDLGPU_VULKAN: SDL's Vulkan GPU backend is not in the build")
  endif()
  if(NOT BOF3X_SDLGPU AND (_sdl_gpu_d3d12 OR _sdl_gpu_vulkan))
    message(FATAL_ERROR "SDL was configured with its GPU API, which BOF3X_SDLGPU did not ask for")
  endif()
  message(STATUS "SDL's GPU API on Windows: Direct3D 12 '${_sdl_gpu_d3d12}', Vulkan '${_sdl_gpu_vulkan}'")
endif()

# --- Dear ImGui, for the drawn launcher (docs/launcher-portable.md, stage P1;
# the owner's call 1, 2026-11-19) -------------------------------------------------
# Fetched at configure time as SDL3 is, pinned to a release tag, MIT
# (docs/THIRD_PARTY.md section 6). It has no build file of its own: the four
# core files and its two SDL3 backends are compiled here into a static library
# that only the drawn launcher links (and its std::string helper). Only src/launcher/ui/ui_imgui.cpp
# includes its headers; the pages name the widgets of src/launcher/ui/ui.h.
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.92.9b
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
add_library(bof3x_imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(bof3x_imgui PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_definitions(bof3x_imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(bof3x_imgui PUBLIC ${BOF3X_SDL})

# The arithmetic every target computes alike (docs/x87-arm64-probes.md 3 and
# 6.2; docs/x87-yield-round.md, X0-f). Set here, after SDL3 and Dear ImGui, so
# it reaches every target of the project's own sources below (src/os, bof3x,
# the launchers, bof3x_media, bof3x_fmvdump, cmake/linux_target.cmake's) and
# no third-party one: the options of a directory reach only the targets and
# subdirectories made after them.
# -ffp-contract=off: no a*b+c fused into one rounding. x87 rounds the product
# and the sum apart, and GCC on ARM64 fuses even under -std=c++20 (probes 3).
# -fsigned-char: `char` signed on every target, as on x86 and in the 2001
# compiler; ARM64's ABI makes it unsigned (probes 3).
# On x86 neither moves a byte: no FMA without -mfma, and `char` is signed
# there already (tools/codegen_same.py, the X0-f gate).
add_compile_options(-ffp-contract=off -fsigned-char)

# The drawn launcher's three built-in files, each as a byte array
# (tools/embed_file.py): the title page's picture, which the Win32 launcher
# held as a resource until stage P6; the text font, from Dear ImGui's own tree (Droid
# Sans, Apache 2.0; docs/THIRD_PARTY.md section 6); and the banner's font,
# TeX Gyre Pagella (GUST Font License; third_party/tex-gyre-pagella,
# docs/THIRD_PARTY.md section 7).
set(_ui_assets "${_gen_dir}/launcher/ui_assets.gen.cpp")
add_custom_command(OUTPUT "${_ui_assets}"
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/embed_file.py" "${_ui_assets}"
          kUiBackgroundPng "${CMAKE_SOURCE_DIR}/docs/images/launcherBackground.png"
          kUiTextFont "${imgui_SOURCE_DIR}/misc/fonts/DroidSans.ttf"
          kUiBannerFont "${CMAKE_SOURCE_DIR}/third_party/tex-gyre-pagella/texgyrepagella-regular.otf"
  DEPENDS "${CMAKE_SOURCE_DIR}/tools/embed_file.py" "${CMAKE_SOURCE_DIR}/docs/images/launcherBackground.png"
          "${imgui_SOURCE_DIR}/misc/fonts/DroidSans.ttf"
          "${CMAKE_SOURCE_DIR}/third_party/tex-gyre-pagella/texgyrepagella-regular.otf"
  COMMENT "Generating launcher/ui_assets.gen.cpp"
  VERBATIM)
# The player's launcher's sources (the drawn launcher, bof3x-launcher since
# stage P6), for this file's target on Windows and cmake/linux_target.cmake's
# on Linux: its own files, and the launcher's parts with no window (the
# settings model and the start of the game).
set(BOF3X_LAUNCHER_SOURCES
  src/launcher/ui/main.cpp
  src/launcher/ui/frame.cpp
  src/launcher/ui/pages.cpp
  src/launcher/ui/page_settings.cpp
  src/launcher/ui/page_extras.cpp
  src/launcher/ui/page_newgame.cpp
  src/launcher/ui/page_music.cpp
  src/launcher/ui/page_versions.cpp
  src/launcher/ui/page_cheats.cpp
  src/launcher/ui/page_solo.cpp
  src/launcher/ui/page_data.cpp
  src/launcher/ui/page_satpixie.cpp
  src/launcher/ui/page_controls.cpp
  src/launcher/ui/page_sources.cpp
  src/launcher/ui/page_mods.cpp
  src/launcher/ui/tool_run.cpp
  src/launcher/ui/capture_key.cpp
  src/launcher/ui/ui_imgui.cpp
  "${_ui_assets}"
  src/launcher/config.cpp
  src/launcher/gpu_probe.cpp
  src/launcher/exe_image.cpp
  src/launcher/save/finds.cpp
  src/launcher/start.cpp
  src/launcher/suites.cpp
  src/common/sha256.cpp
  src/common/cache_manifest.cpp
  src/common/home.cpp
  src/input/bindings.cpp
  src/input/function_keys.cpp
  src/input/key_sdl.cpp
  src/input/pad_sdl.cpp)
# The Jukebox (docs/launcher-portable.md, stage P5): its page, its player
# (the one file of it that calls SDL's audio) and the decoders it plays
# through, as the Win32 launcher's parts and bof3x_media hold them.
list(APPEND BOF3X_LAUNCHER_SOURCES
  src/launcher/ui/page_jukebox.cpp
  src/launcher/ui/jukebox_play.cpp
  src/audio/spu.cpp
  src/audio/seq.cpp
  src/audio/song.cpp
  src/media/xa_clip.cpp
  src/media/xa_adpcm.cpp
  src/media/resample.cpp)
# The save editor (stage P5): its page and the format core it is over.
list(APPEND BOF3X_LAUNCHER_SOURCES
  src/launcher/ui/page_saves.cpp
  src/launcher/save/block.cpp
  src/launcher/save/card.cpp
  src/launcher/save/namemap.cpp
  src/launcher/save/names.cpp)

# --- DXVK-native's Direct3D 11 headers, for a target that is not Windows ----
# (docs/linux-round.md section 6, call 1). Read only when the target is not
# Windows: the i686 and x86_64 presets never enter the file and keep the
# toolchain's headers. Headers only; nothing links bof3x_dxvk_headers yet.
# A build with BOF3X_D3D11 OFF (above) fetches none.
if(NOT WIN32 AND BOF3X_D3D11)
  include(cmake/dxvk_headers.cmake)
endif()

# --- the injected DLL --------------------------------------------------------
# One source list for both widths. The 64-bit DLL serves the exe host alone,
# so it drops every fuzz file (any *_fuzz.cpp: the shadow fuzz runs Capcom's
# function beside ours inside BOF3.exe, which no 64-bit process can hold) -
# the hosted mode's own files (inject_all, detour, exe_image, code_bytes)
# stay, since the exe host shares them (the bind table patches through
# detour.cpp, Engine_Main runs InjectAll) and the host is told apart at run
# time (host.cpp DetectHost); what of them a 64-bit process cannot do is
# stage B4's #if. The i686 list is the whole list, in this order.
# src/game's part of the list, generated from the tree (tools/game_sources.py):
include(cmake/game_sources.cmake)
# The operating-system seam (src/os/os.h): one header per service, one backend
# folder per system. Nothing outside it names a system.
add_subdirectory(src/os)
set(_dll_sources
  src/hook/dllmain.cpp
  src/hook/host.cpp
  src/hook/host_win32.cpp
  src/hook/exe_host.cpp
  src/hook/exe_file.cpp
  src/hook/exe_icon.cpp
  src/hook/exe_icon_picture.cpp
  src/hook/code_bytes.cpp
  src/common/sha256.cpp
  src/common/file_token.cpp
  src/common/cache_manifest.cpp
  src/hook/bind.cpp
  src/hook/detour.cpp
  src/hook/behaviour.cpp
  src/hook/exe_image.cpp
  src/hook/exe_own.cpp
  src/hook/calltrace.cpp
  src/hook/gapwatch.cpp
  src/hook/input_script.cpp
  src/hook/statehash.cpp
  src/hook/wav_dump.cpp
  src/hook/stallwatch.cpp
  src/hook/snapshot.cpp
  src/hook/region_table.cpp
  src/hook/draw_order.cpp
  src/hook/write_watch.cpp
  src/hook/stp_census.cpp
  src/hook/task_census.cpp
  src/hook/task_guard.cpp
  src/hook/crash.cpp
  # The fault catcher and the stack watch per system (docs/linux-round.md
  # LB7): these two on Windows; crash_posix.cpp and stackwatch_posix.cpp take
  # their places in the Linux build's list (cmake/linux_target.cmake).
  src/hook/crash_win32.cpp
  src/hook/stackwatch_win32.cpp
  src/hook/log.cpp
  src/hook/inject_all.cpp
  ${BOF3X_GAME_SOURCES}
  src/hook/bof3x.rc)
if(NOT BOF3X_HOSTED_BUILD)
  list(FILTER _dll_sources EXCLUDE REGEX "_fuzz\.cpp$")
endif()
# The Linux build (--preset linux-x86_64): one ELF from this list, by
# tools/linux_probe/linux_tree.py's rule, and nothing below this line - no
# DLL, no make_exe.py; the launcher is cmake/linux_target.cmake's.
# The based image (docs/based-image-design.md; docs/wide-image-stage-b.md,
# call 3): -DBOF3X_BASED=ON compiles the ELF's objects with BOF3X_BASED, so
# the helpers' based branches (common/image_base.h, common/code_word.h) and
# their compile-time refusals - Wide of a function type, Low32 of a function
# pointer (the owner, 2026-12-01, item 12a) - are checked from stage B's first
# unit. The ELF's based link is cmake/linux_target.cmake's. On Windows
# (docs/based-image-design.md 13, stage C's WC1-e) the based tree links
# bof3x.dll high and writes the based bof3x.exe beside it, both in `all`
# (below, at the DLL's link and at bof3x.exe).
# Since the wide-image round's stage D (docs/wide-image-stage-d.md, WD1-w;
# the owner's call 5) the 64-bit Windows tree is the based one: ON is its
# default and the x86_64 preset sets it, and OFF is refused, so a narrow
# 64-bit Windows tree - or an old build-x86_64 whose cache still says OFF -
# is not configured again. The 32-bit tree keeps OFF (refused ON below). On
# Linux the linux-x86_64 preset sets ON and cmake/linux_target.cmake refuses
# OFF (WD1-l), so there too every 64-bit tree is based.
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(_bof3x_based_default ON)
else()
  set(_bof3x_based_default OFF)
endif()
option(BOF3X_BASED "Build the based image (docs/based-image-design.md)" ${_bof3x_based_default})
if(BOF3X_BASED AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "BOF3X_BASED: the based build is 64-bit alone (docs/based-image-design.md 3)")
endif()
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT BOF3X_BASED)
  message(FATAL_ERROR
    "BOF3X_BASED is OFF in a 64-bit Windows tree: the narrow 64-bit Windows build is retired, the based one is "
    "the x86_64 preset (docs/wide-image-stage-d.md, WD1-w). Configure with `cmake --preset x86_64`, or pass "
    "-DBOF3X_BASED=ON to an older build-x86_64 whose cache still says OFF.")
endif()
if(NOT WIN32)
  include(cmake/linux_target.cmake)
  return()
endif()
# The SDL GPU backend's file is in no Windows list (linux_tree.py's
# LINUX_ONLY, from which the Linux list takes it): the switch adds it here.
if(BOF3X_SDLGPU)
  list(APPEND _dll_sources src/render/render_sdlgpu.cpp)
endif()
add_library(bof3x SHARED ${_dll_sources})
# Each object's functions and their stack frames, in a .su file beside it: tools/frame_census.py
# reads them (docs/task_sched.md 9, known-defects D444: a large frame in code the loop or a task
# reaches runs into the tasks' arena). The flag writes a file and changes no code.
target_compile_options(bof3x PRIVATE -fstack-usage)
target_compile_definitions(bof3x PRIVATE ${BOF3X_SDLGPU_DEFINE})
add_dependencies(bof3x bof3x_symbols bof3x_rebase)
target_include_directories(bof3x PRIVATE src third_party "${_gen_dir}")
set_target_properties(bof3x PROPERTIES PREFIX "" OUTPUT_NAME "bof3x")
# The Direct3D 11 render backend (docs/render-backend.md): the OS's own
# libraries, nothing vendored; the shader compiler is d3dcompiler_47.dll.
# ole32 and windowscodecs: DIV-0095's icon - WIC encodes its 256 px PNG and
# the self-test decodes the .ico files (src/hook/exe_icon.cpp).
# dinput and dxguid: the SDK's c_dfDIKeyboard and its GUID_Key, static data
# (src/game/rdata_consts.cpp); no import of dinput.dll, which pad_read.cpp
# loads itself.
target_link_libraries(bof3x PRIVATE bof3x_media d3d11 dxgi d3dcompiler_47 uuid winmm ole32 windowscodecs dinput dxguid SDL3::SDL3-static bof3x_os)
# The 32-bit DLL (the hosted build and the 32-bit exe host) takes a fixed
# load address (the owner, 2026-10-19; docs/quicksave.md 4a). Since stage D
# (docs/wide-image-stage-d.md, WD2-k) it is the only DLL that does. A
# quicksave's task stacks hold return addresses into this DLL and the span
# holds pointers into it, so a quick-load is good only where the DLL sat at
# the take. Without DYNAMIC_BASE the loader takes the preferred base,
# 0x10000000 (clear of Capcom's range 0x400000..0x987000 and the draw pool's
# candidates below 16 MB), whenever it is free. The relocation section is
# KEPT: when the range is taken the loader still relocates rather than
# failing to load (the hosted build inside BOF3.exe), and the quicksave's
# header check refuses the mismatch.
# The 64-bit DLL is the based build's (BOF3X_BASED, the x86_64 preset since
# stage D), linked high instead: DYNAMIC_BASE with HIGH_ENTROPY_VA, no
# --image-base, so lld's DLL default 0x180000000 and the loader's choice above 4 GB (the owner's call 4,
# 2026-12-03; docs/based-image-design.md 13.8, its "high" column). With the
# executable, the stacks and the heap high too (13.1), nothing of ours lies
# below 4 GB, so a narrowing of our address that the census missed faults on
# Windows as on Linux. A quicksave's DLL base is then exact while the DLL
# keeps its base and loads by name otherwise, the based ELF's rule. The
# relocation section is kept, as in the 32-bit DLL, and make_exe.py's verify
# checks it is there, both bits set, and no CETCOMPAT.
if(BOF3X_BASED)
  target_link_options(bof3x PRIVATE -Wl,--dynamicbase -Wl,--high-entropy-va)
else()
  target_link_options(bof3x PRIVATE -Wl,--disable-dynamicbase -Wl,--image-base,0x10000000)
endif()
if(BOF3X_BASED)
  target_compile_definitions(bof3x PRIVATE BOF3X_BASED=1)
  # The room of ours (docs/based-image-design.md 5.1) and the window's
  # .CRT$XCB entry (2.3): the based build's alone.
  target_sources(bof3x PRIVATE src/common/window_room.cpp src/hook/exe_window_win32.cpp)
endif()

# --- bof3x.exe, our own executable (docs/state3-design.md section 1.3) ------
# Written by tools/make_exe.py, not linked: lld will not place a section
# before .text (docs/state3-build.md section 1.2). It imports
# bof3x.dll!Engine_Main. In the 32-bit tree it is a PE32 based at 0x400000
# and spanning Capcom's range (--width 32). The script reads
# the layout from src/hook/exe_layout.h - the table the engine reads too -
# and verifies what it wrote (section table, base, no relocations, stack,
# imports, resources, and the DLL's Engine_Main export) with tools/pe_read.py;
# a mismatch deletes the output and fails the build.
# The target depends on a stamp, not on bof3x.exe itself: CMake reads a
# DEPENDS path named <target>.exe as the target `bof3x` (the DLL) and drops
# the file rule (measured 2026-10-11: the command never ran).
# The 64-bit tree is the based one (BOF3X_BASED) and writes the based
# executable instead, make_exe.py --width 64 --based (docs/based-image-design.md
# 13; make_exe.py refuses --width 64 without --based since stage D's WD2-k):
# not the image but its start - .text, .idata and .rsrc at 0x140000000, DYNAMIC_BASE and
# HIGH_ENTROPY_VA, no .stub, .game or .pool (the based DLL's window holds
# the image) - and verifies the DLL's high link with it.
set(_exe_based_arg "")
if(BOF3X_BASED)
  set(_exe_based_arg --based)
endif()
set(_exe_out "${CMAKE_BINARY_DIR}/bof3x.exe")
set(_exe_stamp "${CMAKE_BINARY_DIR}/bof3x_exe.verified")
add_custom_command(
  OUTPUT "${_exe_out}" "${_exe_stamp}"
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/make_exe.py"
          --layout "${CMAKE_SOURCE_DIR}/src/hook/exe_layout.h"
          --dll "$<TARGET_FILE:bof3x>"
          --version "${PROJECT_VERSION}" --version-tag "${BOF3X_VERSION_TAG}"
          --width ${BOF3X_WIDTH} ${_exe_based_arg}
          --out "${_exe_out}"
  COMMAND "${CMAKE_COMMAND}" -E touch "${_exe_stamp}"
  DEPENDS bof3x
          "${CMAKE_SOURCE_DIR}/tools/make_exe.py"
          "${CMAKE_SOURCE_DIR}/tools/pe_read.py"
          "${CMAKE_SOURCE_DIR}/src/hook/exe_layout.h"
          "${CMAKE_SOURCE_DIR}/data/icon/bof3x.ico"
          "${_gen_dir}/version.gen.h"
  COMMENT "Writing and verifying bof3x.exe (tools/make_exe.py)"
  VERBATIM)
add_custom_target(bof3x_exe ALL DEPENDS "${_exe_stamp}")

# The same executable at base 0xA00000, for the relocatable image's proof
# (docs/relocatable-image-design.md 1.5): its span 0xA00000..0xF8F000 lies in
# the 16 MB window and off Capcom's range 0x400000..0x98F000, which the engine
# then fences, so an address left absolute faults at its own VA. Started only
# by the launcher's developer switch BOF3X_IMAGEBASE=0xA00000; never shipped.
# The 32-bit tree's alone (it carries the 32-bit DLL): in the based 64-bit
# tree a moved image is the run-time variable BOF3X_IMAGEBASE, not a file
# (docs/based-image-design.md 13.3, 13.9), and make_exe.py refuses
# --image-base at width 64.
if(NOT BOF3X_BASED)
  set(_exe_moved_out "${CMAKE_BINARY_DIR}/bof3x-A00000.exe")
  set(_exe_moved_stamp "${CMAKE_BINARY_DIR}/bof3x_exe_A00000.verified")
  add_custom_command(
    OUTPUT "${_exe_moved_out}" "${_exe_moved_stamp}"
    COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/make_exe.py"
            --layout "${CMAKE_SOURCE_DIR}/src/hook/exe_layout.h"
            --dll "$<TARGET_FILE:bof3x>"
            --version "${PROJECT_VERSION}" --version-tag "${BOF3X_VERSION_TAG}"
            --width ${BOF3X_WIDTH} --image-base 0xA00000
            --out "${_exe_moved_out}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${_exe_moved_stamp}"
    DEPENDS bof3x
            "${CMAKE_SOURCE_DIR}/tools/make_exe.py"
            "${CMAKE_SOURCE_DIR}/tools/pe_read.py"
            "${CMAKE_SOURCE_DIR}/src/hook/exe_layout.h"
            "${CMAKE_SOURCE_DIR}/data/icon/bof3x.ico"
            "${_gen_dir}/version.gen.h"
    COMMENT "Writing and verifying bof3x-A00000.exe (tools/make_exe.py --image-base)"
    VERBATIM)
  add_custom_target(bof3x_exe_moved ALL DEPENDS "${_exe_moved_stamp}")
endif()

# --- the launchers -------------------------------------------------------------
# The player's launcher, bof3x-launcher.exe, is the drawn one since the
# cutover (docs/launcher-portable.md, stage P6, 2026-11-20; the owner: "no
# need to keep both"): one set of windows for Windows and Linux, drawn by Dear
# ImGui on SDL3's renderer, from BOF3X_LAUNCHER_SOURCES above. The Win32
# dialogs it replaced are gone. It holds no code that writes into another
# process (.github/workflows/build.yml checks its imports); the hosted build
# and a moved image are the developer launcher's below, and it hands such a
# run to it. RC is enabled in project() above: launcher.rc is its icon, its
# version block and its manifest.
add_executable(bof3x_launcher ${BOF3X_LAUNCHER_SOURCES} src/launcher/launcher.rc)
target_include_directories(bof3x_launcher PRIVATE src third_party "${_gen_dir}")
add_dependencies(bof3x_launcher bof3x_symbols bof3x_suites)
target_link_libraries(bof3x_launcher PRIVATE bof3x_imgui SDL3::SDL3-static bof3x_os)
# -mwindows: no console of its own; os::AttachParentTerminal (main.cpp) writes
# to the terminal it was started from.
target_link_options(bof3x_launcher PRIVATE -mwindows)
set_target_properties(bof3x_launcher PROPERTIES OUTPUT_NAME "bof3x-launcher")
# bof3x-fmvdump: the FMV decoders (src/video, DIV-0205) as a console tool
# that writes an AVI's frames raw, for tools/fmv_compare.py to hold against
# ffmpeg's decode of the same file. Not a player file.
add_executable(bof3x_fmvdump src/video/fmv_dump.cpp src/video/avi_reader.cpp src/video/cinepak.cpp
  src/video/msvideo1.cpp src/video/movie.cpp)
target_include_directories(bof3x_fmvdump PRIVATE src)
target_link_libraries(bof3x_fmvdump PRIVATE bof3x_media)
set_target_properties(bof3x_fmvdump PROPERTIES OUTPUT_NAME "bof3x-fmvdump")
# bof3x_media: the STR / XA decoders and the XA clip reader (src/media,
# docs/psx-media-round.md). No operating-system header; linked into bof3x.dll,
# the launchers and bof3x-fmvdump. Host tests: tools/media_host.
add_library(bof3x_media STATIC
  src/media/xa_adpcm.cpp
  src/media/resample.cpp
  src/media/xa_clip.cpp
  src/media/str_movie.cpp)
target_include_directories(bof3x_media PRIVATE src)
# The developer launcher, bof3x-launcher-dev.exe (src/launcher/launcher.cpp):
# Win32 and 32-bit (docs/launcher-portable.md section 6), with no window since
# stage P6 - the hosted start (BOF3.exe with bof3x.dll injected, which only a
# 32-bit process can do to a 32-bit one) and a moved image's fence, under the
# start's steps with no window (launcher/start.cpp). The release does not ship
# it. key_codes_check.cpp is the build-time check of src/input/key_codes.h
# against the Windows SDK's names, compiled with it as it was with the Win32
# launcher: no code, the build is the check.
if(BOF3X_HOSTED_BUILD)
  add_executable(bof3x_launcher_dev
    src/launcher/launcher.cpp
    src/launcher/launcher.rc
    src/launcher/key_codes_check.cpp
    src/launcher/config.cpp
    src/launcher/exe_image.cpp
    src/launcher/save/finds.cpp
    src/launcher/start.cpp
    src/launcher/suites.cpp
    src/common/sha256.cpp
    src/common/cache_manifest.cpp
    src/common/home.cpp
    src/input/bindings.cpp
    src/input/function_keys.cpp)
  # symbols.gen.h for exe_image.cpp alone: Key_TableDefault is read out of the
  # player's BOF3.exe, not copied (docs/exe-table-audit.md).
  target_include_directories(bof3x_launcher_dev PRIVATE src third_party "${_gen_dir}")
  add_dependencies(bof3x_launcher_dev bof3x_symbols bof3x_suites)
  target_link_libraries(bof3x_launcher_dev PRIVATE bof3x_os)
  # -mwindows: no console of its own; wmain the entry (-municode).
  target_link_options(bof3x_launcher_dev PRIVATE -municode -mwindows)
  set_target_properties(bof3x_launcher_dev PROPERTIES OUTPUT_NAME "bof3x-launcher-dev")
endif()
# The Jukebox's names (docs/music-player.md section 4), beside the launcher.
# Edit data/music-names.tsv, not the copy: every build refreshes it.
# A rule of its own, so an edit to the file alone is copied too.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/music-names.tsv"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/data/music-names.tsv" "${CMAKE_BINARY_DIR}/music-names.tsv"
  DEPENDS "${CMAKE_SOURCE_DIR}/data/music-names.tsv"
  VERBATIM)
add_custom_target(bof3x_music_names DEPENDS "${CMAKE_BINARY_DIR}/music-names.tsv")
add_dependencies(bof3x_launcher bof3x_music_names)   # the Jukebox (stage P5)
# The save editor's reference names (docs/save-editor.md section 4), the same way.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/save-names.tsv"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/data/save-names.tsv" "${CMAKE_BINARY_DIR}/save-names.tsv"
  DEPENDS "${CMAKE_SOURCE_DIR}/data/save-names.tsv"
  VERBATIM)
add_custom_target(bof3x_save_names DEPENDS "${CMAKE_BINARY_DIR}/save-names.tsv")
add_dependencies(bof3x_launcher bof3x_save_names)   # the save editor (stage P5)

# --- every object, no link ---------------------------------------------------
# The x86_64 CI job's compile step (docs/x64-build-round.md 3 "XA4"): a
# target that builds every object of the DLL, the launcher and SDL3 and links
# nothing, so a build whose link cannot yet resolve (the 64-bit build until
# the round's stage C) still gives a whole compile log. `cmake --build <dir>
# --target bof3x_compile`. Not ALL: a plain build is unchanged by it.
add_custom_target(bof3x_compile
  DEPENDS $<TARGET_OBJECTS:bof3x> $<TARGET_OBJECTS:bof3x_launcher> $<TARGET_OBJECTS:SDL3-static>)
