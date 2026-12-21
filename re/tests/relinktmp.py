"""Scratch directories for the relink tests.

Created under E:\\SH3\\build\\relink\\tmp (not %TEMP% on C:) so repeated runs (e.g.
header_guard) do not fill drive C:.  Each directory is removed at process exit when possible;
a lingering mspdbsrv.exe can still hold it open then, so every new mkdtemp() also removes
directories older than STALE_HOURS (long enough that no running test still uses them).
Set RELINK_KEEP=1 to keep them for inspection.

A helper module, not a test: the relink tests import it (mkdtemp, src_tree).
Environment:
  RELINK_TMP   scratch root (default E:\\SH3\\build\\relink\\tmp); point it at a private
               directory when several agents or runs share the machine
  RELINK_KEEP  1 = keep the scratch directories and source snapshots"""
import atexit
import os
import shutil
import tempfile
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import toolpaths  # noqa: E402

ROOT = os.environ.get('RELINK_TMP') or os.path.join(toolpaths.BUILD, 'relink', 'tmp')
STALE_HOURS = 6


def _sweep():
    cutoff = time.time() - STALE_HOURS * 3600
    for name in os.listdir(ROOT):
        p = os.path.join(ROOT, name)
        try:
            if os.path.isdir(p) and os.path.getmtime(p) < cutoff:
                shutil.rmtree(p, True)
        except OSError:
            pass


def mkdtemp(prefix):
    os.makedirs(ROOT, exist_ok=True)
    if not os.environ.get('RELINK_KEEP'):
        _sweep()
    d = tempfile.mkdtemp(prefix=prefix, dir=ROOT)
    if not os.environ.get('RELINK_KEEP'):
        atexit.register(shutil.rmtree, d, True)
    return d


# ---------------------------------------------------------------- private source snapshots
# A relink test that compiles from the live tree (E:\SH3\src through the E:\ubi_projects
# junction) sees every concurrent edit: a header changed before its generated include is
# regenerated, a variant applied and restored by a search, ... (simdata.md "Tenth pass"; the
# flake itself was cl's TMP length, buildlib.make_workdir).  src_tree() copies the directories a layout compiles from into a per-process
# tree whose root is exactly as long as E:\ubi_projects, so every __FILE__ string keeps its size
# (the layout rewrites the root back to the original build path after the link).
LIVE_SRC = toolpaths.SRC
BUILD_PATH = toolpaths.UBI                    # buildlib.BUILD_ROOT, what the original cl saw
TREE_PARENT = toolpaths.BUILD
TREE_PREFIX = 'z'                             # E:\SH3\build\z0 .. zz (36 concurrent trees)


def _same_tree(a, b):
    """True when directory trees a and b hold the same relative file names with equal bytes."""
    def files(r):
        return {os.path.relpath(os.path.join(d, f), r)
                for d, _, fs in os.walk(r) for f in fs}
    fa = files(a)
    if fa != files(b):
        return False
    for f in fa:
        with open(os.path.join(a, f), 'rb') as x, open(os.path.join(b, f), 'rb') as y:
            if x.read() != y.read():
                return False
    return True


def src_tree(rel_dirs, tries=5):
    """Copy LIVE_SRC\\<d> for each d of rel_dirs into a fresh E:\\SH3\\build\\z? tree and return
    its root (same length as E:\\ubi_projects).  The copy is compared with the live tree
    afterwards and retaken when a file changed meanwhile, so it is one consistent state.  Removed
    at exit (RELINK_KEEP=1 keeps it); trees older than STALE_HOURS are leftovers and swept."""
    import random
    cutoff = time.time() - STALE_HOURS * 3600
    for name in os.listdir(TREE_PARENT):
        p = os.path.join(TREE_PARENT, name)
        if len(name) == 2 and name[0] == TREE_PREFIX and os.path.isdir(p) and not os.path.islink(p):
            try:
                if os.path.getmtime(p) < cutoff and not os.environ.get('RELINK_KEEP'):
                    shutil.rmtree(p, True)
            except OSError:
                pass
    chars = list('0123456789abcdefghijklmnopqrstuvwxyz')
    random.shuffle(chars)
    root = None
    for c in chars:
        p = os.path.join(TREE_PARENT, TREE_PREFIX + c)
        try:
            os.mkdir(p)            # atomic: the first process to create it owns it
        except OSError:
            continue
        root = p
        break
    if root is None:
        raise RuntimeError('no free private source tree slot in %s' % TREE_PARENT)
    assert len(root) == len(BUILD_PATH), root
    if not os.environ.get('RELINK_KEEP'):
        atexit.register(shutil.rmtree, root, True)
    for _ in range(tries):
        for d in rel_dirs:
            dst = os.path.join(root, d)
            shutil.rmtree(dst, True)
            shutil.copytree(os.path.join(LIVE_SRC, d), dst)
        if all(_same_tree(os.path.join(LIVE_SRC, d), os.path.join(root, d)) for d in rel_dirs):
            os.utime(root)
            return root
        time.sleep(0.5)
    raise RuntimeError('the live source tree kept changing while it was copied')
