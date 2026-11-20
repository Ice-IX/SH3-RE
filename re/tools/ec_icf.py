"""ICF what-if for the EventCamera.act relink: mt_icf.py with EventCamera's objects and the
original's wanted survivors (docs/link710-icf.md, docs/eventcamera.md "Two ICF survivor positions").
Works on a snapshot of the build directory (a fresh private relink made by freshbuild.Lazy, or
$EC_ICF_BUILD).  Same options as mt_icf.py.

Usage: ec_icf.py [--drop ...] [--add POS:SIZE:NREL ...] [--set NAME=SIZE] [--search] [--refresh]
"""
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mt_icf  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('eventcamera', 'EC_ICF_BUILD')   # a fresh private relink unless $EC_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\eventcamera)
OBJS = ['EventCamera.obj', 'EvLaunch.obj', 'Placeholder.obj']
# fold group member -> member whose copy EventCamera.act keeps (filled from the original's map
# positions; see eventcamera.md).  Empty: just print the groups.
_RC = '??_GRuntimeClass@?$TRuntime@VEvLaunch'
_RTP = ['??_GEventPropsClass@@UAEPAXI@Z', '??_GCEventCameraClass@@UAEPAXI@Z']
WANT = {
    # 0x1b10: the IEventListener group keeps the copy in EventCamera.obj's ??_G sweep
    '??_GIEventListener@@UAEPAXI@Z': '??_GIEventListener@@UAEPAXI@Z',
    '??_GCHitListener@@UAEPAXI@Z': '??_GIEventListener@@UAEPAXI@Z',
    # 0x2c70: the CRuntimeProps-derived group keeps a RuntimeClass copy in EvLaunch.obj
    _RTP[0]: _RC, _RTP[1]: _RC,
}


def _score(m):
    n = 0
    for k, v in WANT.items():
        sv = m.get(k) or ''
        n += sv.startswith(_RC) if v == _RC else sv == v
    return n


def main(argv):
    mt_icf.score = _score
    snap = tempfile.mkdtemp(prefix='ec_icf_')
    for f in os.listdir(BUILD):
        if os.path.isfile(os.path.join(BUILD, f)):
            shutil.copy(os.path.join(BUILD, f), snap)
    mt_icf.BUILD, mt_icf.OBJS, mt_icf.WANT = snap, OBJS, WANT
    mt_icf.CACHE = os.path.join(HERE, 'ec_icf_crt.json')
    mt_icf.main(argv)


if __name__ == '__main__':
    main(sys.argv[1:])
