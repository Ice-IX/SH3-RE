"""verdicts.py: the written review verdict of every Sound.act DIFF function (package P11), merged into
re/tools/data/func_eq/sound.json next to the emucheck evidence lines the harnesses write (runall.sh,
P11_RECORD=1).  Byte-identical functions (sh3match: 0 byte diffs; relocations one symbol <-> one original object,
relocmap2.py; referenced tables equal, datacmp.py) get the review line alone.  Run after runall.sh."""
import glob
import json
import os

D = '2026-11-24 P11'
IDENT = ('byte-identical to the original (sh3match: 0 byte diffs; the relocation targets map one symbol to one '
         'original object, relocmap2.py; the referenced tables are equal, datacmp.py); the report\'s DIFF is %s')
V = {
    # ---- mpglib (Sound/mpglib)
    '100091f0': 'decode_header: the same header fields, table look-ups (tabsel_123 / freqs) and frame sizes; '
                'store order and the shared epilogue differ. mpg_header.py: 122 headers (sync, version, layer, '
                'protection, bitrate 0/1/14/15, rate, padding, mode / mode_ext, flags) x 2 precisions; 7 of 9 jcc '
                'both ways, the 2 others unreachable (freqs[] is never 0; free format fails the tabsel test first).',
    '100093a0': 'get1bit: the same three sources (word, reservoir ring with the bsfill update, frame bytes); '
                'register / store order. mpg_header.py: word / reservoir (1..5 bytes, wrapping) / frame (0..5 '
                'bytes left) states; 7 of 9 jcc both ways (the other 2 are loop guards of n > 0).',
    '1000a040': 'synth_1to1_mono: the same call and copy; register choice. l3_layer.py: synth_1to1, dct64, '
                'dct64_1, synth_window run for real on initialised decwin, synth_bo 0/1/7/15.',
    '1000a390': 'init_layer2: the same tables; the fstp / add order of the muls loop differs. l3_layer.py: the '
                'muls / grp tables / itable it writes compared.',
    '1000acd0': 'init_layer3: ' + IDENT % 'the relocation check of statics the binding names differently.',
    '1000b6c0': 'III_get_side_info_1: ' + IDENT % 'the .rdata content check of bandInfo (the TU\'s .rdata '
                'section holds the tables in another order; bandInfo itself is equal).',
    '1000b8c0': 'III_get_side_info_2: ' + IDENT % 'the .rdata content check of bandInfo.',
    '1000ba80': 'III_get_scale_factors_1: the same bit budget checks and reads (indexed scf stores in the '
                'original, pointer increments in ours). l3_bits.py: block types / mixed / scfsi -1 / 0 / 5 / 10 / '
                '15 / scalefac_compress / part2_3_length 0 / 30 / 4000 with the real bit reader.',
    '1000bd40': 'III_get_scale_factors_2: the same slen tables, preflag, stab selection and bit budget; indexed '
                'stores. l3_bits.py: i_stereo 0/1, block types, scalefac_compress 0/100/300/511, part2_3_length.',
    '1000bee0': 'III_dequantize_sample: the same bounds checks, gain look-ups (pow() outside gainpow2), huffman '
                'walks and count1 handling; register allocation / block order. Original bug kept: a walk that runs '
                'out of part2_3 bits leaves a negative codeword and reads ispow[x < 0]; our layer3 .bss order and '
                'contiguity are the original\'s, so that read sees the same neighbouring tables. l3_deq.py: 110 '
                'configurations x 2 precisions (block types, big_values, table selects incl. linbits, count1 '
                'tables, gains, bit budgets, sfreq, preflag / scalefac_scale, subblock gains, out-of-range scf).',
    '1000cbd0': 'III_i_stereo: ' + IDENT % 'the .rdata content check of bandInfo; also run for real inside '
                'do_layer3 (l3_layer.py).',
    '1000e510': 'make_decode_tables: ' + IDENT % 'sh3match\'s end check (the original runs into the import thunks).',
}
EMU = {
    # ---- game code
    '10001060': 'Mp3Stream::Fill: the same fread refill and moves; register choice.',
    '100010e0': 'Mp3Stream::Sync: the same sync scan and header test; block order.',
    '10001ae0': 'CPlaylist::PrepareSound: the same creation, copies and calls; the original keeps i / data in '
                'other registers (sound.md cps pass).',
    '10001cb0': 'CPlaylist::IsLoaded: the same test (93 % or 1.95 s), early returns; block order.',
    '10002490': 'CPlaylist::Prepare: the same per-mode preparation; register choice.',
    '10002730': 'CPlaylist::NextIndex: the same sequence / shuffle selection; register choice.',
    '10002870': 'CPlaylist::PlayNext: the same calls and delay; register choice.',
    '10002b90': 'CPlaylist::Action: the same state machine; one register choice left (sound.md).',
    '10002e90': 'CPlaylist::LoadDirectory: the same directory scan and list; register choice (sound.md rb pass).',
    '10003980': 'SdPlaylist::Action: identical but one register choice (689 / 689 bytes, sound.md).',
    '100040e0': 'SMicrophone::Action: the same transform / velocity; the original stores and reloads v[0] '
                '(sound.md cps pass): same values at both precisions.',
    '10004270': 'SMicrophone::Message: the same cases; register choice.',
    '10004460': 'CSListener::SetEnvironment: the same calls / traces / returns (g_pEaxManager is never written in '
                'the original: the function always returns at its first test, an original dead feature).',
    '10004600': 'CSSource::IsPlaying (STUB): the same test and GetStatus call; the original returns status & 1 '
                'in eax, ours the same bool.',
    '10004730': 'CSSource::Rewind: the same half-buffer refill logic, Lock / Restore / Unlock and reader calls; '
                'register allocation.',
    '10004bf0': 'CSSource::CreateBuffer: the same COM calls and releases; register choice.',
    '10004d10': 'CSSource::Duplicate: the same copies and CreateBuffer; register choice.',
    '10004e30': 'CSSource::GetPlayPos: the same conversions and calls; the original merges the returns.',
    '10004ed0': 'CSSource::Restart: the same calls (SoundList Reset then Pause, as the original); block order.',
    '10005130': 'CSSource::CSSource: the same reader choice, sizes, buffer creation and holder list; block order '
                'and register allocation.',
    '10005510': 'CSListener::CSListener: the same QueryInterface, CSSource creation and buffer; scheduling.',
    '100056f0': 'DestroyListener: the same delete and clear; the original tests differently.',
    '10005760': 'InitWaveFormat: the same fields; register choice.',
    '10005900': 'CWaveFile::Read: the same rewind / read / notify; block order.',
    '10005e90': 'CMp3File::Read: the same ring copy, decode and size estimate; register allocation.',
    '100060d0': 'MemoryFileCache::Load: the same load / unload logic, CRT calls and EngAlloc; register choice.',
    '10006320': 'OggRead (the report binds the annotation to ??1CMp3File by similarity; compared with our '
                'OggRead): the same bounds and copy.',
    '100063a0': 'OggSeek: the same three seek modes and clamping; the original loads size early (same reads now).',
    '100063f0': 'COggFile::Open: the same cache take-over (the original inlines MemoryFileCache::Get / Load), the '
                'disk read and vorbisfile calls; our Get / Load / Find are followed in the evidence runs.',
    '10006810': 'CMp3File::Open: the same stream open, first frame and format; register choice.',
    '10007a50': 'SoundSourceCtl::SoundSourceCtl: the same member initialisation and holder; scheduling of the '
                'constant loads around the vptr store (sound.md).',
    '10007d80': 'SoundSourceCtl::Create: the same calls; register choice.',
    '100080d0': 'SoundSourceCtl::ApplyVolume: the original multiplies in source order, cl canonicalises the '
                'product (sound.md): the same value at both precisions in the evidence runs.',
    '10008170': 'SoundSourceCtl::IsEnded: the original compares the two float results as integers (cmp / sete).',
    '100081c0': 'SoundSourceCtl::Message: one load order in the last case.',
    '100084d0': 'SoundSourceCtl::Action: the same creation, distance cut-off, 3D position / Doppler and refill; '
                'register allocation (0 cached in esi, sound.md).',
    '10008bf0': 'SoundDataLib::Serialize: the same file I/O and property load / save; the original keeps the '
                'fopen-failure returns at the end.',
    '10008e20': 'SoundSourceCtl vector deleting destructor (now bound by name: Playlist.cpp annotates SSourceData\'s '
                'at 0x10001f50): the same element loop, holder / CSSource deletes and ~sController; register '
                'choice.',
}


