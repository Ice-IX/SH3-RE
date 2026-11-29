"""Compare two MessageNet message logs (communitypatches.ini [Debug] MessageLog=1, MessageNet/MsgLog.h).

    python re/tools/msglog_compare.py A.log B.log [--bits N] [--max N] [--no-time] [--quiet]

Both builds replay the same save (docs/modernization/WP8_MESSAGELOG.md); their logs should hold the same message
sequence, with float fields equal or within a few units in the last place.  The lines are aligned by their letter and
order number (S n with S n, R n with R n, D n with D n), so one extra or missing line of one letter does not shift
the others.  Each pair is classed:

    equal       the same line
    float-near  every difference is a float (a known float field, or a 4- / 8-byte group that decodes to a normal
                float / double on both sides) whose two values differ by at most 2**bits - 1 units in the last place
                (default --bits 8: only the low 8 mantissa bits differ; doubles get bits + 29)
    differ      anything else: an integer or flag field, a length, a type, a group that is no near float
    missing     a line that only one log has

Message bodies are decoded with the layouts below where the message type is known (ty= of the line, or the type
prefix of a kind-0 message); the field lists come from the Serialize bodies of SH3Sim (SimMessages.h/.cpp),
Mission (MisNet.h/.cpp), SH3Collisions (DamageMessages.cpp, ColisionableObject.cpp), EnvSim (SEnvMgr.cpp), Utils
(TimeCompr.cpp) and sh3.exe (gameinfo.cpp, PageTorpedo.cpp, GameInfoSensor.cpp).  Every value is big-endian.  A
layout that does not fit the body's length, and every unknown type, is compared byte-wise: a run of differing bytes
counts as float-near when a 4- or 8-byte window around it decodes as near floats on both sides.

The first divergence (the earliest line, by g= of A, that is not equal; and the earliest that differs) is printed
first, then every difference (at most --max).  Exit code 0: no line differs or is missing (float-near allowed);
1 otherwise; 2: a usage or read error.
"""
import argparse
import re
import struct
import sys

