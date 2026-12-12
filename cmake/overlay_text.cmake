# The game's notice text (docs/achievements-round.md stage D, step D-2):
# src/render/text_face.cpp as the static library bof3x_overlay_text, with
# Droid Sans built in as bytes (tools/embed_file.py; the launcher's text font,
# Apache 2.0, docs/THIRD_PARTY.md section 6) and stb_truetype's header from
# Dear ImGui's tree (imstb_truetype.h). The game links it on every system:
# CMakeLists.txt (Windows), cmake/linux_target.cmake, cmake/android_game.cmake.
# A library of its own so that the third party's header and the font's bytes
# reach one file, and the game's own sources include neither.
#
# Wants BOF3X_PYTHON (cmake/gen_headers.cmake) and _gen_dir.
include("${CMAKE_CURRENT_LIST_DIR}/imgui_source.cmake")
get_filename_component(_overlay_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(_overlay_font "${_gen_dir}/render/overlay_font.gen.cpp")
add_custom_command(OUTPUT "${_overlay_font}"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${_gen_dir}/render"
  COMMAND "${BOF3X_PYTHON}" "${_overlay_root}/tools/embed_file.py" "${_overlay_font}"
          kOverlayTextFont "${imgui_SOURCE_DIR}/misc/fonts/DroidSans.ttf"
  DEPENDS "${_overlay_root}/tools/embed_file.py" "${imgui_SOURCE_DIR}/misc/fonts/DroidSans.ttf"
  COMMENT "Generating render/overlay_font.gen.cpp"
  VERBATIM)
add_library(bof3x_overlay_text STATIC "${_overlay_root}/src/render/text_face.cpp" "${_overlay_font}")
target_include_directories(bof3x_overlay_text PRIVATE "${_overlay_root}/src" "${imgui_SOURCE_DIR}")
set_target_properties(bof3x_overlay_text PROPERTIES POSITION_INDEPENDENT_CODE ON)
