# The game as libmain.so (docs/android-round.md 1.3, seam 2; section 10.3;
# wave N2): BOF3X_ANDROID_MAIN=game, android/app's game flavour.
# cmake/android_target.cmake includes this after add_library(main SHARED
# src/hook/android_start.cpp), the start of section 8.4.
#
# What libmain.so holds, and where each list comes from (none is copied here):
#   the game          the Linux ELF's list with no Direct3D 11:
#                     tools/linux_probe/linux_tree.py --cmake-list ... --no-d3d11
#                     over the DLL's list (cmake/dll_sources.cmake, with
#                     cmake/game_sources.cmake), as cmake/linux_target.cmake
#                     makes bof3x's; and window_room.cpp, the based image's
#                     room, which that file adds by hand as well
#   the start         linux_tree.py's ANDROID_ONLY (android_start.cpp, the
#                     main source) and the launcher's files of the one-process
#                     start (section 8.4: config.cpp, start.cpp, suites.cpp,
#                     exe_image.cpp, save/finds.cpp, common/home.cpp)
#   the os layer      bof3x_os, src/os's own list (src/os/CMakeLists.txt)
#   the decoders      bof3x_media, src/media/*.cpp, as on Linux
#   the headers       cmake/gen_headers.cmake, the desktop's commands
#
# The flags are the Linux ELF's (cmake/linux_target.cmake) and section 10.3's:
# the based image, BOF3X_D3D11=0, BOF3X_SDLGPU=1; __cdecl as ms_abi on x86-64
# (the asm texts are written to the Win64 rule) and empty on AArch64.
# The link: -Bsymbolic, so the asm's PC-relative references to the game's own
# globals (Bof3_ImageAt, Bof3_Window, SoundRest_g, StackWatch_Armed,
# Task_FrameDepth) bind inside the library and need no text relocation; no
# packed relocations, which tools/android_init_order.py refuses; and that
# check run on the linked, unstripped library as a step of the build.

# CMAKE_SOURCE_DIR is the repository (CMakeLists.txt; cmake/game_sources.cmake
# reads it so too).
set(_bof3x_root "${CMAKE_SOURCE_DIR}")

# The processor's calling rule for __cdecl, as cmake/linux_target.cmake's.
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
  set(_bof3x_cdecl "-D__cdecl=__attribute__((ms_abi))")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  set(_bof3x_cdecl "-D__cdecl=")
else()
  message(FATAL_ERROR "the Android game is built for x86_64 or aarch64; CMAKE_SYSTEM_PROCESSOR is "
    "'${CMAKE_SYSTEM_PROCESSOR}', for which cmake/android_game.cmake has no __cdecl")
endif()
# The options CMakeLists.txt gives every target of ours (the Android build
# leaves that file before them), then the ELF's.
set(_bof3x_options -Wall -Wextra -Werror=return-type -falign-functions=16 -fno-strict-aliasing
    -ffp-contract=off -fsigned-char -fdeclspec "${_bof3x_cdecl}" -D__stdcall=)
# C++20, as CMakeLists.txt sets it for the desktop's targets: here for the two
# libraries made below, and on main, made before this file, by its property.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_target_properties(main PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

# --- the generated headers --------------------------------------------------------
set(BOF3X_VERSION_TAG "v${PROJECT_VERSION}" CACHE STRING "The release tag stamped into the binaries' ProductVersion")
include("${_bof3x_root}/cmake/gen_headers.cmake")

# --- the lists ----------------------------------------------------------------------
include("${_bof3x_root}/cmake/game_sources.cmake")
include("${_bof3x_root}/cmake/dll_sources.cmake")
list(FILTER _dll_sources EXCLUDE REGEX "_fuzz\\.cpp$")   # the 64-bit list (CMakeLists.txt, no hosted build)
set(_android_in "${CMAKE_BINARY_DIR}/gen/linux_sources_windows.txt")
set(_android_gen "${CMAKE_BINARY_DIR}/gen/linux_sources.gen.cmake")
string(REPLACE ";" "\n" _android_in_text "${_dll_sources}")
file(WRITE "${_android_in}" "${_android_in_text}\n")
execute_process(
  COMMAND "${BOF3X_PYTHON}" "${_bof3x_root}/tools/linux_probe/linux_tree.py" --cmake-list "${_android_in}" "${_android_gen}" --no-d3d11
  WORKING_DIRECTORY "${_bof3x_root}"
  RESULT_VARIABLE _android_rc)
