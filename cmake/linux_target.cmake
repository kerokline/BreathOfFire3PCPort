# The Linux build (--preset linux-x86_64, cmake/x86_64-linux.cmake;
# docs/linux-round.md, stage LC, group C1; and --preset linux-aarch64,
# cmake/aarch64-linux.cmake, docs/arm64-linux-round.md). CMakeLists.txt includes this file
# when the target is not Windows, in place of everything from the DLL's
# target down, and stops there: no PE, no make_exe.py, and of the launchers
# the player's alone (bof3x_launcher below, bof3x-launcher: the drawn launcher
# of docs/launcher-portable.md, the player's on both systems since stage P6;
# the developer launcher is Windows' only).
#
# One target, `bof3x`: an ELF executable made of the exe host's sources -
# the 64-bit DLL's list (_dll_sources in CMakeLists.txt, fuzz files already
# out) - less the Windows files by design and plus their counterparts. The
# rule is tools/linux_probe/linux_tree.py's (--cmake-list), and so is the
# table it reads (WINDOWS_ONLY, SKIP): the build and the probe cannot drift.
#
# Since wave B (B1) the link completes with no undefined name: the start-up's
# `main` is src/hook/exe_host_posix.cpp, and the files the Windows list never
# holds are linux_tree.py's LINUX_ONLY. `bof3x_compile` builds every object
# and links nothing, as on Windows.

# --- the source list ----------------------------------------------------------
set(_linux_in "${CMAKE_BINARY_DIR}/gen/linux_sources_windows.txt")
set(_linux_gen "${CMAKE_BINARY_DIR}/gen/linux_sources.gen.cmake")
string(REPLACE ";" "\n" _linux_in_text "${_dll_sources}")
file(WRITE "${_linux_in}" "${_linux_in_text}\n")
# BOF3X_D3D11 OFF (CMakeLists.txt): the Direct3D 11 renderer's files leave the list (linux_tree.py's D3D11_ONLY).
set(_linux_no_d3d11 "")
if(NOT BOF3X_D3D11)
  set(_linux_no_d3d11 --no-d3d11)
endif()
execute_process(
  COMMAND "${BOF3X_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/linux_probe/linux_tree.py" --cmake-list "${_linux_in}" "${_linux_gen}" ${_linux_no_d3d11}
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  RESULT_VARIABLE _linux_rc)
if(NOT _linux_rc EQUAL 0)
  message(FATAL_ERROR "tools/linux_probe/linux_tree.py --cmake-list failed (${_linux_rc})")
endif()
include("${_linux_gen}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tools/linux_probe/linux_tree.py")

# --- how every object of ours is compiled --------------------------------------
# __cdecl as ms_abi (stage LA3's road, docs/linux-round.md "ms_abi verdict"):
# the asm texts are written to the Win64 convention, and one text serves both
# systems when every __cdecl function keeps it. __stdcall, WINAPI and
# STDMETHODCALLTYPE stay as DXVK-native's headers define them (empty), so the
# calls into DXVK and SDL keep System V. -D__stdcall= gives every file that
# empty __stdcall, also one that includes no DXVK header (the generated
# symbols.gen.h, the *_callees.h): clang ignores the keyword on x86-64 Linux
# and said so once per use, 6,574 of the build's -Wignored-attributes, so
# the code is the same and the warning stays on for every other attribute.
# DXVK's own `#define __stdcall` is the same empty text, so it redefines
# nothing. -fdeclspec: __declspec(naked) and the others. The same flags as
# tools/linux_probe/linux_tree.py's compile.
# -fno-pie: the launcher's (below), linked -no-pie. The ELF takes
# BOF3X_LINUX_ELF_COMPILE_OPTIONS instead.
# ms_abi is x86-64's: the Win64 rule is one of x86-64's two. ARM64 has one
# calling rule (AAPCS64), so there __cdecl is empty (docs/arm64-linux-round.md,
# A0-b; tools/linux_probe/linux_tree.py's NOT_X86 and the Pi's probe define it
# so), and the asm texts written to the Win64 rule are x86-64's arms alone.
# Any other processor stops here: each needs its own answer to this line and
# to the seams of the round doc's 1.3 (the task switch, the CPU context).
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
  set(_bof3x_cdecl "-D__cdecl=__attribute__((ms_abi))")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  set(_bof3x_cdecl "-D__cdecl=")
