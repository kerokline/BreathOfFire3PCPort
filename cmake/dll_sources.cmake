# The injected DLL's source list (CMakeLists.txt, "the injected DLL"), in link
# order: sets _dll_sources. One list for both widths and the source of every
# other system's list: cmake/linux_target.cmake and cmake/android_game.cmake
# turn it into theirs with tools/linux_probe/linux_tree.py --cmake-list. Moved
# here from CMakeLists.txt (wave N2 of docs/android-round.md) so that the
# Android build, which leaves CMakeLists.txt before the DLL's part, reads the
# same list and does not copy it. Wants BOF3X_GAME_SOURCES
# (cmake/game_sources.cmake) set first.
set(_dll_sources
  src/hook/dllmain.cpp
  src/hook/host.cpp
  src/hook/host_win32.cpp
  src/hook/exe_host.cpp
  src/hook/exe_host_common.cpp
  src/hook/exe_file.cpp
  src/hook/exe_icon_sdl.cpp
  src/hook/exe_icon_picture.cpp
  src/hook/code_bytes.cpp
  src/common/sha256.cpp
  src/common/exe_data_image.cpp
  src/common/file_token.cpp
  src/common/cache_manifest.cpp
  src/common/home.cpp
  src/common/notice_queue.cpp
  src/hook/bind.cpp
  src/hook/detour.cpp
  src/hook/behaviour.cpp
  src/hook/exe_image.cpp
  src/hook/exe_own.cpp
  src/hook/calltrace.cpp
  src/hook/gapwatch.cpp
  src/hook/input_script.cpp
  src/hook/statehash.cpp
  src/hook/wav_dump.cpp
  src/hook/stallwatch.cpp
  src/hook/snapshot.cpp
  src/hook/snapshot_selftest.cpp
  src/hook/region_table.cpp
  src/hook/draw_order.cpp
  src/hook/write_watch.cpp
  src/hook/stp_census.cpp
  src/hook/task_census.cpp
  src/hook/task_guard.cpp
  src/hook/crash.cpp
  src/hook/memory_refused.cpp
  # The fault catcher and the stack watch per system (docs/linux-round.md
  # LB7): these two on Windows; crash_posix.cpp and stackwatch_posix.cpp take
  # their places in the Linux build's list (cmake/linux_target.cmake).
  src/hook/crash_win32.cpp
  src/hook/stackwatch_win32.cpp
  src/hook/log.cpp
  src/hook/inject_all.cpp
  ${BOF3X_GAME_SOURCES}
  src/hook/bof3x.rc)
# calltrace.cpp arms Capcom's 32-bit .text in hosted mode (BOF3.exe) and is
# never used on 64-bit builds, where RefuseHostedSwitches stops BOF3X_CALLTRACE.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  list(REMOVE_ITEM _dll_sources src/hook/calltrace.cpp)
endif()
