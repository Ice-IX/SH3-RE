"""fromsource_rdata_order.py LINKDIR OUT [--prepend CODEORDER] [--report FILE] (rdataA, docs/sh3exe-link.md
".rdata from source"): the `.rdata` contributions of a from-source link (fullarray.py --order .. --rdata-comdat),
each mapped to its sh3.exe address, written in sh3.exe's order as /ORDER names (a FITTED link device, the data
counterpart of fromsource_order.py: the order comes from sh3.exe's addresses, every byte from the objects).

Units: every `.rdata` COMDAT (its first external symbol; a COMDAT kept from an earlier object is that object's)
and every object's plain `.rdata` (fullarray.comdat_plain_rdata's leader name).  Mapping:
(1) references: every dword of .text / .data at the same position in both images whose values are .rdata
    addresses in both (operands of the placed functions, pointers of the placed data) votes linked -> original;
    a unit takes the most-voted address whose bytes are its own (pointers into .rdata and to the import thunks
    masked), else the most-voted one if it has two votes;
(2) content: the unit's masked bytes found in sh3.exe's masked .rdata (one hit; else the hit inside the
    member's partition range, between its mapped neighbours, nearest to them).
Units without an original place (constants sh3.exe does not have) go behind every ordered unit, so that they
shift only the unordered tail.  From CUT on (msvcrt's plain scope tables
behind InOutCmd.obj) nothing is ordered: /ORDER cannot place a library's plain section, and ordered COMDATs go
in front of all unordered contributions, so msvcrt, atls, piece C and loadcfg keep link's own order (which is
sh3.exe's).  LINKDIR needs sh3.exe.vanilla, sh3.exe.map, members.json, orig.json.

OUT receives the /ORDER names (--prepend CODEORDER puts that order file's lines first, so OUT is the whole
/ORDER file); --report FILE writes the mapping details.  Pipeline role: from-source link (FITTED device
generator; recorded by build_sh3exe_record.py).
"""
import bisect
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from image import Image  # noqa: E402
import coff  # noqa: E402
from coff import CoffObject  # noqa: E402
import fullarray  # noqa: E402

ORIG = r'E:\SH3\vanilla\sh3.exe.vanilla'
RLO, RHI = 0x51da78, 0x5330a0          # sh3.exe's .rdata group (cl-data-order.md: 0x51da74 is alignment)
CUT = 0x532e10


def isptr(w):
    # only pointers into .rdata and to the import thunks behind the ordered code (link's own order) move;
    # the other code and named data are at sh3.exe's addresses
    return 0x517586 <= w < 0x534000


def masked(bs):
    """bs with every aligned dword that isptr() replaced by ff ff ff ff."""
    r = bytearray(bs)
    for i in range(0, len(bs) - 3, 4):
        if isptr(struct.unpack_from('<I', bs, i)[0]):
            r[i:i + 4] = b'\xff\xff\xff\xff'
    return bytes(r)