# --- layouts: tokens u8 u16 u32 i32 f32 f64 x4 (4 bytes, int or float not established), pos (f64 f64 f32),
# id (u16: the To id), 'T*n' repeats, 'rest' (the remaining bytes, compared byte-wise), 'rest4' (the remaining
# bytes as 4-byte values of unknown kind), 'restf' (the remaining bytes as f32)
POS = 'f64 f64 f32'
LAYOUTS = {
    # SH3Sim (SimMessages.h; kind 4 messages carry no To)
    0x96C: ('sObjDestroyMsg', 'id u8'),
    0x96D: ('sObjPosMsg', 'f32 pos f32*3 f32*3 f32*3'),
    0x96E: ('sHydroStatMsg', 'id f32 f32'),
    0x96F: ('sShipCmdMsg', 'f32 f32 u8 restf'),
    0x970: ('sAirplaneCmdMsg', 'f32 f32 f32 pos'),
    0x971: ('sSubDepthMsg', 'f32 f32 x4*4 u8 u8'),
    0x972: ('sTurretAnglesMsg', 'f32 f32 f32'),
    0x973: ('sCannonFireMsg', 'f32 u8 f32 u8 restf'),
    0x974: ('sSearchlightFireMsg', 'id u8'),
    0x975: ('sDCRackFireMsg', 'id u8 i32'),
    0x976: ('sKGunFireMsg', 'id f32 u8 i32 f32*3'),
    0x977: ('sHedgehogFireMsg', 'id'),
    0x978: ('sOpenTubeMsg', 'id u8 u8'),
    0x979: ('sFireTubeMsg', 'id f32 u8 u8 x4*4'),
    0x97A: ('sEndFireTubeMsg', 'id u8'),
    0x97B: ('sBoldFireMsg', 'id'),
    0x97C: ('sBombFireMsg', 'id f32 pos f32*3 f32*3'),
    0x97D: ('sTorpedoPosMsg', 'f32 pos f32*2 f32 f32*2 f32*3'),
    0x97F: ('sTorpedoExplMsg', 'id pos'),
    0x980: ('sExtensiblePosMsg', 'f32 x4'),
    0x981: ('sContactMsg', 'id f32 u16 u8 i32 f32 f32 x4*4'),
    # Mission (MisNet.h)
    0x6F: ('CUpdateLogicMsg', 'id i32'),
    0x70: ('CCreateRndGrpInstMsg', 'id u16 u16 i32'),
    0x71: ('CRemove3DInstMsg', 'id u16 pos i32 i32 i32'),
    0x72: ('CCreate3DInstMsg', 'id u16'),
    0x73: ('CDisbandGroupMsg', 'id u16'),
    0x74: ('CDetachFromGroupMsg', 'id u16'),
    0x75: ('CSetGroupLeaderMsg', 'id u16'),
    0x76: ('CWPReachedMsg', 'id u16 i32'),
    0x77: ('CUnitDestroyedMsg', 'id u16 u16 i32 i32'),
    0x78: ('CLocationReachedMsg', 'id u16'),
    0x79: ('CCreateAirStrikeMsg', 'id u16 i32 i32 u16 i32 pos pos'),
    0x7A: ('CMissLogicSaveMsg', 'id u8*3 i32 i32 i32 f64 i32*12'),
    0x7B: ('CUnitsReportTimeISMsg', 'id u16 f64'),
    0x7C: ('CEventsStateISMsg', 'id u16 u8 u8'),
    0x7D: ('C3DUnitsDataMsg', 'id u16 i32'),
    0x7E: ('CUnitAttackerISMsg', 'id rest'),
    # SH3Collisions
    0x47: ('ColisionableObject', 'i32 f32 f32'),
    0x4A: ('CDamageMessage', 'rest'),
    0x4B: ('CDamageObjMessage', 'id i32 f32*3'),
    0x4C: ('CDamageObjMessage2', 'id'),
    0x4D: ('CShipDiedMessage', 'id i32'),
    0x4E: ('CObjectDestroyedMessage', 'id f32'),
    0x4F: ('CShipBrakeMessage', 'id f32*3'),
    0x50: ('CAmmoDamageMessage', 'id u8 u16 u32 f32*3 u16'),
    0x52: ('CExplosionMessage', 'id u8'),
    0x53: ('CSaveDamageMessage', 'id u8 i32 rest4'),
    # EnvSim (u8 machine, u16 id first)
    0xA92E: ('CNSEnvMgrMsg', 'u8 u16 f32*3 u8*6 i32 f32 u8 i32 f32*4 u32 f32 f32*4 f32*5 i32 f32 f32 i32 f32 f32 u8 '
                             'i32 i32 f32 f32 i32 i32 f32*3 i32 i32 i32'),
    0xA92F: ('CNSEnvMgrTimeMsg', 'u8 u16 i32'),
    0xA930: ('CNSEnvMgrDateTimeMsg', 'u8 u16 i32 i32'),
    # Utils, sh3.exe
    0xEAD6: ('CTimeComprManager', 'f32 f32'),
    0x8CA0: ('CGameInfoTorpedo', 'id u16 u8 f32'),
    0xF317: ('CGameInfo', 'f32*12 f32*3 f32 f32 f32*12 u8*11 u8*11 u8*44 u8*6 u8 i32 u8 f32 f32 f32 f32*44 f32*11 '
                          'i32*5 u8*5 i32 u8 i32 i32 i32'),
    0xF0F8: ('CTorpedoNet', 'i32*39 i32*3 i32*5 u8'),
    0x1EB2: ('CSaveGameDataMsg', 'i32 i32 u16*8'),
    0x1EB3: ('CSaveDifficultySettingsMsg', 'i32*17'),
}
SIZES = {'u8': 1, 'u16': 2, 'u32': 4, 'i32': 4, 'f32': 4, 'f64': 8, 'x4': 4}


