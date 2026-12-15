r"""mp25_icfmodel.py BUILD [--sdk visible|full] [--late] [--sweep N]: linkicf model of the Multiplayer
from-source link's .text /OPT:ICF array (docs/multiplayer.md, "Twenty-fifth pass").

BUILD is a relink directory of layouts/multiplayer_src.py (relink.py --out BUILD).  The real array is dumped
once from link.exe (icfcheck.real_icf_array, cached as BUILD/icf_real.pkl).
* no --sdk: our link's array (object COMDATs, static COMDATs per object, weak aliases of mpsrc_plan.json
  resolved, library keys from the real link); checks the fold groups against the map (0 mismatches).
* --sdk visible: the SDK blob's visible functions 0x100100e0-0x100355b8 as COMDAT nodes at es_sdk.obj's
  place (16-aligned starts: function list, int3-padding splits, call targets; real bytes, relocations =
  .reloc DIR32 + rel32 branches leaving the function + self calls).
* --sdk full: also the controllers'/.\Source functions we lack, the original keys for compiled nodes of
  another size, and nodes /OPT:REF drops in our link made live; --late adds the late object.
* --sweep N: survivors of the 8 target groups with one of N random SDK nodes left out (sensitivity).
Prints every fold group: our survivor's object against the original's (ok/BAD; * = a target group).
"""
import bisect, glob, json, os, pickle, re, struct, sys
sys.path.insert(0, r'E:\SH3\re\tools')
import icfcheck, linkicf  # noqa
import pefile

B = sys.argv[1]
MODE = sys.argv[sys.argv.index('--sdk') + 1] if '--sdk' in sys.argv else None
IMAGE = r'E:\SH3\vanilla\steam\Multiplayer.act'
EXPORT = r'E:\SH3\re\analysis\Multiplayer'
SDK = (0x100100e0, 0x100355b8)

objs = [l.strip() for l in open(os.path.join(B, 'link.rsp')) if l.strip().lower().endswith('.obj')]
log = open(os.path.join(B, 'link.log'), errors='replace').read()
cache = os.path.join(B, 'icf_real.pkl')
if os.path.exists(cache):
    real = pickle.load(open(cache, 'rb'))
else:
    real = icfcheck.real_icf_array(B)
    pickle.dump(real, open(cache, 'wb'))

secs, objof = [], {}
seen = set()
for p in objs:
    bn = os.path.basename(p)
    disc = set(re.findall(r'Discarded .*?\((\S+)\) from %s\n' % re.escape(bn), log))
    disc |= set(re.findall(r'Discarded (\S+) from %s\n' % re.escape(bn), log))
    from coff import CoffObject
    exts = {x.name for x in CoffObject.load(p).symbols if x.sclass == 2 and x.secnum > 0}
    for s in icfcheck.code_comdats(p):
        if s["name"] not in exts:
            s["name"] = bn + ":" + s["name"]
        if s['name'] in seen or s.get('sec', '.text') != '.text':
            continue
        seen.add(s['name'])
        s['bucket'] = '.text'
        if s['name'] in disc:
            s['removed'] = True
        secs.append(s)
        objof[s['name']] = bn
mine = [(len(s['data']), len(s['relocs'])) for s in secs]
arr = real[0]
if arr[:len(mine)] != mine:
    i = next(i for i in range(len(mine)) if arr[i] != mine[i])
    print('mismatch at', i, len(arr), len(mine), secs[i]['name'], objof[secs[i]['name']], mine[i - 2:i + 3], arr[i - 2:i + 3])
    sys.exit(1)
extra = arr[len(mine):]
print('array: %d object nodes + %d library nodes' % (len(mine), len(extra)))

# ---- SDK nodes
pe = pefile.PE(IMAGE, fast_load=False)
base = pe.OPTIONAL_HEADER.ImageBase
mem = pe.get_memory_mapped_image()
dir32 = sorted(base + e.rva for blk in pe.DIRECTORY_ENTRY_BASERELOC for e in blk.entries if e.type == 3)
entries = sorted({int(json.loads(l)['entry'], 16) for l in open(os.path.join(EXPORT, 'functions.jsonl'))})
flow = []
for line in open(os.path.join(EXPORT, 'refs.tsv')):
    f = line.rstrip('\n').split('\t')
    if len(f) >= 3 and ('CALL' in f[2] or 'JUMP' in f[2]):
        try:
            flow.append((int(f[0], 16), int(f[1], 16)))
        except ValueError:
            pass
