"""fpm.py: float-difference measurement of single functions, original image against ours (emulation).

Built on re/tools/emucheck.py and the P9 harness library re/experiments/p9/h9.py (Mem objects, OUT hooks for
stubbed out-parameter callees).  The measurement of 2026-11-30 (docs/stability/FLOAT_RESTORE.md section 2a; written
in a scratch folder, kept here since the float restore of CollidePair / SweptSphere / ImpulseBetween /
ImpulseOnSurface / unit_Airplane::vf35 uses it as its proof and re/tests/test_float_restore.py runs it).
Scripts: col.py (swept, ib, ios, constrain, push), col2.py (pair, collide), air.py (vf35; --tie for the h2 == s * s
ties), torp.py (amun_Torpedo::Update).  Usage: `python col2.py pair 2500` etc. in this folder.
Environment: FPM_BUILD (a build.cmd -Out folder: dlls\\<image>\\X.act), FPM_DLLS (our other DLLs for the callee
pops; default FPM_BUILD), FPM_COL_NEW / FPM_SIM_NEW (the SH3Collisions.act / SH3Sim.act to measure, default the
ones in FPM_BUILD), H9_NEW (h9's SH3Sim.act).  Unlike emucheck's
pass/fail compare, every case is analysed: each dword written outside the stack (after translating image
addresses by name), every call's arguments, the return value; float differences are measured in float32 ulps,
absolute and relative; anything else (a dword written on one side only, a non-float value, another call
sequence, another outcome) is a STATE difference.  The control flow of each side is recorded as its sequence of
basic blocks inside the function (+ followed callees); paths are paired across cases (a well-behaved pairing is
one-to-one), so a case whose original path pairs with another new path than usual took a different branch.

Per-side state (multi-step runs): Ctx.case(..., over_o=..., over_n=...) gives each side its own overlays.
"""
import math
import os
import random
import shutil
import struct
import sys
import tempfile
from collections import Counter, defaultdict

os.environ.setdefault('EMUCHECK_STAB_OFF', '1')
os.environ.setdefault('EMUCHECK_READS', '0')
WT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
BUILD = os.environ.get('FPM_BUILD', os.path.join(WT, 'build', 'fpm'))   # a build.cmd -Out folder
DLLS = os.environ.get('FPM_DLLS', BUILD)   # emucheck --dlls: our other DLLs (DIR\X.dll or DIR\*\X.dll)
P9 = os.path.join(WT, 're', 'experiments', 'p9')
os.environ.setdefault('H9_NEW', os.path.join(BUILD, 'dlls', 'sh3sim', 'SH3Sim.act'))
sys.path.insert(0, P9)
import h9  # noqa: E402
E = h9.E
import unicorn as U  # noqa: E402

Mem, F, B = h9.Mem, h9.F, h9.B
STD = (0x037f, 0x027f, 0x007f)
PREC = {0x037f: '64', 0x027f: '53', 0x007f: '24'}

# ----------------------------------------------------------------------------- path recording
_PATH = {'ranges': [], 'path': None}
_UcCls = type(U.Uc(U.UC_ARCH_X86, U.UC_MODE_32))
_orig_start = _UcCls.emu_start


def _emu_start(self, begin, until, timeout=0, count=0):
    path = []
    _PATH['path'] = path
    for lo, hi in _PATH['ranges']:
        self.hook_add(U.UC_HOOK_BLOCK, lambda uc, a, s, d, lo=lo: path.append(a - lo), None, lo, hi - 1)
    return _orig_start(self, begin, until, timeout, count)


_UcCls.emu_start = _emu_start


# OUT-hook writes (h9.OUT: stubbed callees that fill an out-parameter) are made with uc.mem_write, which no
# write hook sees: log them and merge them into the side's writes, so they are compared and carried.
_OUTLOG = []
_orig_wr = h9._wr


def _wr(uc, a, vals):
    _orig_wr(uc, a, vals)
    data = struct.pack('<%df' % len(vals), *[h9._f32(v) for v in vals])
    _OUTLOG.append((a, data))


h9._wr = _wr


