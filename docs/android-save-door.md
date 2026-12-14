# The save door's protocol, from RecompLauncher's client

**Status:** DRAFT (read 2026-12-14, lane `rl-door-read` of the RecompLauncher
round; nothing built, no RecompLauncher ran). The description a builder writes
our own door from ([`IDEAS.md`](IDEAS.md) I78, unit L2-s of
[`recomplauncher-round.md`](recomplauncher-round.md), its seam 10 and call 7).

**What was read.** `elripalda/RecompLauncher` at `87a64313` (2026-12-13; a
pull on 2026-12-14 found nothing newer), the launcher's **calling side only**,
for the facts, at the owner's word of 2026-12-14:
`src-tauri/gen/android/app/src/main/java/com/recomplauncher/app/SaveDoors.kt`
(all), `src-tauri/src/door.rs` (all), the door lines of `ApkPlugin.kt`
(`55`..`62`, `158`..`193`), `src-tauri/src/android.rs:400`..`534`,
`src-tauri/src/saves.rs` (`1`..`219`, `253`..`509`, `520`..`560`,
`1150`..`1400`), `src-tauri/src/cloud.rs` (`680`..`830`, `1660`..`1700`,
`2245`..`2285`), `src-tauri/src/lib.rs:1475`..`1520`,
`src-tauri/gen/android/app/src/main/AndroidManifest.xml`,
`src-tauri/gen/android/app/build.gradle.kts:25`..`62`, and the docs
(`docs/DEVELOPERS.md:778`..`846`, `docs/BUILDING.md:165`..`176` and
`:326`..`356`, `patch-notes/0.95-beta-2.md:40`, the live schema's `saves`
keys). And RecompLauncher's release APK, for its signing certificate only
(section 4).

**What was not read.** `docs/android/RecompSaveDoor.java`, the door they give
games (GPL-3.0), was **not opened**, nor any copy of it. `tests/save-door.test.cjs`
reads that file and checks its text, so only its test titles were seen (by a
`grep` for its `test(` lines) and its bodies were not opened. The APK's classes
were not unpacked. Nothing here is their code: the facts are in our own words,
and the names in `code` are interface (the authority, URI shapes, method and key
names, mode strings) or Android's own API.

