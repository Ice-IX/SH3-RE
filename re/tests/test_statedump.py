"""communitypatches.ini [Debug] StateDump (Stability/StateDump.cpp, docs/modernization/WP8_STATEDUMP.md).

* StateDump.cpp's list of the [Stability] switches (written into statedump_ini.txt) equals the STAB_SWITCH
  declarations of the sources, names and defaults;
* the shipped ini has the two keys with their defaults, and the schema document names them;
* the hooks are where the user guide says (WinMain, DoFrame, CGameSim::Action, CPageGame::ResetAlpha);
* re/tools/statedump_compare.py and re/tools/savecmp.py on small made-up inputs.

Run: python -m pytest re/tests/test_statedump.py
"""
import configparser
import io
import os
import re
import struct
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SRC = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
INI = os.path.join(ROOT, 'dist', 'communitypatches.ini')
SCHEMA = os.path.join(ROOT, 'docs', 'community-patches', 'communitypatches.ini.md')
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 're', 'tools'))
import test_stab_switches  # noqa: E402
import statedump_compare  # noqa: E402
import savecmp  # noqa: E402


def read(*parts):
    return open(os.path.join(SRC, *parts), encoding='latin-1').read()


class TestStateDumpSources(unittest.TestCase):
    def test_switch_list_matches_code(self):
        text = read('Stability', 'StateDump.cpp')
        block = text.split('// BEGIN STAB SWITCHES', 1)[1].split('// END STAB SWITCHES', 1)[0]
        listed = {m.group(1): int(m.group(2)) for m in re.finditer(r'\{"(\w+)", ([01])\}', block)}
        code = {name: uses[0][1] for name, uses in test_stab_switches.code_switches().items()}
        self.assertEqual(sorted(set(code) - set(listed)), [], 'switches missing from StateDump.cpp kSwitches')
        self.assertEqual(sorted(set(listed) - set(code)), [], 'kSwitches names no STAB_SWITCH of the sources')
        for name, d in code.items():
            self.assertEqual(listed[name], d, '%s: default %d in the code, %d in StateDump.cpp' % (name, d, listed[name]))

    def test_hooks(self):
        main = read('SH3', 'Main.cpp')
        self.assertIn('StateDumpStartup(g_ExeDir.m_path);', main)
        self.assertIn('if (g_bRecord) dt = 0.01f; if (StateDumpFrame(&dt))', main)
        scene = read('game', 'scene.cpp')
        self.assertIn('StateDumpScene(this, done); CP_SCENE_ACTION_END(done) }', scene)
        page = read('SH3', 'Pages', 'PageGame.cpp')
        self.assertIn('StateDumpLoadBegin(GetMultiplayerMaster()->GetMode());', page)
        self.assertIn('StateDumpLoadEnd(session->GetMode());', page)
        self.assertNotIn('#include "../../Stability/StateDump.h"', page)

    def test_ini_and_schema(self):
        cp = configparser.ConfigParser(interpolation=None, strict=False)
        cp.optionxform = str
        cp.read(INI, encoding='utf-8')
        self.assertEqual(cp['Debug']['StateDump'].strip(), '0')
        self.assertEqual(cp['Debug']['StateDumpSeconds'].strip(), '60')
        self.assertEqual(cp['Debug']['StateDumpPause'].strip(), '1')
        schema = open(SCHEMA, encoding='utf-8').read()
        debug = schema.split('### [Debug]', 1)[1].split('\n## ', 1)[0]
        self.assertIn('| StateDump |', debug)
        self.assertIn('| StateDumpSeconds |', debug)
        self.assertIn('| StateDumpPause |', debug)
        code = read('Stability', 'StateDump.cpp')
        self.assertIn('"Debug", "StateDump"', code)
        self.assertIn('"Debug", "StateDumpSeconds"', code)
        self.assertIn('"Debug", "StateDumpPause"', code)
        self.assertIn(': 60;', code)        # the default


def f32(v):
    return '%.9g 0x%08x' % (v, struct.unpack('<I', struct.pack('<f', v))[0])


def f64(v):
    return '%.17g 0x%016x' % (v, struct.unpack('<Q', struct.pack('<d', v))[0])


