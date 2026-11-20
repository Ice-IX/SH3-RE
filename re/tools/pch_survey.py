r"""Precompiled-header survey: per rebuilt project, the evidence for /Yc-/Yu (docs/pch-survey.md).

Usage: pch_survey.py [--json OUT]

For every build.json project under silenthunter3/src:
  * image, flags, whether build.json has a "pch" block (already /Yu, at least for some TUs);
  * TUs (.cpp/.c), which of them are Rich-header placeholders (code-less objects: Placeholder*.cpp,
    or a file whose text says "Rich header only"), whether a StdAfx.h/.cpp exists and how many TUs
    include StdAfx.h first;
  * for images with a known original: the original's Rich header counts of C++ objects (prodid
    0x60, Utc1310_CPP) and C objects (0x5f), all builds.
A code-less C++ object in the Rich header that the project fills with a placeholder is the typical
footprint of an AppWizard stdafx.obj (/Yc: it defines nothing but the PCH).
"""
import glob
import json
import os
import re
import sys

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
ORIGINALS = {
    'anim': r'E:\SH3\vanilla\steam\anim.act',
    'bezierwaypoint': r'E:\SH3\vanilla\steam\BezierWaypoint.act',
    'cameramanager': r'E:\SH3\vanilla\steam\CameraManager.act',
    'camerabehavior': r'E:\SH3\vanilla\steam\CameraBehavior.act',
    'drawlib': r'E:\SH3\GWX\DrawLib.dll',
    'effectmanagers': r'E:\SH3\vanilla\steam\EffectManagers.act',
    'envsim': r'E:\SH3\vanilla\steam\EnvSim.act',
    'eventcamera': r'E:\SH3\vanilla\steam\EventCamera.act',
    'filemanager': r'E:\SH3\vanilla\steam\FileManager.dll',
    'kernel': r'E:\SH3\GWX\Kernel.dll',
    'lipssync': r'E:\SH3\vanilla\steam\LipsSync.act',
    'messagenet': r'E:\SH3\GWX\MessageNet.dll',
    'missionengine': r'E:\SH3\GWX\MissionEngine.dll',
    'movietex': r'E:\SH3\vanilla\steam\movietex.act',
    'multiplayer': r'E:\SH3\vanilla\steam\Multiplayer.act',
    'particles': r'E:\SH3\vanilla\steam\Particles.act',
    'property': r'E:\SH3\GWX\property.dll',
    'sh3collisions': r'E:\SH3\vanilla\steam\SH3Collisions.act',
    'sh3controllers': r'E:\SH3\vanilla\steam\SH3Controllers.act',
    'sh3sim': r'E:\SH3\vanilla\steam\SH3Sim.act',
    'sh3sound': r'E:\SH3\vanilla\steam\SH3Sound.act',
    'simdata': r'E:\SH3\GWX\SimData.dll',
    'sound': r'E:\SH3\GWX\Sound.dll',
    'statemachine': r'E:\SH3\GWX\StateMachine.dll',
    'statemachinectl': r'E:\SH3\vanilla\steam\StateMachineCtl.act',
    'utils': r'E:\SH3\GWX\Utils.dll',
}


def rich_counts(path):
    """Rich-header counts of the C/C++ compiler entries (prodid 0x5f/0x60) of an image, or None."""
    import pefile
    if not path or not os.path.exists(path):
        return None
    pe = pefile.PE(path, fast_load=True)
    rh = pe.parse_rich_header()
    if not rh:
        return None
    v = rh['values']
    out = {}
    for i in range(0, len(v), 2):
        prod, build, n = v[i] >> 16, v[i] & 0xffff, v[i + 1]
        if prod in (0x5f, 0x60):
            out['%s/%d' % ('cpp' if prod == 0x60 else 'c', build)] = n
    return out


def survey():
    """One row per project with a build.json: sources, placeholders, StdAfx users and Rich counts."""
    rows = []
    for bj in sorted(glob.glob(os.path.join(SRC, '**', 'build.json'), recursive=True)):
        d = os.path.dirname(bj)
        cfg = json.load(open(bj))
        srcs = sorted(glob.glob(os.path.join(d, '*.cpp')) + glob.glob(os.path.join(d, '*.c')))
        place, stdafx_users, has_stdafx = [], 0, os.path.exists(os.path.join(d, 'StdAfx.h')) or \
            os.path.exists(os.path.join(d, 'stdafx.h'))
        for s in srcs:
            txt = open(s, encoding='latin-1').read()
            base = os.path.basename(s)
            if base.lower().startswith('placeholder') or 'Rich header only' in txt[:600]:
                place.append(base)
            first = re.search(r'^\s*#\s*include\s*["<]([^">]+)[">]', txt, re.M)
            if first and first.group(1).lower().endswith('stdafx.h'):
                stdafx_users += 1
        img = cfg.get('image', '?')
        rows.append({
            'dir': os.path.relpath(d, SRC), 'image': img, 'flags': cfg.get('flags', ''),
            'pch': bool(cfg.get('pch')), 'pch_users': len((cfg.get('pch') or {}).get('users', [])),
            'tus': len(srcs), 'placeholders': place, 'stdafx': has_stdafx, 'stdafx_first': stdafx_users,
            'rich': rich_counts(ORIGINALS.get(img)),
        })
    return rows


def main(argv):
    rows = survey()
    for r in rows:
        print('%-26s %-15s TUs %3d  placeholders %-34s StdAfx %-3s first-include %3d  pch %-5s rich %s' % (
            r['dir'], r['image'], r['tus'], ','.join(r['placeholders'])[:34] or '-', 'yes' if r['stdafx'] else 'no',
            r['stdafx_first'], ('yes/%d' % r['pch_users']) if r['pch'] else 'no', r['rich']))
    if '--json' in argv:
        json.dump(rows, open(argv[argv.index('--json') + 1], 'w'), indent=1)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