def f32(u):
    return struct.unpack('<f', struct.pack('<I', u & 0xffffffff))[0]


def u32(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def ford(u):
    """Monotonic integer order of a float32 bit pattern."""
    return (u & 0x7fffffff) if not u & 0x80000000 else -(u & 0x7fffffff)


def dulp(a, b):
    def o(x):
        u = struct.unpack('<q', struct.pack('<d', x))[0]
        return u if u >= 0 else -(u & 0x7fffffffffffffff)
    return abs(o(a) - o(b))


def isfloatish(u):
    e = (u >> 23) & 0xff
    return u in (0, 0x80000000) or 0 < e < 0xff


class Ctx:
    def __init__(self, image, new, orig, func, follow=(), sets=(), names=(), code=None, dlls=(DLLS,),
                 pops=None, max_insns=400000):
        self.image = image
        tmp = tempfile.mkdtemp(prefix='fpm_')
        copy = os.path.join(tmp, os.path.basename(orig))
        shutil.copyfile(orig, copy)
        E.DLL_DIRS[:] = list(dlls)
        o = E.Side('original', copy, image=image)
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        E.place_fixed((o, n))
        for name, ova_, nva_ in names:
            for s, va_ in ((o, ova_), (n, nva_)):
                s.pe.add_name(va_, name)
                s.by_name.setdefault(name, va_)
        self.opts = {'fill': 'mixed', 'max_insns': max_insns, 'pops': dict(pops or {}), 'fpcw': 0x037f}
        for s in (o, n):
            buf = bytearray(s.hi - s.lo)
            hdr = s.pe.raw[:E.PAGE]
            buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
            for nm, va, vsize, ch, rawp, rawn in s.pe.sections:
                data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
                buf[va - s.lo:va - s.lo + len(data)] = data
            for slot, nm in s.pe.iat.items():
                struct.pack_into('<I', buf, slot - s.lo, E.imp_target(nm))
            for nm, off, val, size in sets:
                oo = s.by_name[nm] + off - s.lo
                buf[oo:oo + size] = (val & ((1 << (8 * size)) - 1)).to_bytes(size, 'little')
            s.image_bytes = bytes(buf)
        E.NEW_ONLY_RANGES[:] = []
        if E.STAB_OFF:
            E.NEW_ONLY_RANGES[:] = E.stab_off_setup(n)
            buf = bytearray(n.image_bytes)
            for lo_, hi_ in E.NEW_ONLY_RANGES:
                if hi_ - lo_ == 4:
                    buf[lo_ - n.lo:hi_ - n.lo] = b'\0\0\0\0'
            n.image_bytes = bytes(buf)
        o.sig_names = E.signature_names(n)
        o.lib_peer = (n, n.lib_names)
        ova, nva, sym, status = E.find_function(func, o, n, image)
        assert ova and nva, func
        self.sym = sym
        self.ova, self.nva = ova, nva
        self.oend, self.nend = o.extent(ova), n.extent(nva)
        self.rkind = E.name_info(sym)[0]
        E.FOLLOW_RANGES.clear()
        self.franges = {'original': [(ova, self.oend)], 'new': [(nva, self.nend)]}
        for f in follow:
            if '=' in f:
                fo, fn = (int(x, 16) for x in f.split('='))
            else:
                fo, fn, _, _ = E.find_function(f, o, n, image)
                assert fo and fn, f
            E.FOLLOW_RANGES.setdefault('original', []).append((fo, o.extent(fo)))
            E.FOLLOW_RANGES.setdefault('new', []).append((fn, n.extent(fn)))
            self.franges['original'].append((fo, o.extent(fo)))
            self.franges['new'].append((fn, n.extent(fn)))
        self.code = dict(code or {})
        for k, h in self.code.items():
            E.INTRINSICS[k] = bytes.fromhex(h) if isinstance(h, str) else h
        self.o, self.n = o, n
        self.t = E.Translator(o, n)
        print('%s: original 0x%08x (%d bytes), new 0x%08x (%d bytes), %s' % (
            sym, ova, self.oend - ova, nva, self.nend - nva, 'stab-off' if E.STAB_OFF else 'stab ON'))

    def pair_writable_operands(self):
        """Name the unnamed writable statics the function refers to on both sides, paired by order of first
        appearance (h9.pair_all's rule; only when both sides have the same count)."""
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        out = []
        for side, va, end in ((self.o, self.ova, self.oend), (self.n, self.nva, self.nend)):
            code = side.pe.read(va, end - va) or b''
            seen = []
            for ins in md.disasm(code, va):
                for off in range(ins.size - 3):
                    a = ins.address + off
                    if a in side.pe.relocs:
                        v = struct.unpack_from('<I', code, a - va)[0]
                        if v in side.pe.iat or side.pe.is_code(v):
                            continue
                        if h9.writable(side, v) and v not in seen:
                            seen.append(v)
            out.append(seen)
        if len(out[0]) != len(out[1]):
            print('pair_writable_operands: %d vs %d, not paired' % (len(out[0]), len(out[1])))
            return 0
        n = 0
        for i, (a, b) in enumerate(zip(*out)):
            if self.o.pe.containing(a)[0] & self.n.pe.containing(b)[0] and                     self.o.pe.containing(a)[1] == self.n.pe.containing(b)[1]:
                continue
            nm = 'fpm_op_%d' % i
            self.o.pe.add_name(a, nm)
            self.o.by_name.setdefault(nm, a)
            self.n.pe.add_name(b, nm)
            self.n.by_name.setdefault(nm, b)
            n += 1
        self.t = E.Translator(self.o, self.n)
        return n

    def emulate(self, side, regs, args, over, mem, seed, case, fpcw):
        E.OVERLAYS.clear()
        E.OVERLAYS.update(over if over is not None else mem.over)
        E.EXTRA_IDENT.clear()
        E.EXTRA_IDENT.update(mem.ident)
        opts = dict(self.opts, fpcw=fpcw)
        opts['pops'] = dict(self.opts['pops'])
        opts['pops'].update(mem.pops)
        lab = side.label
        _PATH['ranges'] = self.franges[lab]
        va, end = (self.ova, self.oend) if side is self.o else (self.nva, self.nend)
        del _OUTLOG[:]
        if self.pre:
            self.pre(side)
        r = E.emulate(side, va, end, regs, args, seed, case, opts)
        for a_, data in _OUTLOG:
            if not (E.STACK_LO <= a_ < E.STACK_HI):
                for i_, x_ in enumerate(data):
                    r['writes'][a_ + i_] = x_
        r['path'] = tuple(_PATH['path'] or ())
        return r

    def case(self, mem, regs=None, args=(), seed=1, case=0, fpcw=0x037f, ret_of=None, over_o=None, over_n=None):
        rg = {r: 0 for r in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp')}
        rg.update(regs or {})
        a = list(args) + [0] * (E.NARGS - len(args))
        E.RET_OF.clear()
        E.RET_OF.update(ret_of or {})
        ra = self.emulate(self.o, rg, a, over_o, mem, seed, case, fpcw)
        rb = self.emulate(self.n, rg, a, over_n, mem, seed, case, fpcw)
        return ra, rb

    # ------------------------------------------------------------------ analysis
    def wmap(self, r, orig):
        """{our address (dword aligned): {offset: byte}} of the side's writes."""
        out = {}
        for a, v in r['writes'].items():
            k = self.t.orig_to_new(a) if orig else a
            if isinstance(k, tuple):
                k = ('o', k[1])
                out.setdefault(k, {})[0] = v
                continue
            out.setdefault(k & ~3, {})[k & 3] = v
        return out

    doubles = set()  # addresses of doubles written (compared as doubles, ulps of double)
    ret_double = False   # st0 return compared as a double (its ulps), else float32
    pre = None       # callable(side) run before each side's emulation (reset per-side stub state)
    LABELS = []      # [(base, size, name)]: dword addresses shown as name+off

    def lab(self, k):
        for b, sz, nm in self.LABELS:
            if b <= k < b + sz:
                return '%s+%x' % (nm, k - b)
        return 'mem %08x' % k

    def analyse(self, ra, rb, floats=None, ignore=()):
        """{'fd': [(where, ua, ub, ulps, abs, rel)], 'sd': [text], 'eq': bool}.  floats: optional set of
        dword addresses known to hold floats (others: heuristic); ignore: addresses not compared."""
        fd, sd = [], []
        if ra['outcome'] != rb['outcome']:
            sd.append('outcome %s / %s' % (ra['outcome'], rb['outcome']))
            return {'fd': fd, 'sd': sd}
        if ra['outcome'] != 'return':
            return {'fd': fd, 'sd': sd, 'both': ra['outcome']}
        wa, wb = self.wmap(ra, True), self.wmap(rb, False)
        for k in sorted(self.doubles):
            da = [wa.get(k, {}).get(i) for i in range(4)] + [wa.get(k + 4, {}).get(i) for i in range(4)]
            db = [wb.get(k, {}).get(i) for i in range(4)] + [wb.get(k + 4, {}).get(i) for i in range(4)]
            ignore = set(ignore) | {k, k + 4}
            if da == db:
                continue
            if None in da or None in db:
                sd.append('double written on one side: %s' % self.lab(k))
                continue
            xa = struct.unpack('<d', bytes(da))[0]
            xb = struct.unpack('<d', bytes(db))[0]
            fd.append(('dbl ' + self.lab(k), 0, 0, dulp(xa, xb), abs(xa - xb), abs(xa - xb) / max(abs(xa), abs(xb), 1e-300)))
        for k in set(wa) | set(wb):
            if k in ignore:
                continue
            da, db = wa.get(k), wb.get(k)
            if da == db:
                continue
            if da is None or db is None or set(da) != set(db):
                sd.append('written on one side: %s' % (self.lab(k) if isinstance(k, int) else k))
                continue
            if len(da) != 4:
                sd.append('partial dword %s' % hex(k))
                continue
            xa = struct.unpack('<I', bytes(da[i] for i in range(4)))[0]
            xb = struct.unpack('<I', bytes(db[i] for i in range(4)))[0]
            if self.o.in_image(xa) and self.t.orig_to_new(xa) == xb:
                continue
            self._fcmp(fd, sd, self.lab(k), xa, xb, floats is None or k in floats)
        # return value
        if self.rkind == 'float' and self.ret_double:
            a, b = ra['st0'], rb['st0']
            if not (a == b or (a != a and b != b)):
                fd.append(('ret st0 (double)', 0, 0, dulp(a, b), abs(a - b), abs(a - b) / max(abs(a), abs(b), 1e-300)))
        elif self.rkind == 'float':
            a, b = ra['st0'], rb['st0']
            if not (a == b or (a != a and b != b)):
                ua, ub = u32(a) if abs(a) < 3.4e38 else 0, u32(b) if abs(b) < 3.4e38 else 0
                fd.append(('ret st0', ua, ub, abs(ford(ua) - ford(ub)), abs(a - b),
                           abs(a - b) / max(abs(a), abs(b), 1e-30)))
        elif self.rkind in ('bool',):
            if (ra['regs']['eax'] & 0xff) != (rb['regs']['eax'] & 0xff):
                sd.append('return al %d / %d' % (ra['regs']['eax'] & 0xff, rb['regs']['eax'] & 0xff))
        elif self.rkind in ('int',):
            if ra['regs']['eax'] != rb['regs']['eax']:
                sd.append('return eax')
        # calls
        ca = [c for c in ra['calls'] if E._stab_keep(c)]
        cb = [c for c in rb['calls'] if E._stab_keep(c)]
        na = [E.norm_callee(sorted(c['callee'])[0]) for c in ca]
        nb = [E.norm_callee(sorted(c['callee'])[0]) for c in cb]
        if len(ca) != len(cb) or any(not (x['callee'] & y['callee']) for x, y in zip(ca, cb)):
            sd.append('calls %s / %s' % (','.join(n.split('@')[0] for n in na[:8]),
                                         ','.join(n.split('@')[0] for n in nb[:8])))
        else:
            for i, (x, y) in enumerate(zip(ca, cb)):
                for j in range(min(len(x['args']), len(y['args']))):
                    u, w = self.t.value(self.o, x['args'][j]), self.t.value(self.n, y['args'][j])
                    if u == w:
                        continue
                    if isinstance(u, int) and isinstance(w, int):
                        self._fcmp(fd, sd, 'call %d %s arg %d' % (i, na[i].split('@')[0], j), u, w, True)
                    else:
                        sd.append('call %d arg %d' % (i, j))
                for j in set(x.get('deref') or {}) | set(y.get('deref') or {}):
                    va_, vb_ = (x.get('deref') or {}).get(j), (y.get('deref') or {}).get(j)
                    if va_ is None or vb_ is None:
                        continue
                    va_ = struct.unpack('<%dI' % (len(va_) // 4), va_)
                    vb_ = struct.unpack('<%dI' % (len(vb_) // 4), vb_)
                    for q, (p1, p2) in enumerate(zip(va_, vb_)):
                        if p1 != p2:
                            self._fcmp(fd, sd, 'call %d %s *arg%d[%d]' % (i, na[i].split('@')[0], j, q), p1, p2, True)
        return {'fd': fd, 'sd': sd}

    @staticmethod
    def _fcmp(fd, sd, where, xa, xb, isfloat):
        if isfloat or (isfloatish(xa) and isfloatish(xb)):
            if isfloatish(xa) and isfloatish(xb):
                a, b = f32(xa), f32(xb)
                ul = abs(ford(xa) - ford(xb))
                fd.append((where, xa, xb, ul, abs(a - b), abs(a - b) / max(abs(a), abs(b), 1e-30)))
                return
        sd.append('%s: 0x%08x / 0x%08x' % (where, xa, xb))


# ----------------------------------------------------------------------------- statistics
class Stats:
    """Per precision: cases, differing cases, ulp histogram, max abs / rel, state differences, path pairing."""

    def __init__(self, final=None):
        self.final = final          # predicate(where) -> True for a final output (counted separately)
        self.d = defaultdict(lambda: {'cases': 0, 'fdiff': 0, 'sdiff': 0, 'both_fault': 0, 'maxulp': 0,
                                      'maxabs': 0.0, 'maxrel': 0.0, 'ulps': Counter(), 'where': Counter(),
                                      'sdex': [], 'pairs': Counter(), 'pathdiff_cases': [], 'fdex': [],
                                      'bigulp': 0, 'final': 0, 'finalmax': 0, 'groups': {}, 'wmax': {}})
        self.case_paths = defaultdict(list)

    def add(self, fpcw, res, ra, rb, label=''):
        s = self.d[fpcw]
        s['cases'] += 1
        if res.get('both'):
            s['both_fault'] += 1
        if res['fd']:
            s['fdiff'] += 1
            mu = max(x[3] for x in res['fd'])
            s['ulps'][min(mu, 1 << 30)] += 1
            if mu > s['maxulp']:
                s['maxulp'] = mu
                s['fdex'] = [label] + [(w, '%08x' % a, '%08x' % b, u, ab, r) for w, a, b, u, ab, r in res['fd'][:4]]
            s['maxabs'] = max(s['maxabs'], max(x[4] for x in res['fd']))
            s['maxrel'] = max(s['maxrel'], max(x[5] for x in res['fd']))
            if mu > 4:
                s['bigulp'] += 1
            if self.final:
                fx = [x for x in res['fd'] if self.final(x[0])]
                if fx:
                    s['final'] += 1
                    s['finalmax'] = max(s['finalmax'], max(x[3] for x in fx))
            for x in res['fd']:
                w0 = x[0].split(' arg')[0] if x[0].startswith('call') else x[0]
                cur = s['wmax'].get(w0, (0, 0.0, 0.0))
                s['wmax'][w0] = (max(cur[0], x[3]), max(cur[1], x[4]), max(cur[2], x[5]))
            for x in res['fd']:
                s['where'][x[0].split(' arg')[0] if x[0].startswith('call') else x[0]] += 1
        g = s['groups'].setdefault(label.split()[0] if label else '', [0, 0, 0.0, 0])
        g[0] += 1
        if res['fd']:
            g[1] += 1
            g[2] = max(g[2], max(x[5] for x in res['fd']))
            g[3] = max(g[3], max(x[3] for x in res['fd']))
        if res['sd']:
            s['sdiff'] += 1
            if len(s['sdex']) < 5:
                s['sdex'].append((label, res['sd'][:3]))
        pa, pb = hash(ra['path']), hash(rb['path'])
        s['pairs'][(pa, pb)] += 1
        self.case_paths[fpcw].append((pa, pb, bool(res['fd']), bool(res['sd']), label, [(w, '%08x' % a, '%08x' % b, u) for w, a, b, u, _, _ in res['fd']][:6], len(ra['path']), len(rb['path'])))

    def path_report(self, fpcw):
        """Cases whose (orig path, new path) pair is not the dominant partner on either side."""
        pairs = self.d[fpcw]['pairs']
        best_o, best_n = {}, {}
        for (a, b), c in pairs.items():
            if c > best_o.get(a, (None, 0))[1]:
                best_o[a] = (b, c)
            if c > best_n.get(b, (None, 0))[1]:
                best_n[b] = (a, c)
        odd = [x for x in self.case_paths[fpcw] if best_o[x[0]][0] != x[1] or best_n[x[1]][0] != x[0]]
        no, nn = len({a for a, b in pairs}), len({b for a, b in pairs})
        return {'orig_paths': no, 'new_paths': nn, 'pairs': len(pairs), 'odd_cases': len(odd),
                'odd_with_fdiff': sum(1 for x in odd if x[2]), 'odd_with_sdiff': sum(1 for x in odd if x[3]),
                'odd_examples': [x[4] for x in odd[:5]], 'odd': odd}

    def summary(self, name):
        lines = []
        for cw in STD:
            if cw not in self.d:
                continue
            s = self.d[cw]
            pr = self.path_report(cw)
            n = s['cases']
            lines.append('%s %s-bit: %d cases (%d both faulted), float-diff %d (%.2f%%), state-diff %d, '
                         'max %d ulp, max abs %.3g, max rel %.3g, >4ulp %d; ulp hist %s; paths o/n/pairs %d/%d/%d, '
                         'odd-pair cases %d (with fdiff %d, sdiff %d)' % (
                             name, PREC[cw], n, s['both_fault'], s['fdiff'], 100.0 * s['fdiff'] / max(n, 1),
                             s['sdiff'], s['maxulp'], s['maxabs'], s['maxrel'], s['bigulp'],
                             dict(sorted(s['ulps'].items())[:8]), pr['orig_paths'], pr['new_paths'], pr['pairs'],
                             pr['odd_cases'], pr['odd_with_fdiff'], pr['odd_with_sdiff']))
            if self.final:
                lines.append('    FINAL outputs differ in %d cases (%.2f%%), max %d ulp' % (
                    s['final'], 100.0 * s['final'] / max(n, 1), s['finalmax']))
            if len(s['groups']) > 1:
                lines.append('    by group: %s' % '; '.join('%s %d/%d max %d ulp rel %.2g' % (k, v[1], v[0], v[3], v[2])
                                                          for k, v in sorted(s['groups'].items())))
            if s['wmax']:
                lines.append('    per output (max ulp, max abs, max rel): %s' % '; '.join(
                    '%s %d %.3g %.3g' % (k, v[0], v[1], v[2]) for k, v in sorted(s['wmax'].items())
                    if not k.startswith('call') or 'Apply' in k or 'Message' in k or 'vf41' in k or 'ret' in k))
            if s['where']:
                lines.append('    where: %s' % dict(s['where'].most_common(25)))
            if s['fdex']:
                lines.append('    max example: %s' % (s['fdex'],))
            if s['sdex']:
                lines.append('    state examples: %s' % s['sdex'][:3])
            if pr['odd_examples']:
                lines.append('    odd-path examples: %s' % pr['odd_examples'][:3])
        return '\n'.join(lines)
