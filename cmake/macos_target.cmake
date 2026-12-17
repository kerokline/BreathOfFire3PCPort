# The macOS build (--preset macos-arm64; docs/macos-round.md, wave M0, unit
# M0-b; seam 1 of its 1.3). CMakeLists.txt includes this file when APPLE is
# set, in place of everything from the DLL's target down, as it includes
# cmake/linux_target.cmake for Linux, and stops there.
#
# Wave M0 changes no game code: this file configures the build, checks what
# SDL made of it, and builds what a Mac can build today - SDL with its Metal
# driver, Dear ImGui, and the probes of wave M0 (`bof3x_m0`, the one target in
# `all`).
#
# Wave M1 (unit M1-l) adds the targets, each out of `all` until it builds and
# links on the runner (tools/platform_probe/mac_m1.sh builds each by name):
# bof3x_media, the player's launcher (bof3x_launcher, `bof3x-launcher`) as
# cmake/linux_target.cmake has it, and the game (`bof3x`) from linux_tree.py's
# --cmake-list. The Mac's compile list (analysis/linux_tree_macos_arm64.tsv,
# tools/linux_probe/linux_tree.py --target arm64-apple-macos15) names the files
# that do not compile yet; the game joins `all` when that list is empty, and
# the launcher when it links (it cannot before bof3x_os builds). To put one in
# `all`, take its name out of _macos_not_in_all at the end of this file.
#
# What cmake/linux_target.cmake assumes that a Mac does not have
# (docs/macos-round.md, "M0-b as run"): a source list by linux_tree.py's
# --cmake-list (the same rule serves the Mac; its WINDOWS_ONLY and LINUX_ONLY
# rows hold), the __cdecl line by processor (aarch64 there; CMake calls
# Apple silicon `arm64`), -fPIE and `-pie` (a Mac links PIE by default, and
# ld64 takes no `-pie`), RUNPATH `$ORIGIN` and --enable-new-dtags (Mach-O
# spells it @executable_path and has no DT_RUNPATH), -z separate-code (an ELF
# option; ld64 refuses it), and the copy of libSDL3.so.0 beside the ELF (SDL
# is static here).

if(NOT APPLE OR IOS)
  message(FATAL_ERROR "cmake/macos_target.cmake is the macOS build's: the target is not macOS")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
  message(FATAL_ERROR "The macOS build is Apple silicon alone (docs/macos-round.md, call 11): "
    "CMAKE_OSX_ARCHITECTURES is '${CMAKE_OSX_ARCHITECTURES}'; configure with --preset macos-arm64")
endif()
# The least macOS version is 15 (the owner, 2026-12-13; docs/macos-round.md, call 8).
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET OR CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS 15.0)
  message(FATAL_ERROR "The macOS build's least version is 15.0; CMAKE_OSX_DEPLOYMENT_TARGET is "
    "'${CMAKE_OSX_DEPLOYMENT_TARGET}'")
endif()
# ARM64 macOS kills a program whose __PAGEZERO is under 4 GB, so the narrow
# image cannot exist there: the based one alone (docs/platform-probes.md 3).
if(NOT BOF3X_BASED)
  message(FATAL_ERROR "The macOS build is the based image: configure with --preset macos-arm64 or -DBOF3X_BASED=ON")
endif()
# No DXVK on a Mac: the SDL GPU backend is the one renderer (seam 1).
if(BOF3X_D3D11)
  message(FATAL_ERROR "The macOS build has no Direct3D 11 (no DXVK): configure with -DBOF3X_D3D11=OFF "
    "(the macos-arm64 preset sets it)")
endif()

# What SDL made of CMakeLists.txt's switches: its GPU API with the Metal
# driver, the Metal video support, and no Vulkan.
foreach(_sdl_out SDL_GPU_METAL SDL_VIDEO_METAL)
  get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION ${_sdl_out})
  if(NOT _sdl_value)
    message(FATAL_ERROR "SDL was configured without ${_sdl_out}: the Mac build draws through SDL's Metal driver")
  endif()
endforeach()
foreach(_sdl_out SDL_GPU_VULKAN SDL_VIDEO_VULKAN)
  get_directory_property(_sdl_value DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION ${_sdl_out})
  if(_sdl_value)
    message(FATAL_ERROR "SDL was configured with ${_sdl_out}, which the Mac build keeps out")
  endif()
endforeach()
get_directory_property(_sdl_render_metal DIRECTORY "${SDL3_SOURCE_DIR}" DEFINITION SDL_VIDEO_RENDER_METAL)
message(STATUS "bof3x: macOS ${CMAKE_OSX_DEPLOYMENT_TARGET} arm64, SDL static with its Metal GPU driver; "
  "the 2D renderer's Metal driver '${_sdl_render_metal}'")

