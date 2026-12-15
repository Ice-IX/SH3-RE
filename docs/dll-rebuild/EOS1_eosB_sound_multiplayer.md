### Sound.act and Multiplayer.act: WEAK records, added runs, reviews (eosB fork C)

Coverage comes from P11's harnesses re-run on b2 (`run_pkg.sh p11`; edges in `build\eosB\p11\log\cov_*.log`) and
P12's (`run_pkg.sh p12`; `build\eosB\p12\cov\p12*.jsonl`), plus the runs added here. All added runs go through
P11's own harness pieces (p11game.fuzz / p11lib.run_set over p11's cov.sh = p11emu.py, kbool-format edge log),
at both x87 precisions, with memory reads and call arguments compared; P11_RECORD unset.

**Sound before / after (the original's 699 jccs):** both ways 387 -> 477, one way 211 -> 200, never 103 -> 22.
WEAK records 31 -> 25. Every added run PASSes (1,792 runs incl. one repeated Action set). **Two real differences found** (below).
**Multiplayer:** 15 records, 127 jccs: 119 both, 8 one way, 0 never; no WEAK record. The 8 one-way are reviewed
below.

Tools (re/archive/experiments/eosB):
* `c_sound.py`: SoundSourceCtl::Action (two sets), the CPlaylist track table, LoadDirectory, the volume
  products, the one-jcc records, SoundDataLib::Serialize.
* `c_file.py`: COggFile::Open with a matching cache. `c_ss.py`: the CSSource constructor's file types.
* `c_one.py`: one p11emu run with its full output. `c_vol.sh`: the volume-difference repro.
* `maskeq.py`: is a function the same instruction stream on both sides once addresses are masked
  (in-function branch targets as offsets)? `MASKEQ_SHOW=1` lists the differing instructions.

#### Real differences (not fixed; reported to the coordinator through eosB)

1. **SoundSourceCtl::Action (orig 0x100084d0, ours 0x10008450): the per-object source count.** On the first
   frame (`m_n2A4 < 0`), the function counts the SoundSource controllers in the target's controller list. The
   original's loop *stops* when it reaches `this`: `cmp esi, ebp; je 0x10008533`, a jump to the store of the
   count. It therefore counts the sound sources before this one, which is this source's index. Ours tests
   `if (c != this && c->IsKindOf(...)) n++` and walks the whole list (`je 0x100084ac` is the `next` step).
   SSource.cpp line ~719: the loop condition should be `c && c != this`, with no skip.
   Found by the first coverage run: with `this` in the list, every case differed ("4-byte read of ecx+0x4 by
   the new only": ours reads this->next). The c_sound.py runs keep `this` out of the list until the fix.
   `EOSC_SELF=1 python c_sound.py Action@SoundSourceCtl` runs the `this`-in-list set for re-proof.
2. **SoundSourceCtl::ApplyVolume (0x100080d0) and ::Create (0x10007d80): the final-volume product.** The
   original computes `((v2dc * v248) * cat) * v2e4 * 0.01`; ours computes `((v2e4 * v2dc) * v248) * cat * 0.01`
   (maskeq: 3 instructions each). Our source is `m_fVolume * volume * cat * m_fFadeVol * 0.01f` (SSource.cpp
   lines 230 and 472). The two orders round differently: at the game's 24-bit precision the stored volume
   (+0x294, SetVolume's argument) differs by 1 ulp (c_vol.sh: 0x3ab00c26 vs 0x3ab00c27). At 53-bit the two
   orders gave the same float in these runs.
   P11's evidence could not see it, for two reasons:
   * its factors were 100 / 1 / 0.5 / 0, which multiply exactly;
   * GetCatVolume is called through the static `?mgr@SoundMgr` object, whose vptr is zero in the emulator, so the
     call left no x87 result and every product was NaN on both sides.
   c_vol.sh gives the object P11's hand-made SoundMgr vftable and makes slot 14 return a float. A fix must
   reorder the source and be checked against the original's instruction order.

#### Added runs (all PASS at 0x027f and 0x007f)

| record | added | both / one / never, before -> after |
|---|---|---|
| SoundSourceCtl::Action 100084d0 | a hand-made CSSource (+0x2bc; valid / streamed), g_bSoundOK both ways, a target with a controller list and IsKindOf both ways, SMicrophone::list NULL / one / two microphones (enabled, secondary, target, positions), primary with / without a target, pData / FindData both ways, Create (slot 14) as code that sets m_pSound, IsPlaying both ways, every state / flag member | 6/7/55 -> 52/15/1 |
| CPlaylist::LoadDirectory 10002e90 | _findfirst / _findnext as code over 1 / 3 / 6 names (.mp3 .txt .OGG .wav none .ogg; -1 handle too), strrchr / _stricmp real code, EngAlloc a bump allocator | 4/8/9 -> 18/3/0 |
| COggFile::Open 100063f0 | _strcmpi real code (MemoryFileCache::Find matches), cached own / shared entries, ov_info / fread / EngAlloc both ways | 1/6/7 -> 8/5/1 |
| CPlaylist::IsLoaded 10001cb0 / ::Action 10002b90 / ::Prepare 10002490 / ::PlayNext 10002870 | the track table {SND, NULL, -1, SND} with a CSSource (+0x178, streamed) and a stream reader (rate / decoded / played around the 0.93 / 1.95 s thresholds; GetDecoded / GetPlayed followed), preload modes, every status | 1/4/4 -> 7/2/0; 6/5/4 -> 8/5/2; 4/4/1 -> 6/2/1; 5/2/0 -> 6/1/0 |
| CSSource ctor 10005130 | strrchr / _stricmp real code; .ogg / .mp3 / .wav / none / .OGG / .txt | 15/10/2 -> 20/7/0 |
| SoundDataLib::Serialize 10008bf0 | pData a two-node list (hand-made SSourceData vftable) or NULL; '\\' / '/' paths; fopen, counted fread and EngAlloc results both ways | 12/6/4 -> 15/5/2 |
| ApplyVolume 100080d0, IsEnded 10008170, SoundSourceCtl ctor 10007a50, Mp3Stream::Fill 10001060 | m_pSound NULL / set; EngAlloc NULL / set; fread 0 / a count | 0/1/0 -> 1/0/0 each |

#### Reviewed instead of run (per record; jccsbs listings in build\eosB\forkC\sbs, maskeq in forkC_maskeq_sound.txt)

* **III_i_stereo 1000cbd0, III_get_side_info_2 1000b8c0 (LAME mpglib): instruction-identical once addresses
  are masked** (maskeq 330 / 330 and 142 / 142). Every path, reached or not, is the same instruction sequence
  on the same data. This includes i_stereo's MPEG-2 mixed-block `do_l` path and its 576-sample bounds checks.
  The tables are compared by datacmp / callcheck.
* **III_dequantize_sample 1000bee0:** the 33 one-way jccs are the bounds checks' error returns (`jae` to the
  error exit) and the pow() table-range fallback (`cmp 0x17a`), which valid granules cannot reach (as P11.md
  says). The other maskeq differences are register choice, plus the +-1.0 sign factor: the original loads it as
  a double, ours as a float. Multiplying by +-1 is exact either way.
* **III_get_scale_factors_2 1000bd40, get1bit 100093a0, decode_header 100091f0:** empty bit-range loops, the
  'no bits left' tests and the free-format / invalid bitrate returns; valid streams don't reach them.
  maskeq: store order / register choice.
* **make_decode_tables 1000e510:** no data-dependent branches except the sign of scaleval. The one-way jccs are
  loop-position tests that go the same way for every input (jccsbs 35 / 35 aligned, the same tests).
* **SdPlaylist::Action 10003980** (13 one-way): maskeq 199 / 199 instructions, 2 differ (the register of one
  vptr load), so the playlist-build / NULL-entry / flag tests it leaves one way are the same instruction stream.
* **SMicrophone::Action 100040e0 / ::Message 10004270:** jccsbs 10 / 10 and 7 / 7 aligned with the same tests.
  maskeq: x87 register order, one argument load moved. The one-way jccs are NULL target / primary and NULL
  reader tests.
* **CSSource::Rewind 10004730:** jccsbs 22 / 22. Left: the short-read tail. That is a looping re-read when +0x28
  is set, else a silence fill with 0x80 / 0 by sample width; the same compares on the same members.
* **CSSource::CreateBuffer 10004bf0:** the QueryInterface (3D buffer, KS property set) and QuerySupport
  failures after a successful CreateSoundBuffer: the same calls and tests.
* **CMp3File::Read 10005e90:** the ring-buffer refill loop's second iteration and overflow clamp.
  **CWaveFile::Read 10005900:** the size clamp (a branch-layout inversion of the same test).
  **MemoryFileCache::Load 100060d0:** EngAlloc / short-read failures.
  **Mp3Stream::Sync 100010e0:** its 'no sync' and Fill-failure exits.
* **Create 10007d80:** the inlined folder strcpy / strcat scans, and the EngAlloc / g_bSoundOK failure tests
  (plus difference 2).
* **SoundSourceCtl::Message 100081c0:** 6 real jccs (cov.py's earlier count of 8 included two jump-table bytes
  decoded as jccs). The message ids between the cases sent, same compares and table.
* **Remaining one-way jccs of the records with added runs:**
  * EngAlloc / reader-allocation NULL tests that both builds then dereference;
  * the ov_open_callbacks failure after a cache hit;
  * the CreateThread failure in Prepare;
  * IsLoaded's `streamed` combination;
  * Serialize's CProperty::Store failure;
  * Action's priority / doppler / stream-skip combinations and the counting loop's `this` exit (after fix 1).
  The jccsbs listings show the same tests on the same members.

**Multiplayer (8 one-way jccs):**
* CFileMessage::Serialize 10003f50: the stream's writing flag in the chunk copy (the runs only read).
* CLobbyRemote::Download 10005460: the InternetReadFile failure exit.
* CPageNetSession::PollJoining 1000c900: the session / interface NULL tests.
* CPageNetSession::PollConnecting 1000d8f0: an occupied record slot and the CPageRecord allocation failing.
* CGSAddress::GetLocalIp 1003e920: a NULL test of a local buffer's address, dead; ours drops it, so ours has
  4 jccs to the original's 5.

All are the same tests, side by side (jccsbs).