else()
  message(FATAL_ERROR "the Linux ELF is built for x86_64 (cmake/x86_64-linux.cmake) or aarch64 "
    "(cmake/aarch64-linux.cmake); CMAKE_SYSTEM_PROCESSOR is '${CMAKE_SYSTEM_PROCESSOR}', for which "
    "cmake/linux_target.cmake has no __cdecl (docs/arm64-linux-round.md, A0-b)")
endif()
set(BOF3X_LINUX_COMPILE_OPTIONS -fdeclspec "${_bof3x_cdecl}" -D__stdcall= -fno-pie)
# The ELF is based and position-independent (docs/wide-image-stage-c.md,
# WC1-x; docs/wide-image-round.md stage C step 1): no code of the image runs,
# so nothing reaches ours by rel32, and the program is linked PIE so that the
# loader places it above 4 GB, outside the low fence. -fPIE for what is linked
# into the ELF - bof3x, bof3x_os, bof3x_media; the launcher keeps the line
# above. Since stage D's WD1-l (docs/wide-image-stage-d.md) the Linux preset
# builds based and the narrow ELF is no longer built: BOF3X_BASED OFF here is
# a configure error, not another build.
if(NOT BOF3X_BASED)
  message(FATAL_ERROR "the Linux ELF is the based image since stage D (WD1-l, docs/wide-image-stage-d.md): "
    "configure with the linux-x86_64 or linux-aarch64 preset, or -DBOF3X_BASED=ON")
endif()
set(BOF3X_LINUX_ELF_COMPILE_OPTIONS -fdeclspec "${_bof3x_cdecl}" -D__stdcall= -fPIE)

# --- how the ELF is linked ------------------------------------------------------
# PIE, with no base of its own: see the target below. The narrow ELF's fixed
# link at 0x10000000 (-Ttext-segment or --image-base, stage LA2,
# docs/linux-round.md) went with it in stage D's WD2-k
# (docs/wide-image-stage-d.md). CheckLinkerFlag serves the link options below.
include(CheckLinkerFlag)

# --- DXVK-native's libraries (cmake/dxvk_native.cmake) --------------------------
# None in a build with BOF3X_D3D11 OFF (CMakeLists.txt): no header target, no library, nothing copied beside
# the ELF. A DXVK folder named for such a build is a contradiction, not a library left unused.
if(BOF3X_D3D11)
  include(cmake/dxvk_native.cmake)
  set(_bof3x_dxvk_headers bof3x_dxvk_headers)
else()
  if(BOF3X_DXVK_LIBDIR)
    message(FATAL_ERROR "BOF3X_DXVK_LIBDIR=${BOF3X_DXVK_LIBDIR} with BOF3X_D3D11=OFF: this build links no DXVK")
  endif()
  set(BOF3X_DXVK_LIBRARIES "")
  set(_bof3x_dxvk_headers "")
  message(STATUS "bof3x: BOF3X_D3D11 is OFF: no Direct3D 11, no DXVK; the SDL GPU backend is the renderer")
endif()

# --- the media decoders: src/media, as the Windows list's bof3x_media ----------
file(GLOB _linux_media CONFIGURE_DEPENDS RELATIVE "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src/media/*.cpp")
add_library(bof3x_media STATIC ${_linux_media})
target_include_directories(bof3x_media PRIVATE src)
target_compile_options(bof3x_media PRIVATE ${BOF3X_LINUX_ELF_COMPILE_OPTIONS})
target_compile_options(bof3x_os PRIVATE ${BOF3X_LINUX_ELF_COMPILE_OPTIONS})
# The seam's message box (os/dialog.h) is SDL3's where the build links SDL's
# video: both programs that take bof3x_os here do. Without this a Fatal on
# Linux wrote to stderr and the log alone (B2b's finding, wave B).
target_compile_definitions(bof3x_os PRIVATE BOF3X_OS_SDL)
target_link_libraries(bof3x_os PRIVATE ${BOF3X_SDL})