flow.sort()


import capstone
_cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
DIR32 = set(dir32)


def _sweep(a, end):
    """[(field offset, kind, target)] rel32 branches leaving [a, end), and every call target."""
    out, calls = [], []
    p = a
    while p < end:
        if p in DIR32:                       # a jump-table entry (or other data word) in the body
            p += 4
            continue
        ins = next(_cs.disasm(bytes(mem[p - base:min(end, p + 16) - base]), p, 1), None)
        if ins is None:
            p += 1
            continue
        b0 = mem[p - base]
        if b0 in (0xe8, 0xe9) and ins.size == 5:
            t = (p + 5 + struct.unpack_from('<i', mem, p + 1 - base)[0]) & 0xffffffff
            if b0 == 0xe8:
                calls.append(t)
            if not (a <= t < end) or (b0 == 0xe8 and t == a):
                out.append((p + 1, t))
        elif b0 == 0x0f and ins.size == 6 and 0x80 <= mem[p + 1 - base] <= 0x8f:
            t = (p + 6 + struct.unpack_from('<i', mem, p + 2 - base)[0]) & 0xffffffff
            if not (a <= t < end):
                out.append((p + 2, t))
        p += ins.size
    return out, calls


def _pieces(starts, R=SDK):
    out = []
    for i, a in enumerate(starts):
        e = starts[i + 1] if i + 1 < len(starts) else R[1]
        body = bytes(mem[a - base:e - base])
        n = len(body)
        while n > 0 and body[n - 1] == 0xcc:
            n -= 1
        out.append((a, a + n))
    return out


def sdk_starts(R=SDK):
    """Function starts in the SDK range R of the original: Ghidra entries, padding splits, and
    16-aligned branch targets found by sweeping the pieces (iterated to a fixpoint, max 3 rounds)."""
    st = {a for a in entries if R[0] <= a < R[1] and a % 16 == 0}
    # padding splits: a 16-aligned non-int3 byte after an int3 run that follows a ret/jmp
    for p in range(R[0], R[1], 16):
        if mem[p - base] != 0xcc and mem[p - 1 - base] == 0xcc and p not in DIR32:
            st.add(p)
    for _ in range(3):
        new = set()
        for a, e in _pieces(sorted(st), R):
            for t in _sweep(a, e)[1]:
                if R[0] <= t < R[1] and t not in st and t % 16 == 0:
                    new.add(t)
        if not new:
            break
        st |= new
    return sorted(st)


def sdk_nodes(R=SDK, pre="sdk"):
    """linkicf nodes for the original's SDK functions in R: bytes with DIR32 (type 6) and rel32
    (type 20) fields zeroed and listed as relocations to 'va_<target>'."""
    out = []
    for a, end in _pieces(sdk_starts(R), R):
        rel = []
        data = bytearray(mem[a - base:end - base])
        for r in dir32[bisect.bisect_left(dir32, a):bisect.bisect_left(dir32, end)]:
            t = struct.unpack_from('<I', mem, r - base)[0]
            rel.append((r - a, 6, 'va_%08x' % t))
            data[r - a:r - a + 4] = b'\0\0\0\0'
        for off, t in _sweep(a, end)[0]:
            rel.append((off - a, 20, 'va_%08x' % t))
            data[off - a:off - a + 4] = b'\0\0\0\0'
        rel.sort()
        out.append({'name': pre + '_%08x' % a, 'data': bytes(data), 'relocs': rel, 'bucket': '.text',
                    'chars': 0x60501020, 'va': a})
    return out


ins = len(secs)
for i, s in enumerate(secs):
    if objof[s['name']] in ('GameClient.obj',):
        ins = i
        break
if MODE == 'visible':
    nodes = sdk_nodes()
    # chars must equal the compiled COMDATs' for a fold with them: copy from a compiled code COMDAT
    ch = 0x60501020
    print('secs[0] chars %x' % secs[0]['chars'])
    for n in nodes:
        n['chars'] = ch
        objof[n['name']] = 'es_sdk.obj'
    secs = secs[:ins] + nodes + secs[ins:]
    print('SDK nodes: %d at index %d' % (len(nodes), ins))