def expand(spec):
    out = []
    for tok in spec.replace('pos', POS).split():
        name, _, n = tok.partition('*')
        out += [name] * (int(n) if n else 1)
    return [('u16' if t == 'id' else t) for t in out]


LINE = re.compile(r'^([SRD]) (\d+) (.*)$')


def parse(path):
    recs = {}
    order = []
    with open(path, 'r', encoding='latin-1') as f:
        for ln, text in enumerate(f, 1):
            text = text.rstrip('\r\n')
            if not text or text.startswith('#'):
                continue
            m = LINE.match(text)
            if not m:
                continue
            letter, n, rest = m.group(1), int(m.group(2)), m.group(3).split(' ')
            kv, hexs = {}, ''
            for part in rest:
                k, eq, v = part.partition('=')
                if eq:
                    kv[k] = v
                elif part:
                    hexs = part
            try:
                data = bytes.fromhex(hexs)
            except ValueError:
                data = b''
            r = {'letter': letter, 'n': n, 'kv': kv, 'data': data, 'line': ln, 'text': text}
            recs[(letter, n)] = r
            order.append((letter, n))
    return recs, order


def fbits(b):
    return struct.unpack('>I', b)[0]


def ulps32(a, b):
    """units in the last place between two float bit patterns, None unless both are normal / zero floats of one
    sign (an int whose bits read as a denormal is not taken for a float)"""
    def ok(x):
        e = (x >> 23) & 0xFF
        return e != 0xFF and (e != 0 or (x & 0x7FFFFF) == 0)
    if not (ok(a) and ok(b)) or (a >> 31) != (b >> 31):
        return None
    if ((a >> 23) & 0xFF) == 0 and a != b and (a & 0x7FFFFFFF) and (b & 0x7FFFFFFF):
        return None
    return abs((a & 0x7FFFFFFF) - (b & 0x7FFFFFFF))


def ulps64(a, b):
    def ok(x):
        e = (x >> 52) & 0x7FF
        return e != 0x7FF and (e != 0 or (x & ((1 << 52) - 1)) == 0)
    if not (ok(a) and ok(b)) or (a >> 63) != (b >> 63):
        return None
    m = (1 << 63) - 1
    return abs((a & m) - (b & m))


def fval(b):
    return struct.unpack('>f', b)[0] if len(b) == 4 else struct.unpack('>d', b)[0]