**Marks.** Each fact is *client* (read in the launcher's client code, cited at
`87a64313`), *docs* (RecompLauncher's docs), *measured* (run here), *Android*
(how Android's own `ContentResolver` and `ContentProvider` behave: known, not
read in their code, so the builder tests it), or *inferred* (our reading: the
builder must test it). Paths below without a folder are in
`src-tauri/gen/android/app/src/main/java/com/recomplauncher/app/` (`.kt`) or
`src-tauri/src/` (`.rs`).

## 1. The protocol

### 1.1 Finding the door

- **Authority:** the game's package name plus `.recompsaves`. Ours:
  `io.github.kerokline.bof3x.recompsaves` (the debug build's,
  `io.github.kerokline.bof3x.debug.recompsaves`). *Client*
  (`SaveDoors.kt:15`, `:19`).
- **The provider must be exported**, and must belong to the game's own
  package: the launcher asks Android to resolve the authority
  (`PackageManager.resolveContentProvider(authority, 0)`) and takes it only
  when the answer's package name equals the game's package and its `exported`
  flag is on. An authority some other app claims is never asked. *Client*
  (`SaveDoors.kt:29`..`34`). The launcher sees every package through
  `QUERY_ALL_PACKAGES` (`AndroidManifest.xml:9`), so the door needs nothing for
  the launcher to find it. *Client.* No `android:permission` on the provider:
  the docs' manifest has none (`DEVELOPERS.md:817`..`822`). *Docs.*
- **Which packages are asked:** the installed packages of the games in the
  website's list (`android_package`), and apps the player added to the Library
  from the phone ("Bring Your Own", id `android:<package>`). *Client*
  (`android.rs:494`..`507`). So a debug build that the player adds that way is
  asked too. *Inferred.*
- **When:** each time the Library follows the device (`android::sync`,
  `android.rs:428`..`445`), which the docs place at start and when the
  launcher comes back to the front (`BUILDING.md:344`..`346`). *Client* and
  *docs.*
- **The handshake** is one `call` (1.3) with method `info`, no argument, no
  extras. The answer's int `places` is the number of save folders. A door is
  kept only when `places` is from 1 to 16; 0, a missing key, more than 16, a
  null answer or any exception means "no door" for this sync, without an error
  shown. *Client* (`SaveDoors.kt:17`, `:40`..`53`).
- **The `recomplauncher.saves` meta-data is not read by the launcher.** No
  client code names it (a search of the tree at `87a64313` finds it only in
  `DEVELOPERS.md:820`, `:832`). It is how *their* door is told its folders. Our
  door may keep its folders in code; the count the launcher uses is `info`'s
  `places` alone. *Client* (absence, by search).
- **`<queries>` for `com.recomplauncher.app`** is the door's need, not the
  launcher's: it lets the game's app look up the launcher's package and
  certificate on Android 11 and newer (`DEVELOPERS.md:826`..`830`). *Docs*
  and *Android.*
- **No version.** `info` is read for `places` only; nothing else in any answer
  is read beyond the keys named here. Extra keys a door adds are ignored.
  *Client* (`SaveDoors.kt:46`, `:58`..`63`, `:120`, `:124`). Launchers before
  0.95.0-beta.2 have no door client at all (`patch-notes/0.95-beta-2.md:40`).
  *Docs.*
- **A door game's save places** are `{door}/0` .. `{door}/<places-1>`, in that
  order. *Client* (`door.rs:40`..`44`). Named `android_saves` (the website's or
  the developer's) win over a door (`cloud.rs:694`..`707`). *Client.*

### 1.2 The URIs

- **For `call`:** `content://<authority>` with no path. *Client*
  (`SaveDoors.kt:21`, `:36`..`38`).
- **For a file's bytes:** `content://<authority>/<folder>/<name>`, built by
  appending each `/`-separated part as one path segment (so each part is
  percent-encoded on the wire; read them back decoded, with
  `Uri.getPathSegments()`). `<folder>` is the save folder's number in decimal
  (`0`, `1`, ...). Example: `content://io.github.kerokline.bof3x.recompsaves/0/BISLPS00.DAT`.
  *Client* (`SaveDoors.kt:23`..`27`).
- **A path in the protocol** (in a list, an argument, an extra) is the same
  string without the scheme and authority: `0/BISLPS00.DAT`. The launcher
  takes a listed path only when it has at least two parts, the first parses as
  an integer, and no part is empty, `.`, `..` or holds a `\`. Anything else in
  a list is dropped without an error. *Client* (`SaveDoors.kt:66`,
  `:71`..`76`). Sub-folders are more parts: `0/sub/file` is allowed. *Client.*
- **The temporary name** is the final path plus `.rl-part`:
  `0/BISLPS00.DAT.rl-part`. *Client* (`SaveDoors.kt:16`, `:115`).

### 1.3 The calls the launcher makes

All four methods go through `ContentResolver.call(uri, method, arg, extras)`
on the base URI. A null `Bundle` back is an error ("the game didn't answer").
*Client* (`SaveDoors.kt:36`..`38`). Any exception the door throws (a
`SecurityException` for a stranger, for example) reaches the launcher as a
failure of that step. *Client* (`SaveDoors.kt:48`..`50`, `ApkPlugin.kt:192`)
and *Android.*

| Method | `arg` | `extras` | The answer's keys |
|---|---|---|---|
| `info` | none | none | `places`: int, 1..16 |
| `list` | none | none | `files`: string array of paths; `sizes`: long array; `times`: long array; or `error`: string |
| `move` | the temporary path (`0/X.rl-part`) | string `to`: the final path (`0/X`) | `ok`: boolean |
| `delete` | the path | none | `ok`: boolean |

*Client* (`SaveDoors.kt:46`, `:57`..`69`, `:118`..`120`, `:124`).

- **`list`**: `files[i]`, `sizes[i]`, `times[i]` describe one file. When
  `error` is present the launcher fails with that text (it may reach the
  player). A missing `files` is an error. A missing `sizes` or `times`, or
  arrays of different lengths from `files`, is an error. *Client*
  (`SaveDoors.kt:58`..`63`). `times` is set as the copy's file time with
  `File.setLastModified`, so it is milliseconds since 1970 (`File.lastModified()`
  of the game's file). *Client* (`SaveDoors.kt:101`) and *Android.* The list is
  of every file in every folder, all in one answer, paths prefixed by their
  folder number; recursion into sub-folders is the door's choice (the launcher
  takes any depth). *Client.* **The launcher sees only what the door lists**
  (1.4, 1.5).
- **`move`**: the launcher calls it after it has written and closed the
  temporary file. `ok` false or missing is an error ("didn't keep"). The final
  file must be replaced if it exists. *Client* (`SaveDoors.kt:116`..`120`);
  the replace is *inferred* from the restore's purpose.
- **`delete`**: called only for paths the door has just listed (1.5). `ok`
  false or missing is an error. *Client* (`SaveDoors.kt:122`..`125`).
- **Bytes, reading:** `ContentResolver.openInputStream(fileUri)`. A null
  stream is an error. *Client* (`SaveDoors.kt:98`). In Android this asks the
  provider for the type `*/*` in mode `r`; `ContentProvider`'s default
  `openTypedAssetFile` then calls `openAssetFile(uri, "r")`, whose default calls
  `openFile(uri, "r")`. So `openFile` alone serves it. *Android* (test it).
- **Bytes, writing:** `ContentResolver.openOutputStream(tempUri, "wt")`. A null
  stream is an error. *Client* (`SaveDoors.kt:116`). In Android this reaches
  `openAssetFile(uri, "wt")` and by default `openFile(uri, "wt")`; the file does
  not exist yet, so the door opens it to create, truncate and write
  (`ParcelFileDescriptor.parseMode("wt")`). The launcher writes through the
  descriptor in its own process: **the door never sees the write end**, so
  `move` is the only sign that the temporary file is whole. *Android* (test it).
- **Never called:** `query`, `insert`, `update`, the provider's `delete`,
  `getType`, `openAssetFile` with any other mode, `rename`, `DocumentsProvider`
  calls. *Client* (absence: `SaveDoors.kt` is the only code that talks to a
  door, `door.rs:73`..`78`, `android.rs:516`..`520`). `ContentProvider`'s
  abstract methods must still exist: by CLAUDE.md rule 4 they throw
  (`UnsupportedOperationException`), never answer empty. *Inferred.*

### 1.4 Pull: the launcher's copy made the same as the door's list

The launcher keeps a copy at `<launcher storage>/<game folder>/.savedoor/<folder>/<name>`
(`saves.rs:149`..`166`). A pull (`SaveDoors.kt:88`..`107`):

1. `list`.
2. For each listed path: when the copy's file has the same size and the same
   time as listed, it is not read again. Else the launcher reads the bytes
   (1.3) into a `.rl-part` file of its own, renames it into place, and sets its
   time to the listed time.
3. Every file in the copy that the list does not hold is deleted **from the
   copy** (not from the game), and empty folders are removed.

*Client.* Nothing is written to the game in a pull.

### 1.5 Push: the game's saves made the same as the launcher's copy

A push (`SaveDoors.kt:109`..`126`):

1. For **every** file in the copy (changed or not; files ending `.rl-part`
   skipped; paths failing 1.2's test skipped): open the temporary path with
   `"wt"`, write all its bytes, close, then `move` it to the final path. One
   file at a time; the first failure stops the push with the files before it
   already moved.
2. `list` again; for each listed path the copy does not hold, `delete`.

*Client.* So **a restore deletes in the game exactly the listed files that the
restored copy lacks, and nothing it was not shown** (section 2). The push is
not atomic across files. *Client.*

### 1.6 When the launcher calls

- **Pull** before anything reads the saves (`cloud::reach`,
  `cloud.rs:806`..`815`): after a session (`after_session`, `cloud.rs:1405`),
  the pre-Play cloud check (`check_saves`, `:1690`), taking a cloud copy
  (`take_cloud`, `:1554`), the player's pick of two copies (`saves_pick`,
  `:1842`), an upload now (`:2118`), a backup now (`:2227`), a restore
  (`saves_restore`, `:2327`). *Client.*
- **Push** at the end of every restore, after the copy's files are in the
  launcher's copy and before the restore counts as done
  (`saves.rs:1376`..`1378`). *Client.*
- **The game may be running.** Android does not tell the launcher that a game
  closed: Play marks a session open, and when the launcher is in front again
  (`android_back`, `lib.rs:1478`..`1491`) it finishes the session, which pulls
  (`BUILDING.md:331`..`333`). The launcher does not check whether the game's
  process is alive before a pull or a push (no such check in the paths above).
  *Client* (absence) and *docs.* The docs' "while your game is closed"
  (`DEVELOPERS.md:842`) is a timing, not a guarantee. A provider call starts
  the game's process if it is not running (no activity). *Android.*
- **No door at the moment of a pull or push** (the game uninstalled since the
  last sync): the error "The launcher couldn't reach this game's saves. Try
  again in a moment." (`door.rs:46`..`71`). *Client.*

### 1.7 "No door", "did not answer", "empty"

- **No door:** no provider, a provider of another package, not exported, or
  `info` failing or out of range (1.1). The game then has no save places on the
  phone unless `android_saves` names some. *Client.*
- **Did not answer (at pull or push):** any failure is an error, never an
  empty save: "an empty copy would be backed up over the real saves"
  (`door.rs:46`..`48`). Before Play, a pull's failure makes the cloud check
  answer `no-access` and the game plays (`cloud.rs:1687`..`1695`). *Client.*
- **Empty:** a `list` with three empty arrays is valid and means "no saves";
  the pull empties the copy (1.4). A backup of an empty set makes no copy
  (`saves.rs:1160`..`1162`). *Client.* So the door must answer `error` (or
  throw) when it cannot read its folder, and an empty list only when the
  folder is readable and holds no saves (a missing `game/` folder, before the
  install, is "no saves"). *Inferred.*

### 1.8 Limits

- 16 save folders at most (`SaveDoors.kt:17`). *Client.*
- The copy then meets the launcher's general save limits: a file over 64 MiB is
  not a save, a place over 1 GiB or 20,000 files is "too big", and names ending
  in archive or program suffixes (`.zip`, `.exe`, `.log`, `.tmp`, ...) are
  never saves (`saves.rs:21`..`35`, `:316`..`323`). *Client.* `.DAT` passes.
- One `list` answer crosses Binder in one transaction (about 1 MB on Android);
  sixteen names are nothing. *Android.*

### 1.9 What the launcher expects the door to check

- The door answers only RecompLauncher, by its **package name** and its
  **signing certificate**; releases are signed with RecompLauncher's own key,
  "so a door never opens for a build someone else signed"
  (`DEVELOPERS.md:805`..`808`, `:843`..`844`; `BUILDING.md:342`..`344`).
  *Docs.*
- The package name is `com.recomplauncher.app` (`build.gradle.kts:27`;
  measured in the APK, section 4). *Client* and *measured.*
- The launcher's own reaction to a refusal: at `info` it means no door,
  silently (`SaveDoors.kt:48`..`50`); at pull or push, an error. *Client.*
- How the door checks is in the file not read. **Our design** (not theirs,
  *inferred*, test each): in every `call` and `openFile`, take
  `Binder.getCallingUid()`; ask `PackageManager.getPackagesForUid(uid)` and require
  `com.recomplauncher.app` among them; read that package's signers (on API 28+
  `GET_SIGNING_CERTIFICATES` and `SigningInfo`, or
  `PackageManager.hasSigningCertificate(pkg, sha256, CERT_INPUT_SHA256)`; on
  API 26 and 27 the old `GET_SIGNATURES`); require exactly one signer whose
  SHA-256 equals section 4's digest; else throw `SecurityException`. Our app's
  least version is API 26 (`CLAUDE.local.md`, the `bof3x26` device), so both
  branches are needed.

## 2. May a door answer for some files of a folder only? Yes.

Everything the launcher touches in the game comes from the door's own `list`,
or from the launcher's copy, which holds only files that came from a `list`
or from a restored backup (section 3):

- A pull reads only listed paths (1.4).
- A push writes the copy's files and deletes **only listed paths** the copy
  lacks (1.5). A file the door never lists is never named by the launcher, so it
  is never read, replaced or deleted. *Client* (`SaveDoors.kt:93`, `:113`,
  `:122`..`124`).
- Folder numbers are the door's: a "folder" is whatever the door says its
  files are under `0/`. Nothing requires it to be a real folder.

So our door can present a virtual folder `0` that holds `game/BISLPS00.DAT`
.. `game/BISLPS0F.DAT` alone; `DAT/`, `BGM/`, `SND/`, `BOF3.CFG` and the
quicksaves `BISLPS10`..`1F` are never listed and so never sent to a cloud nor
touched by a restore. **No move of the saves is needed.**

What the door must still guard (*inferred*, our design):

- **A write of a name it would not list.** The launcher pushes every file of
  its copy, and a restored copy can hold names the door never listed (a PC copy
  under shared saves: section 3). The door should map only the names it
  serves and refuse others (throw `FileNotFoundException` from `openFile`, or
  `ok` false). A refusal fails the restore part-way (1.5), with earlier files
  already moved. Accepting and dropping a foreign name would let a restore
  "succeed" without the file; refusing is the honest answer.
- **`move` and `delete`:** accept only a temporary name that is a served name
  plus `.rl-part`, a `to` equal to that name without the suffix, and a
  `delete` of a served name; refuse `..`, `\`, other folders, other names.
- **The temporary file** lives beside the save (`game/BISLPS00.DAT.rl-part`) so
  the move is a same-folder rename; the game never reads that name (its list
  pattern is `BISLPS??.DAT`, `src/hook/exe_own.cpp:103`).

## 3. `android_saves_shared` and our PC `saves` entry

What the launcher does (*client*):

- **On or off.** For a door game, `android_saves_shared: true` in the PC
  release's `recomplauncher.json` (the catalog carries it as `launcher`) or in
  the website's listing turns sharing on; no `android_saves` is needed
  (`cloud.rs:771`..`781`). The live schema's text "Needs android_saves" is not
  what the code does.
- **The cloud names.** Off: the phone's copies go under `<id>.android`, apart
  from the PC's `<id>`. On: the phone uses `<id>`, the PC's own copies
  (`cloud.rs:759`..`769`, `:783`..`789`).
- **The match at restore** (`saves.rs:1267`..`1292`): a copy records its
  places as written (`{install}/game/...` on a PC, `{door}/N` on the phone).
  The launcher maps the copy's place N to this device's place N only when
  (`moved_places`, `saves.rs:1225`..`1247`): both lists have the **same count**,
  every place here came from the developer or the catalog (a door's do), no
  place is the whole `{install}`, no place merely changed position, and **each
  pair is of the same kind: both a `*` pattern or both not**. Else a copy from
  the other kind of device is refused ("its save folders don't line up",
  `saves.rs:1285`..`1289`).
- **A door place is never a pattern** (`{door}/0`), so **a PC place with a `*`
  can never line up with a door**: `{install}/game/BISLPS*.DAT` (today's file)
  or `BISLPS0*.DAT` is refused both ways. *Client.*
- **`?` is not a wildcard.** A pattern is `*` alone, in the last part
  (`wild`, `saves.rs:330`..`353`; `DEVELOPERS.md:794`..`795`; the schema's
  `saves` text). `{install}/game/BISLPS0?.DAT` (the round's W.3 item 6) would be
  read as one file of that literal name and **back up nothing**. The PC-only
  pattern for the saves without the quicksaves is `{install}/game/BISLPS0*.DAT`.
- **Where a file goes** (`saves.rs:1351`..`1363`): into a file place, a file
  whose name equals the place's last part becomes that file; into a folder
  place (a door's `.savedoor/N`), `<place>/<name>`.
- **The set's checksum** is over (place number, path in place, SHA-256) of each
  file (`saves.rs:525`..`529`), so the same bytes under the same place numbers
  and names give the same checksum on both devices: no false conflict.

What our entry must look like for one shared copy (*client* for each rule;
the whole is *inferred* until the test in section 5.3):

- **PC `saves`: sixteen file places in slot order**, no pattern:
  `{install}/game/BISLPS00.DAT`, `{install}/game/BISLPS01.DAT`, ...,
  `{install}/game/BISLPS09.DAT`, `{install}/game/BISLPS0A.DAT`, ...,
  `{install}/game/BISLPS0F.DAT` (upper-case hex, as the game writes them,
  `src/hook/snapshot.cpp:1564`).
- **The door: `places` = 16**; folder N (a decimal number, 0..15) lists at
  most one file, `N/BISLPS0<N as one upper-case hex digit>.DAT` (folder `10`
  holds `BISLPS0A.DAT`), the same name as the PC place's last part. Then
  a PC copy's `N/BISLPS0N.DAT` lands at `.savedoor/N/BISLPS0N.DAT` and is
  pushed as that path; a phone copy's `N/BISLPS0N.DAT` lands on the PC at the
  file `{install}/game/BISLPS0N.DAT`. A name that differed would be written
  on the PC as a folder below the file's path (`saves.rs:1359`..`1362`): the
  names must match exactly.
- **`android_saves_shared: true`** in our `recomplauncher.json`.
- Quicksaves stay out on both sides: no place names them.
- Effects to accept: the PC's earlier copies (one pattern place) still restore
  on the PC by their own recorded places (`saves.rs:1290`..`1291`) but are
  refused on the phone; the schema advises keeping the count when moving
  places, and this changes it once. The Saves tab will show sixteen places.
  The player's own-folder override needs one named place and is lost
  (`saves.rs:83`..`86`). *Client.*

Without sharing, the door answers `places` = 1 with folder `0` holding
`0/BISLPS00.DAT` .. `0/BISLPS0F.DAT`, the PC keeps one pattern place
(`BISLPS0*.DAT` if the quicksaves leave the backup), and the two clouds stay
apart. The other road the round names, the saves in a folder of their own on
every system (one folder place on the PC, `places` = 1), also lines up, but it
changes where the game writes its saves: a game change with a ledger entry,
which the door does not need.

## 4. The certificate (measured 2026-12-14)

- **The file:** `RecompLauncher_0.95.0-beta.2_arm64.apk`, release
  `v0.95.0-beta.2` of `elripalda/RecompLauncher` (2026-12-12, the newest
  release that day; `gh release list`), 29,664,493 bytes, SHA-256
  `c121c34dc8cc390ff628b541303515df045a209e238e95e7bca677ca6e8ff311` (matches
  the release's listed digest). Downloaded with `gh release download` into
  `D:\bof3x-runs\rl0\ext\apk\`, an empty folder of its own. Never installed,
  never run, never unpacked.
- **`apksigner verify --verbose --print-certs`** (build-tools 35.0.0):
  verifies; APK Signature Scheme **v2 only** (v1, v3, v3.1, v4 false), so no
  signing lineage and no key rotation; one signer.
  - Signer #1 certificate DN: `CN=RecompLauncher, O=RecompLauncher`
  - **Signer #1 certificate SHA-256 digest:
    `d8da33070e8d7a714ec7fc5af25bec00656410276c8b9b9d7d13e7996cace3c5`**
  - SHA-1 `fbadc83fe402dfdedbfdee2a5bb20452b889954f`; RSA 4096; public key
    SHA-256 `8c081a86d460c349694902f0511ba0d14455223800555a5be1f585ec21e51ef5`.
- **`aapt2 dump badging`:** package `com.recomplauncher.app`, versionCode
  9500002, versionName `0.95.0-beta.2`, minSdk 26, targetSdk 37.
- **Stable across releases:** the docs say releases from 0.95 Beta 1 are signed
  with RecompLauncher's own key (alias `recomplauncher`), and "that key never
  changes", since Android installs an update only over the same key
  (`BUILDING.md:168`..`172`). Their CI test builds are signed with a debug key
  and will not pass the check (`BUILDING.md:164`..`166`,
  `build.gradle.kts:56`..`59`). *Docs.* Only beta.2's APK was measured; beta.1's
  was not downloaded.

## 5. A test plan without RecompLauncher

The door refuses every caller but RecompLauncher, so `adb shell content`
(uid 2000, package `com.android.shell`) can test only the refusals. The
accepting path needs a caller the door accepts. *Proposal* (our design): the
door's accepted (package, certificate SHA-256) pair is a build constant;
release builds carry only section 4's; a test build carries one more, a tiny
**test caller** APK built in our tree (like the `org.bof3x.tmp.*` probes in
`android/app/build.gradle`) signed with our debug key. The test caller runs
the sequence of 5.2 with the same Android calls the launcher makes (1.3) and
prints each answer. The release build must be checked to hold no second pair
(5.1 step 2).

### 5.1 Refusals, with `adb` (emulator `bof3x35`, release or debug build)

Set `MSYS_NO_PATHCONV=1` in Git Bash; `A=content://io.github.kerokline.bof3x.recompsaves`
(`.debug` before `.recompsaves` for the debug build).

1. `adb -s emulator-5554 shell content call --uri $A --method info`
   → refused (the tool prints a `SecurityException`; no `places`).
2. `content call --uri $A --method list` → refused.
3. `content read --uri $A/0/BISLPS00.DAT` → refused, no bytes.
4. `content write --uri $A/0/BISLPS00.DAT.rl-part < somefile` → refused; the
   file does not appear in `/sdcard/Android/data/<pkg>/files/game/`.
5. `content call --uri $A --method move --arg 0/BISLPS00.DAT.rl-part --extra to:s:0/BISLPS00.DAT`
   and `content call --uri $A --method delete --arg 0/BISLPS00.DAT` → refused;
   the save is unchanged (`adb shell sha256sum` before and after).
6. `content query --uri $A/0` → refused or unsupported, never rows.
7. With the release APK: `apksigner`/`aapt2` show the package; a search of the
   built door for the test caller's digest finds nothing (the second pair is
   test-only).

### 5.2 The accepted path (test build plus the test caller)

Before: in `<files>/game/` put `BISLPS00.DAT`, `BISLPS03.DAT`, `BISLPS0A.DAT`
(any bytes; real saves are better), a quicksave `BISLPS10.DAT`, `BISLPS10.TMP`,
and note `sha256sum` of every file under `game/` (including `DAT/`, `BGM/`,
`SND/`, `BOF3.CFG`).

1. **Resolve:** `resolveContentProvider("<pkg>.recompsaves", 0)` gives our
   package, `exported` true.
2. **`info`** → `places` = 1 (or 16 under shared saves).
3. **`list`** → `files` = exactly `0/BISLPS00.DAT`, `0/BISLPS03.DAT`,
   `0/BISLPS0A.DAT` (16-place layout: `0/BISLPS00.DAT`, `3/BISLPS03.DAT`,
   `10/BISLPS0A.DAT`); `sizes` their lengths; `times` their
   `lastModified()` in ms; three arrays of equal length; no quicksave, no `.TMP`,
   nothing of `DAT/`, `BGM/`, `SND/`, no `BOF3.CFG`; no `error`.
4. **Read** each listed path with `openInputStream` → bytes equal the file's
   (compare SHA-256).
5. **Write and move:** `openOutputStream("0/BISLPS03.DAT.rl-part", "wt")`,
   write new bytes, close → `BISLPS03.DAT` unchanged so far, the `.rl-part`
   file holds the bytes. `call move`, arg `0/BISLPS03.DAT.rl-part`, extra
   `to` = `0/BISLPS03.DAT` → `ok` true; `BISLPS03.DAT` holds the new bytes, no
   `.rl-part` left. A new slot the same way (`0/BISLPS05.DAT`) → created.
6. **Write over a longer file with a shorter one** → the result is the shorter
   length (`wt` truncates).
7. **Delete:** `call delete`, arg `0/BISLPS0A.DAT` → `ok` true; gone.
8. **A full push as the launcher does it** (copy = slots 00 and 03 only, the
   game holding 00, 03, 05): write and move both, `list`, delete `0/BISLPS05.DAT`
   → the game holds 00 and 03 alone.
9. **Refusals of names:** each fails (exception or `ok` false) and changes
   nothing: `openOutputStream("0/BOF3.CFG.rl-part")`,
   `openOutputStream("0/BISLPS10.DAT.rl-part")` (a quicksave),
   `openOutputStream("0/../BISLPS00.DAT.rl-part")`, `"1/BISLPS00.DAT.rl-part"`
   with `places` = 1, `move` with `to` not equal to the temporary name less its
   suffix, `move` of a temporary that does not exist, `delete` of
   `0/BISLPS10.DAT`, `delete` of `0/DAT`, `openInputStream("0/BOF3.CFG")`.
10. **Empty and error:** with no `BISLPS0?.DAT` in `game/` → three empty
    arrays; with `game/` absent → three empty arrays; with external storage
    unavailable (`getExternalFilesDir` null) → `error` or an exception, never
    empty arrays.
11. **Process not running:** `adb shell am force-stop <pkg>`, then `info` →
    answers (the provider starts the process with no activity, and no game
    code runs).
12. **After:** every file under `game/` but the saves the steps changed has
    its old SHA-256.

### 5.3 With RecompLauncher (the round's done-criterion 5, on the Switch)

Back a save up, delete it in the game, restore it from RecompLauncher; and
under shared saves, a save made on a PC loads on the Switch and the reverse.
Only this run proves the certificate check against the real caller.

## 6. Still unknown

- **How their door checks the caller** (uid or calling package; which
  certificate API; the lineage): in the file not read. Section 1.9's design is
  ours; 5.3 is its proof.
- **The provider's routing of `openInputStream` and `"wt"`** (1.3): Android's
  behaviour as we know it, not measured here.
- **What their door does with a name it does not serve**, and whether it keeps
  file times on `move`: not read; ours chooses (section 2).
- **Whether the launcher ever pushes while our game is in the foreground of
  another task** (the player switching back to the launcher mid-game and
  restoring): the client does not guard it (1.6). Whether the game, holding a
  slot list in memory, then shows a stale list is a test of our own.
- **What a synced quicksave does** on another build: moot under section 3's
  layout, where no quicksave is synced.
- **beta.1's certificate:** not measured (only beta.2 was downloaded); the docs
  say the key is the same.
