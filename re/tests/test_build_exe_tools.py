"""Every toolchain file re/tools/build_exe.py links is one the setup provides.

build.ps1's setup unpacks only the files listed in re/tools/data/sh3exe_build/tools.sha256 into the tooling
folder; a link input outside that list works on a machine with a fuller tooling folder and fails everywhere else
(LNK1181).  Checks build_exe.SYSTEM_LIBS and the recipe's "tool" libraries against the manifest.

Run: python -m pytest re/tests/test_build_exe_tools.py
"""
import json
import os
import sys
import unittest

RE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RE, 'tools'))
DATA = os.path.join(RE, 'tools', 'data', 'sh3exe_build')


def manifest():
    names = set()
    for line in open(os.path.join(DATA, 'tools.sha256'), encoding='utf-8'):
        line = line.strip()
        if line and '*' in line:
            names.add(line.split('*', 1)[1].replace('\\', '/').lower())
    return names


class TestBuildExeTools(unittest.TestCase):
    def test_system_libs_in_manifest(self):
        import build_exe
        have = manifest()
        for dll, path in build_exe.SYSTEM_LIBS.items():
            self.assertIn(path.lower(), have, '%s: %s is not in tools.sha256 (the setup does not provide it)' % (dll, path))

    def test_recipe_tool_libs_in_manifest(self):
        have = manifest()
        recipe = json.load(open(os.path.join(DATA, 'recipe.json')))
        for lib in recipe['libs']:
            if 'tool' in lib:
                self.assertIn(lib['tool'].lower(), have, lib['tool'])


if __name__ == '__main__':
    unittest.main()
