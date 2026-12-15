r"""MessageNet.dll relink experiments on a scratch copy of the sources.

  mn_try.py <name>                                    relink the unmodified copy
  mn_try.py <name> --pyedit script.py                 script gets `src` (dir) to edit files

Copies src/.../MessageNet to build/mnwork/<name>/src, runs the edit script, relinks with the
layout (PROJECT redirected) into build/mnwork/<name>/out, prints mn_residue and Rich Import0.
(An older `--patch FILE.cpp:OLD=>NEW` form is not implemented; use --pyedit.)

Environment: MN_LINKFLAGS (extra link flags, space separated), MN_PH_POS (move the
Placeholder2.cpp piece to this index of the layout's PIECES).
"""
import importlib.util
import io
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import relink  # noqa: E402
import mn_residue  # noqa: E402

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\MessageNet'
LAYOUT = os.path.join(os.path.dirname(HERE), 'layouts', 'messagenet.py')
WORK = r'E:\SH3\build\mnwork'


def run(name, edit=None, quiet=True):
    """Fresh copy, edit(src), relink in-process with a redirected layout module.
    Returns (relink rc, captured stdout, path of the relinked MessageNet.dll)."""
    root = os.path.join(WORK, name)
    src = os.path.join(root, 'src')
    out = os.path.join(root, 'out')
    if os.path.exists(src):
        shutil.rmtree(src)
    shutil.copytree(SRC, src)
    os.makedirs(out, exist_ok=True)
    if edit:
        edit(src)
    spec = importlib.util.spec_from_file_location('mnlayout_' + name, LAYOUT)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.PROJECT = src
    if os.environ.get('MN_LINKFLAGS'):
        mod.LINK_FLAGS = list(mod.LINK_FLAGS) + os.environ['MN_LINKFLAGS'].split()
    if os.environ.get('MN_PH_POS'):
        ph = [p for p in mod.PIECES if getattr(p, 'cpp', '').endswith('Placeholder2.cpp')][0]
        mod.PIECES.remove(ph)
        mod.PIECES.insert(int(os.environ['MN_PH_POS']), ph)
    for p in mod.PIECES:
        if hasattr(p, 'cpp'):
            p.cpp = os.path.join(src, os.path.basename(p.cpp))
        if hasattr(p, 'first'):
            p.first.cpp = os.path.join(src, os.path.basename(p.first.cpp))
    old = sys.stdout
    buf = io.StringIO()
    sys.stdout = buf
    try:
        orig_load = relink.load_layout
        relink.load_layout = lambda path: mod
        try:
            rc = relink.main([LAYOUT, '--out', out])
        finally:
            relink.load_layout = orig_load
    finally:
        sys.stdout = old
    return rc, buf.getvalue(), os.path.join(out, 'MessageNet.dll')


if __name__ == '__main__':
    name = sys.argv[1]
    edit = None
    if '--pyedit' in sys.argv:
        code = open(sys.argv[sys.argv.index('--pyedit') + 1]).read()

        def edit(src, code=code):
            exec(code, {'src': src, 'os': os})
    rc, log, dll = run(name, edit)
    if not os.path.exists(dll):
        print(log[-3000:])
        sys.exit(1)
    mn_residue.main([dll])
    import subprocess
    print(subprocess.run([sys.executable, os.path.join(HERE, 'richdump.py'), dll], capture_output=True, text=True).stdout.splitlines()[0])
    for l in log.splitlines():
        if 'error' in l or 'warning' in l:
            print(l)
