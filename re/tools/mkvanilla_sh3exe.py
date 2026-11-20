"""Reconstruct the vanilla (unpatched) SH3 1.4b sh3.exe and the GWX/H.sie patch layer.

Sources (all read-only, none executed):
  GWX   E:\\SH3\\GWX\\sh3.exe            unprotected 1.4b + H.sie patches (reference for layout)
  STEAM <Steam>\\Silent Hunter 3\\sh3.exe  vanilla, .text encrypted by SteamStub (.rdata/.data/.rsrc/headers usable)
  NOSF  (env var SH3_NOSF_EXE)           unprotected memory dump of the 1.4b exe; used only
                                          to read vanilla .text bytes at the H.sie patch sites

Outputs:
  vanilla image  (E:\\SH3\\vanilla\\sh3.exe.vanilla)  -- what a clean relink must reproduce
  patch layer    (E:\\SH3\\re\\patches\\sh3exe_gwx.json) -- applied to the vanilla image it must
                  reproduce the GWX exe byte for byte (checked here).

Usage: python re/tools/mkvanilla_sh3exe.py   (no arguments; the paths are the constants
below, NOSF from the SH3_NOSF_EXE environment variable; both outputs are overwritten).  One-time setup step of the project: every matching
and relink tool reads the vanilla image it writes.  Each patch edit is tagged with its
provenance ('H.sie' or 'unattributed', see attribute()); needs pefile and capstone.
"""
import json
import os
import struct
import sys

import pefile

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

GWX = r'E:\SH3\GWX\sh3.exe'
STEAM = r'E:\SteamLibrary\steamapps\common\Silent Hunter 3\sh3.exe'
NOSF = os.environ.get('SH3_NOSF_EXE', '')  # local unprotected 1.4b sh3.exe (set env var)
OUT_IMAGE = r'E:\SH3\vanilla\sh3.exe.vanilla'
OUT_PATCH = r'E:\SH3\re\patches\sh3exe_gwx.json'


def runs(a, b, base, gap=8):
    """[(va, length)] of the byte runs where a and b differ (runs closer than gap merged)."""
    out = []
    for i in range(len(a)):
        if a[i] != b[i]:
            if out and i <= out[-1][1] + gap:
                out[-1][1] = i
            else:
                out.append([i, i])
    return [(base + s, e - s + 1) for s, e in out]


