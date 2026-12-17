# Sound.act: third-party code

Sound.act decodes the game's music and speech with three public libraries. Their sources are **not** in this
repository: `re/tools/third_party.py` fetches the pinned releases, checks size and SHA-256 against
`re/tools/data/third_party.json` (archive and every source file used), and extracts them below the third-party
root (`SH3_THIRD_PARTY`, default `<root>\third_party`). Both builds (`build.ps1` / `re/tools/build_dll.py sound`
with VC7.1, `build_vs.ps1` / `vs/thirdparty/build_third_party.py` with VS2022) build them from there.

| Library | Version | Licence | Used for | Built from |
|---|---|---|---|---|
| libogg | 1.3.6 | BSD 3-clause (Xiph.Org) | the Ogg container (`framing.c`, `bitwise.c`) | `libogg-1.3.6.tar.gz` |
| libvorbis | 1.3.7 | BSD 3-clause (Xiph.Org) | Vorbis decoding and `vorbisfile` (`COggFile`, SoundReaders.h) | `libvorbis-1.3.7.tar.gz`, without the encoder TU `vorbisenc.c` |
| dr_mp3 | 0.7.4 | MIT No Attribution (MIT-0; its decoder core is based on minimp3, CC0) | MP3 decoding (`CMp3File` / `Mp3Stream`), the low-level `drmp3dec_*` API only | `dr_mp3.h` at dr_libs commit aec2dd2 (tag mp3-0.7.4), compiled by `DrMp3.cpp` |

URLs, sizes and SHA-256s: `re/tools/data/third_party.json` and docs/BUILDING.md.

1.4b shipped libogg 1.0 / libvorbis 1.0 and an mpglib port. The update and the replacement are the user's
decisions of 2026-12-17; `src/tests/Sound/run_ogg_compare.py` and `src/tests/Sound/run_mp3_compare.py` compare the
new decoders' output with 1.4b's (the old xiph 1.0 releases stay pinned as test references only).

Our code that touches the libraries: `SoundReaders.h` (the readers' declarations, the real `vorbisfile.h`),
`SoundFile.cpp` (COggFile, CMp3File), `Mp3Stream.cpp` (frame buffering for dr_mp3), `DrMp3.cpp` (the
`DR_MP3_IMPLEMENTATION` TU). VS2022 x86 forces `vs/thirdparty/vorbis/vorbis_ftoi_sse2.h` into libvorbis so that
its float-to-int rounding uses SSE2 instead of x87 assembly.

Licence notices for binary copies: `dist/THIRD_PARTY_NOTICES.txt` (copied next to sh3.exe by every build). The mpglib
port that this replaced is LGPL-derived and remains only in older commits: see `NOTICE` at the repository root.
