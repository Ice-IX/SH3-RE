r"""Make the test runners build THIS checkout (main or a worktree), whichever checkout they live in.

    import thistree   (with src\tests on sys.path) -- before anything from re\tools is imported

* puts this checkout's re\tools first on sys.path (cc, sh3match, coff, toolpaths come from here, not E:\SH3);
* points SH3_UBI at this checkout's src\ when the build-path alias (SH3_UBI, default the E:\ubi_projects
  junction) leads to another checkout.  sh3match.compile_tu runs cl in to_build_path(project) = SH3_UBI + the
  path below SH3_ROOT\src, so in a worktree the junction (-> E:\SH3\src) compiled the MAIN checkout's sources
  (the VC7.1 Kernel.dll of run_all was the main checkout's Kernel).  Unchanged in the main checkout, where the
  junction is this tree.  Child processes inherit the variable.
"""
import os
import sys

TESTS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(TESTS, '..', '..'))
SRC = os.path.join(REPO, 'src')
TOOLS = os.path.join(REPO, 're', 'tools')


def _same(a, b):
    return os.path.normcase(os.path.realpath(a)) == os.path.normcase(os.path.realpath(b))


if not _same(os.environ.get('SH3_UBI') or r'E:\ubi_projects', SRC):
    if 'toolpaths' in sys.modules:
        raise SystemExit('thistree: import it before toolpaths (SH3_UBI is read when toolpaths loads)')
    os.environ['SH3_UBI'] = SRC
if TOOLS not in sys.path:
    sys.path.insert(0, TOOLS)