def build():
    """Undo the GWX/H.sie changes on a copy of the GWX exe.

    Returns (vanilla bytes, [(file offset, vanilla bytes, gwx bytes, note)], vanilla file
    size, bytes GWX appends after the vanilla end)."""
    gwx = bytearray(open(GWX, 'rb').read())
    g, r, s = Image(GWX), Image(NOSF), Image(STEAM)
    steam_pe = pefile.PE(STEAM)
    vsize = {x.Name.rstrip(b'\0').decode(): x.Misc_VirtualSize for x in steam_pe.sections}

    van = bytearray(gwx)
    edits = []  # (file offset, vanilla bytes, gwx bytes, note)

    def take(va, n, src, note):
        name, sva, vs, raw, rs = g.section_of(va)
        off = raw + (va - sva)
        new = src.read(va, n)
        edits.append((off, bytes(new), bytes(gwx[off:off + n]), note))
        van[off:off + n] = new

    # .text: H.sie hooks inside vanilla code -> unprotected-dump bytes; H.sie code appended after the vanilla end -> zero
    text_end = 0x401000 + vsize['.text']
    for va, n in runs(r.read(0x401000, text_end - 0x401000), g.read(0x401000, text_end - 0x401000), 0x401000):
        take(va, n, r, '.text hook')
    name, sva, vs, raw, rs = g.section('.text')
    tail = text_end - sva
    edits.append((raw + tail, bytes(rs - tail), bytes(gwx[raw + tail:raw + rs]), '.text slack (H.sie code)'))
    van[raw + tail:raw + rs] = bytes(rs - tail)

    # .rdata: H.sie data edits -> Steam bytes (outside the IAT, which link.exe regenerates)
    rd_end = 0x51d000 + vsize['.rdata']
    for va, n in runs(s.read(0x51da74, rd_end - 0x51da74), g.read(0x51da74, rd_end - 0x51da74), 0x51da74):
        if va >= 0x533bf4:
            raise SystemExit('unexpected .rdata difference in the import tables at %#x' % va)
        take(va, n, s, '.rdata edit')
    name, sva, vs, raw, rs = g.section('.rdata')
    tail = rd_end - sva
    if any(gwx[raw + tail:raw + rs]):
        edits.append((raw + tail, bytes(rs - tail), bytes(gwx[raw + tail:raw + rs]), '.rdata slack (H.sie data)'))
        van[raw + tail:raw + rs] = bytes(rs - tail)

    # headers: drop the three H.sie sections, restore vanilla sizes and flags
    pe = pefile.PE(data=bytes(gwx))
    hdr_edits = []
    nt = pe.DOS_HEADER.e_lfanew
    fh = nt + 4
    opt = fh + 20
    secs = opt + pe.FILE_HEADER.SizeOfOptionalHeader

    def hset(off, fmt, value, note):
        old = gwx[off:off + struct.calcsize(fmt)]
        new = struct.pack(fmt, value)
        if old != new:
            hdr_edits.append((off, new, bytes(old), note))
            van[off:off + len(new)] = new

    hset(fh + 2, '<H', 4, 'NumberOfSections')
    hset(fh + 18, '<H', steam_pe.FILE_HEADER.Characteristics, 'Characteristics (LARGE_ADDRESS_AWARE)')
    hset(opt + 56, '<I', 0x233000, 'SizeOfImage')
    hset(opt + 64, '<I', steam_pe.OPTIONAL_HEADER.CheckSum if False else 0, 'CheckSum')
    for i, nm in enumerate(('.text', '.rdata', '.data', '.rsrc')):
        hset(secs + 40 * i + 8, '<I', vsize[nm], nm + ' VirtualSize')
    first_extra = secs + 40 * 4
    blank = bytes(40 * 3)
    if gwx[first_extra:first_extra + 120] != blank:
        hdr_edits.append((first_extra, blank, bytes(gwx[first_extra:first_extra + 120]), 'H.sie section headers'))
        van[first_extra:first_extra + 120] = blank

    # IAT: the GWX exe carries resolved DLL addresses in its IAT (it was rebuilt from a
    # memory image).  On disk, link.exe writes the IAT as a copy of the import name
    # table (hint/name RVAs); restore that from each descriptor's OriginalFirstThunk.
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        int_off = pe.get_offset_from_rva(d.struct.OriginalFirstThunk)
        iat_off = pe.get_offset_from_rva(d.struct.FirstThunk)
        n = (len(d.imports) + 1) * 4
        new = bytes(gwx[int_off:int_off + n])
        if gwx[iat_off:iat_off + n] != new:
            edits.append((iat_off, new, bytes(gwx[iat_off:iat_off + n]), 'IAT (resolved addresses in GWX)'))
            van[iat_off:iat_off + n] = new

    # file body: vanilla ends after .rsrc
    rsrc = [x for x in pe.sections if x.Name.rstrip(b'\0') == b'.rsrc'][0]
    end = rsrc.PointerToRawData + rsrc.SizeOfRawData
    appended = bytes(gwx[end:])
    del van[end:]
    return bytes(van), edits + hdr_edits, end, appended


HSIE_CODE = [(0x633000, 0x640000), (0x51cf8a, 0x51d000)]   # added sections + .text slack
HSIE_DATA = [(0x53a0fe, 0x53b000), (0x633000, 0x640000)]   # .rdata slack + added sections