def main(argv):
    ld, outp = argv[0], argv[1]
    O = Image(ORIG)
    L = Image(os.path.join(ld, 'sh3.exe.vanilla'))
    mp = open(os.path.join(ld, 'sh3.exe.map'), encoding='latin1').read()
    m = re.search(r'0002:([0-9a-f]{8}) ([0-9a-f]{8})H \.rdata +DATA', mp)
    LLO = 0x51d000 + int(m.group(1), 16)
    LHI = LLO + int(m.group(2), 16)
    members = json.load(open(os.path.join(ld, 'members.json')))
    ranges = {}
    for mem_, r_ in json.load(open(os.path.join(ld, 'orig.json')))['ranges'].items():
        if r_.get('.rdata'):
            ranges[mem_] = r_['.rdata'][0]
    bybase = {os.path.basename(x['obj']).lower(): x for x in members if x['kind'] == 'obj'}

    units, symunit = {}, {}
    for x in members:
        if x['kind'] != 'obj':
            continue
        o = CoffObject.load(x['obj'])
        plain = {id(s_): nm for s_, ss_, ls_, nm in fullarray.plain_rdata_leaders(o, x['member'])}
        for sec in o.sections:
            if sec.name != '.rdata' or not sec.size:
                continue
            syms = [s for s in o.symbols if s.secnum == sec.index and not s.name.startswith('.')]
            if sec.is_comdat:
                lead = [s for s in syms if s.sclass == coff.SYM_CLASS_EXTERNAL]
                if not lead or lead[0].name in units:
                    continue
                key = lead[0].name
            else:
                key = plain[id(sec)]
            units[key] = dict(name=key, member=x['member'], size=sec.size)
            for s in syms:
                symunit[(s.name, None if s.sclass == coff.SYM_CLASS_EXTERNAL else x['member'])] = (key, s.value)

    lva = {}
    for x in re.finditer(r'^ 0002:[0-9a-f]{8} +(\S+) +([0-9a-f]{8}) (?:f )?(?:i )?\s*(\S+)', mp, re.M):
        nm, va, obj = x.group(1), int(x.group(2), 16), x.group(3)
        if not (LLO <= va < LHI):
            continue
        if ':' in obj and obj.split(':')[0][1:2] == '.':
            mem = obj.split(':')[0]
        else:
            mem = bybase.get(obj.split(':')[-1].lower(), {}).get('member')
        k = symunit.get((nm, None)) or symunit.get((nm, mem))
        if k:
            lva.setdefault(k[0], va - k[1])
    U = sorted((u for u in units.values() if u['name'] in lva), key=lambda u: lva[u['name']])
    for u in U:
        u['lva'] = lva[u['name']]
        u['votes'] = Counter()
        u['orig'] = None

    refs = defaultdict(Counter)
    for sec in ('.text', '.data'):
        n, va, vsz, raw, rsz = O.section(sec)
        a, b = O.read(va, rsz), L.read(va, rsz)
        for i in range(0, rsz - 3):
            wo = struct.unpack_from('<I', a, i)[0]
            wl = struct.unpack_from('<I', b, i)[0]
            if RLO <= wo < RHI + 0x50 and LLO <= wl < LHI:
                refs[wl][wo] += 1
    starts = [u['lva'] for u in U]
    for wl, c in refs.items():
        k = bisect.bisect_right(starts, wl) - 1
        if k < 0 or wl - U[k]['lva'] >= U[k]['size']:
            continue
        for wo, n in c.items():
            U[k]['votes'][wo - (wl - U[k]['lva'])] += n
    omask = masked(O.read(RLO, RHI - RLO))
    for u in U:
        if not u['votes']:
            continue
        lb = masked(L.read(u['lva'], u['size']))
        for wo, nv in u['votes'].most_common():
            if RLO <= wo and omask[wo - RLO:wo - RLO + u['size']] == lb:
                u['orig'], u['how'] = wo, 'ref'
                break
        else:
            wo, nv = u['votes'].most_common(1)[0]
            if nv >= 2 or wo + u['size'] > RHI:
                u['orig'], u['how'] = wo, 'refx'
    taken = set(u['orig'] for u in U if u['orig'] is not None)
    for u in U:
        if u['orig'] is None:
            bs = masked(L.read(u['lva'], u['size']))
            hits, st = [], 0
            while True:
                i = omask.find(bs, st)
                if i < 0:
                    break
                if (RLO + i) % 4 == 0 and RLO + i not in taken:
                    hits.append(RLO + i)
                st = i + 1
            u['cands'] = hits
    for rnd in range(3):
        for idx, u in enumerate(U):
            if u['orig'] is not None or not u.get('cands'):
                continue
            prev = next((U[j] for j in range(idx - 1, -1, -1) if U[j]['member'] == u['member'] and U[j]['orig']), None)
            nxt = next((U[j] for j in range(idx + 1, len(U)) if U[j]['member'] == u['member'] and U[j]['orig']), None)
            c = [h for h in u['cands'] if h not in taken]
            if not c:
                continue
            rg = ranges.get(u['member'])
            if rg:
                c = [h for h in c if rg[0] - 8 <= h < rg[1]] or c
            if len(c) == 1 and rnd > 0:
                pick = c[0]
            elif prev or nxt:
                ref = prev['orig'] if prev else nxt['orig']
                within = [h for h in c if (not prev or h > prev['orig']) and (not nxt or h < nxt['orig'])]
                if len(c) > 1 and not within and rnd < 2:
                    continue
                pick = min(within or c, key=lambda h: abs(h - ref))
            else:
                if len(c) > 1:
                    continue
                pick = c[0]
            u['orig'], u['how'] = pick, 'content%d' % len(c)
            taken.add(pick)

    key = []
    for idx, u in enumerate(U):
        if u['orig'] is not None:
            key.append((u['orig'], 0, idx))
        else:
            # a constant sh3.exe does not have: behind every ordered one, so that it shifts only the tail
            key.append((CUT - 0.5, idx, idx))
            u['how'] = 'none'
    key.sort()
    with open(outp, 'w') as f:
        if '--prepend' in argv:
            for line in open(argv[argv.index('--prepend') + 1]):
                if line.strip():
                    f.write(line.strip() + '\n')
        for k in key:
            if k[0] >= CUT:
                continue
            nm = U[k[2]]['name']
            f.write((nm[1:] if nm.startswith('_') else nm) + '\n')   # /ORDER adds the C underscore
    c = Counter((u.get('how') or 'none').rstrip('0123456789') for u in U)
    print('%d units: %s' % (len(U), dict(c)))
    if '--report' in argv:
        with open(argv[argv.index('--report') + 1], 'w') as f:
            for k in key:
                u = U[k[2]]
                f.write('%s %#x %-10s %5d %-40s %s\n' % ('%#x' % u['orig'] if u['orig'] else '   ?    ', u['lva'],
                        u.get('how'), u['size'], u['member'][:40], u['name'][:90]))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
