"""The generic functional from-source DLL build (re/tools/build_dll.py, dll_recipes.py, build_all_dlls.py) and
check_dll.py's generic rules (docs/dll-rebuild/DLL_OVERVIEW.md "Build tooling"):

  * every recipe's TUs exist, every .cpp of its project is in the recipe (or listed as left out on purpose
    below), the dependency order has no cycle, and every `dll:` library names a recipe;
  * build_dll.py drawlib into a private scratch directory (Kernel.dll is built first as its dependency,
    OUT\\deps\\kernel): exit 0, 0 unresolved, check_dll PASS;
  * negative check on a modified copy of OUR DrawLib.dll: a swapped vftable slot fails;
  * build_dll.py sound exits 3 and prints the recipe's missing list and the trial link's undefined names
    (no blob is linked; no image is left behind).

Run: python -m pytest re/tests/test_build_dll.py
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, relinktmp.py); SH3_TOOLS etc. via toolpaths.py.
"""
import json
import os
import shutil
import struct
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
sys.path.insert(0, HERE)
import relinktmp  # noqa: E402
import toolpaths  # noqa: E402
import dll_recipes  # noqa: E402

TOOL = os.path.join(RE, 'tools', 'build_dll.py')
LINK = os.path.join(toolpaths.VC71, 'bin', 'link.exe')

# .cpp files of a recipe's project that the functional build does not link, on purpose
LEFT_OUT = {
    'kernel': set(),
    'sh3sim': {'SimRefs.cpp'},          # FITTED caller stand-in of the byte-level tools
}


class Recipes(unittest.TestCase):
    def test_tus_exist_and_cover_the_project(self):
        for k, r in dll_recipes.RECIPES.items():
            listed = set()
            for e, gl in dll_recipes.tu_entries(r):
                p = os.path.join(r['project'], e['cpp'])
                self.assertTrue(os.path.exists(p), '%s: %s missing' % (k, p))
                listed.add(os.path.normcase(os.path.normpath(p)))
            if not os.path.isdir(r['project']):
                continue
            for root, dirs, files in os.walk(r['project']):
                if os.path.normcase(root) != os.path.normcase(r['project']) and k not in ('kernel', 'multiplayer'):
                    break       # only the project's own directory (Kernel: cServer; Multiplayer: GameService)
                for f in files:
                    if not f.lower().endswith('.cpp') or f in LEFT_OUT.get(k, ()):
                        continue
                    p = os.path.normcase(os.path.normpath(os.path.join(root, f)))
                    if k == 'multiplayer' and 'gameservicesdk' in p:
                        continue    # the SDK's own two TUs: part of the missing SDK (recipe `missing`)
                    self.assertIn(p, listed, '%s: %s is not in the recipe' % (k, p))

    def test_dependency_order(self):
        order = dll_recipes.build_order()
        self.assertEqual(sorted(order), sorted(dll_recipes.RECIPES))
        for i, k in enumerate(order):
            for d in dll_recipes.dependencies(dll_recipes.RECIPES[k]):
                self.assertLess(order.index(d), i, '%s before its dependency %s' % (k, d))

    def test_reference_data_committed(self):
        # check_dll.py names the original from re/tools/data/dll_check/<image>.json (a clone has no
        # re/progress): every buildable image needs one
        import check_dll
        for k, r in dll_recipes.RECIPES.items():
            if not r.get('missing'):
                self.assertIsNotNone(check_dll.reference_data(r['image']), '%s: no data/dll_check file' % k)

    def test_not_buildable_have_reasons(self):
        for k in ('sound', 'multiplayer', 'intro'):
            self.assertTrue(dll_recipes.RECIPES[k].get('missing'), k)


@unittest.skipUnless(os.path.exists(LINK) and os.path.exists(dll_recipes.RECIPES['drawlib']['original']),
                     'toolchain or original missing')
