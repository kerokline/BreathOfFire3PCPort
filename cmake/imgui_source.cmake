# Dear ImGui's source tree, fetched at configure time and pinned to a release
# tag (MIT; docs/THIRD_PARTY.md section 6). It has no build file of its own, so
# this only puts the tree at ${imgui_SOURCE_DIR}. Two users: the drawn
# launcher's library (CMakeLists.txt, bof3x_imgui) and the game's notice text
# (cmake/overlay_text.cmake: the font file and stb_truetype's header).
include(FetchContent)
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.92.9b
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
