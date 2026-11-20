r"""cl's TMP length must not depend on the pid or on the scratch root (tools/cltmp.py).

SimData's StdAfx.cpp compiled /Yc is TMP-length sensitive (docs/simdata.md "Tenth pass": its
adjustor-thunk order rotates with the length of cl's TMP).  It is compiled through
sh3match.compile_tu (which takes its TMP from cltmp) under different fake pids and different TMP
roots: the objects must be identical (timestamp and .debug sections ignored).  Negative control: a TMP of another
length band (52 characters instead of cltmp.TMP_LEN = 34) gives a different object, so the test
would notice a helper that stopped fixing the length.

/Yc is also history-dependent: over an existing .pch at the /Fp path cl keeps the old file's
thunk order whatever its TMP.  test_stale_pch: a stale .pch from another TMP band must not change
the object (compile_tu -> cltmp.run deletes the exact /Fp target before a /Yc compile), with the
same negative control (without the deletion the stale order wins).

Skipped when cl.exe or the SimData sources are missing.  Takes ~1 min (six /Yc compiles).

Run: python -m pytest re/tests/test_cl_tmp_determinism.py
Writes: work files under cltmp.ROOT (SH3_CLTMP_ROOT, else <SH3_ROOT>\build\tmp) and the
alternative TMP root ALT_ROOT (E:\SH3\build\ct, removed again when empty).
"""
import functools
import json
import os
import shutil
import sys
import tempfile
import unittest

TOOLS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools')
sys.path.insert(0, TOOLS)
import cltmp  # noqa: E402
from coff import CoffObject  # noqa: E402
import sh3match  # noqa: E402

PROJ = os.path.join(sh3match.SRC_ROOT, r'silenthunter_root\silenthunter3\src\SimData')
ALT_ROOT = r'E:\SH3\build\ct'
HAVE = (os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe'))
        and os.path.exists(os.path.join(PROJ, 'StdAfx.cpp')))


def _normalized(path):
    """The object without what differs between any two compiles: the COFF timestamp and the
    .debug sections (/Yc records the .pch signature and path in .debug$T).  Section order,
    contents, relocations and the symbol table (incl. adjustor-thunk order) are compared."""
    o = CoffObject.load(path)
    secs = [(s.name, s.chars, bytes(s.data), [(r.offset, r.symidx, r.type) for r in s.relocs])
            if not s.name.startswith('.debug') else (s.name,) for s in o.sections]
    syms = [(y.name, y.value, y.secnum, y.type, y.sclass) for y in o.symbols]
    return secs, syms


