"""The committed inputs of the public sh3.exe build (re/tools/data/sh3exe_build, docs/BUILDING.md).

Checks recipe.json against the source tree, the implib specs, sh3.order and tools.sha256, that no
private (C:\\Users / AppData) path is committed, toolpaths.tool_path, the regeneration of four
import libraries (implibdata.py; only where build/implib exists) and msiextract's long-name parser.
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
        order = open(os.path.join(DATA, 'sh3.order')).read().split()
        self.assertGreater(len(order), 8000)
        self.assertTrue(all(re.match(r'^[0-9a-f]{64} \*\S', x) for x in open(os.path.join(DATA, 'tools.sha256'))))
        self.assertIn('/SECTION:.rsrc,R', self.recipe['link_flags'])

    def test_no_private_paths(self):
        for d, ds, fs in os.walk(DATA):
            for f in fs:
                text = open(os.path.join(d, f), encoding='latin1').read()
                self.assertIsNone(re.search(r'(?i)c:\\users|appdata', text), f)

    def test_tool_path(self):
        if toolpaths.TOOLS.lower().rstrip('\\') == r'e:\tools':
            self.assertEqual(toolpaths.tool_path('E:/tools/vs2003/atlmfc/include'), 'E:/tools/vs2003/atlmfc/include')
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


if __name__ == '__main__':
    unittest.main()