# --- how every object of ours is compiled ---------------------------------------
# As cmake/linux_target.cmake's aarch64 line: one calling rule (AAPCS64, Apple's
# form of it), so __cdecl is empty; __stdcall empty; -fdeclspec for
# __declspec(naked) and the others. The same flags as linux_tree.py's compile
# for this target (its NOT_X86). No -fPIE, -fno-pie or -pie: Apple's clang
# compiles position-independent code and ld64 links a PIE by default on
# arm64, and a program that is not PIE is not an option there (from memory:
# ld64 refuses -no_pie for arm64). So the launcher, which Linux links
# -no-pie, is a PIE here, as the game is.
set(BOF3X_MACOS_COMPILE_OPTIONS -fdeclspec -D__cdecl= -D__stdcall=)

# --- the source list (as cmake/linux_target.cmake's) -----------------------------
# linux_tree.py's rule serves the Mac as it is (M0-b): the 64-bit Windows list
# less WINDOWS_ONLY and SKIP, plus LINUX_ONLY, and --no-d3d11 (the Mac build has
# no Direct3D 11). Its own file names, so a tree never mixes the two.
set(_macos_in "${CMAKE_BINARY_DIR}/gen/macos_sources_windows.txt")
set(_macos_gen "${CMAKE_BINARY_DIR}/gen/macos_sources.gen.cmake")
string(REPLACE ";" "\n" _macos_in_text "${_dll_sources}")
file(WRITE "${_macos_in}" "${_macos_in_text}\n")
execute_process(
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/linux_probe/linux_tree.py" --cmake-list "${_macos_in}" "${_macos_gen}" --no-d3d11
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  RESULT_VARIABLE _macos_rc)
if(NOT _macos_rc EQUAL 0)
  message(FATAL_ERROR "tools/linux_probe/linux_tree.py --cmake-list failed (${_macos_rc})")
endif()
include("${_macos_gen}")   # sets BOF3X_LINUX_SOURCES, the script's one name for the POSIX list
set(BOF3X_MACOS_SOURCES ${BOF3X_LINUX_SOURCES})
# The start's file first, whatever the list's order (M1-h's start, road B:
# the game is a program). src/hook/exe_host_posix.cpp's constructor(101),
# PreInitFirst, maps the window, and main stops by name when it was not the
# program's first initialiser (FirstInitialiser reads the Mach header back).
# dyld runs the program's initialisers in the linker's order: each file's by
# priority, the files in link order (M0-s, measured on the runner); a
# priority does not reach across files. CMake gives ld64 the target's objects
# in source order, so the start's object is the first on the link line. No
# member of a static library of ours (bof3x_media, bof3x_os, rl_achievements,
# bof3x_overlay_text) can come before it: the libraries come after every
# object on the link line, and ld64 loads an archive's member only to resolve
# a name that the objects before it left undefined, so a member's
# initialisers are placed after every object's (from memory of ld64's order;
# the start's own check is what holds it, and it stops by name). SDL's static
# library has no initialiser (M0-s), and window_room.cpp is added after the
# list (target_sources below).
set(_macos_start src/hook/exe_host_posix.cpp)
list(FIND BOF3X_MACOS_SOURCES "${_macos_start}" _macos_start_at)
if(_macos_start_at EQUAL -1)
  message(FATAL_ERROR "${_macos_start} is not in linux_tree.py --cmake-list's list (${_macos_gen}): the Mac's "
    "game has no start (docs/macos-round.md seam 2)")
endif()
list(REMOVE_ITEM BOF3X_MACOS_SOURCES "${_macos_start}")
list(PREPEND BOF3X_MACOS_SOURCES "${_macos_start}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tools/linux_probe/linux_tree.py")

# --- the os layer and the media decoders ---------------------------------------------
# As on Linux: the seam's options, its message box through SDL (os/dialog.h,
# BOF3X_OS_SDL), and src/media as the library bof3x_media.
target_compile_options(bof3x_os PRIVATE ${BOF3X_MACOS_COMPILE_OPTIONS})
target_compile_definitions(bof3x_os PRIVATE BOF3X_OS_SDL)
target_link_libraries(bof3x_os PRIVATE ${BOF3X_SDL})
file(GLOB _macos_media CONFIGURE_DEPENDS RELATIVE "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src/media/*.cpp")
add_library(bof3x_media STATIC ${_macos_media})
target_include_directories(bof3x_media PRIVATE src)
target_compile_options(bof3x_media PRIVATE ${BOF3X_MACOS_COMPILE_OPTIONS})

