"""ICF what-if for the EffectManagers.act relink: mt_icf.py with EffectManagers' objects and the
original's survivors (icf_want_from_image.py effectmanagers; docs/effectmanagers.md, docs/link710-icf.md).
Works on a snapshot of the build directory (default: a fresh private relink made by
freshbuild.Lazy, or $EM_ICF_BUILD).  Options as mt_icf.py.

  python re/tools/em_icf.py [--build DIR] [--drop ...] [--add POS:SIZE:NREL ...] [--set NAME=SIZE] [--search] [--refresh]
"""
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mt_icf  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
import freshbuild  # noqa: E402
BUILD = freshbuild.Lazy('effectmanagers', 'EM_ICF_BUILD')   # a fresh private relink unless $EM_ICF_BUILD or an explicit build is given (was the shared, possibly stale build\relink\effectmanagers)
OBJS = ['EffectLauncher.obj', 'InteriorEffectsManager.obj', 'InteriorActions.obj', 'InteriorSMProxy.obj',
        'LightEffect.obj', 'Timers.obj', 'TextureChanger.obj', 'StdAfx.obj']
SOBJ = 'PAUsObject@@U?$less'        # the map<string, sObject *> instance (float map: 'MU?$less')


def want(names):
    """fold group member -> wanted survivor, by name pattern (icf_want_from_image.py, 2026-10-29)."""
    w = {}
    by = {}
    for n in names:
        for key in ('?_Min@?$_Tree', '?_Rrotate@?$_Tree', '?find@?$_Tree'):
            if n.startswith(key) and '_Tmap_traits' in n:
                by.setdefault(key, []).append(n)
    for key, ns in by.items():
        # the original keeps the sObject map's _Min (0x10001a90) and _Rrotate (0x10001d50), and the
        # float map's find (0x10002b10, next to that instance's members)
        keep = [n for n in ns if (SOBJ in n) != (key == '?find@?$_Tree')]
        for n in ns:
            if keep:
                w[n] = keep[0]
    w['?GetClassID@EffectLauncherClass@@UAEIXZ'] = '?GetClassID@EffectLauncherClass@@UAEIXZ'
    w['?GetClassID@EffectLauncher@@UAEIXZ'] = '?GetClassID@EffectLauncherClass@@UAEIXZ'
    return w


def main(argv):
    build = BUILD
    if '--build' in argv:
        i = argv.index('--build'); build = argv[i + 1]; argv = argv[:i] + argv[i + 2:]
    snap = tempfile.mkdtemp(prefix='em_icf_', dir=r'E:\SH3\build\tmp_ss3' if os.path.isdir(r'E:\SH3\build\tmp_ss3') else None)
    for f in os.listdir(build):
        if os.path.isfile(os.path.join(build, f)) and not f.endswith('.pch'):
            shutil.copy(os.path.join(build, f), snap)
    import icfcheck
    names = []
    for o in OBJS:
        names += [s['name'] for s in icfcheck.code_comdats(os.path.join(snap, o))]
    mt_icf.BUILD, mt_icf.OBJS, mt_icf.WANT = snap, OBJS, want(names)
    mt_icf.CACHE = os.path.join(r'E:\SH3\build', 'em_icf_crt.json')
    try:
        mt_icf.main(argv)
    finally:
        shutil.rmtree(snap, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
