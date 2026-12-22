# Breath of Fire III — PC Port

<a href="https://recomplauncher.com/game/breathoffire3pcport"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

<!-- game-art -->
<p align="center"><img width="424" height="240" alt="Widescreen Start Page" src="docs/images/widescreenIntro.png" /></p>
<p align="center"><img width="560" height="240" alt="Ending Ultrawide Frame" src="docs/images/ultrawideEnding.png" /></p>


A renovation / overhaul of the 2001 Chinese PC port of *Breath of Fire III*:
fix its bugs, modernize its platform, and consolidate QOL features that
people have been adding over the years (simple cheats, difficulty mods, etc.)

> **Status: Decompilations efforts are effectively completed. The original 
> port's BOF3.exe has been replaced by our own `bof3x.exe`, which loads the 
> game with no code of Capcom's, only art and data assets. All that remains is testing.
> (state 3, [`docs/state3-build.md`](docs/state3-build.md)). 
>
> The game can be installed from the 2001 PC port, from a PlayStation disc alone, 
> or from a PSP disc alone, and is playable in English, French, German and Japanese.
>
> This doc is mostly hand-written and edited now to keep it readable - the AI written 
> status is kept in [`docs/STATUS.md`](docs/STATUS.md); every document
> is indexed in [`docs/README.md`](docs/README.md); every deliberate change to
> the game is in [`docs/DIVERGENCE.md`](docs/DIVERGENCE.md). 

<!-- game-art -->
<p align="center"><img width="560" height="240" alt="Ultrawide Mural" src="docs/images/ultrawideMural.png" /></p>
<!-- /game-art -->

## Website and Wiki

The site is at https://kerokline.github.io/bof3x/ - it has install guides for Windows, 
Linux and Android, a list of features, modding info, and my documentation of the PC port's
DAT files. It also links to the other Breath of Fire III wikis.

## Let's Play

To demo some of the new features and show the game in action, I'm recording a Let's Play
you can watch it on YouTube here -> https://www.youtube.com/playlist?list=PLRBLYnUHFNoM

## Highlights

Here's a non-exhaustive list of the things that have changed ->

- **Install From What You Own**: the importer builds one game asset cache from any
  mix of the PC port, the PlayStation discs, and the PSP discs. A PlayStation disc 
  alone or a PSP disc alone is a complete install, with no PC files at all.
- **Localizations**: the game uses the scripts of the copy you install it from. Most
  of my time has been spent on English testing, a little on Japanese, and lots of
  automated testing on the Chinese. If you have multiple installs, the localization
  choice is a dropdown in the launcher.
- **Music**: when available, the game uses the PlayStation's own sequenced music
  played by a rebuilt synthesizer. You can also choose the PSP's audio or the PC's
  audio by dropdowns in the launcher. There's also a...
- **A Jukebox** in the launcher! I matched the songs to their names in the OST
  for easy searching.
- **Version Change Choice**: if you installed from both a PSX and PSP copy of the
  game, you can choose which version changes to run with. For instance, you could 
  run with the original Stallion colors, but still steal Ivory Dice from Myria.
- **Display**: choose between a PSX 4:3, PSP 16:9 (widened fully, not vertically
  cropped like the original), a Steam Deck 16:10, or a comically large 21:9 Ultrawide.
- **Looks**: the port originally used a smooth filter, so the launcher now offers
  a choice of that, a sharp point filter, or the SatPixie shader.
- **Controls**: modern pads through SDL3
- **Fixes and QOL Changes**: Oh so many! Take a look at the divergence doc if you'd 
  like to see an exhaustive list of changes that have been made. 

<!-- game-art -->
<p align ="center"><img width="424" height="240" alt="Japanese Stallion" src="docs/images/widescreenJapaneseStallion.png" /></p>
<!-- /game-art -->

## Building and Running

You need a legally owned copy of the game: the Chinese PC port (`BOF3.exe`,
2001-04-18 - the importer checks its SHA-256 when it sets up the install and
refuses any other build), or a PlayStation or PSP disc image of *Breath of
Fire III*. Nothing you own is
modified; everything the game reads is built on your machine from your own
copies.

