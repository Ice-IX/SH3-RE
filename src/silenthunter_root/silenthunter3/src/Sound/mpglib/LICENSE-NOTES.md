# Sound.act mpglib: licence notes

Sound.act's MP3 decoder is Ubisoft's C++ port of Michael Hipp's mpglib. The files in this folder are this
project's reconstruction of that port from the original's code (docs/dll-rebuild/P11.md). The port is a
derivative of mpglib, so this reconstruction is too: it follows the structure and algorithm of the mpglib
that ships with LAME 3.96.1, and it carries the original's changes. Those files are `common.cpp`,
`decode.cpp`, `interface.cpp`, `layer2.cpp`, `layer3.cpp`, `tabinit.cpp`, `dct64.cpp` and `mpglib.h`.

## LAME 3.96.1 code used at build time (LGPL, not distributed here)

Some parts of LAME's mpglib are used unchanged: the layer 2 / layer 3 tables and three DCT routines. LAME
distributes mpglib under the **GNU Library General Public License, version 2 or later** (LAME's `COPYING`
and `LICENSE`). **None of that code is in this repository.** It is a build dependency, like the DirectX 9
SDK and the Xiph.Org libraries:

* The user provides the release archive `lame-3.96.1.tar.gz` (or build.ps1's setup downloads it).
  `re/tools/third_party.py extract` checks its SHA-256 and extracts it. Then it writes the excerpts below to
  `<third-party root>\lame-3.96.1\derived\lame\`.
* Each excerpt is a verbatim range of lines from a verified file, with no change at all.
  `re/tools/data/third_party.json` holds only the file names, the line numbers and the SHA-256s of the source
  files and of the excerpts.
* Sound's `build.json` adds that folder to the include path (`tp:lame-3.96.1/derived`).

| excerpt | from LAME 3.96.1 | lines | included by |
|---|---|---|---|
| `lame/dct64.h` | `mpglib/dct64_i386.c` (dct64_1, dct64) | 22-325 | `dct64.cpp` |
| `lame/dct36_12.h` | `mpglib/layer3.c` (dct36, dct12) | 1230-1482 | `layer3.cpp` |
| `lame/bandinfo.h` | `mpglib/layer3.c` (the `bandInfo` table) | 48-94 | `layer3.cpp` |
| `lame/huffman_tabs.h` | `mpglib/huffman.h` (tab0 .. tab_c1) | 15-288 | `layer3.cpp` |
| `lame/huffman_ht.h` | `mpglib/huffman.h` (`ht[]`'s initialiser) | 290-324 | `layer3.cpp` |
| `lame/huffman_htc.h` | `mpglib/huffman.h` (`htc[]`) | 326-330 | `layer3.cpp` |
| `lame/l2tables.h` | `mpglib/l2tables.h` (whole file) | 1-155 | `layer2.cpp` |

There is no patch. Where the original differs from LAME's declarations, our own files make the change around
the include:

* `layer3.cpp` defines `struct newhuff` with non-const members (LAME's `huffman.h` lines 9-13 are not used).
  It also declares `ht[]` as `static struct newhuff ht[] =` before LAME's initialiser, because the original
  keeps `ht[]` in .data and `htc[]` in .rdata.
* `layer3.cpp` puts `static` before the `bandInfo` excerpt.
* `layer2.cpp` maps LAME's struct name with `#define al_table2 al_table`.

The licence for the repository as a whole is the user's decision. Nothing here comes from the GPL
mpglib 0.2 / mpg123 releases.

## Other third-party code

The Xiph.Org libraries (libogg 1.0, libvorbis 1.0, BSD licence) are not in the repository either. The build
takes them from their release archives, checked by SHA-256, the same way (`re/tools/third_party.py`,
`re/tools/data/third_party.json`). The tables in our files (tabsel, freqs, mulmul, the layer 2 group tables,
slen / stab, pretab, Ci) are the public MPEG audio constants. The synthesis window (`tabinit.cpp`) holds the
ISO reference decoder's coefficients (11172-3 Annex D), stored as doubles, as the original stores them.
