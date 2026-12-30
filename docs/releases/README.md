# Releases: how one is cut

**Status:** IN PROGRESS (2026-10-15; checked 2026-12-04: ten tags pushed, `v0.1.0-alpha.1` to `v0.1.1-beta.2`; the last published pre-releases are `v0.1.0-beta.2`, 2026-11-24, and `v0.1.1-beta.2`, 2026-11-28, each with the two Windows zips, the Linux tarball and three symbols zips; the notes `v0.1.2-beta.2.md` are merged (PR #304) and not tagged; 2026-12-09: `v0.1.2-beta.2` is folded into `v0.3.0-beta.3`, whose notes `v0.3.0-beta.3.md` carry its changes, and `v0.1.2-beta.2.md` stays as the record; 2026-12-10: `v0.3.1-beta.3`, a fix release for beta.3's 64-bit start with a wide picture, PR #354; 2026-12-13: `v0.4.0-beta.4`, the fourth beta, notes in PR #364; 2026-12-15: `v0.5.0-beta.5`, the fifth beta, notes in PR #384; 2026-12-16: `v0.5.1-beta.5`; 2026-12-20: `v0.6.0-beta.6`, the sixth beta and the first with the macOS app; 2026-12-22: `v0.6.1-beta.6`, a small release with the cheats of issue 404)

A release is a zip a player unzips and runs: `bof3x-launcher.exe`,
`bof3x.dll`, `bof3x.exe`, the Jukebox's `music-names.tsv`, the save
editor's `save-names.tsv`, `README.txt`, `LICENSE`, `THIRD_PARTY.md`,
`THIRD_PARTY_RUNTIME.txt`, `recomplauncher.json` (for RecompLauncher,
[`../recomplauncher.md`](../recomplauncher.md); the list in
`tools/make_release.py`'s docstring is the authority), `licenses\` (the notices of the work inside the
launcher, which is the drawn one since stage P6 of
[`../launcher-portable.md`](../launcher-portable.md), 2026-11-20: Dear
ImGui's MIT notice from the build's fetched tree, Droid Sans's Apache
License 2.0 and TeX Gyre Pagella's four text files from `third_party/`;
[`../THIRD_PARTY.md`](../THIRD_PARTY.md) sections 6 and 7), and under
`runtime\` a bundled Python with the importer, so the player installs
nothing but the game they own. **No game data is in it** (CLAUDE.md rule 1):
the player adds their own PC folder or disc images on the launcher's Sources
page ([`../install-sources.md`](../install-sources.md)), and
`tools/make_release.py` refuses to write a zip holding any file of a
game-data kind or any file whose hash `fixtures.toml` catalogs.

## Cutting one

1. Write the notes: `docs/releases/<tag>.md` (copy the last one's shape:
   what works, what has been watched but not played, how to add a source,
   the ffmpeg link, known issues). Read [`../STATUS.md`](../STATUS.md) and
   the README's status line first; a release note never claims more than
   they do. Commit it on `main` (signed off, rule 7).

   **The downloads' names since `v0.5.0-beta.5`** (the owner's call 2 of
   2026-12-13): the "In the downloads" section names
   `bof3x-<tag>-win-x64.zip` first, as the default, and
   `-win-x86.zip` as the 32-bit build, for compatibility and for
   developers; the symbols zips are `-win-x64-symbols.zip` and
   `-win-x86-symbols.zip`. **The first release with these names** says so
   to players, in its own words or these: "The 64-bit Windows zip
   (`-win-x64.zip`) is now the default. The 32-bit zip is now named
   `-win-x86.zip`, for compatibility and for developers. If you used the
   32-bit zip, you can use the 64-bit zip: unzip it over your folder. Your
   install and your saves stay. The game can refuse a quicksave from the
   32-bit build, as it can refuse one from an older release." (The two
   widths share the saves; a quicksave of the other width is refused with
   its save offered, [`../STATUS.md`](../STATUS.md) on the 64-bit build.)
   Past notes keep the names they were written with.
2. Tag that commit and push the tag:

   ```
   git tag -a v0.1.0-alpha.1 -m "v0.1.0-alpha.1"
   git push origin v0.1.0-alpha.1
   ```

3. `.github/workflows/release.yml` runs: it builds the engine exactly as
   `build.yml` does, in both widths, runs `tools/importer.py check`, lays
   out the zips with `tools/make_release.py --version <tag>`, and creates a
   **draft pre-release** with the zips attached and the notes file as its
   text. It stops if the notes file is missing. Two zips:
   `bof3x-<tag>-win-x64.zip` is the 64-bit build, the players' default;
   `bof3x-<tag>-win-x86.zip` is the 32-bit build of the same files, for
   compatibility and for developers
   ([`../x64-build-round.md`](../x64-build-round.md) 6). Both need the same
   copy of the game. Until `v0.4.0-beta.4` the 32-bit zip was the default
   and was named `bof3x-<tag>-win.zip`; the owner's call 2 of 2026-12-13
   turned it round ([`../recomplauncher-round.md`](../recomplauncher-round.md)
   "L1 as run"). RecompLauncher's store takes the Windows zip by its
   pattern `bof3x-*-win-x64.zip`: keep that name. The Linux tarball is built first and goes on the same
   draft ("The Linux tarball" below).
   **The macOS app and the Android APK come last.** Two jobs of their own
   make them after the draft is there and add them to it, so that a failure
   of one does not hold the other files. Look that
   `bof3x-<tag>-macos-arm64.zip` and `bof3x-<tag>-android.apk` are on the
   draft before you publish it. If one is missing, run the failed job again
   (`gh run rerun <run> --failed`): on 2026-12-22 a site that answered "429:
   Too Many Requests" ended the APK's job. Since then `make_release.py`
   `download` tries again, for about two and a half minutes.
4. The owner reads the draft on GitHub, downloads the zip, tries it on a
   clean folder, and presses **Publish**. Nothing is public before that
   click. (`workflow_dispatch` with a tag re-runs step 3 for an existing tag,
   e.g. after deleting a bad draft.)

## Signing (2026-10-16)

The three binaries in the zip (`bof3x.exe`, `bof3x.dll`, `bof3x-launcher.exe`)
are Authenticode-signed by the workflow with the owner's **Azure Trusted
Signing** identity (public trust, individual validation). Why: an unsigned
build scored 11/70 on VirusTotal, every hit a machine-learning label keyed on
the executable's packer-like shape (`docs/state3-build.md` 2.1), and Windows
Defender had quarantined the launcher twice; a publisher identity is what
those models score.

How: jsign (`ebourg/jsign`, pinned by version in `release.yml`) signs the
files from the Ubuntu job - Microsoft's action needs a Windows runner - with
SHA-256 and the service's own RFC 3161 timestamp, so the signature outlives
the three-day certificate. Then `make_exe.py --verify-only` checks the signed
executable's layout again and that its certificate table is the file's
trailing blob. The workflow takes:

**Windows did not read `bof3x.exe`'s signature until 2026-11-23.** The signed
`bof3x.exe` of beta.1 and of "latest" at 3398f7bb answered `NotSigned` to
`Get-AuthenticodeSignature`, beside a `Valid` `bof3x.dll` and launcher from
the same jsign call. The cause is the optional header's linker version, which
`make_exe.py` wrote as 1.0: Windows reads no signature on an image whose
linker version is below 3.0 (with a minor below about 5). Measured on the
downloaded file by changing those two bytes alone - the signature's hash
covers them, so a file Windows reads answers `HashMismatch`: 0.0, 1.0, 1.1,
2.0, 2.1 `NotSigned`; 1.99, 2.24, 3.0, 4.0, 14.0, 255.0 `HashMismatch`. Twelve
other header changes (DOS fields, OS version, section flags and pointers,
sizes, checksum) left it `NotSigned`. `make_exe.py` writes 14.0 now, as lld
does in `bof3x.dll`, and its verification refuses another value. **Seen**
in run 45263911609 ("latest" at 5e1b6dd6): `bof3x.exe`, `bof3x.dll` and
`bof3x-launcher.exe` of both zips are `Valid` and timestamped to
`Get-AuthenticodeSignature`.

| Where | Name | What |
|---|---|---|
| repository **secrets** | `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET` | an App Registration in the owner's tenant, with a client secret, given the *Trusted Signing Certificate Profile Signer* role on the signing account |
| repository **variables** | `SIGNING_ENDPOINT` | the account's regional endpoint, host only, e.g. `eus.codesigning.azure.net` |
| | `SIGNING_ACCOUNT` | the Trusted Signing account name |
| | `SIGNING_PROFILE` | the certificate profile name (public trust) |

Without the secrets (a fork) the job warns and ships unsigned. There is no
thumbprint or serial to configure: the service issues a fresh certificate
every few days under the same validated identity, and reputation
(SmartScreen, Defender) accrues to the identity. A client secret expires
(two years at most): when signing starts failing with an authentication
error, make a new one and replace the secret.

**A 403 from the signing endpoint is authorisation, not credentials.** The
*Signer* role must be assigned to the App Registration itself (its service
principal, type "App"), not only to the owner's user: that was the first
failure, before signing went in with PR #72 (merged 2026-10-16; the first
signed "latest" passed the same day). A signed executable reads "signed
(certificate table present)" from `make_exe.py --verify-only`.

Follow-ups listed 2026-10-17 and not recorded as done (the jar's pin read
again in `release.yml` 2026-12-11): a VirusTotal rescan of a signed build;
false-positive reports to Microsoft and Avira; the jsign jar pinned by hash
(`release.yml` pins its version and prints the jar's sha256, but does not
check it; 7.6's is `6cf58aa080e7ff82656f320cff8d4a3bff30408df8766806dcba3740dd839fa5`).

## Symbols (2026-11-23)

The presets build `RelWithDebInfo`, so a binary as built holds its DWARF:
71 of `bof3x.dll`'s 93 MB and 31 of the launcher's 38 MB (the 32-bit build,
measured 2026-11-23). Until that day the downloads shipped it. A player's copy
needs none of it: the log's `CRASH` lines name an address as
`module+0xOFFSET`, the Windows minidump is `MiniDumpWriteDump`'s, and the
game's own addresses are named from `symbols.toml`. Debug information is read
on the developer's side only.

So `release.yml` runs `tools/strip_symbols.py` in both jobs, after the build
and **before the signing** (a strip after Authenticode breaks the signature):

- each binary **as built** goes into a symbols zip, an asset beside the
  downloads: `bof3x-<tag>-win-x86-symbols.zip`, `-win-x64-symbols.zip`,
  `-linux-x86_64-symbols.zip` and `-linux-aarch64-symbols.zip`;
- the build's own file is then stripped of its `.debug_*` sections
  (`strip --strip-debug`: the symbol table stays).

`make_release.py` refuses a binary that still holds debug sections
(`--keep-debug` takes it anyway, for a download made by hand).

**How a report finds its symbols:** the log's `build:` line, its second line,
names the tag (`v0.1.0-beta.2`, or `latest-<commit>`) and the build id, which
the strip keeps: on Linux the ELF's GNU build id, on Windows `bof3x.dll`'s
CodeView record - its GUID and age, as one hex string, the GUID's digits in
the order `llvm-readobj --coff-debug-directory bof3x.dll` prints them (lld
puts a hash of the linked file in it, so two builds of one tag differ). The
symbols zip's file shows the same id: that is how to tell which of two builds
of one tag a log came from. Take that tag's symbols zip; for a
Linux log, `python tools/crash_report.py --log bof3x.log --elf <the zip's
bof3x>` names the engine's addresses by `addr2line`; for a Windows log or
minidump, `--dll <the zip's bof3x.dll>` names the addresses inside
`bof3x.dll` the same way. Both were tried from the downloads of "latest" at
3398f7bb (2026-11-23, a fault made with `BOF3X_CRASH_TEST=0`): the symbols
zip gave the function, the file and the line (`crash_win32.cpp:175`,
`crash_posix.cpp:296`); the player's stripped file gave the function alone.
The report of that fault had no stack line inside the DLL, so the naming of
stack words by `--dll` has not been seen on a real report. A `latest` build's
symbols are replaced with the build, so a report against an older `latest`
needs a rebuild of that commit (same toolchain, same tag: the layout is the
same).

By hand, the same two steps before the zip:

```
python tools/strip_symbols.py --build build-x86_64 --out build/release/bof3x-<tag>-win-x64-symbols.zip
python tools/make_release.py --version <tag> --build build-x86_64
```

## The latest build (2026-10-15)

Every push to `main` builds the same zips as a release does and publishes
them as the pre-release **"Latest build (main)"**, tag `latest`, always at the
same address:

```
https://github.com/kerokline/BreathOfFire3PCPort/releases/download/latest/bof3x-latest-win-x64.zip
```

That is the 64-bit build, the default. The 32-bit build sits beside it as
`bof3x-latest-win-x86.zip`, for compatibility and for developers.

**The old names on `latest` (2026-12-14).** Until the rename the 32-bit zip
was `bof3x-latest-win.zip`, with `bof3x-latest-win-symbols.zip`. `gh release
upload --clobber` replaces a file of the same name only, so the old two stay
on `latest` after the rename. The `Latest pre-release` step of
`release.yml` deletes these two exact names from `latest` after it puts the
new files up, and skips a name that is not there. If that step warns that it
could not, delete them by hand:

```
gh release delete-asset latest bof3x-latest-win.zip --yes
gh release delete-asset latest bof3x-latest-win-symbols.zip --yes
```

After that, a link to `releases/download/latest/bof3x-latest-win.zip` ends
in GitHub's "Not Found". A published `v*` release keeps the names it was
made with.

`release.yml`, when run for a branch: the `latest` tag is moved to the commit,
the zips (`make_release.py --version latest-<commit>`) replace the ones there,
and the notes name the commit and the time. It is published, not a draft -
it is the download link for current builds (the owner's ask) - and never
marked GitHub's latest release, so a published `v*` release keeps that. No
notes file is needed; a newer push cancels a latest build still running,
but not one that is publishing: job `publish` (the draft, or the files, the
tag and the notes of "latest") is outside the group a push cancels, so
"latest" is never left with one build's tag and another's files
(2026-11-23). A run whose commit is older than what "latest" holds by then
does not publish. A
`v*` tag still makes a draft as in "Cutting one" above. The repository is
public, so the latest build is too.

## Building the zip locally

```
cmake --preset i686 && cmake --build build
python tools/strip_symbols.py --build build --out build/release/bof3x-v0.1.0-alpha.1-win-x86-symbols.zip
python tools/make_release.py --version v0.1.0-alpha.1
```

writes `build/release/bof3x-v0.1.0-alpha.1-win-x86.zip`, the 32-bit build.
For the 64-bit build, the players' default,
`cmake --preset x86_64 && cmake --build build-x86_64` and then
`make_release.py --version v0.1.0-alpha.1 --build build-x86_64` writes
`bof3x-v0.1.0-alpha.1-win-x64.zip`: the script reads the width from the
build's `bof3x.exe`, names the zip by it, and adds one paragraph to the
32-bit zip's `README.txt` (which zip is the default).
Downloads (python.org's embeddable package and three PyPI wheels) are pinned
by version and sha256 in the script and kept in `build/release-downloads/`,
so a second run is offline. To try the bundle without the system Python:

```
<unzipped>\runtime\python\python.exe <unzipped>\runtime\tools\importer.py identify --json "<a .cue>"
```

## The Linux tarball (2026-11-22, the Linux round's group D2)

```
cmake --preset linux-x86_64 -DBOF3X_VERSION_TAG=<tag> && cmake --build build-linux-x86_64     # on Linux
python3 tools/strip_symbols.py --linux --build build-linux-x86_64 --out build/release/bof3x-<tag>-linux-x86_64-symbols.zip
python3 tools/make_release.py --linux --version <tag>
```

writes `build/release/bof3x-<tag>-linux-x86_64.tar.gz`: one folder
of that name holding `bof3x`, `bof3x-launcher`, `libSDL3.so.0`,
`libdxvk_d3d11.so.0`, `libdxvk_dxgi.so.0`, the two names files, `README.txt`
(the Linux one), `LICENSE`, `THIRD_PARTY.md`, `licenses/` (the zip's three
and the notices of SDL3, DXVK and what DXVK carries,
[`../THIRD_PARTY.md`](../THIRD_PARTY.md) section 8) and `runtime/` (the
zip's reached tools and data, and `tools/requirements.txt`). **No Python is
in it** ([`../linux-round.md`](../linux-round.md) section 6, call 3): the
player makes a venv in `runtime/python`, or uses `python3` from `PATH`, and
the launcher takes the first it finds. Nothing is downloaded. The game-data
scan is the zip's. The archive sets the modes (0755 for the two programs and
the three libraries) whatever the host's filesystem keeps, and the script
reads each binary's `RUNPATH` and `NEEDED` names from the file and stops
unless the programs find the three libraries beside them (`$ORIGIN`) and
need nothing else but glibc and the C++ runtime. It prints the newest glibc
and libstdc++ versions the binaries need and writes them into `README.txt`:
**that is the oldest system the tarball runs on**, and it follows the build
machine (a build on Ubuntu 26.04 needs glibc 2.43, one on 24.04, as the
release job's, 2.38). The tarball is signed by a build attestation, not by
Authenticode (below).

**The tarball's signature (2026-11-22, the owner).** Run on GitHub since
`v0.1.0-beta.2`: GitHub's attestation API holds one attestation each for the
`v0.1.0-beta.2` and `v0.1.1-beta.2` tarballs' sha256 (checked 2026-12-04).
Authenticode signs Windows files, and Linux has no check like SmartScreen
that a signature would satisfy. What a Linux download can have is proof of
where it was built. Job `linux` of `release.yml` runs `actions/attest` on the
tarball: a SLSA build provenance attestation over the file's sha256, signed
with a Sigstore certificate issued to that workflow run, and stored by GitHub
for the repository. It uses no secret and no key of the owner's. To check a
download (GitHub's CLI):

```
gh attestation verify bof3x-<tag>-linux-x86_64.tar.gz --repo kerokline/BreathOfFire3PCPort
```

It passes only for a file this repository's workflow built, byte for byte.
The Windows zips are not attested; their binaries carry Authenticode. If the
attestation step fails, the Linux job fails and there is no release.

**The ARM64 tarball (2026-12-09, the owner's call; after the Pi's runs of
[`../arm64-linux-round.md`](../arm64-linux-round.md) and the arm64 code's
runs on the Switch).** Job `linux` is a matrix of two legs: `x86_64` on
`ubuntu-24.04` and `aarch64` on `ubuntu-24.04-arm`, GitHub's ARM64 runner,
native as `build.yml`'s `linux-aarch64` job is. Each leg sets
`BOF3X_LINUX_PRESET=linux-<arch>`, so `linux-build.sh` builds
`build-linux-<arch>/`, and runs the same steps and the same lines with that
folder. `make_release.py --linux` reads the architecture from the ELF's
`e_machine` and names the tarball, its folder and its README after it
(`bof3x-<tag>-linux-aarch64.tar.gz`; the program loader it accepts is
`ld-linux-aarch64.so.1` there). Each leg attests its own tarball, and either
leg failing blocks the release. To check the ARM64 download, give its name
to the `gh attestation verify` line above.

**In `release.yml`** (since 2026-11-22; first run for a tag at
`v0.1.0-beta.2`): job `linux`
builds on `ubuntu-24.04` with `.github/scripts/linux-build.sh` (`deps`,
`configure`, `build`, `check`; the same steps as `build.yml`'s Linux job,
but with no DXVK cache, so DXVK-native is built from its pinned commit and
its notices come from that tree) and runs the line above with the tag. The
`release` job needs `linux`: it starts when the tarball is made, fetches it,
and puts `bof3x-<tag>-linux-x86_64.tar.gz` on the release with the zips: the
draft for a tag, or "latest" for a push to `main`. If the Linux build fails,
there is no release, as when a Windows build fails (the owner, 2026-11-22):
no draft is made, and "latest" keeps the files of the last good run. The
zips are built after the Linux build, not beside it, so a release run takes
longer. A build on `ubuntu-24.04` needs glibc 2.38
and `GLIBCXX_3.4.31` or newer (measured in a 24.04 root, `../linux-round.md`
"D2 as run"). The notes of "latest" name the tarball.

**For the release notes** of the first release that carries the tarball, a
paragraph to adapt (used for `v0.1.0-beta.2`, which says more: the owner had
played the first scenes on the laptop by then; kept as the record):

> **Linux (new, not yet played).** `bof3x-<tag>-linux-x86_64.tar.gz` is a
> native build for 64-bit Linux. It needs a Vulkan 1.3 driver, X11 or
> Wayland, and Python 3.11 or newer with the packages in
> `runtime/tools/requirements.txt`; its `README.txt` says how to make the
> Python environment and gives the lowest glibc it runs on. It ran on a
> computer with no screen and a software graphics driver only: the setup
> from the PC game folder, the install check and the game's self-tests
> passed. Nobody has played it on a graphics card, heard its sound or used
> a pad with it yet. Reports are welcome. The Windows zips under Proton or
> Wine stay the other way to play on Linux.

## The macOS app (2026-12-20, wave M3 of the macOS round)

On a Mac with Xcode's command-line tools, CMake, Ninja and Python 3.13:

```
BOF3X_VERSION_TAG=<tag> .github/scripts/macos-build.sh configure
.github/scripts/macos-build.sh build
python3 tools/strip_symbols.py --macos --build build-macos-arm64 --out build/release/bof3x-<tag>-macos-arm64-symbols.zip
python3 tools/make_release.py --macos --version <tag>
.github/scripts/macos-build.sh try build/release/bof3x-<tag>-macos-arm64.zip
```

writes `build/release/bof3x-<tag>-macos-arm64.zip`: `bof3x.app`, the Mac's
`recomplauncher.json`, `README.txt`, `LICENSE`, `THIRD_PARTY.md`,
`THIRD_PARTY_RUNTIME.txt` and `licenses/` at the top of the zip, with no
folder around them, because RecompLauncher looks for the app there.
`tools/release_macos.py` says what is in the app and where. Its Python is
python-build-standalone's CPython at the version of the Windows zip, pinned by
sha256 there with the three wheels: **change the version in both places
together**, and the texts in `third_party/python-macos/` with it.

**The signature** is ad hoc: a seal with no identity, which Apple silicon
needs to run a program at all. The app is not notarized, so macOS stops the
first start and the player selects Open Anyway (the owner's call for the
betas). The zip has a build attestation, as the Linux tarballs do.

**The Mac's `recomplauncher.json`** is made from the repository's file
(`release_macos.py` `mac_manifest`): `{data}` in place of `{install}`, the app
as the program, and no Graphics API row. `checks.yml` holds both to the
schema. A change to the repository's file reaches the Mac's by itself.

**The symbols** are a `.dSYM` for each program. The log's `build:` line gives
the `LC_UUID`; `dwarfdump --uuid` on the `.dSYM` shows the same one.

`try` extracts the zip and starts each part of the app with no game data. A
runner has no game data and no person at its screen, so a play is the
owner's.

## Versions

`v<major>.<minor>.<patch>-alpha.<n>` while the game had been watched more
than played (`alpha.1` to `alpha.6`); `-beta.<n>` since `v0.1.0-beta.1`
(2026-11-08), when two people had played the game to the end. The two
releases after `v0.1.0-beta.2` raised the patch number and kept `beta.2`
(`v0.1.1-beta.2`, PR #297; `v0.1.2-beta.2`, PR #304, notes only). The
pre-release flag stays on until the owner says otherwise. The owner's call of
2026-12-04: no beta until the wide-image round's stage D, the x87 rewrite
and the native macOS ARM64 build land; then 1.0. Changed 2026-12-07: the
next beta carries the Android app and does not wait for the macOS build
([`../HANDOFF.md`](../HANDOFF.md) item 5). That beta is `v0.3.0-beta.3`
(the owner, 2026-12-09), which holds the untagged `v0.1.2-beta.2`'s fixes;
the macOS build goes in a later beta or in 1.0: `v0.6.0-beta.6` (the owner, 2026-12-20: "one more beta release, with mac included"). **From beta.3 on, the minor
number follows the beta number** (`v0.3.0-beta.3`, then `v0.4.0-beta.4`, `v0.5.0-beta.5` and `v0.6.0-beta.6`;
the owner, 2026-12-09), so that each beta raises the version RecompLauncher
compares, not only the pre-release part. `project(VERSION)` in
`CMakeLists.txt` is set to the coming release's number in the notes' PR.
A fix release between betas raises the patch number and keeps the beta
number, as before: `v0.3.1-beta.3` (the owner, 2026-12-10),
`v0.5.1-beta.5` (the owner, 2026-12-16), `v0.6.1-beta.6` (the owner,
2026-12-22), `v0.6.2-beta.6` (the owner, 2026-12-23),
`v0.6.3-beta.6` (the owner, 2026-12-24), `v0.6.4-beta.6` (the owner,
2026-12-25) and `v0.6.5-beta.6` (the owner, 2026-12-30).
The bundled Python's version and the wheels' versions are pinned in
`tools/make_release.py` (`PYTHON_VERSION`, `WHEELS`) - change a pin and its
sha256 together, each measured and compared with the publisher's own digest.
