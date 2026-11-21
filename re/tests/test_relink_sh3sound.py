"""Whole-file rebuild of SH3Sound.act from source: compile the thirteen TUs and StdAfx.cpp (the
fitted precompiled header, used by SdAmbient, SdProxyStop and SdSubCtl) of silenthunter3/src/SH3Sound, link them with Kernel.lib, generated property.lib/FileManager.lib/
Utils.lib and the VC7.1 CRT (re/layouts/sh3sound.py), and compare with the Steam SH3Sound.act
(docs/sh3sound.md).

State (2026-10-28, second pass): MATCH_MIN of the annotated functions match (sh3match).  The
relinked file has the original size, Rich header, section table (names, RVAs, raw sizes), import
directory (DLL order, every imported name with its hint) and export names.  The residue
(RESIDUE_MAX bytes) comes from the emission order inside the objects (the original emits the
TRuntime template members early, docs/sh3sound.md), the ICF survivors (FindSoundSource,
??_GRuntimeClass), the few functions that still differ in size, and the IAT order within
Kernel/property/MSVCR71.  test_byte_identical is an expected failure.

Run: python -m pytest re/tests/test_relink_sh3sound.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'sh3sound.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sound.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Sound'
TUS = [os.path.join(PROJECT, t + '.cpp') for t in (
    'SdAirplane', 'SdAlgo', 'SdAmbient', 'SdDetect', 'SdMenu', 'SdMusic', 'SdProxyStop', 'SdShipCtl',
    'SdSpeechCtl', 'SdSplashWave', 'SdSubCtl', 'SHSound', 'SonarCtl')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 182                         # (2026-11-10 ss5 pass: SdShipCtl Init/ctors, SdAmbientVol copy ctor/Action, SdMusic::Action, SdAirplane/SdSubCtl ctors); 172 (2026-11-10 ss4 pass: SdDetect::Action, SHSound::Message); 170 (2026-11-09 sss pass: Speak, SonarCtl::BeforeRender, SetWorld, RenderStats); 166 (2026-11-04, gap2 annotations: TRuntime members, ??_G, $E); 141 of 167 (2026-10-28, SdDetect::BeforeRender fixed)
RESIDUE_MAX = 45882                     # differing bytes (2026-11-21 P2: +9, two behaviour fixes: IsSubmerged reads the geometry only once visible, SHSound::Action's music switch is off without an ini file; 2026-11-10 ss5 pass: +7 re-bound for correct fixes: the Trace fallback
                                        # literal "-" of SdShipCtl::Init (+5, its .rdata block now has the original's layout but
                                        # sits 0x84 early) and the store-order / NaN-compare fixes of SdShipCtl/SdAirplane (+4),
                                        # SdSubCtl -2; every changed function MATCHes; 45866 before) (2026-11-10 ss4 pass: FindSoundSource defined after its users, the FITTED ICF nodes moved to SdAirplane/SdProxyStop (1 wrong ICF group, was 3), SdDetect::Action and SHSound::Message MATCH; 47253 before) (2026-11-09 sss pass: Speak/BeforeRender MATCH, SdSubCtl Init/Action, SdMusic/SdAmbient Action at the original sizes, SonarCtl .bss; 49418 before) (2026-11-04: literal_scan pass, SonarCtl/SdSubCtl/SdAirplane constants; 49729 before) (2026-11-03: +18 with the FITTED ICF node of SHSound.cpp,
                                        # which gives 3 more original survivors; 49711 before) (2026-10-29: the fitted StdAfx.h
                                        # (47253) was reverted, its gain was not the original's structure;
                                        #48717 before BeforeRender went 5 -> 15 bytes: its new
                                        # ICF key flips the survivor of the two SdAirplane GetClassID
                                        # copies to .text+0)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Sound.act missing')
class TestSH3SoundRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3sound_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Sound.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(open(ORIGINAL, 'rb').read(), open(self.rebuilt, 'rb').read())

    def test_residue_bounded(self):
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), RESIDUE_MAX, self.log)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)

    def test_headers_imports_exports(self):
        """Rich header, PE header offset, section table (names, RVAs, raw sizes), import directory
        (DLL order, imported names with hints), export names."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        self.assertEqual(a.parse_rich_header()['values'], b.parse_rich_header()['values'])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)
        exp = lambda pe: sorted(s.name for s in pe.DIRECTORY_ENTRY_EXPORT.symbols)
        self.assertEqual(exp(a), exp(b))


if __name__ == '__main__':
    unittest.main()
