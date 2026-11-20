"""Replay random translation units through cl 13.10 and check tools/clorder.py.

Run: python -m unittest E:/SH3/re/tests/test_clorder.py -v
Each case generates a TU mixing uninitialised globals/file statics, explicit
zero initialisers, .data initialisers, dynamically initialised objects (with
and without destructors, int = f(), arrays), class static members, named
namespaces and extern pre-declarations, compiles it with /O2 and compares the
real .bss/.data symbol order with clorder.predict.  A solver round-trip test
renames random names into a requested order and checks it with the compiler.
Skipped when cl.exe is missing.
"""
import os
import random
import string
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import clorder  # noqa: E402
from coff import CoffObject  # noqa: E402
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402

CL = os.path.join(VC, 'bin', 'cl.exe')
HAVE_CL = os.path.exists(CL)
KW = set('do if for int while char new delete try case else enum goto long void auto bool '
         'break catch class const float short union using friend inline public return signed '
         'sizeof static struct switch this throw true false typedef typeid virtual default '
         'double extern mutable private register template typename unsigned volatile continue '
         'operator protected namespace asm and or not xor'.split())

PRE = ('int ff();\n'
       'struct T { T(); char c[8]; };\n'
       'struct D { D(); ~D(); int c; };\n')


def compile_layout(src):
    """Compile src with /O2 /MD in a temporary directory; {'.bss'|'.data': symbol names in offset order}."""
    d = tempfile.mkdtemp(prefix='clorder')
    cpp, obj = os.path.join(d, 't.cpp'), os.path.join(d, 't.obj')
    with open(cpp, 'w') as f:
        f.write(src)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = cltmp.run([CL, '/nologo', '/c', '/O2', '/MD', '/Fo' + obj, cpp],
                  env=env, capture_output=True, text=True, cwd=d)
    if r.returncode:
        raise AssertionError(r.stdout + r.stderr + src)
    o = CoffObject.load(obj)
    out = {}
    for sec in o.sections:
        if sec.name in ('.bss', '.data') and not sec.is_comdat:
            out[sec.name] = [n for _, n in sorted((s.value, s.name) for s in o.symbols
                                                   if s.secnum == sec.index and s.name != sec.name)]
    for f in (cpp, obj):
        os.remove(f)
    os.rmdir(d)
    return out


def rname(rng, used):
    while True:
        n = rng.choice(string.ascii_lowercase) + ''.join(
            rng.choice(string.ascii_lowercase + string.digits + '_') for _ in range(rng.randint(0, 7)))
        if n not in KW and n not in used and not n.startswith('_'):
            used.add(n)
            return n


def gen_tu(seed, n=None):
    """Return (source, syms, symbol-name map) for one random TU."""
    rng = random.Random(seed)
    used = {'ff', 'T', 'D', 'CC', 'N1', 'N2'}
    n = n or rng.randint(20, 160)
    lines = [PRE]
    syms = []
    cls_members = []
    externs = []
    in_ns = None
    for i in range(n):
        # occasionally open/close a namespace block (members of N1/N2 may be split)
        if rng.random() < 0.06:
            if in_ns:
                lines.append('}\n')
                in_ns = None
            else:
                in_ns = rng.choice(['N1', 'N2'])
                lines.append('namespace %s {\n' % in_ns)
        nm = rname(rng, used)
        kind = rng.choice(['bss', 'bss', 'sbss', 'zero', 'data', 'dyn', 'sdyn', 'dynd', 'dyni',
                           'arr', 'cls', 'clsdyn', 'ext'])
        if in_ns and kind in ('cls', 'clsdyn', 'sbss', 'sdyn'):
            kind = 'bss'
        ns = (in_ns,) if in_ns else ()
        if kind in ('bss', 'ext'):
            if kind == 'ext' and not in_ns:
                # extern declaration now, definition later (insertion at the extern)
                lines.append('extern int %s;\n' % nm)
                externs.append((nm, len(syms)))
                continue
            lines.append('int %s;\n' % nm)
            syms.append(dict(name=nm, kind='bss', ns=ns))
        elif kind == 'sbss':
            lines.append('static int %s; int* p_%s() { return &%s; }\n' % (nm, nm, nm))
            used.add('p_' + nm)
            syms.append(dict(name=nm, kind='bss'))
        elif kind == 'zero':
            lines.append('int %s = 0;\n' % nm)
            syms.append(dict(name=nm, kind='zero', ns=ns))
        elif kind == 'data':
            lines.append('int %s = %d;\n' % (nm, i + 1))
            syms.append(dict(name=nm, kind='data', ns=ns))
        elif kind == 'dyn':
            lines.append('T %s;\n' % nm)
            syms.append(dict(name=nm, kind='dyn', ns=ns))
        elif kind == 'sdyn':
            lines.append('static T %s; T* q_%s() { return &%s; }\n' % (nm, nm, nm))
            used.add('q_' + nm)
            syms.append(dict(name=nm, kind='dyn'))
        elif kind == 'dynd':
            lines.append('D %s;\n' % nm)
            syms.append(dict(name=nm, kind='dyn', ns=ns, dtor=True))
        elif kind == 'dyni':
            lines.append('int %s = ff();\n' % nm)
            syms.append(dict(name=nm, kind='dyn', ns=ns))
        elif kind == 'arr':
            lines.append('T %s[3];\n' % nm)
            syms.append(dict(name=nm, kind='dyn', ns=ns))
        elif kind in ('cls', 'clsdyn'):
            cls_members.append((nm, kind))
            # the global-table entry is made at the in-class declaration (top of TU)
            syms.append(dict(name=nm, kind='bss' if kind == 'cls' else 'dyn',
                             decl=-1 + len(cls_members) * 1e-4,
                             class_static=True,
                             hashname='?%s@CC@@2%s' % (nm, 'HA' if kind == 'cls' else 'UT@@A'),
                             _cls=kind))
            lines.append('@@CLS%s@@' % nm)
    if in_ns:
        lines.append('}\n')
    # definitions of externs at the end
    for nm, pos in externs:
        lines.append('int %s;\n' % nm)
        syms.append(dict(name=nm, kind='bss', decl=pos - 0.5))
    decl = 'struct CC {%s};\n' % ''.join('static %s %s;' % ('int' if k == 'cls' else 'T', nm)
                                           for nm, k in cls_members)
    src = ''.join(lines)
    for nm, k in cls_members:
        src = src.replace('@@CLS%s@@' % nm, '%s CC::%s;\n' % ('int' if k == 'cls' else 'T', nm))
    src = src.replace(PRE, PRE + decl, 1)
    for s in syms:
        s.pop('_cls', None)
    return src, syms