# --- bof3x, the game ------------------------------------------------------------------
# A program (a Mach-O executable), as Linux's ELF is: M1-h's road B (the start
# maps the window from the program's first initialiser, not from a loader).
# Its first source is the start's file (the source list above). Nothing else in
# this file names the target's kind.
add_executable(bof3x ${BOF3X_MACOS_SOURCES})
add_dependencies(bof3x bof3x_symbols bof3x_rebase)
target_include_directories(bof3x PRIVATE src third_party "${_gen_dir}")
target_compile_options(bof3x PRIVATE ${BOF3X_MACOS_COMPILE_OPTIONS})
target_compile_definitions(bof3x PRIVATE ${BOF3X_SDLGPU_DEFINE} ${BOF3X_D3D11_DEFINE} BOF3X_BASED=1)
# The room of ours (docs/based-image-design.md 5.1), as on Linux.
target_sources(bof3x PRIVATE src/common/window_room.cpp)
# The home folder (seam 15): on a Mac the game writes its log, bof3x.ini, bof3x.window
# and the magic-080 frame there, not beside the program, so the game links
# home.cpp too. Linux's game does not call it.
target_sources(bof3x PRIVATE src/common/home.cpp)
# No link option of Linux's: -pie (the default), --error-limit=0 (ld64 names every
# undefined symbol already, from memory), -z separate-code (ELF), RUNPATH and the
# copy of libSDL3.so.0 (SDL is static here, and nothing else is shared).
target_link_libraries(bof3x PRIVATE bof3x_media ${BOF3X_SDL} bof3x_os
  rl_achievements    # IDEAS I76: Recomp Achievements (cmake/rl_achievements.cmake); built on the runner (M0-b)
  bof3x_overlay_text)   # the notices' text (cmake/overlay_text.cmake)

# --- the launcher, bof3x-launcher (docs/launcher-portable.md) -------------------------
# The same sources as on Windows and Linux (BOF3X_LAUNCHER_SOURCES,
# CMakeLists.txt), with the options of the game's objects: a caller of bof3x_os
# must agree with it on __cdecl. SDL is static (call 4): its target,
# SDL3::SDL3-static, carries the system frameworks it needs (Cocoa, Metal,
# QuartzCore, IOKit, the audio and pad ones) in its link interface, so the
# launcher names none (M0-b: the GPU probe linked with that target alone and
# ran on the runner). Nothing is shared, so no RPATH.
add_executable(bof3x_launcher ${BOF3X_LAUNCHER_SOURCES})
add_dependencies(bof3x_launcher bof3x_symbols bof3x_suites)
target_include_directories(bof3x_launcher PRIVATE src third_party "${_gen_dir}")
target_compile_options(bof3x_launcher PRIVATE ${BOF3X_MACOS_COMPILE_OPTIONS})
# BOF3X_D3D11=0: the launcher asks DXVK nothing and greys the entry (gpu_probe.cpp).
target_compile_definitions(bof3x_launcher PRIVATE ${BOF3X_D3D11_DEFINE})
set_target_properties(bof3x_launcher PROPERTIES OUTPUT_NAME "bof3x-launcher")
target_link_libraries(bof3x_launcher PRIVATE bof3x_imgui ${BOF3X_SDL} bof3x_os)
# The Jukebox's names and the save editor's beside it (stage P5), as on Linux.
# In bof3x.app they go to Contents/Resources (M3-k), where the launcher looks
# for them in a bundle (tool_run.cpp, LauncherDataDir).
foreach(_names music-names save-names)
  add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/${_names}.tsv"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/data/${_names}.tsv" "${CMAKE_BINARY_DIR}/${_names}.tsv"
    DEPENDS "${CMAKE_SOURCE_DIR}/data/${_names}.tsv"
    VERBATIM)
endforeach()
add_custom_target(bof3x_launcher_names DEPENDS "${CMAKE_BINARY_DIR}/music-names.tsv" "${CMAKE_BINARY_DIR}/save-names.tsv")
add_dependencies(bof3x_launcher bof3x_launcher_names)

# --- every object, no link (as linux_target.cmake's bof3x_compile) ------------------
add_custom_target(bof3x_compile
  DEPENDS $<TARGET_OBJECTS:bof3x> $<TARGET_OBJECTS:bof3x_media> $<TARGET_OBJECTS:bof3x_os>
          $<TARGET_OBJECTS:bof3x_launcher>)

# --- what is not in `all` yet ----------------------------------------------------------
# Each builds by name (`cmake --build build-macos-arm64 --target <name>`); a
# plain build must not stop on one. A name leaves this list when its target
# builds and links on the runner: bof3x when the compile list is empty.
set(_macos_not_in_all bof3x_os bof3x_overlay_text rl_achievements bof3x_media bof3x_launcher bof3x)
foreach(_later ${_macos_not_in_all})
  if(TARGET ${_later})
    set_target_properties(${_later} PROPERTIES EXCLUDE_FROM_ALL ON)
  endif()
endforeach()

# --- the GPU probe (tools/platform_probe/gpu_probe.cpp; M0-g) ---------------------
# SDL's GPU API with the backend's committed shaders and no game in it, linked
# with this build's SDL. tools/platform_probe/gpu_probe/CMakeLists.txt builds
# the same file with SDL alone, for the machines with no Mac build.
add_executable(bof3x_gpu_probe tools/platform_probe/gpu_probe.cpp)
target_include_directories(bof3x_gpu_probe PRIVATE src)
target_link_libraries(bof3x_gpu_probe PRIVATE SDL3::SDL3-static)
set_target_properties(bof3x_gpu_probe PROPERTIES OUTPUT_NAME "gpu_probe")

# What wave M0 builds: SDL, Dear ImGui over it, the generated headers, the probe.
add_custom_target(bof3x_m0 ALL DEPENDS SDL3-static bof3x_imgui bof3x_symbols bof3x_rebase bof3x_suites bof3x_gpu_probe)