class BuildDrawLib(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out = relinktmp.mkdtemp('build_dll_')
        env = dict(os.environ, SH3MATCH_TMP=os.path.join(cls.out, 'tmp'))
        cls.proc = subprocess.run([sys.executable, TOOL, 'drawlib', os.path.join(cls.out, 'drawlib'), '--jobs', '2'],
                                  capture_output=True, text=True, env=env)
        cls.dll = os.path.join(cls.out, 'drawlib', 'DrawLib.dll')
        cls.sound = subprocess.run([sys.executable, TOOL, 'sound', os.path.join(cls.out, 'sound'), '--jobs', '2',
                                    '--implib-dir', os.path.join(cls.out, 'drawlib', 'deps')],
                                   capture_output=True, text=True, env=env)

    def test_build_and_check(self):
        out = self.proc.stdout + self.proc.stderr
        self.assertEqual(self.proc.returncode, 0, out[-4000:])
        self.assertIn('link rc 0, 0 unresolved', out)
        res = json.load(open(os.path.join(self.out, 'drawlib', 'check.json')))
        self.assertEqual(res['failures'], [])
        self.assertEqual(res['counts']['exports'], [81, 81])
        self.assertTrue(os.path.exists(os.path.join(self.out, 'drawlib', 'deps', 'kernel', 'Kernel.lib')))

    def test_check_without_reports(self):
        # a clone: no re/progress.  The committed reference data alone must give the same result; with
        # neither, a clear error
        import check_dll
        import progress
        self.assertTrue(os.path.exists(self.dll), 'build failed')
        empty = os.path.join(self.out, 'no_reports')
        os.makedirs(empty, exist_ok=True)
        saved, saved_ref = progress.PROGRESS, check_dll.REF_DATA
        try:
            progress.PROGRESS = empty
            res = check_dll.check(dll_recipes.RECIPES['drawlib']['original'], self.dll, image='drawlib')
            self.assertEqual(res['failures'], [])
            self.assertEqual(res['counts']['original_names_from'], 'data/dll_check/drawlib.json')
            check_dll.REF_DATA = empty
            with self.assertRaises(SystemExit) as cm:
                check_dll.check(dll_recipes.RECIPES['drawlib']['original'], self.dll, image='drawlib')
            self.assertIn('no reference names', str(cm.exception))
        finally:
            progress.PROGRESS, check_dll.REF_DATA = saved, saved_ref

    def test_swapped_vftable_slot_fails(self):
        import check_dll
        self.assertTrue(os.path.exists(self.dll), 'build failed')
        bad = os.path.join(self.out, 'bad_vft.dll')
        shutil.copyfile(self.dll, bad)
        shutil.copyfile(os.path.splitext(self.dll)[0] + '.map', os.path.splitext(bad)[0] + '.map')
        img = check_dll.PE(self.dll)
        data = bytearray(open(bad, 'rb').read())
        for name in sorted(img.exports):
            if name.startswith('??_7'):
                va = img.exports[name][1]
                slots = check_dll.vft_slots(img, va)
                if len(slots) >= 2 and slots[0] != slots[1]:
                    s = img.section_of(va)
                    struct.pack_into('<II', data, s[4] + va - s[1], slots[1], slots[0])
                    break
        else:
            self.fail('no vftable with two distinct slots')
        with open(bad, 'wb') as f:
            f.write(data)
        res = check_dll.check(dll_recipes.RECIPES['drawlib']['original'], bad, image='drawlib')
        self.assertTrue(any(f.startswith('vftable ') for f in res['failures']), res['failures'])

    def test_not_buildable_lists_what_is_missing(self):
        out = self.sound.stdout + self.sound.stderr
        self.assertEqual(self.sound.returncode, 3, out[-3000:])
        self.assertIn('NOT BUILDABLE FROM SOURCE YET', out)
        self.assertIn('ov_open_callbacks', out)       # a vorbisfile entry point SoundFile.cpp calls
        self.assertFalse(os.path.exists(os.path.join(self.out, 'sound', 'Sound.act')))
        self.assertFalse(os.path.exists(os.path.join(self.out, 'sound', 'trial', 'Sound.act')))


if __name__ == '__main__':
    unittest.main()
