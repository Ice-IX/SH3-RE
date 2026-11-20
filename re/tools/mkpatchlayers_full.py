"""Account for every byte of the GWX sh3.exe with the three community patches,
applied in their documented order:

  H.sie V16B1 output --[Stiebler4C bsdiff]--> --[Tycho v3 binpatch map]--> ... vs GWX

Nothing from the kits is executed: Stiebler's BSDIFF40 patch is decoded here
(bspatch algorithm, bz2 blocks) and Tycho's text map is parsed, with every
entry's "original byte" checked against the file before it is applied.

Tycho's map ships some options disabled ('@@@' prefix, mutually exclusive
alternatives such as the mouse-sensitivity factors); each disabled group is
reported if GWX has it applied.  Whatever is left after that is not explained
by the three patches (or by option-selector toggles, which are reported per
region).

usage: python re/tools/mkpatchlayers_full.py [--json OUT]

Provenance analysis of the GWX exe (not needed for matching or relinking).  The kit
paths are the constants below (local copies of the patch kits); --json writes the
layers (Stiebler, Tycho taken/skipped, option settings) and the remaining runs to OUT.
"""
import bz2
import json
import os
import re
import struct
import sys

HSIE = r'E:\SH3\vanilla\hsie_V16B1_from_NOSF.exe'
GWX = r'E:\SH3\GWX\sh3.exe'
STIEBLER = os.environ.get('SH3_STIEBLER_PATCH', '')  # local Stiebler 4C V16B1 patch file (set env var)
HSIE_FLAGS = ['Realistic Repair Times', 'WO Range Inaccuracy', 'WP Range Inaccuracy', 'Snorkelling Fix',
              'Periscopes Fix', 'Hydrophone Fix', 'Fog Warning', 'CrashDive Blues Bugfix', 'External Torpedo Reload',
              'Internal Torpedo Reload', 'Move 1WO to bridge', 'Oxygen supply Fix', 'U-Tanker Fix', 'BDU Messages',
              'War News Fix', 'Radar Bugfix', 'Wolfpack Mod', 'Wolfpk less contact reports', 'Torpedo Failure Fix',
              'Diesel Damage Fix', 'Night Vision Fix', 'Bad Weather Fix']          # HSIEContents.txt, flags at 0x14EF00
STIEBLER_FLAGS = ['CAM-ship Mod', 'Surrender Option', 'Smoke-on-Horizon Mod', 'Silent-Running Fix',
                  'Shallow-water Asdic mod', "Reduce 'Ship Sighted' mod", 'Change Patrol Grid mod', 'Minimum TC fix',
                  'BdU message improvement', 'Null Grid Fix', 'Weather Meter', 'Air Torpedo (Fido)',
                  'Radar on Turms fix']                                            # StieblerContents.txt, at 0x14FF00
TYCHO = os.environ.get('SH3_TYCHO_MAP', '')  # local TychoSh3Patch v3 WorkFolder\TychoSh3Patch.map (set env var)

sys.path.insert(0, os.path.dirname(__file__))
from mkpatchlayers_sh3exe import diff_runs, region  # noqa: E402


def offtin(b):
    """bsdiff's 8-byte sign-magnitude integer."""
    v = struct.unpack('<Q', b)[0]
    return -(v & 0x7FFFFFFFFFFFFFFF) if v >> 63 else v


def bspatch(old, patch):
    """Apply a BSDIFF40 patch to old (pure-Python bspatch: control/diff/extra bz2 blocks)."""
    assert patch[:8] == b'BSDIFF40', 'not a BSDIFF40 patch'
    clen, dlen, newsize = offtin(patch[8:16]), offtin(patch[16:24]), offtin(patch[24:32])
    ctrl = bz2.decompress(patch[32:32 + clen])
    diff = bz2.decompress(patch[32 + clen:32 + clen + dlen])
    extra = bz2.decompress(patch[32 + clen + dlen:])
    new = bytearray(newsize)
    oldpos = newpos = ci = di = ei = 0
    while newpos < newsize:
        x, y, z = (offtin(ctrl[ci + 8 * k:ci + 8 * k + 8]) for k in range(3))
        ci += 24
        for k in range(x):
            o = old[oldpos + k] if 0 <= oldpos + k < len(old) else 0
            new[newpos + k] = (diff[di + k] + o) & 0xFF
        di += x
        newpos += x
        oldpos += x
        new[newpos:newpos + y] = extra[ei:ei + y]
        ei += y
        newpos += y
        oldpos += z
    assert ci == len(ctrl) and di == len(diff) and ei == len(extra), 'patch blocks not fully consumed'
    return bytes(new)


