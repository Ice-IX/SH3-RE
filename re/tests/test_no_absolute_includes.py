"""The functional build must work from any clone: no source file may #include a header by an absolute
drive-letter path, and no build.json may add an include folder under the original e:\\ubi_projects build path
(a local E:\\ubi_projects junction hid both until a clean machine failed on CameraManager / CameraBehavior /
SH3Controllers, 2026-11-28)."""
import json
import os
import re

SRC = os.path.join(os.path.dirname(__file__), '..', '..', 'src', 'silenthunter_root', 'silenthunter3', 'src')
ABS_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"][A-Za-z]:[\\/]', re.M)
EXTS = ('.c', '.cpp', '.cxx', '.h', '.hpp', '.inl', '.rc')


def test_no_absolute_include_in_sources():
    bad = []
    for root, _dirs, files in os.walk(SRC):
        for f in files:
            if f.lower().endswith(EXTS):
                p = os.path.join(root, f)
                with open(p, encoding='latin-1') as fh:
                    for m in ABS_INCLUDE.finditer(fh.read()):
                        bad.append(os.path.relpath(p, SRC))
    assert not bad, bad


def test_no_ubi_projects_in_build_settings():
    bad = []
    for root, _dirs, files in os.walk(SRC):
        if 'build.json' in files:
            p = os.path.join(root, 'build.json')
            with open(p, encoding='latin-1') as fh:
                d = json.load(fh)
            for k, v in d.items():
                if k != 'comment' and 'ubi_projects' in json.dumps(v).lower():
                    bad.append((os.path.relpath(p, SRC), k))
    assert not bad, bad
