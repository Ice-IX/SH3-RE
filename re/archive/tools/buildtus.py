"""Compile every reconstructed sh3.exe translation unit the way sh3match.py does.

Objects go to E:\\SH3\\build\\tus\\<path below silenthunter_root>.obj (our own
directory: re\\progress objects are per-process and usually deleted).
Work/experiment folders whose names start with '_' are skipped.

Usage: buildtus.py [--quiet]          one ok/FAIL line per TU (none with --quiet), exit 1 if any failed
API:   all_tus() -> [cpp];  compile_all() -> {cpp: obj or None}

Core from-source build step: the relink (layouts/sh3exe.py full members) and fullcheck take
the objects from here.  Environment: BUILDTUS_OUT overrides the output directory (tests and
agents use a private one); SH3MATCH_TMP / SH3_* as for sh3match.py.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import toolpaths  # noqa: E402

SRC = os.path.join(toolpaths.SRC, 'silenthunter_root')                    # default E:\SH3\src\silenthunter_root
OUT = os.environ.get('BUILDTUS_OUT') or os.path.join(toolpaths.BUILD, 'tus')   # tests set a private dir


def all_tus(image='sh3exe'):
    """Every .cpp below the source root whose nearest build.json names `image` (dirs starting with '_' skipped)."""
    import json
    out = []
    for root, dirs, files in os.walk(SRC):
        dirs[:] = sorted(d for d in dirs if not d.startswith('_'))
        if 'build.json' in files:
            with open(os.path.join(root, 'build.json')) as f:
                if json.load(f).get('image', 'sh3exe') != image:
                    continue
        for f in sorted(files):
            if f.endswith('.cpp'):
                out.append(os.path.join(root, f))
    return out


def obj_path(cpp):
    rel = os.path.relpath(cpp, SRC)
    return os.path.join(OUT, os.path.splitext(rel)[0] + '.obj')


def compile_one(cpp):
    """Compile one TU to obj_path(cpp) as sh3match does (cl's stderr swallowed); the object path, or None on failure."""
    import io
    import sh3match
    try:
        proj_dir, cfg = sh3match.find_build_json(cpp)
    except SystemExit:
        return None   # not part of a project (no build.json above it)
    obj = obj_path(cpp)
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    err = io.StringIO()
    old = sys.stderr
    sys.stderr = err
    try:
        for attempt in range(3):
            sh3match.compile_tu(cpp, proj_dir, cfg, obj)
            # another process compiling the same TU into the same path can leave it empty
            # for a moment (seen in sh3exe relinks run beside tests): compile again
            if os.path.exists(obj) and os.path.getsize(obj) > 0:
                break
        else:
            return None
    except SystemExit:
        return None
    finally:
        sys.stderr = old
    _COMPILED[os.path.abspath(cpp)] = obj
    return obj


_COMPILED = {}   # cpp -> obj compiled by this process (compile_one)


def compiled_now(cpp):
    """The object compile_one built for `cpp` in this process (same output dir), else None."""
    obj = _COMPILED.get(os.path.abspath(cpp))
    if obj and obj == obj_path(cpp) and os.path.exists(obj) and os.path.getsize(obj):
        return obj
    return None


def compile_all(quiet=True):
    out = {}
    for cpp in all_tus():
        out[cpp] = compile_one(cpp)
        if not quiet:
            print('%-6s %s' % ('ok' if out[cpp] else 'FAIL', os.path.relpath(cpp, SRC)))
    return out


if __name__ == '__main__':
    res = compile_all(quiet='--quiet' in sys.argv)
    sys.exit(0 if all(res.values()) else 1)