# --- bof3x, the ELF ---------------------------------------------------------------
add_executable(bof3x ${BOF3X_LINUX_SOURCES})
add_dependencies(bof3x bof3x_symbols bof3x_rebase)
target_include_directories(bof3x PRIVATE src third_party "${_gen_dir}")
target_compile_options(bof3x PRIVATE ${BOF3X_LINUX_ELF_COMPILE_OPTIONS})
target_compile_definitions(bof3x PRIVATE ${BOF3X_SDLGPU_DEFINE} ${BOF3X_D3D11_DEFINE})
# The based image (CMakeLists.txt, BOF3X_BASED; the only Linux ELF since
# stage D's WD1-l): linked PIE, with no base of its own: the kernel places it
# above 4 GB (readelf: type DYN, no LOAD segment's address below 4 GB), so the
# low fence [64 KB, 4 GB) holds nothing of ours. (WD2-e then keeps that base
# one from run to run: os::FixLoadAddress.)
target_compile_definitions(bof3x PRIVATE BOF3X_BASED=1)
# The room of ours (docs/based-image-design.md 5.1).
target_sources(bof3x PRIVATE src/common/window_room.cpp)
set_target_properties(bof3x PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_options(bof3x PRIVATE -pie)
# Every undefined name at once, not ld.lld's first 20: the list is wave B's
# work order (analysis/linux_link.tsv). GNU ld reports them all already.
check_linker_flag(CXX "-Wl,--error-limit=0" BOF3X_LINK_ERROR_LIMIT)
if(BOF3X_LINK_ERROR_LIMIT)
  target_link_options(bof3x PRIVATE -Wl,--error-limit=0)
endif()
# aarch64: the constants in a segment of their own, not in the code's. GNU ld
# for aarch64 puts .rodata in the R E segment by default (x86-64's binutils
# split them; ld.lld splits them on both), so a native build on the Pi gave
# bof3x two PT_LOADs, R E holding .text and .rodata, where the cross build's
# has them apart, and os::ModuleImage's "executable part" (the crash report's
# and task_census's "in our code") took a constant's address for code
# (PR #331, the Pi, 2026-12-06: readelf -lW; os_tests line 821). With the
# flag both linkers give the same kinds of segment. x86-64's link line is
# unchanged.
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  check_linker_flag(CXX "-Wl,-z,separate-code" BOF3X_LINK_SEPARATE_CODE)
  if(NOT BOF3X_LINK_SEPARATE_CODE)
    message(FATAL_ERROR "the aarch64 link wants -Wl,-z,separate-code (the constants out of the code's segment) "
      "and this linker refuses it")
  endif()
  target_link_options(bof3x PRIVATE -Wl,-z,separate-code)
endif()
target_link_libraries(bof3x PRIVATE bof3x_media ${_bof3x_dxvk_headers} ${BOF3X_SDL} bof3x_os ${BOF3X_DXVK_LIBRARIES}
  rl_achievements    # IDEAS I76: Recomp Achievements (cmake/rl_achievements.cmake)
  bof3x_overlay_text)   # the notices' text (cmake/overlay_text.cmake)

# --- the three libraries beside the ELF (wave B, B1; the owner's call 3 of
# 2026-11-20) -------------------------------------------------------------------
# SDL3 is shared off Windows (CMakeLists.txt, BOF3X_SDL): DXVK-native opens
# "libSDL3.so.0" by name, so the ELF and DXVK must find one file. Both are
# found beside the ELF: RUNPATH $ORIGIN (the ELF's NEEDED names are the
# libraries' sonames - libSDL3.so.0, libdxvk_d3d11.so.0, libdxvk_dxgi.so.0 -
# and DXVK's dlopen of libSDL3.so.0 finds the copy the ELF has loaded
# already, by its soname). The build copies each library under its soname
# into the build folder, beside bof3x and bof3x-launcher, which is the
# tarball's layout (call 5 of section 6).
set_target_properties(bof3x PROPERTIES BUILD_RPATH "\$ORIGIN" INSTALL_RPATH "\$ORIGIN"
                      BUILD_WITH_INSTALL_RPATH ON)
# RUNPATH, not the older RPATH: LD_LIBRARY_PATH may still override it.
check_linker_flag(CXX "-Wl,--enable-new-dtags" BOF3X_LINK_NEW_DTAGS)
if(BOF3X_LINK_NEW_DTAGS)
  target_link_options(bof3x PRIVATE -Wl,--enable-new-dtags)
endif()
add_custom_command(TARGET bof3x POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
          "$<TARGET_FILE_DIR:bof3x>/$<TARGET_SONAME_FILE_NAME:SDL3::SDL3-shared>"
  COMMENT "Copying libSDL3.so.0 beside bof3x"
  VERBATIM)
foreach(_lib ${BOF3X_DXVK_LIBRARIES})
  # An imported library: its file, and its soname (libdxvk_<x>.so.0), read
  # from the file by the copy step's own name.
  add_custom_command(TARGET bof3x POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:${_lib}>"
            "$<TARGET_FILE_DIR:bof3x>/$<TARGET_FILE_NAME:${_lib}>.0"
    COMMENT "Copying $<TARGET_FILE_NAME:${_lib}>.0 beside bof3x"
    VERBATIM)
endforeach()

# --- the launcher, bof3x-launcher (docs/launcher-portable.md, stages P1 to P6) ---
# The same sources as on Windows (BOF3X_LAUNCHER_SOURCES, CMakeLists.txt),
# compiled as the ELF's are: the seam's library is built with these options,
# and a caller of it must agree on __cdecl.
add_executable(bof3x_launcher ${BOF3X_LAUNCHER_SOURCES})
add_dependencies(bof3x_launcher bof3x_symbols bof3x_suites)
target_include_directories(bof3x_launcher PRIVATE src third_party "${_gen_dir}")
target_compile_options(bof3x_launcher PRIVATE ${BOF3X_LINUX_COMPILE_OPTIONS})
# BOF3X_D3D11=0 when the build has no Direct3D 11: the launcher asks DXVK nothing and greys the entry.
target_compile_definitions(bof3x_launcher PRIVATE ${BOF3X_D3D11_DEFINE})
set_target_properties(bof3x_launcher PROPERTIES POSITION_INDEPENDENT_CODE OFF OUTPUT_NAME "bof3x-launcher")
target_link_options(bof3x_launcher PRIVATE -no-pie)
if(BOF3X_LINK_SEPARATE_CODE)  # aarch64 alone: the constants out of the code's segment, as bof3x's link above
  target_link_options(bof3x_launcher PRIVATE -Wl,-z,separate-code)
endif()
target_link_libraries(bof3x_launcher PRIVATE bof3x_imgui ${BOF3X_SDL} bof3x_os)
# RUNPATH $ORIGIN, as bof3x's: the launcher finds the libSDL3.so.0 beside it.
set_target_properties(bof3x_launcher PROPERTIES BUILD_RPATH "\$ORIGIN" INSTALL_RPATH "\$ORIGIN"
                      BUILD_WITH_INSTALL_RPATH ON)
if(BOF3X_LINK_NEW_DTAGS)
  target_link_options(bof3x_launcher PRIVATE -Wl,--enable-new-dtags)
endif()
# The Jukebox's names beside it (stage P5), as CMakeLists.txt copies them for
# the Windows launcher: edit data/music-names.tsv, not the copy.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/music-names.tsv"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/data/music-names.tsv" "${CMAKE_BINARY_DIR}/music-names.tsv"
  DEPENDS "${CMAKE_SOURCE_DIR}/data/music-names.tsv"
  VERBATIM)
add_custom_target(bof3x_music_names DEPENDS "${CMAKE_BINARY_DIR}/music-names.tsv")
add_dependencies(bof3x_launcher bof3x_music_names)
# The save editor's reference names beside it (stage P5), as CMakeLists.txt copies them on Windows.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/save-names.tsv"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/data/save-names.tsv" "${CMAKE_BINARY_DIR}/save-names.tsv"
  DEPENDS "${CMAKE_SOURCE_DIR}/data/save-names.tsv"
  VERBATIM)
add_custom_target(bof3x_save_names DEPENDS "${CMAKE_BINARY_DIR}/save-names.tsv")
add_dependencies(bof3x_launcher bof3x_save_names)

# --- every object, no link (as CMakeLists.txt's bof3x_compile on Windows) --------
add_custom_target(bof3x_compile
  DEPENDS $<TARGET_OBJECTS:bof3x> $<TARGET_OBJECTS:bof3x_media> $<TARGET_OBJECTS:bof3x_os> $<TARGET_OBJECTS:SDL3-shared>)
