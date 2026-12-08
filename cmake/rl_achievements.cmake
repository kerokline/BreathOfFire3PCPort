# Recomp Achievements' library (IDEAS I76; docs/retroachievements-feasibility.md
# 5a, docs/THIRD_PARTY.md section 9, docs/achievements-recomp.md).
# Fetched at configure time as Dear ImGui is, pinned to the commit whose
# licence was read (Recomp Achievements License 1.0 at 89f4c47b, 2026-12-08):
# a later commit may change the terms. Its own build file (sdk/) makes the
# static library rl_achievements, with rcheevos and cJSON (both MIT) inside.
# RetroAchievements' part stays off (RL_ACH_RETROACHIEVEMENTS, its default):
# that client is a later round. Included by CMakeLists.txt (Windows and
# Linux, before the project's add_compile_options) and by
# cmake/android_game.cmake; the game links rl_achievements
# (src/game/achievements/achievements.cpp is the one file that includes it).
FetchContent_Declare(rl_achievements
  GIT_REPOSITORY https://github.com/elripalda/RecompAchievements.git
  GIT_TAG 89f4c47bbf52bdb0e786273b970b51e8d3a5c075
  SOURCE_SUBDIR sdk)
set(RL_ACH_RETROACHIEVEMENTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(rl_achievements)