class TestCompare(unittest.TestCase):
    def dump(self, d, lines):
        p = os.path.join(d, 'x%d.txt' % len(os.listdir(d)))
        with open(p, 'w', encoding='latin-1') as f:
            f.write('# comment\nmeta.written s "now"\n' + '\n'.join(lines) + '\nend\n')
        return p

    def run_cmp(self, a, b, *extra):
        out = io.StringIO()
        old = sys.stdout
        sys.stdout = out
        try:
            rc = statedump_compare.main([a, b] + list(extra))
        finally:
            sys.stdout = old
        return rc, out.getvalue()

    def test_equal_near_and_diff(self):
        with tempfile.TemporaryDirectory() as d:
            a = self.dump(d, ['unit.L0.name s "Ship \\"A\\"\\x41"', 'unit.L0.type i 3', 'unit.L0.pos.x f ' + f32(100.0),
                              'env.fog.distance f ' + f32(5000.0), 'unit.L0.rec.x d ' + f64(123456.0)])
            b = self.dump(d, ['unit.L0.name s "Ship \\"A\\"\\x41"', 'unit.L0.type i 3', 'unit.L0.pos.x f ' + f32(100.0005),
                              'env.fog.distance f ' + f32(5000.3), 'unit.L0.rec.x d ' + f64(123456.005)])
            rc, text = self.run_cmp(a, b)
            self.assertEqual(rc, 0, text)
            self.assertIn('3 of 3 floats within tolerance', text)
            c = self.dump(d, ['unit.L0.name s "Ship B"', 'unit.L0.type i 4', 'unit.L0.pos.x f ' + f32(100.01),
                              'env.fog.distance f ' + f32(5001.0)])
            rc, text = self.run_cmp(a, c)
            self.assertEqual(rc, 1)
            for k in ('unit.L0.name', 'unit.L0.type', 'unit.L0.pos.x', 'env.fog.distance'):
                self.assertIn('DIFF    ' + k, text)
            self.assertIn('MISSING unit.L0.rec.x: only in A', text)
            rc, text = self.run_cmp(a, c, '--tol', '*.pos.x=0,0.1', '--ignore', 'unit.L0.n*', '--ignore', 'unit.L0.t*',
                                    '--ignore', 'env.*', '--ignore', '*.rec.x', '--ignore', 'meta.*')
            self.assertEqual(rc, 0, text)

    def test_nan_and_error(self):
        nan = struct.unpack('<f', struct.pack('<I', 0x7fc00000))[0]
        with tempfile.TemporaryDirectory() as d:
            a = self.dump(d, ['x f nan 0x7fc00000', 'y u 0x0000000a'])
            b = self.dump(d, ['x f -1.#QNAN 0xffc00000', 'y u 0x0000000a', 'error exception'])
            self.assertTrue(nan != nan)
            rc, text = self.run_cmp(a, b)
            self.assertEqual(rc, 1)
            self.assertIn('ERROR', text)
            self.assertNotIn('DIFF', text)


class TestRenamedKeys(unittest.TestCase):
    """statedump_rules.RENAMES: a dump of a build before the C12 key renames compares with a newer one."""
    dump = TestCompare.dump
    run_cmp = TestCompare.run_cmp

    def test_rename_key(self):
        rk = statedump_compare.statedump_rules.rename_key
        self.assertEqual(rk('boat.sub.m480'), 'boat.sub.airPressure')
        self.assertEqual(rk('boat.sub.state394'), 'boat.sub.engineMode[1]')
        self.assertEqual(rk('unit.L3.hull.state'), 'unit.L3.hull.damageType')
        self.assertEqual(rk('unit.G2.11.hull.state'), 'unit.G2.11.hull.damageType')
        self.assertEqual(rk('env.sim.m820#1'), 'env.sim.precipitation#1')
        for k in ('boat.sub.airPressure', 'unit.L0.hull.max', 'hull.state', 'unit.X.hull.state', 'crew0.name'):
            self.assertEqual(rk(k), k)
        for old, new in statedump_compare.statedump_rules.RENAMES.items():
            self.assertNotIn(new, statedump_compare.statedump_rules.RENAMES, 'a new key that is an old one: ' + new)

    def test_old_dump_against_new(self):
        with tempfile.TemporaryDirectory() as d:
            a = self.dump(d, ['env.sim.m848 f ' + f32(1.5), 'boat.sub.state390 i 1', 'unit.L0.hull.state i 3'])
            b = self.dump(d, ['env.sim.fadeTime f ' + f32(1.5), 'boat.sub.engineMode[0] i 1',
                              'unit.L0.hull.damageType i 3'])
            rc, text = self.run_cmp(a, b, '--no-rules')
            self.assertEqual(rc, 0, text)
            self.assertIn('A: 3 key(s) of an older build renamed', text)
            c = self.dump(d, ['env.sim.fadeTime f ' + f32(1.5), 'boat.sub.engineMode[0] i 2',
                              'unit.L0.hull.damageType i 3'])
            rc, text = self.run_cmp(a, c, '--no-rules')     # teeth: a renamed key's value still compared
            self.assertEqual(rc, 1)
            self.assertIn('DIFF    boat.sub.engineMode[0]', text)
            entries, _ = statedump_compare.parse(a, rename=False)
            self.assertIn('boat.sub.state390', entries)


class TestSaveCmp(unittest.TestCase):
    def test_folders(self):
        with tempfile.TemporaryDirectory() as d:
            for side, val, txt in (('A', 1.5, 'Fuel=0.123456\nName=X\n'), ('B', 1.5000001, 'Fuel=0.123457\nName=Y\n')):
                os.makedirs(os.path.join(d, side))
                with open(os.path.join(d, side, 'save.isf'), 'wb') as f:
                    f.write(b'\x01\x02\x03\x04' + struct.pack('<f', val) + b'\x00' * 16 + bytes([7 if side == 'A' else 9]))
                with open(os.path.join(d, side, 'crew.cfg'), 'w') as f:
                    f.write(txt)
            open(os.path.join(d, 'A', 'only.txt'), 'w').close()
            out = io.StringIO()
            old = sys.stdout
            sys.stdout = out
            try:
                rc = savecmp.main([os.path.join(d, 'A'), os.path.join(d, 'B'), '--rel', '1e-5'])
            finally:
                sys.stdout = old
            text = out.getvalue()
            self.assertEqual(rc, 1)
            self.assertIn('float-near', text)
            self.assertIn('DIFF 0x00000018', text)
            self.assertIn('MISSING only.txt', text)
            self.assertIn('near line 1', text)
            self.assertIn('DIFF line 2', text)


if __name__ == '__main__':
    unittest.main()
