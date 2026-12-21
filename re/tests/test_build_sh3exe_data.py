"""The committed inputs of the public sh3.exe build (re/tools/data/sh3exe_build, docs/BUILDING.md).

Checks recipe.json against the source tree, the implib specs and tools.sha256, that no
private (C:\\Users / AppData) path is committed, toolpaths.tool_path, the regeneration of four
import libraries (implibdata.py; only where build/implib exists), msiextract's long-name parser and
ZIP self-extractor reader, and the Kernel build's DirectX SDK manifest (re/tools/data/kernel_build).
Writes only to temporary directories.

Run: python -m pytest re/tests/test_build_sh3exe_data.py
Environment: the tools/toolpaths.py variables (SH3_ROOT, SH3_TOOLS, ...) through toolpaths.
"""
import json
import os
import re
import sys
import tempfile
import unittest

RE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RE, 'tools'))
import toolpaths  # noqa: E402

DATA = os.path.join(RE, 'tools', 'data', 'sh3exe_build')


class BuildData(unittest.TestCase):
    def setUp(self):
        self.recipe = json.load(open(os.path.join(DATA, 'recipe.json')))

    def test_members_exist(self):
        root = os.path.join(toolpaths.SRC, 'silenthunter_root')
        ms = [m['member'] for m in self.recipe['members']]
        self.assertEqual(len(ms), len(set(ms)))
        for m in self.recipe['members']:
            self.assertTrue(os.path.exists(os.path.join(root, *m['cpp'].split('/'))), m['cpp'])
        in_libs = [x for lib in self.recipe['libs'] for x in lib.get('members', [])]
        self.assertEqual(sorted(in_libs + self.recipe['cmdline']), sorted(ms))

    def test_files(self):
        for lib in self.recipe['libs']:
            if 'implib' in lib:
                spec = json.load(open(os.path.join(DATA, 'implib', lib['implib'] + '.json')))
                self.assertIn(spec['kind'], ('def', 'base'))
        self.assertTrue(all(re.match(r'^[0-9a-f]{64} \*\S', x) for x in open(os.path.join(DATA, 'tools.sha256'))))

    def test_no_private_paths(self):
        for d, ds, fs in os.walk(DATA):
            for f in fs:
                text = open(os.path.join(d, f), encoding='latin1').read()
                self.assertIsNone(re.search(r'(?i)c:\\users|appdata', text), f)     # fixed-path-ok (test data)

    def test_tool_path(self):
        token = toolpaths._DEFAULT_TOOLS.replace('\\', '/') + '/vs2003/atlmfc/include'     # build.json's prefix
        if toolpaths.TOOLS.lower().rstrip('\\') == toolpaths._DEFAULT_TOOLS.lower():
            self.assertEqual(toolpaths.tool_path(token), token)
        else:
            self.assertEqual(toolpaths.tool_path(token), os.path.join(toolpaths.TOOLS, 'vs2003\\atlmfc\\include'))
        self.assertEqual(toolpaths.tool_path('../Menubase/'), '../Menubase/')

    @unittest.skipUnless(os.path.isdir(os.path.join(toolpaths.BUILD, 'implib')), 'no build/implib on this machine')
    def test_implibs_regenerate(self):
        import implibdata
        for name in ('Kernel', 'Intro', 'StateMachine', 'shell32'):
            spec = json.load(open(os.path.join(DATA, 'implib', name + '.json')))
            with tempfile.TemporaryDirectory() as tmp:
                out = implibdata.make(spec, os.path.join(tmp, name + '.lib'))
                self.assertEqual(implibdata.compare(os.path.join(toolpaths.BUILD, 'implib', name + '.lib'), out), [])


class MsiNames(unittest.TestCase):
    def test_long_names(self):
        import msiextract
        self.assertEqual(msiextract._long('.:PROGRA~1|program files'), 'program files')
        self.assertEqual(msiextract._long('.:common|.:common'), 'common')
        self.assertEqual(msiextract._long('MICROS~1|Microsoft Visual C++ Toolkit 2003'), 'Microsoft Visual C++ Toolkit 2003')
        self.assertEqual(msiextract._long('CONFOR~1.CPP|Conformance.cpp', source=False), 'Conformance.cpp')
        self.assertEqual(msiextract._long('bin'), 'bin')

    def test_sfxzip(self):
        """A ZIP behind a stub (the dx9asdk.exe form): --only selection; a name leaving DEST is refused."""
        import zipfile
        import msiextract
        with tempfile.TemporaryDirectory() as tmp:
            exe = os.path.join(tmp, 'sfx.exe')
            zp = os.path.join(tmp, 'a.zip')
            with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED) as z:
                z.writestr('Include/d3d9.h', b'x' * 100)
                z.writestr('Lib/d3dx9.lib', b'y')
                z.writestr('Doc/readme.txt', b'z')
            with open(exe, 'wb') as f:
                f.write(b'MZ' + b'\0' * 4094 + open(zp, 'rb').read())
            got = msiextract.extract_sfxzip(exe, os.path.join(tmp, 'out'),
                                            lambda n: bool(re.search(r'^(include/|lib/d3dx?9\.lib$)', n, re.I)))
            self.assertEqual(sorted(n for n, p in got), ['Include/d3d9.h', 'Lib/d3dx9.lib'])
            self.assertEqual(open(os.path.join(tmp, 'out', 'Include', 'd3d9.h'), 'rb').read(), b'x' * 100)
            bad = os.path.join(tmp, 'bad.zip')
            with zipfile.ZipFile(bad, 'w') as z:
                z.writestr('../evil.txt', b'e')
            with self.assertRaises(SystemExit):
                msiextract.extract_sfxzip(bad, os.path.join(tmp, 'out2'))


class KernelBuildData(unittest.TestCase):
    def test_manifest(self):
        """re/tools/data/kernel_build/tools.sha256: the DirectX 9.0a SDK files build_kernel.py uses."""
        lines = open(os.path.join(RE, 'tools', 'data', 'kernel_build', 'tools.sha256')).read().splitlines()
        self.assertTrue(all(re.match(r'^[0-9a-f]{64} \*dxsdk_2003/\S', x) for x in lines))
        rels = [x.split(' *', 1)[1] for x in lines]
        self.assertIn('dxsdk_2003/Lib/d3d9.lib', rels)
        self.assertIn('dxsdk_2003/Lib/d3dx9.lib', rels)
        self.assertIn('dxsdk_2003/Include/d3dx9.h', rels)
        self.assertEqual(len(rels), len(set(r.lower() for r in rels)))


if __name__ == '__main__':
    unittest.main()