late_nodes = []
if MODE == 'full':
    # every visible original function: SDK nodes at es_sdk's place; the controllers'/.\Source functions we
    # do not have (unwritten, placeholders) after the node with the nearest lower original address; compiled
    # nodes whose key differs from the original function's get its content; nodes /OPT:REF dropped in our
    # link but live in the original are live
    orig0 = {}
    for p in glob.glob(r'E:\SH3\re\progress\multiplayer\**\*.json', recursive=True):
        for f in json.load(open(p)).get('functions', []):
            if f.get('symbol'):
                orig0.setdefault(f['symbol'], set()).add(int(f['address'], 16))
    CTL, SRCR, LATE = (0x10001000, 0x10010060), (0x10035660, 0x100461e6), (0x10046884, 0x1004d6e0)
    pcs = {}
    for R, pre in ((CTL, 'ctl'), (SRCR, 'src')):
        for n in sdk_nodes(R, pre):
            pcs[n['va']] = n
    covered, nfix, nlive = set(), 0, 0
    for s in secs:
        A = sorted(a for a in orig0.get(s['name'], ()) if a in pcs)
        if not A:
            continue
        covered.update(A)
        s['anchor'] = A[0]
        if s.get('removed'):
            s['removed'] = False
            nlive += 1
        p = pcs[A[0]]
        if (len(s['relocs']), len(s['data'])) != (len(p['relocs']), len(p['data'])):
            s['data'], s['relocs'] = p['data'], p['relocs']
            nfix += 1
    new = [pcs[a] for a in sorted(pcs) if a not in covered]
    anch = [(s['anchor'], i) for i, s in enumerate(secs) if 'anchor' in s]
    place = {}
    for n in new:
        lo = [(a, i) for a, i in anch if a < n['va'] and (CTL[0] <= a < CTL[1]) == (CTL[0] <= n['va'] < CTL[1])]
        idx = max(lo)[1] + 1 if lo else 0
        place.setdefault(idx, []).append(n)
        objof[n['name']] = objof[secs[idx - 1]['name']] if idx else '?'
    sdk = sdk_nodes()
    for n in sdk:
        objof[n['name']] = 'es_sdk.obj'
    place.setdefault(ins, [])[:0] = sdk
    out = []
    for i, s in enumerate(secs):
        out.extend(place.get(i, []))
        out.append(s)
    out.extend(place.get(len(secs), []))
    secs = out
    print('full: %d SDK nodes, %d other new nodes, %d keys fixed, %d made live' % (len(sdk), len(new), nfix, nlive))
    if '--late' in sys.argv:
        late_nodes = sdk_nodes(LATE, 'late')
        for n in late_nodes:
            objof[n['name']] = 'es_late.obj'
k = 0
for size, nrel in extra:
    k += 1
    secs.append({'name': '<lib %d>' % k, 'data': (k.to_bytes(4, 'little') * size)[:size], 'bucket': '.text',
                 'relocs': [(4 * j, 6, '<x%d_%d>' % (k, j)) for j in range(nrel)]})
    objof['<lib %d>' % k] = 'lib'
secs.extend(late_nodes)
aux = icfcheck.aux_sections(B, objs)
ALIAS = json.load(open(os.path.join(B, "mpsrc_plan.json")))["alias"]
for s in list(secs) + list(aux.values()):
    s["relocs"] = [(o, t, ALIAS.get(x, x)) for o, t, x in s["relocs"]]
m = linkicf.fold(secs, aux=aux)

# ---- groups and the original survivors
OS = [(0x10001000, 'Client.obj'), (0x10002e20, 'FileTransfer.obj'), (0x10005350, 'LobbyRemote.obj'), (0x10006bb0, 'LobbyLan.obj'),
      (0x10007850, 'Lobby.obj'), (0x10007ea0, 'Master.obj'), (0x10008b10, 'NetworkMonitor.obj'), (0x100091e0, 'NetworkTester.obj'),
      (0x1000a770, 'SessionInfo.obj'), (0x1000abf0, 'Replay.obj'), (0x1000c070, 'Pages.obj'), (0x1000c540, 'PageNetSession.obj'),
      (0x1000ee40, 'PageModes.obj'), (0x10010060, 'es_sdk.obj'), (0x10035660, 'GameClient.obj'), (0x100381d0, '.\\Source')]


