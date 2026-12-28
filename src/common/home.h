// The install's home folder (docs/install-sources.md): the one place a
// player's install keeps what the launcher makes - game\ (the game folder the
// Sources page lays out), cache\ (the importer's cache), sources.toml (the
// ordered list of the player's sources) and runtime\ (the importer and the
// Python it runs on, in a release). The log, crash dumps, screenshots,
// bof3x.ini and bof3x.window already live beside the launcher and the DLL,
// which is the home by default, so they need no change.
//
// Every older way of naming a folder still wins over the home's default:
// --game and BOF3_GAME_DIR, BOF3X_CACHE and the ini's cache=. In a source
// checkout the launcher sits in build\, which holds no game\ or cache\, so
// the defaults there are what they were (./bof3 and no cache).
#pragma once

#include <string>

namespace bof3x {

// BOF3X_HOME when the environment sets it, else the folder of the running
// executable (the launcher's; the release keeps everything beside it). No
// trailing separator. Empty only when Windows cannot say where we run.
// On Android the program is the system's app_process64, whose folder is not
// ours: there the second answer is AndroidHome(), and HomeDir is never empty.
// On macOS (docs/macos-round.md seam 15, call 3) the program is in an app
// bundle, which is not written to: after BOF3X_HOME come RECOMPLAUNCHER_DATA
// (RecompLauncher's data folder) and then ~/Library/Application Support/bof3x,
// and the folder is made when it is not there; empty only with no HOME. The
// files the program's folder holds on Windows and Linux - bof3x.ini,
// bof3x.log, bof3x.window, the F11 frames - are the home's there, as on
// Android (docs/recomplauncher-round.md W.3, item 5).
std::wstring HomeDir();

// The folder where writable engine files live (bof3x.ini, bof3x.log,
// bof3x.window, F11 frames, and the SDL icon cache). On Android and macOS the
// program's own folder is read-only (libmain.so, bof3x.app), so this returns
// HomeDir(). On Windows and Linux this returns the folder of the module
// holding `module_inside`, or of the running executable when `module_inside`
// is null. Empty when the path cannot be determined.
std::wstring WritableDir(const void* module_inside = nullptr);

#if defined(__ANDROID__)
// The home on Android (docs/android-round.md, call 3; seam 8): the app's own
// external files folder, Context.getExternalFilesDir(null), as
// SDL_GetAndroidExternalStoragePath gives it - for example
// /storage/emulated/0/Android/data/<app id>/files. adb reaches it and no
// permission is needed; the player copies an install made on a computer into
// it. The system makes the folder when it is asked for.
//
// For the start (src/hook/android_start.cpp) to call once SDL_main runs, on
// any thread (SDL attaches the calling thread to the Java VM), before the log
// is opened: the start sets BOF3X_HOME to it, and then opens the log there.
// Not from an initialiser that runs when the library loads: SDL knows the
// activity only from SDLActivity.onCreate's nativeSetupJNI on. A Fatal (it
// reaches logcat: the log is not open yet) when SDL gives no folder or the
// folder cannot be written.
std::wstring AndroidHome();

// The sentence that stops a start whose home holds no install (call 4), for
// the player, in Simplified Technical English; empty when the home holds one:
// <home>/game with a DAT folder (HomeGameDefault) and <home>/cache with
// manifest.toml (HomeCacheDefault). The start shows it with its StartDie.
std::wstring AndroidNoInstall(const std::wstring& home);
#endif

// <home>\game when it holds a DAT folder (an install the Sources page laid
// out), else empty.
std::wstring HomeGameDefault();

// <home>\cache when it holds manifest.toml (a cache the importer built),
// else empty.
std::wstring HomeCacheDefault();

// The PC folder this home plays in place (docs/exe-retire-round.md X3, X6):
// the path of the first [[source]] row of <home>\sources.toml
// (tools/player_sources.py save_sources) that says `play_in_place = true`,
// or empty. Whether it is a game folder is the caller's to ask
// (InstallGameFolder): launcher/start.cpp StartFindGame takes it after
// HomeGameDefault. The path is a basic string as json.dumps writes it: \" and
// \\ are read, and a row with any other escape is not taken (a Windows path
// holds no control character); a relative path is the home's.
std::wstring HomeInPlaceFolder();

}  // namespace bof3x
