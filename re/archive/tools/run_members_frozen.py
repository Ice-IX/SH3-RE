"""run_members_frozen.py OUT EXTRA [ENV=VAL ...]: tools/run_members.py on FROZEN objects (fableL22's `rmh.py`
method, fableL23).  BUILDTUS_OUT must name a private object tree that holds every TU's object; nothing is
compiled (buildtus.compile_one returns the object that is there).  A trial object (e.g. one written by
icf_steer.py --apply) is measured by putting it into a copy of the tree.  Never point it at the shared tree.
"""
import os
import runpy
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if not os.environ.get('BUILDTUS_OUT'):
    raise SystemExit('run_members_frozen: set BUILDTUS_OUT to the frozen (private) object tree')
sys.path.insert(0, HERE)
import buildtus  # noqa: E402


def frozen(cpp):
    """Stand-in for buildtus.compile_one: the existing object, never a compile."""
    obj = buildtus.obj_path(cpp)
    if os.path.exists(obj) and os.path.getsize(obj):
        buildtus._COMPILED[os.path.abspath(cpp)] = obj
        return obj
    try:
        import sh3match
        sh3match.find_build_json(cpp)
    except SystemExit:
        return None       # not part of a project (what compile_one returns)
    raise RuntimeError('run_members_frozen: no frozen object for %s' % cpp)


buildtus.compile_one = frozen
sys.argv = [os.path.join(HERE, 'run_members.py')] + sys.argv[1:]
runpy.run_path(sys.argv[0], run_name='__main__')