def parse_tycho(path):
    """[(group title, enabled, [(offset, orig, new)])] in file order."""
    groups, title = [], None
    line_re = re.compile(r'^(@@@\s*)?([0-9A-Fa-f]{8}):\s*([0-9A-Fa-f]{2})\s+([0-9A-Fa-f]{2})\s*$')
    for raw in open(path, encoding='utf-8-sig', errors='replace'):
        line = raw.rstrip('\r\n')
        m = line_re.match(line.strip())
        if m:
            enabled = m.group(1) is None
            entry = (int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16))
            if not groups or groups[-1][0] != title or groups[-1][1] != enabled:
                groups.append((title, enabled, []))
            groups[-1][2].append(entry)
        elif line.startswith('@@'):
            title = line.lstrip('@').strip() or title
    return groups


def main(argv):
    hsie = open(HSIE, 'rb').read()
    gwx = open(GWX, 'rb').read()

    stieb = bspatch(hsie, open(STIEBLER, 'rb').read())
    l_stieb = diff_runs(hsie, stieb)

    # Tycho: the map's default selection, and the selection GWX actually contains
    groups = parse_tycho(TYCHO)
    default = bytearray(stieb)
    bad_orig = []
    for title, enabled, entries in groups:
        for off, orig, new in entries:
            if stieb[off] != orig:
                bad_orig.append((title, hex(off), hex(stieb[off]), hex(orig)))
            if enabled:
                default[off] = new
    as_gwx = bytearray(stieb)
    taken, skipped = [], []
    for title, enabled, entries in groups:
        has = [gwx[o] == n for o, _, n in entries]
        if all(has) and any(stieb[o] != n for o, _, n in entries):
            for o, _, n in entries:
                as_gwx[o] = n
            taken.append((title, enabled))
        elif enabled and not any(has[i] and stieb[o] != n for i, (o, _, n) in enumerate(entries)):
            skipped.append(title)
        elif enabled:
            taken.append((title + ' (PARTIAL)', enabled))
            for o, _, n in entries:
                if gwx[o] == n:
                    as_gwx[o] = n
    as_gwx = bytes(as_gwx)
    l_tycho = diff_runs(stieb, as_gwx)

    # options-selector toggles and sliders (documented in HSIEContents.txt / StieblerContents.txt)
    toggles = []
    for base, names, who in ((0x14EF00, HSIE_FLAGS, 'H.sie'), (0x14FF00, STIEBLER_FLAGS, 'Stiebler')):
        for i, name in enumerate(names):
            a, b = as_gwx[base + i], gwx[base + i]
            if a != b:
                toggles.append('%s option "%s": %s -> %s' % (who, name, 'on' if a else 'off', 'on' if b else 'off'))
    sel = bytearray(as_gwx)
    for base, n in ((0x14EF00, len(HSIE_FLAGS)), (0x14FF00, len(STIEBLER_FLAGS))):
        sel[base:base + n] = gwx[base:base + n]
    for base, who in ((0x14E074, 'H.sie'), (0x14FEF8, 'Stiebler')):
        for k in range(2):
            o = base + 4 * k
            a, b = struct.unpack_from('<f', as_gwx, o)[0], struct.unpack_from('<f', gwx, o)[0]
            if a != b:
                toggles.append('%s slider %d: %g -> %g' % (who, k + 1, a, b))
            sel[o:o + 4] = gwx[o:o + 4]
    rest = diff_runs(bytes(sel), gwx)

    print('Stiebler4C: %d bytes, %d runs (new size %d)' % (sum(a != b for a, b in zip(hsie, stieb)), len(l_stieb), len(stieb)))
    print('Tycho v3 map: original-byte check mismatches: %d' % len(bad_orig))
    print('Tycho entries present in GWX (%d runs):' % len(l_tycho))
    for t, en in taken:
        print('   %s%s' % (t, '' if en else '   [disabled by default in the map]'))
    print('Tycho default-enabled entries NOT in GWX:')
    for t in skipped:
        print('   ' + t)
    print("Options-selector settings that differ from the kits' defaults:")
    for t in toggles:
        print('   ' + t)
    print('Remaining differences vs GWX: %d runs, %d bytes' % (len(rest), sum(len(r['to']) // 2 for r in rest)))
    for r in rest:
        print('   0x%06x %-22s %s -> %s' % (r['offset'], r['region'][:22], r['from'][:40], r['to'][:40]))
    if '--json' in argv:
        out = argv[argv.index('--json') + 1]
        json.dump({'stiebler': l_stieb, 'tycho_as_in_gwx': l_tycho, 'tycho_taken': taken, 'tycho_skipped': skipped,
                   'tycho_orig_mismatch': bad_orig, 'option_settings': toggles, 'remaining': rest}, open(out, 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