As multiple people have made it through the whole game, I'm officially calling
the builds beta now, not alpha. See the [releases page](https://github.com/kerokline/BreathOfFire3PCPort/releases) for details.

Each release has these downloads:

- `bof3x-<version>-win-x64.zip`: the 64-bit Windows build. Use this one on Windows.
- `bof3x-<version>-win-x86.zip`: the 32-bit Windows build of the same files,
  for compatibility and for developers. Releases before `v0.5.0-beta.5` call it
  `bof3x-<version>-win.zip`, and call it the default.
- `bof3x-<version>-linux-x86_64.tar.gz`: the Linux build (see "Linux" below).
- `bof3x-<version>-linux-aarch64.tar.gz`: the Linux build for 64-bit ARM
  computers, such as the Raspberry Pi 4 (see "Linux" below).
- `bof3x-<version>-macos-arm64.zip`: the macOS app, for Macs with Apple
  silicon, since `v0.6.0-beta.6` (see "macOS" below).
- `bof3x-<version>-android.apk`: the Android app.

The `-symbols` zips are for crash reports only. You do not need them to play.

For the documentation on the scripted process, please refer to [`docs/install_process.md`](docs/install_process.md)

## macOS

There is a native app for Macs with Apple silicon (M1 or newer) and macOS 15
or newer: `bof3x-<version>-macos-arm64.zip`, since `v0.6.0-beta.6`. It is new.
Its first scenes were played on one MacBook Air M2, and on ten scripted routes
it computes the same game as the Windows builds. An install from
RecompLauncher works, and a cloud save loads there. If you try it, please tell us
what you see. There is no build for Intel Macs.

1. Extract the zip and move `bof3x.app` to a folder of your choice.
2. Open the app. The first time, macOS says that it cannot check it, because
   the app is not notarized by Apple. Select **Done**.
3. Open **System Settings**, **Privacy & Security**, go down to **Security**,
   and select **Open Anyway** next to the text about bof3x.
4. Add your copy of the game on the Sources page.

The app holds its own Python. ffmpeg is optional, as on Windows. The install,
the saves, the settings and the logs are in
`~/Library/Application Support/bof3x`, not beside the app.

## Linux

There is a native Linux build for x86-64: `bof3x-<version>-linux-x86_64.tar.gz`,
on the releases page beside the Windows zips (since `v0.1.0-beta.2`). It is new, and only its first scenes have been played: on one laptop the
picture, the sound and the controls were right. On ten scripted routes it
computes the same game as the Windows builds. Nobody has played it further,
or on another desktop or graphics card. If you try it, please tell us what
you see.

There is also a build for 64-bit ARM Linux:
`bof3x-<version>-linux-aarch64.tar.gz`. It ran on a Raspberry Pi 4 with
Debian 13. On the Pi 4 the game uses the SDL GPU renderer, because that
graphics chip cannot run DXVK; the launcher selects a renderer that can
start. On ten scripted routes it computes the same game as the x86-64 Linux
build. The steps below are the same for both builds.

What you need:

- A 64-bit Linux system with a recent glibc. The tarball's `README.txt`
  gives the lowest glibc version that it needs.
- A Vulkan 1.3 graphics driver, and X11 or Wayland.
- Python 3.11 or newer with Pillow and capstone. The setup uses them. The
  tarball holds no Python.
- ffmpeg is optional, as on Windows.

How to start:

1. Extract the tarball to a folder you can write to.
2. In that folder, make the Python environment for the setup:
   `python3 -m venv runtime/python` and then
   `runtime/python/bin/pip install -r runtime/tools/requirements.txt`.
   On Debian and Ubuntu, `python3 -m venv` needs the package `python3-venv`.
   If there is no `runtime/python`, the launcher uses `python3` from your
   `PATH`.
3. Start `./bof3x-launcher` and add your copy of the game on the Sources page.

The folder is portable, as on Windows: the install, the settings and the
logs stay in it. The Linux build has no developer launcher. To play the
Windows build on Linux, you can also use Proton or Wine
([`docs/linux-round.md`](docs/linux-round.md) section 2).

<!-- game-art -->
<p align ="center"><img width="320" height="240" alt="Shroom German" src="docs/images/shroomGerman.png" /></p>
<!-- /game-art -->

## Decompilation Target

The shipped `BOF3.exe` (2,584,576 bytes, 2001-04-18), measured:

- 32-bit x86, MSVC 6.0, no packing, fixed image base `0x400000` — **native code,
  there is no CPU to emulate**
- ~590,900 instructions in `.text`; ~2,950 functions found by static
  discovery, 10,246 starts in all once functions reached only through a
  pointer are counted.
- **101 imported symbols across 7 DLLs** — DirectDraw, DirectSound, DirectInput,
  MCI, user32/gdi32, and the MSVC6 CRT. The entire host platform to reimplement
  fits on one page.
- It is a compilation of the same C source tree as the PlayStation release,
  which is what lets names and findings transfer from the sibling project
  ([`docs/SHARED_SOURCE.md`](docs/SHARED_SOURCE.md)).

<!-- game-art -->
<p align ="center"><img width="424" height="240" alt="The Bridge" src="docs/images/widescreenBridge.png" /></p>
<!-- /game-art -->

## The Approach

**Incremental decompilation into a hybrid binary**, the OpenRCT2 /
OpenLoco model: load the original executable in-process, replace one function at
a time with readable C++, delete original code paths as subsystems complete. The 
last of the game's own functions was replaced in October 2026, and since then our 
`bof3x.exe` runs the game without Capcom's executable. It reads only the data tables,
which the importer takes one time from the player's `BOF3.exe` or from a disc into the install;
after that, the game does not read `BOF3.exe` ([`docs/platform-layers-plan.md`](docs/platform-layers-plan.md),
[`docs/exe-retire-round.md`](docs/exe-retire-round.md)).

This project relies heavily on AI for coding, because my experience is with databases
and .Net, less Python, and very little memory fiddling in languages like assembly or
C / C++. However, I have drawn a line in the sand for myself that as much as I
rely on AI to write code, it won't be generating new assets for the game. I love this
game, every pixel and jazz chord and odd translation choice - I want to keep it 
itself. If something can't be done without altering assets or drawing new ones, it 
won't be done.

<!-- game-art -->
<p align ="center"><img width="320" height="240" alt="French Intro" src="docs/images/frenchIntro.png" /></p>
<!-- /game-art -->

## Shoutouts

- [**bof3ext**](https://github.com/TheRealBiggs/bof3ext) and [**bof3ext_resources**](https://github.com/TheRealBiggs/bof3ext_resources) by TheRealBiggs — 
  used a replacement `ddraw.dll` that translates most of the game to English, fixes
  bugs, and replaces the renderer with OpenGL. Big inspiration for me starting
  my project [`docs/PLAN.md`](docs/PLAN.md) §4.

- [**bof3**](https://github.com/raulcorreia7/bof3) and [**bof3-wiki**](https://raulcorreia7.github.io/bof3-wiki/) - 
  Huge thank you to https://github.com/raulcorreia7 and his decomposition project, which has
  been a great resource when trying to restore PSX functionality to some broken
  areas of the PC port.

- [**bof3-notes**](https://github.com/glitch-in-the-herring/bof3-notes) and [**bof3-save-editor**](https://github.com/glitch-in-the-herring/bof3-save-editor) - 
  Incredible source of original-psx bugs, and the save editor was a huge help in
  revealing a bug in my own.

- [**BreathOfFire3Recomp**](https://github.com/kerokline/BreathOfFire3Recomp) —
  This is less a shoutout to myself and more to the psxrecomp team - their AI 
  tooling is what opened up the ability to go back and renovate the PC port. The
  various documentation on PSX functionality and decomp examples remains
  invaluable when pieces of the PC port were unrecoverable / shipped broken.

- [**OpenRCT2**](https://github.com/OpenRCT2/OpenRCT2/) — absolutely the coolest
  project there is, going strong since 2014. Their pattern / development plan 
  served as the guide for how this project could begin.

- [**ScrubOasis**](https://github.com/ScrubOasis) - Your playtesting and brainstorming were
  an incalculable help, thank you!

## Legal

**No game data is distributed here and none may be committed** — see [`.gitignore`](.gitignore).
You need a legally owned copy of the game: the Chinese PC port, or the PlayStation or PSP release.
Everything built from game data is built on the player's machine from the player's own copies.

This repository is licensed under [PolyForm Noncommercial 1.0.0](LICENSE).
It is an independent interoperability and preservation effort, not affiliated
with or endorsed by Capcom. The third-party code and fonts that it carries
(for example SDL3, Dear ImGui, the SatPixie shader, minimp3, and DXVK in the
Linux build) are listed with their notices in
[`docs/THIRD_PARTY.md`](docs/THIRD_PARTY.md).

[`docs/LICENSING.md`](docs/LICENSING.md) explains why that license and what
follows from it — including why no copyleft source is vendored here.

## Contributing

[`CONTRIBUTING.md`](CONTRIBUTING.md). Three rules matter most: never commit game
data, ledger every intentional behavioral change, and cite the measurement
behind every claim. Commits must be signed off (`git commit -s`); CI checks it.
