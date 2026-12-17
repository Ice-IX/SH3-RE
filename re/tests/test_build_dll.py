"""The generic functional from-source DLL build (re/tools/build_dll.py, dll_recipes.py, build_all_dlls.py) and
check_dll.py's generic rules (docs/dll-rebuild/DLL_OVERVIEW.md "Build tooling"):

  * every recipe's TUs exist, every .cpp of its project is in the recipe (or listed as left out on purpose
    below), the dependency order has no cycle, and every `dll:` library names a recipe;
  * build_dll.py drawlib into a private scratch directory (Kernel.dll is built first as its dependency,
    OUT\\deps\\kernel): exit 0, 0 unresolved, check_dll PASS;
  * negative check on a modified copy of OUR DrawLib.dll: a swapped vftable slot fails;
  * build_dll.py sound (P11) builds from the game TUs, the wave reader and the verified public libvorbis 1.3.7 /
    libogg 1.3.6 / dr_mp3 sources and passes check_dll (without the third-party sources: a clear error).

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
            for cpp in r.get('arglog_tus', ()):        # T2: compiled only into the instrumented (--arglog) build
                p = os.path.join(r['project'], cpp)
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
        # Intro.dll builds from source since P13, Multiplayer.act (graceful ubi.com stub, Q10 c) since P12,
        # Sound.act (public libvorbis / libogg sources, Q10 b) since P11: a recipe still marked `missing`
        # must say why
        for k, r in dll_recipes.RECIPES.items():
            if 'missing' in r:
                self.assertTrue(r['missing'], k)
        self.assertFalse(dll_recipes.RECIPES['sound'].get('missing'))

    def test_sound_third_party_manifest(self):
        # Sound.act's tp: libraries name packages of the manifest, and the manifest's sources exist there
        import third_party
        m = third_party.manifest()
        for tok in dll_recipes.RECIPES['sound']['libs']:
            if tok.startswith('tp:'):
                lib = m['libs'][tok[3:]]
                self.assertIn(lib['package'], m['packages'])
                for src in lib['sources']:
                    self.assertIn(src, m['packages'][lib['package']]['files'])
        # Sound's build.json includes the headers of libvorbis 1.3.7, libogg 1.3.6 and dr_mp3 from the third-party
        # root (tp:<package>/<folder>), each a manifest package; LAME (mpglib) is gone since 2026-12-17
        import buildlib
        cfg = buildlib.find_build_json(os.path.join(dll_recipes.RECIPES['sound']['project'], 'Sound.cpp'))[1]
        tps = sorted(i[3:].split('/', 1)[0] for i in cfg['includes'] if i.startswith('tp:'))
        self.assertEqual(tps, ['dr_mp3-0.7.4', 'libogg-1.3.6', 'libvorbis-1.3.7'])
        for name in tps:
            self.assertIn(name, m['packages'])
        self.assertFalse([p for p in m['packages'] if 'lame' in p.lower() or 'mpg' in p.lower()])
        self.assertFalse(any('derived' in p for p in m['packages'].values()))
        # dr_mp3 is one file pinned to a commit (no archive): its download is the file, its SHA-256 the file's
        dr = m['packages']['dr_mp3-0.7.4']
        self.assertEqual(dr['type'], 'file')
        self.assertEqual(dr['files'], {dr['file']: dr['sha256']})
        self.assertRegex(dr['url'], r'/dr_libs/[0-9a-f]{40}/dr_mp3\.h$')
        # the test-only reference libraries (libvorbis / libogg 1.0) are in no recipe
        for tok in [t for r in dll_recipes.RECIPES.values() for t in r['libs'] if t.startswith('tp:')]:
            self.assertFalse(m['libs'][tok[3:]].get('test_only'), tok)

    def test_third_party_single_file(self):
        # a package of type `file` (dr_mp3): extract copies the verified download to <root>\<package>\<dir>\<file>;
        # a download with other bytes is refused
        import third_party
        m = third_party.manifest()
        pk = m['packages']['dr_mp3-0.7.4']
        have = os.path.join(third_party.root_dir(), '_downloads', pk['archive'])
        if not os.path.isfile(have):
            self.skipTest('dr_mp3 is not in <third-party root>\\_downloads')
        tmp = relinktmp.mkdtemp('tp_file_')
        try:
            dl = os.path.join(tmp, '_downloads')
            os.makedirs(dl)
            shutil.copyfile(have, os.path.join(dl, pk['archive']))
            self.assertEqual(third_party.extract(tmp, dl, packages=['dr_mp3-0.7.4'], log=lambda s: None), [])
            self.assertTrue(os.path.isfile(os.path.join(tmp, 'dr_mp3-0.7.4', pk['dir'], pk['file'])))
            with open(os.path.join(tmp, 'dr_mp3-0.7.4', pk['dir'], pk['file']), 'ab') as f:
                f.write(b'/* changed */\n')
            self.assertTrue(third_party.verify(['dr_mp3-0.7.4'], tmp))
            shutil.rmtree(os.path.join(tmp, 'dr_mp3-0.7.4'))
            with open(os.path.join(dl, pk['archive']), 'ab') as f:
                f.write(b' ')
            with self.assertRaises(RuntimeError):
                third_party.extract(tmp, dl, packages=['dr_mp3-0.7.4'], log=lambda s: None)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_vs_third_party_download(self):
        # build_vs.ps1's step (vs\\thirdparty\\build_third_party.py --download): into an empty root, the packages
        # Sound.act needs (libogg 1.3.6, libvorbis 1.3.7, dr_mp3) are downloaded from their URLs (file:// here: no
        # network), checked and extracted; without --download it stops with the manual fallback
        import pathlib
        import third_party
        sys.path.insert(0, os.path.join(os.path.dirname(RE), 'vs', 'thirdparty'))
        import build_third_party
        have = os.path.join(third_party.root_dir(), '_downloads')
        real = third_party.manifest()
        need = build_third_party.needed_packages()
        self.assertEqual(sorted(need), ['dr_mp3-0.7.4', 'libogg-1.3.6', 'libvorbis-1.3.7'])
        if not all(os.path.isfile(os.path.join(have, real['packages'][p]['archive'])) for p in need):
            self.skipTest('the third-party archives are not in <third-party root>\\_downloads')
        tmp = relinktmp.mkdtemp('tp_vsdl_')
        saved = third_party.manifest
        try:
            m = json.loads(json.dumps(real))
            for name in need:
                m['packages'][name]['url'] = pathlib.Path(os.path.join(have, m['packages'][name]['archive'])).as_uri()
            third_party.manifest = lambda: m
            root = os.path.join(tmp, 'tp')
            self.assertEqual(build_third_party.main(['--root', root, '--verify-only']), 1)
            self.assertEqual(build_third_party.main(['--root', root, '--verify-only', '--download']), 0)
            self.assertEqual(third_party.verify(need, root), [])
            self.assertEqual(sorted(os.listdir(os.path.join(root, '_downloads'))),
                             sorted(m['packages'][p]['archive'] for p in need))
        finally:
            third_party.manifest = saved
            shutil.rmtree(tmp, ignore_errors=True)

    def test_third_party_fetch(self):
        # build.ps1's setup (third_party.py extract --search DIR --download): an archive below a search folder
        # is found by size and SHA-256 under any name, one still missing is downloaded (here from a file://
        # URL: no network) and checked; a failed download names the URL, size, SHA-256 and where to put it
        import pathlib
        import third_party
        have = os.path.join(third_party.root_dir(), '_downloads')
        real = third_party.manifest()
        if not all(os.path.isfile(os.path.join(have, p['archive'])) for p in real['packages'].values()):
            self.skipTest('the third-party archives are not in <third-party root>\\_downloads')
        tmp = relinktmp.mkdtemp('tp_fetch_')
        saved = third_party.manifest
        try:
            m = json.loads(json.dumps(real))
            search = os.path.join(tmp, 'installers', 'sub')
            os.makedirs(search)
            pk = m['packages']
            shutil.copyfile(os.path.join(have, pk['libogg-1.0']['archive']), os.path.join(search, 'renamed.tgz'))
            with open(os.path.join(search, 'decoy.tar.gz'), 'wb') as f:       # right size, wrong bytes
                f.write(b'\0' * pk['libvorbis-1.0']['size'])
            for name in [n for n in pk if n != 'libogg-1.0']:     # every other one 'downloaded' (file://)
                pk[name]['url'] = pathlib.Path(os.path.join(have, pk[name]['archive'])).as_uri()
            third_party.manifest = lambda: m
            root = os.path.join(tmp, 'tp')
            with self.assertRaises(RuntimeError) as cm:          # no download allowed: the manual fallback
                third_party.extract(root, search=[os.path.join(tmp, 'installers')], log=lambda s: None)
            msg = str(cm.exception)
            self.assertIn(pk['dr_mp3-0.7.4']['sha256'], msg)
            self.assertIn('198,998 bytes', msg)
            self.assertIn(pk['libvorbis-1.3.7']['url'], msg)
            self.assertNotIn('libogg-1.0.tar.gz (', msg)        # found below the search folder
            bad = third_party.extract(root, search=[os.path.join(tmp, 'installers')], allow_download=True,
                                      log=lambda s: None)
            self.assertEqual(bad, [])
            for p in pk.values():
                self.assertEqual(third_party.sha256(os.path.join(root, '_downloads', p['archive'])), p['sha256'])
            # a download that fails or delivers other bytes is refused, with the fallback text
            shutil.rmtree(os.path.join(root, 'libogg-1.0'))
            os.remove(os.path.join(root, '_downloads', pk['libogg-1.0']['archive']))
            pk['libogg-1.0']['url'] = pathlib.Path(os.path.join(search, 'decoy.tar.gz')).as_uri()
            with self.assertRaises(RuntimeError) as cm:
                third_party.extract(root, allow_download=True, log=lambda s: None)
            self.assertIn('not the manifest', str(cm.exception))
            self.assertIn('get libogg-1.0.tar.gz yourself', str(cm.exception))
            self.assertFalse(os.path.exists(os.path.join(root, '_downloads', pk['libogg-1.0']['archive'] + '.part')))
        finally:
            third_party.manifest = saved
            shutil.rmtree(tmp, ignore_errors=True)

    def test_pick_original(self):
        # build_all_dlls.py --original-dir: the 1.4b original of the committed check data is preferred in any
        # folder order; only a patched copy (GWX's) -> built, check skipped with the reason; none -> None
        import build_all_dlls
        r = dll_recipes.RECIPES['filemanager']
        if not os.path.isfile(r['original']):
            self.skipTest('original FileManager.dll missing')
        tmp = relinktmp.mkdtemp('pick_orig_')
        try:
            van, pat, empty = (os.path.join(tmp, d) for d in ('van', 'pat', 'empty'))
            for d in (van, pat, empty):
                os.makedirs(d)
            shutil.copyfile(r['original'], os.path.join(van, r['dll']))
            data = bytearray(open(r['original'], 'rb').read())
            data[-1] ^= 0xff
            with open(os.path.join(pat, r['dll']), 'wb') as f:
                f.write(data)
            self.assertEqual(build_all_dlls.pick_original(r, [pat, van]), (os.path.join(van, r['dll']), None))
            p, why = build_all_dlls.pick_original(r, [empty, pat])
            self.assertEqual(p, os.path.join(pat, r['dll']))
            self.assertIn('not the 1.4b original', why)
            self.assertEqual(build_all_dlls.pick_original(r, [empty]), (None, None))
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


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
        self.assertTrue(os.path.exists(self.dll), 'build failed')
        empty = os.path.join(self.out, 'no_reports')
        os.makedirs(empty, exist_ok=True)
        saved, saved_ref = check_dll.PROGRESS, check_dll.REF_DATA
        try:
            check_dll.PROGRESS = empty
            res = check_dll.check(dll_recipes.RECIPES['drawlib']['original'], self.dll, image='drawlib')
            self.assertEqual(res['failures'], [])
            self.assertEqual(res['counts']['original_names_from'], 'data/dll_check/drawlib.json')
            check_dll.REF_DATA = empty
            with self.assertRaises(SystemExit) as cm:
                check_dll.check(dll_recipes.RECIPES['drawlib']['original'], self.dll, image='drawlib')
            self.assertIn('no reference names', str(cm.exception))
        finally:
            check_dll.PROGRESS, check_dll.REF_DATA = saved, saved_ref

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

    def test_sound_builds_with_third_party(self):
        # Sound.act from source (P11): the game TUs, Wave.c and the verified public libvorbis 1.3.7 / libogg 1.3.6
        # release sources and dr_mp3 (third_party.py); without those sources the build stops with a clear error
        import third_party
        out = self.sound.stdout + self.sound.stderr
        if third_party.verify(['libogg-1.3.6', 'libvorbis-1.3.7', 'dr_mp3-0.7.4']):
            self.assertNotEqual(self.sound.returncode, 0, out[-3000:])
            self.assertIn('third_party.py extract', out)
            return
        self.assertEqual(self.sound.returncode, 0, out[-3000:])
        self.assertIn('link rc 0, 0 unresolved', out)
        res = json.load(open(os.path.join(self.out, 'sound', 'check.json')))
        self.assertEqual(res['failures'], [])


if __name__ == '__main__':
    unittest.main()