def attribute(edit, gwx_img):
    """Provenance of one edit: 'H.sie' when evidenced, else 'unattributed'.

    Evidence for H.sie: the edit lies in H.sie's added code/data areas or headers it
    creates, or the patched instruction stream at the site transfers control into
    H.sie code, or it is the LARGE_ADDRESS_AWARE flag that HsieOptionsSelector's
    '4GB patch' option sets (HSIEoptions.chm, 4_GByte_Patch.htm).
    """
    import capstone
    note = edit['note']
    if note in ('.text slack (H.sie code)', '.rdata slack (H.sie data)', 'H.sie section headers',
                'NumberOfSections', 'SizeOfImage', 'Characteristics (LARGE_ADDRESS_AWARE)') or \
            note.endswith('VirtualSize'):
        return 'H.sie'
    off = edit['offset']
    va = None
    for name, sva, vs, raw, rs in gwx_img.sections:
        if raw <= off < raw + rs:
            va = sva + off - raw
    if va is None or not note.startswith('.text'):
        return 'unattributed'
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    n = len(bytes.fromhex(edit['gwx']))
    # an operand re-pointed into H.sie's added data (.rdata slack or its sections)
    ctx = gwx_img.read(va - 3, n + 6)
    for k in range(len(ctx) - 3):
        v = struct.unpack_from('<I', ctx, k)[0]
        if any(a <= v < b for a, b in HSIE_DATA) and va - 3 + k + 4 > va and va - 3 + k < va + n:
            return 'H.sie'
    # decode the patched stream from a little before the edit so a partially
    # rewritten instruction (e.g. push -> jmp sharing a byte) is seen whole
    for start in range(va - 4, va + 1):
        for ins in md.disasm(gwx_img.read(start, n + 16), start):
            if ins.address > va + n:
                break
            if ins.address + ins.size <= va:
                continue
            if ins.mnemonic in ('jmp', 'call') or ins.mnemonic.startswith('j'):
                try:
                    tgt = int(ins.op_str, 16)
                except ValueError:
                    continue
                if any(a <= tgt < b for a, b in HSIE_CODE):
                    return 'H.sie'
    return 'unattributed'


def apply_patch(vanilla, patch):
    """Apply a patch layer (the JSON written by main) to the vanilla bytes: the GWX exe."""
    out = bytearray(vanilla)
    for e in patch['edits']:
        off = e['offset']
        old, new = bytes.fromhex(e['vanilla']), bytes.fromhex(e['gwx'])
        if out[off:off + len(old)] != old:
            raise ValueError('patch precondition failed at %#x (%s)' % (off, e['note']))
        out[off:off + len(new)] = new
    if len(out) != patch['vanilla_size']:
        raise ValueError('vanilla size mismatch')
    out += bytes.fromhex(patch['appended'])
    return bytes(out)


def main():
    van, edits, end, appended = build()
    os.makedirs(os.path.dirname(OUT_PATCH), exist_ok=True)
    patch = {
        'description': 'GWX/H.sie patch layer for SH3 1.4b sh3.exe (vanilla -> GWX)',
        'vanilla_size': len(van),
        'edits': [{'offset': o, 'vanilla': v.hex(), 'gwx': w.hex(), 'note': n} for o, v, w, n in sorted(edits)],
        'appended': appended.hex(),
    }
    gimg = Image(GWX)
    for e in patch['edits']:
        e['source'] = attribute(e, gimg)
    patch['appended_source'] = 'H.sie (.pcode/.pconst/.pdata sections)'
    with open(OUT_PATCH, 'w') as f:
        json.dump(patch, f, indent=1)
    unattr = [e for e in patch['edits'] if e['source'] != 'H.sie']
    print('attributed to H.sie: %d edits; unattributed: %d edits (%d bytes)' % (
        len(patch['edits']) - len(unattr), len(unattr), sum(len(e['gwx']) // 2 for e in unattr)))
    for e in unattr:
        print('   unattributed: file+%06x %-14s %s -> %s' % (e['offset'], e['note'], e['vanilla'][:24], e['gwx'][:24]))
    with open(OUT_IMAGE, 'wb') as f:
        f.write(van)
    back = apply_patch(van, patch)
    ok = back == open(GWX, 'rb').read()
    print('vanilla %d bytes, %d edits (%d bytes), %d appended bytes; round-trip to GWX: %s' % (
        len(van), len(edits), sum(len(e[1]) for e in edits), len(appended), 'OK' if ok else 'FAILED'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