if(NOT _android_rc EQUAL 0)
  message(FATAL_ERROR "tools/linux_probe/linux_tree.py --cmake-list failed (${_android_rc})")
endif()
include("${_android_gen}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_bof3x_root}/tools/linux_probe/linux_tree.py")

# The launcher's files of the one-process start (section 8.4), as
# cmake/android_start_probe.cmake takes them; some are in the game's list
# already (sha256, cache_manifest, bindings), and a file is compiled once.
set(_android_start_sources
  src/launcher/config.cpp
  src/launcher/start.cpp
  src/launcher/suites.cpp
  src/launcher/exe_image.cpp
  src/launcher/save/finds.cpp
  src/common/home.cpp
  src/common/window_room.cpp)
set(_android_sources ${BOF3X_LINUX_SOURCES} ${_android_start_sources})
list(REMOVE_DUPLICATES _android_sources)
list(LENGTH _android_sources _android_count)
message(STATUS "bof3x Android: libmain.so is the game, ${_android_count} source files and android_start.cpp")

# --- the os layer and the decoders ---------------------------------------------------
add_subdirectory("${_bof3x_root}/src/os" "${CMAKE_BINARY_DIR}/src/os")
target_compile_options(bof3x_os PRIVATE ${_bof3x_options})
set_target_properties(bof3x_os PROPERTIES POSITION_INDEPENDENT_CODE ON)
# The seam's message box is SDL3's (os/dialog.h), as on Linux.
target_compile_definitions(bof3x_os PRIVATE BOF3X_OS_SDL)
target_link_libraries(bof3x_os PRIVATE SDL3::SDL3-shared log)
file(GLOB _android_media CONFIGURE_DEPENDS "${_bof3x_root}/src/media/*.cpp")
add_library(bof3x_media STATIC ${_android_media})
target_include_directories(bof3x_media PRIVATE "${_bof3x_root}/src")
target_compile_options(bof3x_media PRIVATE ${_bof3x_options})
set_target_properties(bof3x_media PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- libmain.so ------------------------------------------------------------------------
list(TRANSFORM _android_sources PREPEND "${_bof3x_root}/")
target_sources(main PRIVATE ${_android_sources})
add_dependencies(main bof3x_symbols bof3x_rebase bof3x_suites)
target_include_directories(main PRIVATE "${_bof3x_root}/src" "${_bof3x_root}/third_party" "${_gen_dir}")
target_compile_options(main PRIVATE ${_bof3x_options})
target_compile_definitions(main PRIVATE BOF3X_BASED=1 BOF3X_SDLGPU=1 BOF3X_D3D11=0)
target_link_options(main PRIVATE -Wl,-Bsymbolic -Wl,--pack-dyn-relocs=none -Wl,--error-limit=0)
# IDEAS I76: Recomp Achievements (cmake/rl_achievements.cmake); on Android the library reads
# RL_SESSION from the intent that opened the app, through SDL's activity.
include("${_bof3x_root}/cmake/rl_achievements.cmake")
# The notices' text: Droid Sans and stb_truetype (docs/achievements-round.md D-2).
include("${_bof3x_root}/cmake/overlay_text.cmake")
target_compile_options(bof3x_overlay_text PRIVATE ${_bof3x_options})
target_link_libraries(main PRIVATE bof3x_media bof3x_os rl_achievements bof3x_overlay_text)

# The order of the start (seam 3): the window's constructor first among ours,
# read off the linked library before Gradle strips the APK's copy.
add_custom_command(TARGET main POST_BUILD
  COMMAND "${BOF3X_PYTHON}" "${_bof3x_root}/tools/android_init_order.py" "$<TARGET_FILE:main>"
  COMMENT "tools/android_init_order.py: the window's constructor is the first of ours"
  VERBATIM)