def origobj(a):
    i = bisect.bisect_right([x[0] for x in OS], a) - 1
    return OS[i][1]


SRC = set(['GameClient.obj']) | {os.path.basename(p) for p in objs[objs.index(next(p for p in objs if p.endswith('GameClient.obj'))):]}


def cls(o):
    return '.\\Source' if o in SRC and o != 'GameClient.obj' else o


orig = {}
for p in glob.glob(r'E:\SH3\re\progress\multiplayer\**\*.json', recursive=True):
    for f in json.load(open(p)).get('functions', []):
        if f.get('symbol'):
            orig.setdefault(f['symbol'], set()).add(int(f['address'], 16))
groups = {}
for n, r in m.items():
    if n != r:
        groups.setdefault(r, [r]).append(n)
names = [s['name'] for s in secs]
removed = {s['name'] for s in secs if s.get('removed')}
TARGETS = [0x10007910, 0x100085e0, 0x100092f0, 0x10009b40, 0x10009ca0, 0x1000c080, 0x1000fac0, 0x10025290]
ok = bad = 0
for r, mem_ in sorted(groups.items(), key=lambda kv: names.index(kv[0])):
    oa = set()
    for n in mem_:
        oa |= orig.get(n, set())
        if n.startswith('sdk_'):
            oa.add(int(n[4:], 16))
    oa = sorted(a for a in oa)
    want = sorted({origobj(a) for a in oa})
    got = cls(objof[r])
    flag = 'ok ' if got in [cls(x) for x in want] else 'BAD'
    if not oa:
        flag = '?  '
    if flag == 'ok ':
        ok += 1
    elif flag == 'BAD':
        bad += 1
    key = (len(next(s for s in secs if s['name'] == r)['relocs']), len(next(s for s in secs if s['name'] == r)['data']))
    tgt = '*' if any(a in TARGETS for a in oa) else ' '
    print('%s%s key %-8s surv %-18s orig %-40s %s' % (tgt, flag, key, got[:18], ','.join('%08x' % a for a in oa)[:40],
                                                      r[:50] + ' <- ' + ' '.join(x[:30] for x in mem_[1:])[:100]))
print('groups ok %d bad %d' % (ok, bad))

if MODE is None:
    a = icfcheck.mapaddr(os.path.join(B, 'Multiplayer.map'))
    nbad = 0
    for s in secs:
        n = s['name']
        if n.startswith('<') or ':' in n or n not in a or s.get('removed'):
            continue
        r = m[n]
        if r in a and a[r] != a[n]:
            nbad += 1
            print('MAPMISMATCH', n, r)
    byaddr = {}
    for s in secs:
        n = s['name']
        if n in a and ':' not in n and not s.get('removed'):
            byaddr.setdefault(a[n], set()).add(m[n])
    for ad, rs in byaddr.items():
        if len(rs) > 1:
            nbad += 1
            print('MAPMERGE %08x' % ad, rs)
    print('map check: %d mismatches' % nbad)

if '--sweep' in sys.argv:
    # sensitivity: survivors of the 8 target groups when one SDK node is left out (not a fit: every node)
    import random
    TG = {}
    for r, mem_ in groups.items():
        for n in mem_:
            for a in orig.get(n, set()) | ({int(n[4:], 16)} if n.startswith('sdk_') else set()):
                if a in TARGETS:
                    TG[a] = n
    def survs(ss):
        mm = linkicf.fold(ss, aux=aux)
        return {a: objof[mm[n]] for a, n in TG.items()}
    b0 = survs(secs)
    sdkidx = [i for i, s in enumerate(secs) if s['name'].startswith('sdk_')]
    random.seed(1)
    pick = random.sample(sdkidx, int(sys.argv[sys.argv.index('--sweep') + 1]))
    flips, rights = [], []
    for i in pick:
        b = survs(secs[:i] + secs[i + 1:])
        flips.append(sum(1 for a in TG if b[a] != b0[a]))
        rights.append(sum(1 for a in TG if cls(b[a]) == cls(origobj(a))))
    print('targets', len(TG), 'drop-one sweep over %d SDK nodes: groups flipped per drop' % len(pick), sorted(flips))
    print('targets right per drop', sorted(rights), 'base right', sum(1 for a in TG if cls(b0[a]) == cls(origobj(a))))
