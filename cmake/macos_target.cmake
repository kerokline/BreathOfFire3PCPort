# The macOS build (--preset macos-arm64; docs/macos-round.md, wave M0, unit
# M0-b; seam 1 of its 1.3). CMakeLists.txt includes this file when APPLE is
# set, in place of everything from the DLL's target down, as it includes
# cmake/linux_target.cmake for Linux, and stops there.
#
# Wave M0 changes no game code: this file configures the build, checks what
# SDL made of it, and builds what a Mac can build today - SDL with its Metal
# driver, Dear ImGui, and the probes of wave M0 (`bof3x_m0`). The game's
# executable and the launcher are wave M1's: the Mac's compile list
# (analysis/linux_tree_macos_arm64.tsv, tools/linux_probe/linux_tree.py
# --target arm64-apple-macos15) names the files that do not compile yet, and
# M1 adds the targets when that list is empty. Until then no `bof3x` target is
# configured here, so a build cannot be taken for the game.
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

# The libraries of the project that wave M0 does not build: each compiles
# against src/ files the Mac's list may still name, and a plain build must
# not stop on them. `cmake --build <dir> --target <name>` still builds one.
foreach(_m0_later bof3x_os bof3x_overlay_text rl_achievements)
  if(TARGET ${_m0_later})
    set_target_properties(${_m0_later} PROPERTIES EXCLUDE_FROM_ALL ON)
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
