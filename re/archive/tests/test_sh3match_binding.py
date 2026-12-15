"""sh3match binding priorities (2026-10-28):

* cl's dynamic initializers / atexit thunks (`_$E<n>`) bind only exactly.  They are ~11 bytes,
  mostly relocations, so they score ~73% at almost any address and used to steal annotations of
  bigger not-yet-matching functions (28 TUs: SH3Sound, EffectManagers, Particles, Kernel, ...).
* A likely-real function defined 1-3 lines below an annotation binds there before similarity is
  compared with other candidates: similarity is positional, so one size change early in a big
  function drops it under a tiny function's prologue-plus-relocations score (SH3Sound's
  Gust::Get at 0x100020a0 lost to a TRuntime Clone at 31%).

Run: python -m unittest E:/SH3/re/tests/test_sh3match_binding.py -v
The SdAmbient run writes its report into a temporary directory under sh3match.TMP_ROOT
(SH3MATCH_TMP, default E:\\SH3\\build\\tmp), never into re/progress; SH3MATCH_REPORT_DIR, if set,
is restored as sh3match's report directory afterwards.  Other sh3match variables
(SH3MATCH_PROGRESS for the other TUs' bindings) apply as in sh3match.py.
"""
import io
import json
import os
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import sh3match  # noqa: E402

SDAMBIENT = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root', 'silenthunter3', 'src', 'SH3Sound', 'SdAmbient.cpp')
HAVE_REAL = (os.path.exists(SDAMBIENT) and os.path.exists(sh3match.IMAGES['sh3sound'])
             and os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe')))


class DynInitPattern(unittest.TestCase):
    def test_names(self):
        for n in ('_$E1', '_$E14', '_$E33'):
            self.assertTrue(sh3match.DYN_INIT.match(n), n)
        for n in ('_$E', '?_$E1@@', '_$Ex', '??_H@YGXPAXIHP6EX0@Z@Z'):
            self.assertFalse(sh3match.DYN_INIT.match(n), n)


@unittest.skipUnless(HAVE_REAL, 'toolchain, SH3Sound.act or SH3Sound source missing')
class SdAmbientBinding(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rep = tempfile.mkdtemp(prefix='sh3match_binding_', dir=sh3match.TMP_ROOT
                                   if os.path.isdir(sh3match.TMP_ROOT) else None)
        old = os.environ.get('SH3MATCH_REPORT_DIR')
        sh3match.REPORT_DIR = cls.rep
        buf = io.StringIO()
        try:
            with redirect_stdout(buf):
                try:
                    sh3match.main([SDAMBIENT])
                except SystemExit:
                    pass
        finally:
            sh3match.REPORT_DIR = old or None
        cls.out = buf.getvalue()
        cls.funcs = []
        for root, _, files in os.walk(cls.rep):
            for f in files:
                if f == 'SdAmbient.json':
                    cls.funcs = json.load(open(os.path.join(root, f)))['functions']

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.rep, ignore_errors=True)

    def test_report_written(self):
        self.assertTrue(self.funcs, self.out[-2000:])

    def test_no_inexact_dynamic_initializer(self):
        bad = [f for f in self.funcs if sh3match.DYN_INIT.match(f.get('symbol') or '')
               and f.get('status') != 'MATCH']
        self.assertEqual(bad, [])

    def test_function_below_annotation_binds_there(self):
        by_addr = {f['address']: f.get('symbol') for f in self.funcs}
        self.assertEqual(by_addr.get('100020a0'), '?Get@Gust@@QAEMXZ')
        self.assertEqual(by_addr.get('100022b0'), '?SetVolume@SdAmbient@@QAEXHM@Z')


@unittest.skipUnless(HAVE_REAL, 'toolchain, SH3Sound.act or SH3Sound source missing')
class DefinitionLines(unittest.TestCase):
    """A call `x->IsKindOf(` 3 lines below an annotation is not a definition: only `Class::member(`
    lines (or a free function's column-0 line) give the "defined below the annotation" phase."""
    def test_call_is_not_definition(self):
        cpp = os.path.join(os.path.dirname(SDAMBIENT), 'SdMusic.cpp')
        text = open(cpp, encoding='latin1').read().splitlines()
        funcs = [('?GetState@SdMusic@@QAEHXZ', None),
                 ('?IsKindOf@?$TRuntime@VSdMusic@@$0DJOBIPFN@UsRenderController@@VCRuntimeProps@@@@UAE_NI@Z', None),
                 ('?Fake@@YAXXZ', None)]
        call = next(n for n, l in enumerate(text, 1) if 'IsKindOf(' in l and l[:1].isspace())
        lines = {funcs[1][0]: call, funcs[2][0]: call}
        d = sh3match.definition_lines(cpp, funcs, lines)
        self.assertTrue(d[funcs[0][0]])
        self.assertTrue(all('SdMusic::GetState' in text[n - 1] for n in d[funcs[0][0]]))
        self.assertEqual(d[funcs[1][0]], set())
        self.assertEqual(d[funcs[2][0]], set())


if __name__ == '__main__':
    unittest.main()
