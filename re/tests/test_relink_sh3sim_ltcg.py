"""SH3Sim.act, LTCG reconstruction (docs/sh3sim.md "Reconstruction" and "Relink").

* ltcgmatch.py on the reconstructed /GL TUs (SimMessages.cpp): the MATCH count must not drop.
* The hybrid relink (layouts/sh3sim.py) with the LTCG splice (tools/sim2_splice.py): the MATCH
  functions' generated code replaces the blob bytes at the original addresses.  The splice count
  must not drop, every spliced function must come out byte-identical, and the residue stays
  bounded.  test_byte_identical is an expected failure (IAT order, docs/sh3sim.md).

Run: python -m pytest re/tests/test_relink_sh3sim_ltcg.py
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
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'sh3sim.py')
ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Sim'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
RESIDUE_MAX = 2500          # differing bytes (2,433 with 359 spliced functions, 2026-11-03, eighth pass)
# ltcgmatch runs all LTCG TUs in link order (layouts/sh3sim.py LTCG_TUS); SimRefs.cpp is a FITTED
# placeholder without annotations.
TUS = ['Sim.cpp', 'Airplane.cpp', 'CostalDefense.cpp', 'Hydro.cpp', 'Ship.cpp', 'Submarine.cpp', 'BoldsLauncher.cpp', 'Cannon.cpp', 'DCRack.cpp', 'Hedgehog.cpp', 'KGun.cpp', 'Searchlight.cpp', 'SubTorpedoSys.cpp', 'Turret.cpp', 'AIAirplane.cpp', 'AICostalDefense.cpp', 'AIFight.cpp', 'AIHumanSub.cpp', 'AIShip.cpp', 'AIUnit.cpp', 'Bold.cpp', 'Bomb.cpp', 'DepthCharge.cpp', 'Shell.cpp', 'Torpedo.cpp', 'LuTorpedo.cpp', 'FaTorpedo.cpp', 'AcousticTorpedo.cpp', 'SimNetEx.cpp', 'SimMessages.cpp', 'SimNet.cpp', 'SimLabel.cpp', 'Extensible.cpp', 'Funnel.cpp', 'Sensor.cpp', 'SimUnit.cpp', 'SimRefs.cpp']
MIN_MATCH = {'Sim.cpp': 61, 'Airplane.cpp': 42, 'CostalDefense.cpp': 11, 'Hydro.cpp': 10, 'Ship.cpp': 23, 'Submarine.cpp': 22, 'BoldsLauncher.cpp': 12, 'Cannon.cpp': 34, 'DCRack.cpp': 15, 'Hedgehog.cpp': 16, 'KGun.cpp': 14, 'Searchlight.cpp': 16, 'SubTorpedoSys.cpp': 23, 'Turret.cpp': 8, 'AIAirplane.cpp': 12, 'AICostalDefense.cpp': 10, 'AIFight.cpp': 26, 'AIHumanSub.cpp': 7, 'AIShip.cpp': 26, 'AIUnit.cpp': 10, 'Bold.cpp': 15, 'Bomb.cpp': 13, 'DepthCharge.cpp': 6, 'Shell.cpp': 8, 'Torpedo.cpp': 17, 'LuTorpedo.cpp': 18, 'FaTorpedo.cpp': 10, 'AcousticTorpedo.cpp': 6, 'SimNetEx.cpp': 3, 'SimMessages.cpp': 110, 'SimNet.cpp': 23, 'SimLabel.cpp': 9, 'Extensible.cpp': 39, 'Funnel.cpp': 10, 'Sensor.cpp': 8, 'SimUnit.cpp': 21}
# Torpedo.cpp 18 -> 17 (sim19 pass): the ??_GCListProp annotation 0x10008400 moved to Ship.cpp, its first user
# now that unit_ShipClass's property list is written (structural, not a regression; Ship.cpp gains it).
MIN_SPLICED = 714           # 714 (sim24 pass: SimPosIn, SimXformPt, obj_Snorkel::Init, obj_Extensible::Update, cmdr_AIUnit::NextWaypoint); 709 (sim23 pass: Hedgehog Update, _SimMan::WaveHeight, SimRound, unit_Ship::vf41); 705 (sim22 pass: Hydro Update, Ship GetLight, Sub SetEngines/vf44/Pump/Flood/Vent/vf43, AIAirplane vf39, SimBlockBegin, the 0x1002f190 ICF group); 693 (sim21 pass: Cannon vf34, AIFight vf30/vf31/ReleaseUnits, SimLightSweep; wpn_SubTorpedoSys vf26-vf28, vf30-vf32, LoadTube; DCRack Drop; Hedgehog Init; unit_Ship vf39, CSimRotLink GetClassID/IsKindOf; SimNetMaster kept); 675 (sim20 pass: KGun Fire; wpn_SubTorpedoSys TubeFlooded, vf29, vf34, Update; CSimUnitBase::CreateNet; the Init of KGun and Searchlight, SetOn, Hedgehog Fire, BoldsLauncher Init); 663 (sim19 pass: wpn_Cannon's slots and Message, the ??_GCListProp move; 655 in the sim18 pass); 645 (sim17 pass: + SimMadV); 644 (sim17 pass: cmdr_AIShip group/order classes, Message; cmdr_AIHumanSub ??_G); 637 (+ obj_Hydro::vf40); 636 (2026-11-04, gap2 annotations via ann_ltcg_unannot.py: 21 .text$yc initializers, ??_E, IsKindOf, ...; residue 2,433); 608
IAT = (0x10033000, 0x100332a0)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Sim.act missing')
class TestSH3SimLtcgMatch(unittest.TestCase):
    def test_match_counts(self):
        # with reports missing, one ltcgmatch run binds less (prior reports): regenerate them first
        import splice_fresh
        splice_fresh.ensure_ltcg('sh3sim', [os.path.join(SRC, t) for t in TUS])
        r = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'ltcgmatch.py')] + TUS,
                           cwd=SRC, capture_output=True, text=True)
        counts, tu = {}, None
        for line in r.stdout.splitlines():
            if line.startswith('== '):
                tu = line.split('\\')[-1].strip()
            m = re.match(r'(\d+)/\d+ MATCH', line)
            if m and tu:
                counts[tu] = int(m.group(1))
        for tu, n in MIN_MATCH.items():
            self.assertIn(tu, counts, r.stdout[-2000:] + r.stderr[-2000:])
            self.assertGreaterEqual(counts[tu], n, '%s: %s' % (tu, counts[tu]))


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or SH3Sim.act missing')
class TestSH3SimLtcgRelink(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('sh3sim_ltcg_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'SH3Sim.act')

    @staticmethod
    def _read(path):
        with open(path, 'rb') as f:
            return f.read()

    def test_spliced(self):
        m = re.search(r'splice_fn: (\d+) functions spliced', self.log)
        self.assertIsNotNone(m, self.log[-3000:])
        self.assertGreaterEqual(int(m.group(1)), MIN_SPLICED, m.group(0))

    def test_spliced_functions_identical(self):
        """Every MATCH function of the reports sits byte-identical in the relinked file."""
        import json
        import sh3match
        from image import Image
        a, b = Image(ORIGINAL), Image(self.rebuilt)
        n = 0
        for tu in MIN_MATCH:
            rep = os.path.join(sh3match.PROGRESS, 'sh3sim', 'silenthunter3', 'src', 'SH3Sim',
                               os.path.splitext(tu)[0] + '.ltcg.json')
            for fn in json.load(open(rep))['functions']:
                if fn.get('status') != 'MATCH':
                    continue
                va, size = int(fn['address'], 16), fn['size']
                x, y = bytearray(a.read(va, size)), bytearray(b.read(va, size))
                # IAT slot operands differ by the known IAT permutation (the residue): mask them
                for k in range(size - 3):
                    u, v = (int.from_bytes(z[k:k + 4], 'little') for z in (x, y))
                    if IAT[0] <= u < IAT[1] and IAT[0] <= v < IAT[1]:
                        x[k:k + 4] = y[k:k + 4] = b'\0\0\0\0'
                self.assertEqual(x, y, '%s %#x' % (fn['symbol'], va))
                n += 1
        self.assertGreaterEqual(n, MIN_SPLICED)

    @unittest.expectedFailure   # IAT / hint-name order (docs/sh3sim.md)
    def test_byte_identical(self):
        self.assertEqual(self._read(ORIGINAL), self._read(self.rebuilt))

    def test_residue_bounded(self):
        a, b = self._read(ORIGINAL), self._read(self.rebuilt)
        self.assertEqual(len(a), len(b), self.log[-3000:])
        diffs = sum(1 for i in range(len(a)) if a[i] != b[i])
        self.assertLessEqual(diffs, RESIDUE_MAX, self.log[-3000:])


if __name__ == '__main__':
    unittest.main()
