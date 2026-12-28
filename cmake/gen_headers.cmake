# The generated headers every build of the game compiles against (moved here
# from CMakeLists.txt in wave N2 of docs/android-round.md, so that the
# Android build, which leaves CMakeLists.txt before this point, makes them
# by the same commands): symbols.gen.h, symbol_addrs.gen.h, bind.gen.h,
# region_table.gen.h, rebase.gen.h, suites.gen.h and version.gen.h, under
# ${CMAKE_BINARY_DIR}/gen (_gen_dir), with the targets bof3x_symbols,
# bof3x_rebase and bof3x_suites. Wants BOF3X_VERSION_TAG set (version.gen.h).

# --- symbols.toml -> bof3/symbols.gen.h -------------------------------------
# Anaconda's `python` on this machine; any 3.11+ works (tomllib).
find_program(BOF3X_PYTHON NAMES python python3 REQUIRED)
set(_gen_dir "${CMAKE_BINARY_DIR}/gen")
configure_file(src/version.h.in "${_gen_dir}/version.gen.h" @ONLY)
set(_gen_hdr "${_gen_dir}/bof3/symbols.gen.h")
# symbol_addrs.gen.h beside it: pure-constant addresses, counts and element
# sizes for consumers like src/launcher/exe_image.cpp (no macros, no __stdcall).
set(_addrs_hdr "${_gen_dir}/bof3/symbol_addrs.gen.h")
# bind.gen.h beside it: the bind table src/hook/bind.cpp alone includes
# (docs/relocatable-image-design.md 4.1).
set(_bind_hdr "${_gen_dir}/bof3/bind.gen.h")
# region_table.gen.h beside it: the region table (tools/region_table.py,
# docs/region-table.md), which src/hook/region_table.cpp checks at start-up.
# gen_symbols.py writes it on every run, from the files below as well.
set(_region_hdr "${_gen_dir}/bof3/region_table.gen.h")
add_custom_command(
  OUTPUT "${_gen_hdr}" "${_addrs_hdr}" "${_bind_hdr}" "${_region_hdr}"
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
add_custom_target(bof3x_symbols DEPENDS "${_gen_hdr}" "${_addrs_hdr}" "${_bind_hdr}" "${_region_hdr}")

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
