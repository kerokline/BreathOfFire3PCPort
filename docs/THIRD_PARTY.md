# Third-party code carried in this repository

**Status:** CURRENT (2026-11-22; section 9 added 2026-12-08, sections 10 and 11 2026-12-14)

`CLAUDE.md` rule 5 keeps this list short: nothing copyleft, nothing whose
terms we could not grant on at a handoff ([`LICENSING.md`](LICENSING.md)
§4). Everything below is permissive and its notice is reproduced in full,
which is all its terms ask.

One entry is not permissive: section 9, Recomp Achievements' library,
under its author's own license. Its terms let any game ship it, paid or
free, without asking; we cannot relicense it, and need not, since a
distributor ships it under those same terms with its notice
([`retroachievements-feasibility.md`](retroachievements-feasibility.md) 5a).

## 1. CRT-SatPixie (the `satpixie` look, DIV-0043)

`src/render/satpixie.cpp` is a port to HLSL of the RetroArch preset in
[Conkwer/satpixie-crt-shader](https://github.com/Conkwer/satpixie-crt-shader)
(`satpixie-crt.slangp` and its four `.slang` passes), a fork of Mattias
Gustavsson's "newpixie" CRT shader as adapted for slang by hunterk. The
repository offers it under the MIT license or, alternatively, as public
domain (the Unlicense); we take it under MIT and keep this notice, taken
from the repository's `LICENSE` file on 2026-09-23:

```
------------------------------------------------------------------------------
This software is available under 2 licenses - you may choose the one you like.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2016 Mattias Gustavsson
Permission is hereby granted, free of charge, to any person obtaining a copy of 
this software and associated documentation files (the "Software"), to deal in 
the Software without restriction, including without limitation the rights to 
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies 
of the Software, and to permit persons to whom the Software is furnished to do 
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all 
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE 
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this 
software, either in source code form or as a compiled binary, for any purpose, 
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this 
software dedicate any and all copyright interest in the software to the public 
domain. We make this dedication for the benefit of the public at large and to 
the detriment of our heirs and successors. We intend this dedication to be an 
overt act of relinquishment in perpetuity of all present and future rights to 
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN 
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION 
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------
```

## 2. SDL3 (the pad, DIV-0050)

`CMakeLists.txt` fetches [libsdl-org/SDL](https://github.com/libsdl-org/SDL)
at the tag `release-3.4.16` at configure time and builds its joystick and
gamepad layers (no video, audio or render) as a static library into
`bof3x.dll` and, since the same day, into `bof3x-launcher.exe`;
`src/input/pad_sdl.cpp` is the one file that includes it.
(Since then the build takes more of SDL: its audio for the sound output,
DIV-0201; its video for the game's window, the Linux round; and since
2026-11-20 its 2D renderer and file dialog, for the drawn launcher of
section 6. `CMakeLists.txt` says which parts and why.)
Since 2026-12-16 the Windows builds change one file of it, SDL's Direct3D 12 GPU
driver, by `cmake/patches/sdl-d3d12-texture-heaps.patch`, which
`cmake/sdl_patches.cmake` applies at configure time
([`slow-presents.md`](slow-presents.md)): **the SDL in those builds is an altered
version, not the original.** But for that patch's context lines,
nothing of SDL is copied into this repository. SDL is offered under the zlib
license, whose notice, taken from the repository's `LICENSE.txt` on
2026-09-24, is:

```
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

## 3. minimp3 (the MP3 decoder, DIV-0091)

`third_party/minimp3/minimp3.h` is lieff's minimp3, verbatim from
[lieff/minimp3](https://github.com/lieff/minimp3) at commit `ea99364f`
(sha256 of the header `29735314aa1814ca4b089a3605202c1f57af67b3413603dfb246402eff413fd7`),
dedicated to the public domain under CC0 1.0 - the choice is in
[`mp3-decoder-choice.md`](mp3-decoder-choice.md), its use in
[`mp3-decoder.md`](mp3-decoder.md). It is included once, from
`src/audio/mp3.cpp` in the DLL, and once more from
`src/launcher/ui/jukebox_play.cpp` in the launcher (the Jukebox,
[`music-player.md`](music-player.md); `src/launcher/music_player.cpp`
until the Win32 dialogs went at stage P6 of
[`launcher-portable.md`](launcher-portable.md), 2026-11-20). CC0 asks for nothing; the dedication is reproduced
here all the same, from the repository's `LICENSE` file as fetched
2026-10-10 (also at `third_party/minimp3/LICENSE`):

```
CC0 1.0 Universal

Statement of Purpose

The laws of most jurisdictions throughout the world automatically confer
exclusive Copyright and Related Rights (defined below) upon the creator and
subsequent owner(s) (each and all, an "owner") of an original work of
authorship and/or a database (each, a "Work").

Certain owners wish to permanently relinquish those rights to a Work for the
purpose of contributing to a commons of creative, cultural and scientific
works ("Commons") that the public can reliably and without fear of later
claims of infringement build upon, modify, incorporate in other works, reuse
and redistribute as freely as possible in any form whatsoever and for any
purposes, including without limitation commercial purposes. These owners may
contribute to the Commons to promote the ideal of a free culture and the
further production of creative, cultural and scientific works, or to gain
reputation or greater distribution for their Work in part through the use and
efforts of others.

For these and/or other purposes and motivations, and without any expectation
of additional consideration or compensation, the person associating CC0 with a
Work (the "Affirmer"), to the extent that he or she is an owner of Copyright
and Related Rights in the Work, voluntarily elects to apply CC0 to the Work
and publicly distribute the Work under its terms, with knowledge of his or her
Copyright and Related Rights in the Work and the meaning and intended legal
effect of CC0 on those rights.

1. Copyright and Related Rights. A Work made available under CC0 may be
protected by copyright and related or neighboring rights ("Copyright and
Related Rights"). Copyright and Related Rights include, but are not limited
to, the following:

  i. the right to reproduce, adapt, distribute, perform, display, communicate,
  and translate a Work;

  ii. moral rights retained by the original author(s) and/or performer(s);

  iii. publicity and privacy rights pertaining to a person's image or likeness
  depicted in a Work;

  iv. rights protecting against unfair competition in regards to a Work,
  subject to the limitations in paragraph 4(a), below;

  v. rights protecting the extraction, dissemination, use and reuse of data in
  a Work;

  vi. database rights (such as those arising under Directive 96/9/EC of the
  European Parliament and of the Council of 11 March 1996 on the legal
  protection of databases, and under any national implementation thereof,
  including any amended or successor version of such directive); and

  vii. other similar, equivalent or corresponding rights throughout the world
  based on applicable law or treaty, and any national implementations thereof.

2. Waiver. To the greatest extent permitted by, but not in contravention of,
applicable law, Affirmer hereby overtly, fully, permanently, irrevocably and
unconditionally waives, abandons, and surrenders all of Affirmer's Copyright
and Related Rights and associated claims and causes of action, whether now
known or unknown (including existing as well as future claims and causes of
action), in the Work (i) in all territories worldwide, (ii) for the maximum
duration provided by applicable law or treaty (including future time
extensions), (iii) in any current or future medium and for any number of
copies, and (iv) for any purpose whatsoever, including without limitation
commercial, advertising or promotional purposes (the "Waiver"). Affirmer makes
the Waiver for the benefit of each member of the public at large and to the
detriment of Affirmer's heirs and successors, fully intending that such Waiver
shall not be subject to revocation, rescission, cancellation, termination, or
any other legal or equitable action to disrupt the quiet enjoyment of the Work
by the public as contemplated by Affirmer's express Statement of Purpose.

3. Public License Fallback. Should any part of the Waiver for any reason be
judged legally invalid or ineffective under applicable law, then the Waiver
shall be preserved to the maximum extent permitted taking into account
Affirmer's express Statement of Purpose. In addition, to the extent the Waiver
is so judged Affirmer hereby grants to each affected person a royalty-free,
non transferable, non sublicensable, non exclusive, irrevocable and
unconditional license to exercise Affirmer's Copyright and Related Rights in
the Work (i) in all territories worldwide, (ii) for the maximum duration
provided by applicable law or treaty (including future time extensions), (iii)
in any current or future medium and for any number of copies, and (iv) for any
purpose whatsoever, including without limitation commercial, advertising or
promotional purposes (the "License"). The License shall be deemed effective as
of the date CC0 was applied by Affirmer to the Work. Should any part of the
License for any reason be judged legally invalid or ineffective under
applicable law, such partial invalidity or ineffectiveness shall not
invalidate the remainder of the License, and in such case Affirmer hereby
affirms that he or she will not (i) exercise any of his or her remaining
Copyright and Related Rights in the Work or (ii) assert any associated claims
and causes of action with respect to the Work, in either case contrary to
Affirmer's express Statement of Purpose.

4. Limitations and Disclaimers.

  a. No trademark or patent rights held by Affirmer are waived, abandoned,
  surrendered, licensed or otherwise affected by this document.

  b. Affirmer offers the Work as-is and makes no representations or warranties
  of any kind concerning the Work, express, implied, statutory or otherwise,
  including without limitation warranties of title, merchantability, fitness
  for a particular purpose, non infringement, or the absence of latent or
  other defects, accuracy, or the present or absence of errors, whether or not
  discoverable, all to the greatest extent permissible under applicable law.

  c. Affirmer disclaims responsibility for clearing rights of other persons
  that may apply to the Work or any use thereof, including without limitation
  any person's Copyright and Related Rights in the Work. Further, Affirmer
  disclaims responsibility for obtaining any necessary consents, permissions
  or other rights required for any use of the Work.

  d. Affirmer understands and acknowledges that Creative Commons is not a
  party to this document and has no duty or obligation with respect to this
  CC0 or use of the Work.

For more information, please see
<http://creativecommons.org/publicdomain/zero/1.0/>
```

## 4. xdelta3 (the DJW stage of `tools/vcdiff.py`; read, not carried)

`tools/vcdiff.py` reads a romhack's `.xdelta` (docs/romhack-mods.md). The
VCDIFF container is RFC 3284. The secondary compressor xdelta3 calls DJW has no
specification but its source, so its decoder here was written from a reading of
`xdelta3/xdelta3-djw.h` in <https://github.com/jmacd/xdelta> (Copyright 2016
Joshua MacDonald, Apache License 2.0), 2026-11-10. No line of that file is in
this repository: the Python is this project's own, and what it shares with the
source is the format - the bit order, the field widths, and the 21-entry
starting order of the code-length list (`DJW_CLEN_MTF`). Listed here so the
origin of that format knowledge is on record; no notice is owed for it.

## 5. bof3-player's psx-formats and psx-machine (the PSX movie and XA decoders, DIV-0214, DIV-0215)

`src/media` (the STR movie, the XA ADPCM decoder, the XA clip reader;
[`psx-media-round.md`](psx-media-round.md)) ports two parts of
[bof3-player](https://github.com/raulcorreia7/bof3-player) at `da74b60`
(2026-11-09), the work of frost (raulcorreia7), who also made the port, from
Rust to C++: the MDEC's dequantization, inverse DCT and
color conversion (`psx-machine/src/mdec.rs`) and the XA ADPCM sound-group
decode (`psx-formats/src/xa.rs`, `adpcm.rs`). The STR frame assembly, the BS
v2 bitstream reader and the resampler are this project's own, from psx-spx.
bof3-player is MIT; its notice, from its `LICENSE`:

```
MIT License

Copyright (c) 2026 Raúl Correia and BOF3 contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 6. Dear ImGui and Droid Sans (the drawn launcher, `bof3x-launcher` since stage P6)

`CMakeLists.txt` fetches [ocornut/imgui](https://github.com/ocornut/imgui) at
the tag `v1.92.9b` (commit `f1cc2ae1`) at configure time, as it fetches SDL3,
and compiles its four core files, its `std::string` helper and its two SDL3
backends into a static library that only the drawn launcher links
([`launcher-portable.md`](launcher-portable.md), stage P1; the owner's call
of 2026-11-19). `src/launcher/ui/ui_imgui.cpp` is the one file that includes
it. Nothing of Dear ImGui is copied into this repository. Since the cutover
(stage P6, 2026-11-20) the drawn launcher is the player's `bof3x-launcher`,
and the release ships it: `tools/make_release.py` copies the fetched tree's
own `LICENSE.txt` into the zip as `licenses\dear-imgui\LICENSE.txt`. Dear
ImGui is MIT; its notice, from the tag's `LICENSE.txt`:

```
The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

**Droid Sans.** The drawn launcher's text font is `misc/fonts/DroidSans.ttf`
from the same fetched tree, built into the executable as a byte array at
build time (`tools/embed_file.py`); the file is not copied into this
repository. Dear ImGui's `docs/FONTS.md` gives it as "DroidSans.ttf, by Steve
Matteson, Apache License 2.0". **Paid at stage P6 (2026-11-20):** the
Apache License 2.0's text (its section 4(a) asks for a copy of the license
with a redistribution) is in
[`third_party/droid-sans/`](../third_party/droid-sans), taken from the
license's own text as a Debian system holds it
(`/usr/share/common-licenses/Apache-2.0`, sha256 `cfc7749b...bc523d30`, in
full in the folder's `README-bof3x.txt`), and the release carries it with
that README as `licenses\droid-sans\`. The font's own notices, read from
the name table of the file the build embeds (sha256 `4e2371bc...401f581072ecd3`):
copyright "Digitized data copyright (c) 2007, Google Corporation."; trademark
"Droid is a trademark of Google and may be registered in certain
jurisdictions."; maker Ascender Corporation; license "Licensed under the
Apache License, Version 2.0" with the license's URL; version "Version 1.00
build 113". The README repeats them. The fetched tree holds no NOTICE file
for the font, so section 4(d) asks nothing more. Which font ships, for the text and for the
banner, was the owner's call ([`launcher-portable.md`](launcher-portable.md)
section 7, call 2): Droid Sans stays the text font (the owner, 2026-11-20),
and the banner's font is section 7's. **In the game too, since 2026-12-12**
([`achievements-round.md`](achievements-round.md) stage D, step D-2): the
notices the game draws on its window use the same font file, built into the
game's program as bytes by the same tool (`cmake/overlay_text.cmake`,
`cmake/imgui_source.cmake`), and draw it with `imstb_truetype.h` from the
same fetched tree: stb_truetype by Sean Barrett, which its own text offers
under the MIT license or as public domain, and which Dear ImGui's
`LICENSE.txt` in the release covers as part of that tree.
`src/render/text_face.cpp` is the one file that includes it. Nothing new is
copied into this repository and the release's `licenses\` folders are as
before. It holds no Japanese or
Chinese: the pages that show such text (the Jukebox's titles, a save's
names) need a font that does before stage P5.

## 7. TeX Gyre Pagella (the drawn launcher's banner)

[`third_party/tex-gyre-pagella/`](../third_party/tex-gyre-pagella) holds
`texgyrepagella-regular.otf`, version 2.609 (31 March 2026), byte for byte
from the OpenType archive on [GUST's page of the
font](https://www.gust.org.pl/projects/e-foundry/tex-gyre/pagella) (sha256
`5dcecb4f...538e100f`, in full in the folder's `README-bof3x.txt`), with the
family's manifest, the GUST Font License and the LPPL 1.3c text beside it.
The drawn launcher draws its banner with it, in place of the Win32 launcher's
Palatino Linotype, which is Windows' font and cannot ship (the owner's
choice, 2026-11-20; [`launcher-portable.md`](launcher-portable.md) section
9). The build writes the file into `bof3x-launcher` (until stage P6,
`bof3x-launcher-ui`) as a byte array (`tools/embed_file.py`).

The font is offered under the GUST Font License, whose text is:

```
% This is version 1.0, dated 22 June 2009, of the GUST Font License.
% (GUST is the Polish TeX Users Group, https://www.gust.org.pl)
%
% For the most recent version of this license see
% https://www.gust.org.pl/fonts/licenses/GUST-FONT-LICENSE.txt
% or
% https://tug.org/fonts/licenses/GUST-FONT-LICENSE.txt
%
% This work may be distributed and/or modified under the conditions
% of the LaTeX Project Public License, either version 1.3c of this
% license or (at your option) any later version.
% 
% Please also observe the following clause:
% 1) it is requested, but not legally required, that derived works be
%    distributed only after changing the names of the fonts comprising this
%    work and given in an accompanying "manifest", and that the
%    files comprising the Work, as listed in the manifest, also be given
%    new names. Any exceptions to this request are also given in the
%    manifest.
%    
%    We recommend the manifest be given in a separate file named
%    MANIFEST-<fontid>.txt, where <fontid> is some unique identification
%    of the font family. If a separate "readme" file accompanies the Work, 
%    we recommend a name of the form README-<fontid>.txt.
%
% The latest version of the LaTeX Project Public License is in
% https://www.latex-project.org/lppl.txt and version 1.3c or later
% is part of all distributions of LaTeX version 2006/05/20 or later.
```

**What the license asks, as this project reads it** (a reading, not advice;
the LPPL 1.3c's text is in the folder):

- The LPPL's clause 2 counts the distribution of a part of the Work as a
  modification. The Work is the whole family that the manifest lists, and
  this repository and the launcher carry one file of it. So both carry a
  Derived Work, under clause 6.
- Clause 6 asks, for that: a prominent notice of what was changed (6b), no
  suggestion that the authors support the copy (6c), and the whole
  unchanged Work or where to get it (6d). `README-bof3x.txt` in the folder
  says the three. Clause 6a (a changed component names itself as changed
  when it is used with its Base Interpreter) is about use with TeX; the
  file is unchanged and keeps its name.
- The GUST license's own clause asks, and does not require, that a derived
  work's fonts take new names. The file is unchanged, so it keeps its name.
- Clause 11: the license puts no condition on works that are not the Work,
  or on putting them together with it. It asks nothing of the launcher's
  own code. That is why it is here under `CLAUDE.md` rule 5: it is not a
  copyleft over the program, and what it asks travels with the font file
  as a notice does.

**Paid at stage P6 (2026-11-20):** the folder's four text files (the
license, the LPPL text, the manifest, the README) go into every release zip
as `licenses\tex-gyre-pagella\` (`tools/make_release.py`), since the
release distributes the font inside the program.

## 8. DXVK-native and what it carries (the Linux build's renderer, docs/linux-round.md)

The Linux build draws through Direct3D 11 on Vulkan: `cmake/dxvk_native.cmake`
fetches [doitsujin/dxvk](https://github.com/doitsujin/dxvk) at v3.1.1 (commit
`b1a1c99ab52b687cf950d62c88bc2fa316b41663`, the one `cmake/dxvk_headers.cmake`
names) with its submodules, at configure time, and builds two shared
libraries with meson: `libdxvk_d3d11.so` and `libdxvk_dxgi.so`. The Linux
tarball ships them beside the ELF as `libdxvk_d3d11.so.0` and
`libdxvk_dxgi.so.0` (the decision: [`linux-round.md`](linux-round.md) section
6, call 1). The Windows build does not use DXVK; its zips hold none of this.
Nothing of DXVK is copied into this repository. **Paid with the Linux
tarball (2026-11-22, group D2):** `tools/make_release.py --linux` copies each
notice below from the fetched tree into `licenses/` and stops if one is
missing or is not the expected text.

What is in the two libraries, read from the tree the build fetched
(`build-linux-x86_64/_deps/dxvk-native/src/dxvk_native`) and its meson build
(`build.ninja` compiles `subprojects/dxbc-spirv` and `subprojects/libdisplay-info`;
meson found no system `libdisplay-info` and built its fallback subproject):

| Work | How it is in the libraries | License | File, sha256 | In the tarball |
|---|---|---|---|---|
| DXVK | compiled | zlib/libpng | `LICENSE`, `a5cb1a6d...3e30ce64` | `licenses/dxvk/LICENSE` |
| dxbc-spirv (Philip Rebohle) | compiled (DXVK's shader compiler) | MIT | `subprojects/dxbc-spirv/LICENSE`, `0f8a5e68...e0e69ad8` | `licenses/dxbc-spirv/LICENSE` |
| libdisplay-info (DXVK's fork, branch `windows`, `275e6459`) | compiled (meson's fallback) | MIT | `subprojects/libdisplay-info/LICENSE`, `15b39624...d339eedd` | `licenses/libdisplay-info/LICENSE` |
| Vulkan-Headers (Khronos) | headers compiled against | Apache-2.0 OR MIT | `include/vulkan/LICENSE.md`, `ac24e5ea...da1ec7bc`, and its `LICENSES/` | `licenses/vulkan-headers/` |
| SPIRV-Headers (Khronos) | headers compiled against | MIT (Khronos's wording) | `include/spirv/LICENSE`, `ea43b1de...b6307613` | `licenses/spirv-headers/LICENSE` |
| MinGW-w64's DirectX headers (Joshua Ashton's copy) | headers compiled against | LGPL-2.1+, with the use of such headers left free (below) | `include/native/directx/README.md` and `COPYING.MinGW-w64.txt` (`f38e6194...5a7127f1`) | `licenses/mingw-directx-headers/` |

**The DirectX headers.** Their folder's README says the headers are under the
LGPL 2.1 and quotes the LGPL 2.1's section 5, paragraph 4: an object file
that uses only numerical parameters, data structure layouts and accessors,
and small macros and inline functions is unrestricted. The engine has
compiled against the same headers since wave 2 (`cmake/dxvk_headers.cmake`).
Nothing of them is vendored, and this project reads the use as that
paragraph allows it (a reading, not advice; [`LICENSING.md`](LICENSING.md)
section 4 is about vendoring copyleft source, which this is not). The
tarball carries the README and the license file so the notice travels with
the libraries.

**Checked at the source, 2026-11-22 (the owner asked).** In the fetched tree:
- The grant is MinGW-w64's own, not only the README's summary:
  `COPYING.MinGW-w64.txt` lines 70 to 84, "DirectX and DDK headers", say
  the headers are LGPLv2.1+ and that using them "doesn't make LGPLv2.1
  apply to your code", and quote the same paragraph.
- 34 of the folder's 62 headers carry the LGPL 2.1-or-later notice in the
  file (Wine's, e.g. `d3dcompiler.h`); the others are generated by WIDL
  from Wine's IDL (`d3d11.h`, `dxgi.h`) and carry no notice of their own,
  so the folder's statement is what covers them.
- The engine includes three of them: `<d3d11.h>`, `<dxgi.h>`,
  `<d3dcompiler.h>` (grep over `src/`). The longest inline function in
  `d3d11.h`, `dxgi.h`, `d3dcommon.h`, `d3d11_1.h` and `dxgi1_2.h` is 3
  lines; the paragraph's limit is ten.
- **The Windows builds have always been in the same position:** llvm-mingw's
  `<d3d11.h>` is MinGW-w64's header too (the preprocessor resolves it to the
  toolchain's `include/d3d11.h`), as for every program built with MinGW-w64.
  The Linux build adds no new kind of use.

So the reading stands on the licensor's own statement: nothing LGPL is
vendored or linked as a library, the headers are used as the paragraph
describes, and [`LICENSING.md`](LICENSING.md) section 4 (never vendor
copyleft) is not touched. This is the project's reading of the texts, not
legal advice; a commercial handoff's counsel would read the same two files.

DXVK's notice, from the commit's `LICENSE`:

```
                  Copyright (c) 2017 Philip Rebohle
                  Copyright (c) 2019 Joshua Ashton
                  Copyright (c) 2019 Robin Kertels
                  Copyright (c) 2023 Jeffrey Ellison

                          zlib/libpng license

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

– The origin of this software must not be misrepresented; you must not
  claim that you wrote the original software. If you use this software
  in a product, an acknowledgment in the product documentation would be
  appreciated but is not required.

– Altered source versions must be plainly marked as such, and must not
  be misrepresented as being the original software.

– This notice may not be removed or altered from any source distribution.
```

The MIT notices of dxbc-spirv ("Copyright (c) 2025 Philip Rebohle") and
libdisplay-info ("Copyright (c) 2022 The libdisplay-info Contributors") are
the standard MIT text, word for word as section 5's but for those lines;
the tarball holds each file whole.

**SDL3 on Linux** (section 2): the Linux build links SDL3 as a shared library
and ships it as `libSDL3.so.0`, where Windows links it statically. Its
license is section 2's zlib notice; the tarball carries the fetched tree's
`LICENSE.txt` as `licenses/sdl3/LICENSE.txt`.

**The C++ runtime inside DXVK's libraries.** DXVK's `meson.build` links its
native libraries with `-static-libgcc -static-libstdc++` (lines 172-173 at
that commit), so each of the two holds the parts of GCC's libstdc++ and
libgcc it uses, from the build machine's GCC; neither names
`libstdc++.so.6` as `NEEDED` (`readelf -d`). Those libraries are GPL-3.0
with the GCC Runtime Library Exception, which lets a program compiled with
them be distributed under any terms. No notice file is owed for that, and
none is added.

**Not in the tarball, and why.** glibc is the player's system's, and so are
libstdc++ and libgcc for `bof3x` and `bof3x-launcher`, which name them as
`NEEDED`. Vulkan's loader (`libvulkan.so.1`) and the graphics driver are the
system's too: no binary in the tarball names the loader as `NEEDED`; DXVK
opens it by name at run time.

## 9. Recomp Achievements' library, and the rcheevos and cJSON inside it (IDEAS I76)

`CMakeLists.txt` fetches
[elripalda/RecompAchievements](https://github.com/elripalda/RecompAchievements)
at commit `89f4c47bbf52bdb0e786273b970b51e8d3a5c075` (2026-12-07) at
configure time and builds its `sdk/` into the static library
`rl_achievements`, which the game links: the `rl_ach_*` calls that report
achievements to RecompLauncher. Nothing of it is copied into this
repository. Its RetroAchievements part (`RL_ACH_RETROACHIEVEMENTS`) is on
for Windows and Linux since 2026-12-09 and off for Android
([`achievements-round.md`](achievements-round.md) C1a): it adds rcheevos'
`client`, `api` and `hash` sources, which are the same rcheevos under the
same MIT notice below, and links Windows' own `winhttp`. The license's
section 2 covers the whole of the Software, this part with it.

The commit is pinned because the terms are "version 1.0" of a young
project: a later commit may change them. Read at this commit on 2026-12-08
(the reading: [`retroachievements-feasibility.md`](retroachievements-feasibility.md)
5a). What it asks of us: keep its license and copyright notice with any copy
of its source, and keep the notices of rcheevos and cJSON (its section 2).
We ship no copy of its source; the release carries the three notices below
with the compiled library all the same.

The library's license, from the commit's `LICENSE`:

```
Recomp Achievements License, version 1.0

Copyright (c) 2026 Ripalda (github.com/elripalda). All rights not granted below are reserved.

1. What's covered

"The Software" is everything in this repository: the rl-achievements library, its bridges, tests
and build files, the documentation, and the list format and channel described in it.

A "Game" is a recompilation, decompilation, source port or other build of a particular game, or an
original game.

A "Launcher" is software, or a service behind it, whose job is to find, install, start, manage or
show games made by other people: launchers, front-ends, stores, library managers, emulator
front-ends, overlays and the like. RecompLauncher is the Launcher the Software was made for.

2. Free for every game

You may use, copy, modify and distribute the Software in or with a Game, in source or compiled form,
for free or as part of a paid product, without asking us, as long as:
  a. this license and the copyright notice stay with any copy of the Software's source, and
  b. the notices of the third-party parts (section 5) stay with them.
A Game doesn't need to say it uses the Software, though "Supports Recomp Achievements" is welcome.

A Game may also talk to RecompLauncher over the channel with its own code, written from the
documentation, under any license the Game likes.

Open-source games: if a Game is released under the GNU General Public License (any version) or another
license approved by the Open Source Initiative, you may also use the Software in that Game under that
license instead of these terms, so the Game can stay fully open source. This only covers the Software
as part of that Game. It gives no permission for Launchers (section 3) and no rights to our names
(section 4).

3. Launchers need our written permission

The permission in section 2 doesn't cover Launchers. Using the Software, or anything made from it,
in or for a Launcher (for example to receive the channel's messages from a Game, to read or show
Recomp Achievements lists, unlocks, profiles or leaderboards, or to offer the same achievements under
another name) requires our written permission first.

If you'd like Recomp Achievements in your launcher, open an issue on this repository or write to
info@recompstore.com. We're glad to talk about it.

4. Names and logos

This license gives no rights to the names "Recomp Achievements", "RecompLauncher" or "RecompStore",
or to their logos, beyond saying truthfully that a Game supports Recomp Achievements.

5. Third-party parts

sdk/third_party/rcheevos (rcheevos, MIT License) and sdk/third_party/cjson (cJSON, MIT License) are
included under their own licenses, which are in their folders. This license doesn't change them.

6. No warranty

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN
NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

7. Ending

If you break these terms, your permission under this license ends. It comes back if you fix it
within 30 days of hearing from us, the first time.
```

**rcheevos** (the tree's `sdk/third_party/rcheevos`, its `VERSION`
`eea6461f`, 2026-11-05) is MIT, "Copyright (c) 2018 RetroAchievements.org";
**cJSON** (`sdk/third_party/cjson`, 1.7) is MIT, "Copyright (c) 2009-2017
Dave Gamble and cJSON contributors". Each notice is the standard MIT text,
word for word as section 5's but for its copyright line.

## 10. The CHD format (`tools/chd.py`; known, not carried)

`tools/chd.py` reads MAME's CHD images (docs/install-sources.md 4.3). The
format has no specification but MAME's source: the version 5 header and hunk
map, the map's Huffman code, the CD codecs and the CD frame are what
`chd.cpp`, `chdcodec.cpp`, `huffman.cpp` and `cdrom.cpp` of
<https://github.com/mamedev/mame> define (BSD-3-Clause), and libchdr
(<https://github.com/rtissera/libchdr>, BSD-3-Clause) reads the same. The
Python was written on 2026-12-14 from the writer's knowledge of that format,
with no file of either project open and no line of either in this
repository; what it shares with them is the format - the field offsets, the
entry types of the map, the bit order. The parity of a CD sector is the
CD-ROM standard's (ECMA-130). It was proved against data and not against
that source: seven CHDs give their plain images' sha256. Listed here so the
origin of the format knowledge is on record; no notice is owed for it.

The `zstandard` package that the Windows release bundles for a CHD packed
with Zstandard is not in this repository: it is a pinned wheel that
`tools/make_release.py` fetches, and the release's `THIRD_PARTY_RUNTIME.txt`
names it and its license.

## 11. CPython for Android in the game's APK (the importer on the device; not in this repository)

[`docs/android-install-round.md`](android-install-round.md), wave I1, unit
I1-i (the owner's call 1 of that round). `tools/android_payload.py` fetches
python.org's own Android packages of CPython 3.14.11
(`python-3.14.11-aarch64-linux-android.tar.gz` and
`python-3.14.11-x86_64-linux-android.tar.gz`, each pinned by the sha256 in
its python.org Sigstore bundle) into `build-android/python`, at build time
and never into the repository, and packs into the game's APK
`libpython3.14.so`, the extension modules a setup can load and the standard
library, cut (the tool's docstring lists the cut). Nothing is changed in
them. CPython is under the PSF License Agreement, version 2, which is
permissive.

What the cut payload carries besides CPython's own code, read on 2026-12-14
from each project's own text at the version the package's `android.py`
names (its dependency list: `bzip2-1.0.8`, `libffi-3.4.4`, `xz-5.4.6`,
`zstd-1.6.0`, `openssl-3.5.10`, `sqlite-3.53.4`):

| Code | In | License | Copyleft |
|---|---|---|---|
| CPython | `libpython3.14.so`, the modules, the library | PSF License Agreement v2 (the package's `LICENSE.txt`) | no |
| mimalloc, SipHash, David Gay's dtoa, cfuhash, GUS | `libpython3.14.so` | MIT, MIT, Gay's permissive notice, BSD-3-Clause, BSD-2-Clause (CPython's `Doc/license.rst`) | no |
| the Mersenne Twister, libmpdec, expat, the Zstandard bindings, asyncio's uvloop parts | `_random`, `_decimal`, `pyexpat`, `_zstd`, `asyncio` | BSD-3-Clause, BSD-2-Clause, MIT, BSD-3-Clause, MIT (the same file) | no |
| HACL* | `_md5`, `_sha1`, `_sha2`, `_sha3`, `_blake2`, `_hmac` | MIT (each file's head, `Modules/_hacl`) | no |
| bzip2 1.0.8 | `_bz2` | bzip2's own BSD-style license | no |
| liblzma of xz 5.4.6 | `_lzma` | public domain (xz's `COPYING`; the GPL and LGPL there cover the command-line tools and scripts, which are not carried) | no |
| zstd 1.6.0 | `_zstd` | BSD-3-Clause or GPL-2.0, at the taker's choice: taken under BSD-3-Clause, the `LICENSE` file | no (as taken) |
| libffi 3.4.4 | `_ctypes` | MIT | no |
| zlib | `zlib`, `binascii` | Android's own `libz.so`, not carried | - |
| OpenSSL 3.5.10 | `_hashlib`, `libcrypto_python.so` | Apache License 2.0 | not carried (below) |
| SQLite | `_sqlite3` | public domain | not carried |

**OpenSSL is left out**: without `_hashlib`, `hashlib` takes CPython's own
HACL* hashes. A US setup in the emulator (API 35, x86-64) made the same
4,070 files, byte for byte, with and without it, in the same time (109 to
111 s without, 110 and 114 s with, under load) and about the same peak
memory (174 to 190 MB PSS without, 179 and 201 MB with) (the round's I1-i "as run", 2026-12-14). It saves about
1.7 to 1.8 MB for each ABI in the APK (the ABI's zip, compressed). `tools/android_payload.py --openssl` would carry it,
and then its Apache 2.0 text with it.

**Where the notices go:** the APK's `assets/licenses/python/`, written by the
tool at each build: CPython's `LICENSE.txt` from the package; CPython's
`Doc/license.rst` of the tag `v3.14.11` (the incorporated software's
notices, in full); HACL*'s MIT notice (the head of
`Modules/_hacl/Hacl_Hash_SHA2.c` at that tag); expat's `COPYING`; bzip2's
`LICENSE` (tag `bzip2-1.0.8`); xz's `COPYING` (`v5.4.6`); zstd's `LICENSE`
(`v1.6.0`); libffi's `LICENSE` (`v3.4.4`); and a `README.txt` that says which
file covers which module. Each fetched text is pinned by sha256 in the tool,
as the packages are. The importer's own files in the payload are this
project's (`LICENSE`).

*The APK carried no notice file before this section: SDL3 (section 2),
Recomp Achievements and its two (section 9) and Droid Sans (section 6, in
the game's notices) are in it without one. Not this unit's to change;
written down for the Android round.*

## 12. CPython for macOS in `bof3x.app` (the importer on a Mac; not in this repository)

[`macos-round.md`](macos-round.md), wave M3 (its call 7: the app carries a
Python). `tools/release_macos.py` fetches python-build-standalone's build of
CPython 3.13.16 for Apple silicon (release `20261020`,
`install_only_stripped`), pinned by its sha256, and three wheels from PyPI,
pinned likewise: Pillow 12.0.0, capstone 5.0.9 and zstandard 0.24.0. None of
it is in this repository. Tcl, Tk, pip, the test suite and the headers are
left out of the app.

What the `python3` program links in, read on 2026-12-20 from the
`PYTHON.json` and the `licenses/` folder of the same release's full archive:

| Code | Module | License | Copyleft |
|---|---|---|---|
| CPython 3.13.16, with what it holds (expat's copy, the Mersenne Twister and others) | - | PSF License Agreement v2, and the notices in the same text | no |
| HACL* | `_md5`, `_sha1`, `_sha2`, `_sha3`, `_blake2` | MIT | no |
| bzip2 | `_bz2` | bzip2's own BSD-style license | no |
| expat | `pyexpat` | MIT | no |
| libffi | `_ctypes` | MIT | no |
| liblzma | `_lzma` | 0BSD | no |
| libuuid | `_uuid` | BSD-3-Clause | no |
| mpdecimal | `_decimal` | BSD-2-Clause | no |
| OpenSSL 3 | `_ssl`, `_hashlib` | Apache License 2.0 | no |
| SQLite | `_sqlite3` | public domain | no |

zlib, ncurses, panel and libedit are macOS's own libraries (the program's load
commands name them in `/usr/lib`), and are not carried.

**Where the notices go:** the zip's `licenses/python/`, from
`third_party/python-macos/`, which holds the texts alone. The wheels keep
their own in their `*.dist-info` folders, and Pillow's lists the libraries in
its wheel. The app's SDL3 is static; its notice is `licenses/sdl3/`.