class Cmp:
    def __init__(self, bits):
        self.lim32 = (1 << bits) - 1
        self.lim64 = (1 << (bits + 29)) - 1

    def near(self, a, b):
        """(ok, text) for two 4- or 8-byte float fields"""
        if len(a) == 4:
            u = ulps32(fbits(a), fbits(b))
            lim = self.lim32
        else:
            u = ulps64(struct.unpack('>Q', a)[0], struct.unpack('>Q', b)[0])
            lim = self.lim64
        if u is None:
            return False, '%s / %s (not near floats)' % (a.hex(), b.hex())
        fmt = '%.9g / %.9g (%d ulp)' if len(a) == 4 else '%.17g / %.17g (%d ulp)'
        return u <= lim, fmt % (fval(a), fval(b), u)

    def bytewise(self, a, b, base):
        """differences of two byte strings of equal length: list of (status, text)"""
        out = []
        n = len(a)
        pos = [q for q in range(n) if a[q] != b[q]]
        # runs of differing bytes; positions up to 3 apart join one run (within one float the sign / exponent bytes
        # often agree while low mantissa bytes differ), at most 8 bytes long
        runs = []
        for q in pos:
            if runs and q - runs[-1][1] < 3 and q - runs[-1][0] < 8:
                runs[-1][1] = q + 1
            else:
                runs.append([q, q + 1])
        for i, j in runs:
            hit = None
            for size in (4, 8):
                if j - i > size:
                    continue
                for s in range(max(0, j - size), min(i, n - size) + 1):
                    ok, txt = self.near(a[s:s + size], b[s:s + size])
                    if ok:
                        hit = (s, size, txt)
                        break
                if hit:
                    break
            if hit:
                out.append(('float-near', '+%d f%d? %s' % (base + hit[0], hit[1] * 8, hit[2])))
            else:
                out.append(('differ', '+%d..+%d: %s / %s' % (base + i, base + j - 1, a[i:j].hex(), b[i:j].hex())))
        return out

    def body(self, ty, a, b):
        """(list of (status, text), layout name or None) for two message wire byte strings of equal length"""
        if len(a) < 2:
            return self.bytewise(a, b, 0), None
        h = struct.unpack('>H', a[:2])[0]
        kind, ln, off = (h >> 12) & 0xC, h & 0x3FF, 2
        if ln == 0x3FF and len(a) >= 4:
            off = 4
        pre = {0: 2, 4: 2, 8: 2, 0xC: 3}[kind]
        out = []
        if a[:off + pre] != b[:off + pre]:
            out.append(('differ', 'header/prefix %s / %s' % (a[:off + pre].hex(), b[:off + pre].hex())))
        if kind == 0 and len(a) >= off + 2:
            ty = struct.unpack('>H', a[off:off + 2])[0]
        start = off + pre
        lay = LAYOUTS.get(ty)
        if lay:
            fields = expand(lay[1])
            fixed = sum(SIZES[f] for f in fields if f in SIZES)
            tail = fields[-1] if fields and fields[-1].startswith('rest') else None
            rem = len(a) - start - fixed
            if rem == 0 or (tail and rem >= 0 and (tail == 'rest' or rem % 4 == 0)):
                p = start
                for idx, f in enumerate(fields):
                    if f.startswith('rest'):
                        if f == 'rest':
                            out += self.bytewise(a[p:], b[p:], p)
                        else:
                            for q in range(p, len(a), 4):
                                out += self.field('f32' if f == 'restf' else 'x4', a[q:q + 4], b[q:q + 4], q, idx)
                        p = len(a)
                        break
                    s = SIZES[f]
                    out += self.field(f, a[p:p + s], b[p:p + s], p, idx)
                    p += s
                return out, lay[0]
        out += self.bytewise(a[start:], b[start:], start)
        return out, None

    def field(self, f, x, y, p, idx):
        if x == y:
            return []
        if f in ('f32', 'f64') or f == 'x4':
            ok, txt = self.near(x, y)
            if ok:
                return [('float-near', '+%d field %d %s %s' % (p, idx, f, txt))]
            if f == 'x4':
                return [('differ', '+%d field %d x4 %d / %d (as floats: %s)' % (
                    p, idx, struct.unpack('>i', x)[0], struct.unpack('>i', y)[0], txt))]
            return [('differ', '+%d field %d %s %s' % (p, idx, f, txt))]
        fmt = {'u8': '>B', 'u16': '>H', 'u32': '>I', 'i32': '>i'}[f]
        return [('differ', '+%d field %d %s %d / %d' % (p, idx, f, struct.unpack(fmt, x)[0], struct.unpack(fmt, y)[0]))]

    def pair(self, ra, rb, use_time):
        """(status, [texts], layout)"""
        diffs = []
        ka, kb = dict(ra['kv']), dict(rb['kv'])
        ta, tb = ka.pop('t', None), kb.pop('t', None)
        ka.pop('g', None), kb.pop('g', None)
        if use_time and ta != tb:
            try:
                ok, txt = self.near(bytes.fromhex(ta), bytes.fromhex(tb))
            except (TypeError, ValueError):
                ok, txt = False, '%s / %s' % (ta, tb)
            diffs.append(('float-near' if ok else 'differ', 'time ' + txt))
        for k in sorted(set(ka) | set(kb)):
            if ka.get(k) != kb.get(k):
                diffs.append(('differ', '%s=%s / %s' % (k, ka.get(k), kb.get(k))))
        lay = None
        da, db = ra['data'], rb['data']
        if da != db:
            if len(da) != len(db):
                diffs.append(('differ', 'length %d / %d' % (len(da), len(db))))
            else:
                ty = int(ka.get('ty', 'ffff'), 16) if re.match(r'^[0-9a-fA-F]+$', ka.get('ty', '')) else 0xFFFF
                d, lay = self.body(ty, da, db)
                diffs += d
        if not diffs:
            return 'equal', [], lay
        st = 'differ' if any(s == 'differ' for s, _ in diffs) else 'float-near'
        return st, [t for _, t in diffs], lay


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--bits', type=int, default=8, help='float-near: at most 2**bits - 1 ulp (default 8)')
    ap.add_argument('--max', type=int, default=200, help='differences printed (default 200; 0 = all)')
    ap.add_argument('--no-time', action='store_true', help='ignore t= (e.g. for live play, where it follows frames)')
    ap.add_argument('--quiet', action='store_true', help='summary only')
    ap.add_argument('--until-time', type=float, default=None,
                    help='compare only the lines whose t= (seconds of the messenger clock) is at most this')
    args = ap.parse_args(argv)
    try:
        A, orderA = parse(args.a)
        B, orderB = parse(args.b)
    except OSError as e:
        print('error: %s' % e)
        return 2
    if args.until_time is not None:
        def keep(r):
            try:
                return struct.unpack('>f', bytes.fromhex(r['kv'].get('t', '')))[0] <= args.until_time
            except (ValueError, struct.error):
                return True
        A = {k: r for k, r in A.items() if keep(r)}
        B = {k: r for k, r in B.items() if keep(r)}
        orderA = [k for k in orderA if k in A]
        orderB = [k for k in orderB if k in B]
    cmp_ = Cmp(args.bits)
    keys = list(orderA) + [k for k in orderB if k not in A]
    counts = {}
    results = []
    for k in keys:
        ra, rb = A.get(k), B.get(k)
        if ra is None or rb is None:
            st, texts, lay = 'missing', ['only in %s' % ('A' if ra else 'B')], None
        else:
            st, texts, lay = cmp_.pair(ra, rb, not args.no_time)
        counts.setdefault(k[0], {}).setdefault(st, 0)
        counts[k[0]][st] += 1
        if st != 'equal':
            results.append((k, st, texts, lay, ra, rb))
    print('A: %s (%d lines)\nB: %s (%d lines)' % (args.a, len(A), args.b, len(B)))
    for letter, name in (('S', 'sent'), ('R', 'received'), ('D', 'delivered')):
        c = counts.get(letter, {})
        print('  %s %-9s equal %d, float-near %d, differ %d, missing %d' % (
            letter, name, c.get('equal', 0), c.get('float-near', 0), c.get('differ', 0), c.get('missing', 0)))

    def describe(item):
        k, st, texts, lay, ra, rb = item
        r = ra or rb
        ty = r['kv'].get('ty', '?')
        head = '%s %d (g=%s / %s, line %s / %s) ty=%s%s: %s' % (
            k[0], k[1], ra['kv'].get('g') if ra else '-', rb['kv'].get('g') if rb else '-',
            ra['line'] if ra else '-', rb['line'] if rb else '-', ty, ' ' + lay if lay else '', st)
        return head + ''.join('\n      ' + t for t in texts)

    first = results[0] if results else None
    first_real = next((x for x in results if x[1] in ('differ', 'missing')), None)
    if first:
        print('first divergence: ' + describe(first))
    if first_real and first_real is not first:
        print('first real difference: ' + describe(first_real))
    if not results:
        print('the logs are equal')
    if not args.quiet and results:
        print('differences (%d):' % len(results))
        for item in results[:args.max or None]:
            print('  ' + describe(item))
        if args.max and len(results) > args.max:
            print('  ... %d more (--max 0 prints all)' % (len(results) - args.max))
    bad = any(st in ('differ', 'missing') for _, st, _, _, _, _ in results)
    print('result: %s' % ('DIFFER' if bad else ('FLOAT-NEAR' if results else 'EQUAL')))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
