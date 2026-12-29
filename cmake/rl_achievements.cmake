# Recomp Achievements' library (IDEAS I76; docs/retroachievements-feasibility.md
# 5a, docs/THIRD_PARTY.md section 9, docs/achievements-recomp.md).
# Fetched at configure time as Dear ImGui is, pinned to the commit whose
# licence was read (Recomp Achievements License 1.0 at 89f4c47b, 2026-12-08):
# a later commit may change the terms. Its own build file (sdk/) makes the
# static library rl_achievements, with rcheevos and cJSON (both MIT) inside.
# RetroAchievements' part is on (RL_ACH_RETROACHIEVEMENTS: rcheevos' client,
# api and hash parts, WinHTTP on Windows; docs/achievements-round.md stage C),
# but for Android, where the library has no HTTP of its own (rl_ra_set_http)
# and none is written yet. Included by CMakeLists.txt (Windows and
# Linux, before the project's add_compile_options) and by
# cmake/android_game.cmake; the game links rl_achievements
# (src/game/achievements/achievements.cpp is the one file that includes it).
FetchContent_Declare(rl_achievements
  GIT_REPOSITORY https://github.com/elripalda/RecompAchievements.git
  GIT_TAG 89f4c47bbf52bdb0e786273b970b51e8d3a5c075
  SOURCE_SUBDIR sdk)
if(ANDROID)
  set(RL_ACH_RETROACHIEVEMENTS OFF CACHE BOOL "" FORCE)
else()
  set(RL_ACH_RETROACHIEVEMENTS ON CACHE BOOL "" FORCE)
endif()
FetchContent_MakeAvailable(rl_achievements)
if(NOT WIN32)
  set_target_properties(rl_achievements PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
