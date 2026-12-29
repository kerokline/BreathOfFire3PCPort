# DXVK-native's two libraries, libdxvk_d3d11.so and libdxvk_dxgi.so, built
# for the Linux ELF (docs/linux-round.md section 6, call 1; stage LC, group
# C1). cmake/linux_target.cmake includes this file; a Windows configure never
# reads it.
#
# Pinned to the commit cmake/dxvk_headers.cmake names (v3.1.1,
# b1a1c99ab52b687cf950d62c88bc2fa316b41663), so the headers the engine
# compiles against and the libraries it links are one DXVK. DXVK builds with
# meson; this is an external project, not a CMake subproject. Built with
# -Dnative_sdl3=enabled: the window is SDL's (src/game/platform/
# game_window_other.cpp) and DXVK's surface is made from it. Direct3D 8, 9
# and 10 are not built; the game uses 11 alone. Nothing of DXVK enters this
# repository (docs/LICENSING.md section 4; DXVK is zlib).
#
# Configured only on a Linux host: meson, ninja, glslang (DXVK compiles its
# shaders with it at build time) and a C++ compiler for the host are needed,
# and the libraries are the host's own build. On Windows (the cross build of
# cmake/x86_64-linux.cmake or cmake/aarch64-linux.cmake), and on a Linux host
# whose processor is not the target's, BOF3X_DXVK_LIBRARIES stays empty and the link
# reports DXVK's names as undefined, which is what the measure of the link
# wants to count.
#
# What DXVK does at run time, read at that commit
# (src/wsi/sdl3/wsi_platform_sdl3.cpp): its SDL3 driver opens "libSDL3.so.0"
# by name and calls SDL through it. SDL is only its headers at build time
# (meson's partial_dependency: compile arguments and includes); the
# sdl3.pc written below points meson at the SDL3 this build fetched.
set(BOF3X_DXVK_LIBRARIES "")
# Libraries built elsewhere (a Linux machine's meson build of the same commit,
# with the options below): their folder, and nothing is built here. The way a
# cross build on Windows links them.
set(BOF3X_DXVK_LIBDIR "" CACHE PATH "A folder holding libdxvk_d3d11.so and libdxvk_dxgi.so built at the pinned commit")
# The ELF machine the libraries must carry (the header's e_machine, 2 bytes
# little-endian at offset 18): EM_X86_64 (62) or EM_AARCH64 (183).
# cmake/linux_target.cmake has stopped any other processor already. A library
# of the other processor otherwise passes the configure and fails the link
# with an "incompatible" line far from its cause (docs/arm64-linux-round.md,
# A0-b).
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  set(_dxvk_machine "b700")
else()
  set(_dxvk_machine "3e00")
endif()
if(BOF3X_DXVK_LIBDIR)
  foreach(_lib d3d11 dxgi)
    if(NOT EXISTS "${BOF3X_DXVK_LIBDIR}/libdxvk_${_lib}.so")
      message(FATAL_ERROR "BOF3X_DXVK_LIBDIR=${BOF3X_DXVK_LIBDIR} holds no libdxvk_${_lib}.so")
    endif()
    file(READ "${BOF3X_DXVK_LIBDIR}/libdxvk_${_lib}.so" _elf LIMIT 20 HEX)
    string(SUBSTRING "${_elf}" 0 8 _elf_magic)
    string(SUBSTRING "${_elf}" 36 4 _elf_machine)
    if(NOT _elf_magic STREQUAL "7f454c46" OR NOT _elf_machine STREQUAL _dxvk_machine)
      message(FATAL_ERROR "BOF3X_DXVK_LIBDIR=${BOF3X_DXVK_LIBDIR}: libdxvk_${_lib}.so is not an ELF for "
        "${CMAKE_SYSTEM_PROCESSOR} (magic ${_elf_magic}, e_machine bytes ${_elf_machine}; this target wants "
        "${_dxvk_machine}): build DXVK-native on a ${CMAKE_SYSTEM_PROCESSOR} Linux machine")
    endif()
    add_library(bof3x_dxvk_${_lib} SHARED IMPORTED GLOBAL)
    set_target_properties(bof3x_dxvk_${_lib} PROPERTIES IMPORTED_LOCATION "${BOF3X_DXVK_LIBDIR}/libdxvk_${_lib}.so")
    list(APPEND BOF3X_DXVK_LIBRARIES bof3x_dxvk_${_lib})
  endforeach()
  return()
endif()
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  message(STATUS "bof3x: DXVK-native's libraries are built on a Linux host only (or named by BOF3X_DXVK_LIBDIR); "
                 "this link leaves their names undefined")
  return()
endif()
# meson below builds for the host's own processor: it is passed the compiler,
# not the target or the sysroot. A cross build from a Linux host of another
# processor (the linux-aarch64 preset in the WSL) takes the Windows host's road:
# the libraries of a native build named by BOF3X_DXVK_LIBDIR, or none.
if(NOT CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL CMAKE_SYSTEM_PROCESSOR)
  message(STATUS "bof3x: DXVK-native's libraries are built on a ${CMAKE_SYSTEM_PROCESSOR} Linux host only (or named "
                 "by BOF3X_DXVK_LIBDIR); this ${CMAKE_HOST_SYSTEM_PROCESSOR} host's link leaves their names undefined")
  return()