@unittest.skipUnless(HAVE, 'needs cl 13.10 and the SimData sources')
class ClTmpDeterminism(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        os.makedirs(cltmp.ROOT, exist_ok=True)
        cls.work = tempfile.mkdtemp(prefix='t_cltmp.', dir=cltmp.ROOT)        # outputs (/Fo, /Fp)
        # another, shorter TMP root (the filler makes up the length); shared, removed only if empty
        cls.alt_root = ALT_ROOT
        os.makedirs(ALT_ROOT, exist_ok=True)
        cls.seen = []

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)
        try:
            os.rmdir(ALT_ROOT)
        except OSError:
            pass

    def compile(self, **make_kw):
        """StdAfx.obj (/Yc) bytes, with cl's TMP made by cltmp.make(**make_kw).  The .pch stays
        at the /Fp path afterwards: removing a stale one before /Yc is compile_tu's job
        (cltmp.run -> cltmp.drop_stale_pch), which test_stale_pch checks."""
        orig = cltmp.make
        seen = self.seen

        def make(tag='cl', **kw):
            p = orig(tag, **dict(kw, **make_kw))
            seen.append(p)
            return p
        with open(os.path.join(PROJ, 'build.json')) as f:
            cfg = dict(json.load(f))
        cfg['flags'] += ' /YcStdAfx.h /Fp' + self.pch
        out = os.path.join(self.work, 'StdAfx.obj')
        cltmp.make = make
        try:
            sh3match.compile_tu(os.path.join(PROJ, 'StdAfx.cpp'), PROJ, cfg, out)
        finally:
            cltmp.make = orig
        data = _normalized(out)
        os.remove(out)
        return data

    @property
    def pch(self):
        return os.path.join(self.work, 'SimData.pch')

    def reference(self):
        """The object at cltmp.TMP_LEN from a fresh /Fp (computed once per class)."""
        cls = type(self)
        if getattr(cls, '_ref', None) is None:
            if os.path.exists(self.pch):
                os.remove(self.pch)
            cls._ref = self.compile(pid=7)
        return cls._ref

    def test_stale_pch(self):
        """/Yc into a directory that holds a .pch made under another TMP band: cl reuses the old
        file (its size stays 6,619,136 instead of 6,553,600) and keeps its thunk order whatever the
        TMP now is, so compile_tu must delete the /Fp target first and give the reference object."""
        ref = self.reference()
        bad = self.compile(pid=7, length=52)                     # leaves a stale band-49..60 .pch
        self.assertNotEqual(bad, ref)
        self.assertTrue(os.path.exists(self.pch))
        # negative control: without the deletion the stale .pch wins over a good TMP
        orig = cltmp.drop_stale_pch
        cltmp.drop_stale_pch = lambda args, cwd=None: None
        try:
            kept = self.compile(pid=7)
        finally:
            cltmp.drop_stale_pch = orig
        self.assertEqual(kept, bad, 'a stale .pch no longer matters: the test has lost its probe')
        self.assertTrue(os.path.exists(self.pch))
        self.assertEqual(self.compile(pid=7), ref, 'a stale .pch at the /Fp path changed the /Yc object')

    def test_drop_stale_pch_exact_target(self):
        """Only the exact /Fp file of a /Yc command line is removed (relative to cwd); /Yu, a
        missing /Fp or a directory /Fp remove nothing."""
        d = tempfile.mkdtemp(prefix='t_droppch.', dir=cltmp.ROOT)
        try:
            a, b = os.path.join(d, 'a.pch'), os.path.join(d, 'b.pch')
            for p in (a, b):
                open(p, 'wb').close()
            cltmp.drop_stale_pch(['cl', '/YuStdAfx.h', '/Fp' + a, 'x.cpp'])
            cltmp.drop_stale_pch(['cl', '/YcStdAfx.h', 'x.cpp'])
            cltmp.drop_stale_pch(['cl', '/YcStdAfx.h', '/Fp' + d + os.sep, 'x.cpp'])
            self.assertTrue(os.path.exists(a) and os.path.exists(b))
            cltmp.drop_stale_pch(['cl', '/YcStdAfx.h', '/Fpa.pch', 'x.cpp'], cwd=d)
            self.assertEqual((os.path.exists(a), os.path.exists(b)), (False, True))
        finally:
            for p in (os.path.join(d, 'a.pch'), os.path.join(d, 'b.pch')):
                if os.path.exists(p):
                    os.remove(p)
            os.rmdir(d)

    def test_fixed_length_any_pid_and_root(self):
        a = self.reference()                                     # 1-digit pid, default root
        b = self.compile(pid=123456, root=self.alt_root)         # 6-digit pid, shorter root
        self.assertEqual([len(p) for p in self.seen[-2:]], [cltmp.TMP_LEN] * 2)
        self.assertEqual(a, b, 'StdAfx.obj depends on the pid / TMP root although the length is fixed')
        for p in self.seen:
            self.assertFalse(os.path.exists(p), 'cl TMP directory not removed: ' + p)
        # negative control: another TMP length band changes the object
        c = self.compile(pid=7, length=52)
        self.assertEqual(len(self.seen[-1]), 52)
        self.assertNotEqual(a, c, 'TMP length no longer matters: the test has lost its probe')


class ClTmpNames(unittest.TestCase):

    def test_length_and_unique(self):
        # cltmp.make: every pid/root gives a distinct directory of exactly TMP_LEN characters,
        # and cltmp.env points TMP and TEMP at it while keeping the caller's INCLUDE/PATH
        ps = []
        try:
            for pid, root in ((1, None), (428, ALT_ROOT), (12345, None), (1234567, ALT_ROOT), (1234567, ALT_ROOT)):
                ps.append(cltmp.make(pid=pid, root=root))
            self.assertEqual({len(p) for p in ps}, {cltmp.TMP_LEN})
            self.assertEqual(len(set(ps)), len(ps))
            e = cltmp.env(ps[0], {'INCLUDE': 'x', 'PATH': 'y'})
            self.assertEqual((e['INCLUDE'], e['PATH'], e['TMP'], e['TEMP']), ('x', 'y', ps[0], ps[0]))
        finally:
            for p in ps:
                os.rmdir(p)
            try:
                os.rmdir(ALT_ROOT)
            except OSError:
                pass

if __name__ == '__main__':
    unittest.main()
