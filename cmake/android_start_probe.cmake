# The start probe's libmain.so (docs/android-round.md 1.3, seams 2 to 5; unit
# N1-so): BOF3X_ANDROID_MAIN=start_probe, android/app's startProbe flavour.
# cmake/android_target.cmake includes this after add_library(main ...) with
# android/native/start_probe.cpp as its first source.
#
# The game's real start - src/hook/android_start.cpp, the launcher's five
# files of the one-process start, the log and the os layer - with the probe's
# stand-ins for the rest of the game (android/native/start_probe.cpp). The
# probe's first constructor (start_probe_window.cpp) is the last source on
# purpose: the constructor's priority, not the link order, puts it first, and
# tools/android_init_order.py reads the linked library to say so.

set(_bof3x_root "${CMAKE_CURRENT_LIST_DIR}/..")
find_program(BOF3X_PYTHON NAMES python python3 REQUIRED)

# The two generated headers the launcher's files include (CMakeLists.txt makes
# them the same way for the desktop builds): symbols.gen.h (exe_image.cpp)
# and suites.gen.h (config.cpp, suites.cpp).
set(_bof3x_gen "${CMAKE_BINARY_DIR}/gen")
set(_bof3x_gen_symbols "${_bof3x_gen}/bof3/symbols.gen.h")
set(_bof3x_gen_addrs "${_bof3x_gen}/bof3/symbol_addrs.gen.h")
set(_bof3x_gen_bind "${_bof3x_gen}/bof3/bind.gen.h")
set(_bof3x_gen_region "${_bof3x_gen}/bof3/region_table.gen.h")
set(_bof3x_gen_suites "${_bof3x_gen}/launcher/suites.gen.h")
add_custom_command(
  OUTPUT "${_bof3x_gen_symbols}" "${_bof3x_gen_addrs}" "${_bof3x_gen_bind}" "${_bof3x_gen_region}"
  COMMAND "${BOF3X_PYTHON}" "${_bof3x_root}/tools/gen_symbols.py"
          --toml "${_bof3x_root}/symbols.toml" --out "${_bof3x_gen_symbols}" --bind-out "${_bof3x_gen_bind}"
  DEPENDS "${_bof3x_root}/symbols.toml" "${_bof3x_root}/tools/gen_symbols.py"
  WORKING_DIRECTORY "${_bof3x_root}"
  COMMENT "Generating bof3/symbols.gen.h from symbols.toml"
  VERBATIM)
add_custom_command(
  OUTPUT "${_bof3x_gen_suites}"
  COMMAND "${BOF3X_PYTHON}" "${_bof3x_root}/tools/suites.py" gen --out "${_bof3x_gen_suites}"
  DEPENDS "${_bof3x_root}/recipes/suites.toml" "${_bof3x_root}/recipes/opt.toml" "${_bof3x_root}/tools/suites.py"
  WORKING_DIRECTORY "${_bof3x_root}"
  COMMENT "Generating launcher/suites.gen.h from recipes/suites.toml"
  VERBATIM)

target_sources(main PRIVATE
  "${_bof3x_gen_addrs}"
  "${_bof3x_gen_symbols}"
  "${_bof3x_gen_suites}"
  "${_bof3x_root}/src/hook/android_start.cpp"
  "${_bof3x_root}/src/hook/log.cpp"
  "${_bof3x_root}/src/launcher/config.cpp"
  "${_bof3x_root}/src/launcher/mods_config.cpp"
  "${_bof3x_root}/src/launcher/page_state.cpp"
  "${_bof3x_root}/src/launcher/presets.cpp"
  "${_bof3x_root}/src/launcher/start.cpp"
  "${_bof3x_root}/src/launcher/suites.cpp"
  "${_bof3x_root}/src/launcher/exe_image.cpp"
  "${_bof3x_root}/src/launcher/save/finds.cpp"
  "${_bof3x_root}/src/common/home.cpp"
  "${_bof3x_root}/src/common/sha256.cpp"
  "${_bof3x_root}/src/common/exe_data_image.cpp"
  "${_bof3x_root}/src/common/cache_manifest.cpp"
  "${_bof3x_root}/src/input/bindings.cpp"
  "${_bof3x_root}/src/input/function_keys.cpp"
  "${_bof3x_root}/src/os/file.cpp"
  "${_bof3x_root}/src/os/posix/addr_window.cpp"
  "${_bof3x_root}/src/os/posix/case_fold.cpp"
  "${_bof3x_root}/src/os/posix/clock.cpp"
  "${_bof3x_root}/src/os/posix/dialog.cpp"
  "${_bof3x_root}/src/os/posix/env.cpp"
  "${_bof3x_root}/src/os/posix/event.cpp"
  "${_bof3x_root}/src/os/posix/file.cpp"
  "${_bof3x_root}/src/os/posix/find.cpp"
  "${_bof3x_root}/src/os/posix/heap.cpp"
  "${_bof3x_root}/src/os/posix/memory.cpp"
  "${_bof3x_root}/src/os/posix/module.cpp"
  "${_bof3x_root}/src/os/posix/named_event.cpp"
  "${_bof3x_root}/src/os/posix/narrow_open.cpp"
  "${_bof3x_root}/src/os/posix/out_file.cpp"
  "${_bof3x_root}/src/os/posix/path_file.cpp"
  "${_bof3x_root}/src/os/posix/process.cpp"
  "${_bof3x_root}/src/os/posix/running.cpp"
  "${_bof3x_root}/src/os/posix/stream.cpp"
  "${_bof3x_root}/src/os/posix/thread_start.cpp"
  "${_bof3x_root}/src/os/posix/wide_file.cpp"
  "${_bof3x_root}/src/os/posix/wide_text.cpp"
  "${_bof3x_root}/src/os/posix/window_key.cpp"
  "${_bof3x_root}/android/native/start_probe_window.cpp")
target_include_directories(main PRIVATE "${_bof3x_root}/src" "${_bof3x_root}/third_party" "${_bof3x_gen}")
# The flags of the game's Linux build that the start's files are written for
# (CMakeLists.txt; tools/linux_probe/linux_tree.py compiles them the same
# way): no Direct3D, the based build, the Windows calling-convention words
# empty.
target_compile_definitions(main PRIVATE BOF3X_BASED=1 BOF3X_D3D11=0 __cdecl= __stdcall=)
target_compile_options(main PRIVATE -std=c++20 -fdeclspec -fsigned-char -ffp-contract=off -fno-strict-aliasing)
# tools/android_init_order.py reads the dynamic relocations: no packed (APS2)
# ones.
target_link_options(main PRIVATE -Wl,--pack-dyn-relocs=none)