def objname_to_plain(n):
    if n.startswith('?'):
        if '@CC@@2' in n:
            return n
        return n[1:].split('@')[0]
    return n[1:]


def plain_order(lst):
    return [objname_to_plain(n) for n in lst]


@unittest.skipUnless(HAVE_CL, 'cl.exe not available')
class TestPredict(unittest.TestCase):
    N_CASES = 24

    def test_random_tus(self):
        for seed in range(self.N_CASES):
            with self.subTest(seed=seed):
                src, syms = gen_tu(1000 + seed)
                real = compile_layout(src)
                for s in syms:
                    if s.get('class_static'):
                        s['name'] = s['hashname']
                pred = clorder.predict(syms)
                for sec in ('.bss', '.data'):
                    self.assertEqual(plain_order(real.get(sec, [])), pred[sec],
                                     '%s differs for seed %d' % (sec, seed))

    def test_large_tu(self):
        src, syms = gen_tu(77, n=900)
        real = compile_layout(src)
        for s in syms:
            if s.get('class_static'):
                s['name'] = s['hashname']
        pred = clorder.predict(syms)
        self.assertEqual(plain_order(real.get('.bss', [])), pred['.bss'])


@unittest.skipUnless(HAVE_CL, 'cl.exe not available')
class TestSolve(unittest.TestCase):
    def roundtrip(self, kind, seed, n):
        # solver round trip: a reachable target order (made by hidden names), clorder's solved
        # names for it, then the real compiler must give that order
        rng = random.Random(seed)
        used = set()
        bases = {}
        for i in range(n):
            bases['v%d' % i] = 'g_' + rname(rng, used)
        # target: the order some other (hidden) set of names produces, so it is
        # reachable (for dyn objects the $S buckets cap what is possible)
        hidden = {i: rname(rng, used) for i in bases}
        syms = [dict(name=i, hashname=hidden[i], kind=kind) for i in bases]
        target = clorder.predict(syms)['.bss']
        if kind == 'dyn':
            # definition order = id order; $S numbers 2,4,6,... (T has no dtor)
            snum = {'v%d' % i: 2 * i + 2 for i in range(n)}
            res = clorder.solve(target, bases, 'dyn', snum)
            src = 'struct T { T(); char c[8]; };\n' + ''.join(
                'T %s;\n' % res['v%d' % i] for i in range(n))
        else:
            res = clorder.solve(target, bases, 'bss')
            src = ''.join('int %s;\n' % res[i] for i in bases)
        real = plain_order(compile_layout(src)['.bss'])
        inv = {v: k for k, v in res.items()}
        self.assertEqual([inv[x] for x in real], target)
        return sum(res[i] != bases[i] for i in bases)

    def test_solve_dyn(self):
        for seed in range(3):
            self.roundtrip('dyn', seed, 60)

    def test_solve_bss(self):
        for seed in range(3):
            self.roundtrip('bss', seed, 60)


if __name__ == '__main__':
    unittest.main()
