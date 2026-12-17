// DrMp3.cpp - dr_mp3's implementation (mackron/dr_libs dr_mp3.h v0.7.4, taken under its MIT-0 option; based on
// minimp3, CC0): Sound.act's MP3 decoder since 2026-12-17, the user's decision (it replaces 1.4b's port of mpglib;
// src/tests/Sound/run_mp3_compare.py compares the two).  Only the low-level frame API is used (Mp3Stream.cpp's
// Probe / DecodeFrame).  dr_mp3.h is not in this repository: it comes from the verified third-party folder
// (re/tools/third_party.py, package dr_mp3-0.7.4; build.json's include tp:dr_mp3-0.7.4/dr_mp3; THIRD_PARTY.md).
// Nothing else is in this TU, so its functions are dr_mp3's (re/tools/test_coverage.py THIRD_PARTY_OBJS).
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO             // the file is read by Mp3Stream
#include "dr_mp3.h"