def main():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools', 'data', 'func_eq',
                        'sound.json')
    path = os.path.normpath(path)
    data = json.load(open(path)) if os.path.exists(path) else {}
    syms = {}
    for p in glob.glob(r'E:\SH3\re\progress\sound\**\*.json', recursive=True):
        for f in json.load(open(p))['functions']:
            syms.setdefault(f['address'], f['symbol'])
    # p11lib records under the function argument: a symbol (lower case) or ORIGVA: key everything by address
    bysym = {}
    for a, s in syms.items():
        bysym.setdefault(s.lower(), a)
    for k in list(data):
        if not (len(k) == 8 and all(c in '0123456789abcdef' for c in k)):
            a = bysym.get(k)
            if a is None:
                raise SystemExit('verdicts.py: no address for %s' % k)
            e = data.pop(k)
            t = data.setdefault(a, {'symbol': syms.get(a), 'evidence': []})
            t['evidence'] += [x for x in e['evidence'] if x not in t['evidence']]
    # do_layer3 is a MATCH now; 0x100149d0 is ftol.py's _ftol proof on a vorbis function (no report: cited in
    # P11.md section 5, not a FUNC-EQ entry)
    for a in ('1000e020', '100149d0'):
        data.pop(a, None)
    for a, text in list(V.items()) + list(EMU.items()):
        e = data.setdefault(a, {'symbol': syms.get(a), 'evidence': []})
        if a == '10006320':
            e['symbol'] = '?OggRead@@YAIPAXII0@Z'
        e['evidence'] = ['review %s: %s' % (D, text)] + [x for x in e['evidence'] if not x.startswith('review')]
    with open(path, 'w', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')
    missing = [a for a in EMU if not any(x.startswith('emucheck') for x in data[a]['evidence'])]
    missing += [a for a in V if 'byte-identical' not in V[a] and
                not any(x.startswith('emucheck') for x in data[a]['evidence'])]
    print('%d entries; without an emucheck line: %s' % (len(data), ' '.join(missing) or 'none'))


if __name__ == '__main__':
    main()