endif()
# Every object of the ELF waits on the build below: the Ninja generator gives
# each object an order-only dependency on dxvk_native, through the imported
# libraries bof3x links (measured 2026-12-06, CMake 4.2.3, a 10-line project:
# `cmake_object_order_depends_target_app: phony || ext`). OFF builds no DXVK
# here and takes the Windows host's road, so the tree's own compile is
# measured with no meson, glslang or DXVK build first (the first native build
# on an ARM64 machine: docs/arm64-linux-round.md, A0-b; the owner's call 2
# there puts DXVK-native after the SDL GPU backend). A compile measure, as
# BOF3X_SDL_NO_DESKTOP is a link measure: never a player's build.
option(BOF3X_DXVK_BUILD "Build DXVK-native's libraries here with meson (OFF: none; the link leaves their names undefined)" ON)
if(NOT BOF3X_DXVK_BUILD)
  message(STATUS "bof3x: BOF3X_DXVK_BUILD is OFF: no DXVK-native build; this link leaves their names undefined")
  return()
endif()

find_program(BOF3X_MESON meson REQUIRED)
find_program(BOF3X_NINJA ninja REQUIRED)
find_program(BOF3X_GLSLANG NAMES glslang glslangValidator)
if(NOT BOF3X_GLSLANG)
  message(FATAL_ERROR "DXVK-native needs glslang to build its shaders (glslang or glslangValidator on PATH; "
                      "Debian and Ubuntu: glslang-tools)")
endif()
# meson finds dependency('sdl3') through pkg-config alone (measured in this
# machine's WSL, which has none: "Pkg-config for machine host machine not
# found").
find_program(BOF3X_PKG_CONFIG NAMES pkg-config pkgconf)
if(NOT BOF3X_PKG_CONFIG)
  message(FATAL_ERROR "DXVK-native's meson build needs pkg-config to find SDL3's headers (Debian and Ubuntu: "
                      "pkgconf)")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/deps_versions.cmake")

# SDL3's headers for meson's dependency('sdl3'): the fetched source's include
# folder and the revision header SDL's configure wrote.
set(_dxvk_pc_dir "${CMAKE_BINARY_DIR}/gen/dxvk-pkgconfig")
file(MAKE_DIRECTORY "${_dxvk_pc_dir}")
file(WRITE "${_dxvk_pc_dir}/sdl3.pc"
  "Name: sdl3\n"
  "Description: SDL3's headers, as bof3x fetched them (cmake/dxvk_native.cmake)\n"
  "Version: ${BOF3X_SDL_VERSION}\n"
  "Cflags: -I${sdl3_SOURCE_DIR}/include -I${sdl3_BINARY_DIR}/include-revision\n"
  "Libs:\n")

include(ExternalProject)
set(_dxvk_prefix "${CMAKE_BINARY_DIR}/_deps/dxvk-native")
ExternalProject_Add(dxvk_native
  GIT_REPOSITORY https://github.com/doitsujin/dxvk.git
  GIT_TAG ${BOF3X_DXVK_TAG}   # v3.1.1, as cmake/dxvk_headers.cmake
  GIT_SUBMODULES_RECURSE ON
  PREFIX "${_dxvk_prefix}"
  CONFIGURE_COMMAND "${CMAKE_COMMAND}" -E env "PKG_CONFIG_PATH=${_dxvk_pc_dir}"
                    "CC=${CMAKE_C_COMPILER}" "CXX=${CMAKE_CXX_COMPILER}"
                    "${BOF3X_MESON}" setup <BINARY_DIR> <SOURCE_DIR>
                    --buildtype=release --prefix=<INSTALL_DIR> --libdir=lib
                    -Dnative_sdl3=enabled -Dnative_sdl2=disabled -Dnative_glfw=disabled
                    -Denable_d3d8=false -Denable_d3d9=false -Denable_d3d10=false
                    -Denable_d3d11=true -Denable_dxgi=true
  BUILD_COMMAND "${BOF3X_NINJA}" -C <BINARY_DIR>
  INSTALL_COMMAND "${BOF3X_MESON}" install -C <BINARY_DIR>
  BUILD_BYPRODUCTS "${_dxvk_prefix}/lib/libdxvk_d3d11.so" "${_dxvk_prefix}/lib/libdxvk_dxgi.so")

foreach(_lib d3d11 dxgi)
  add_library(bof3x_dxvk_${_lib} SHARED IMPORTED GLOBAL)
  set_target_properties(bof3x_dxvk_${_lib} PROPERTIES IMPORTED_LOCATION "${_dxvk_prefix}/lib/libdxvk_${_lib}.so")
  add_dependencies(bof3x_dxvk_${_lib} dxvk_native)
  list(APPEND BOF3X_DXVK_LIBRARIES bof3x_dxvk_${_lib})
endforeach()
