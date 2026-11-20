"""Relink-driven search over a precompiled header for SH3Sound.act (docs/sh3sound.md, "Template
members first"; the recipe of tools/ls_relsearch.py).

Under /Yu, c1xx merges the PCH's inline functions and the template instances into the TU's IL at
positions that depend on the PCH's content (docs/cl-emission-order.md, "Head-node _Buynode()"), so
a PCH can put the TRuntime members ahead of source functions.  Every candidate StdAfx.h is written
to a scratch copy of the project (tools/ss_scratch.py; the name is padded so that absolute __FILE__
strings keep their length), the TUs include it on a comment line (no __LINE__ moves), StdAfx.cpp
replaces Placeholder.cpp, and the copy is relinked through layouts/sh3sound.py (SH3SOUND_PROJECT).

  python re/tools/ss_relsearch.py eval  "<item>|<item>|..." [--tus A,B,..]  residue of one list
  python re/tools/ss_relsearch.py search N SEED [--tus A,B,..]            random search
  python re/tools/ss_relsearch.py write "<item>|..." DIR [--tus ..]       write the variant's files

(No STL headers: SH3Sound links no msvcprt.lib.)
Items: KERNEL (= #define KERNEL_DEFER_OPERATORS + Kernel.h; the TUs then include EngOperators.h
right after the PCH), INLINES<n> (n one-line non-template inlines), or any '#include ...' line.
--tus: the TUs that use the PCH (default: all).
Environment: SS_RELSEARCH_NAME (scratch copy name under build\\ss_scratch; default a 26-character
name so the copy's path is as long as the real project path).
"""
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ss_scratch  # noqa: E402

NAME = os.environ.get('SS_RELSEARCH_NAME') or 'ss' + 'x' * 24          # E:\SH3\build\ss_scratch\<26 chars>\SH3Sound: as long as the real path
REAL = os.path.join(ss_scratch.SRC, 'SH3Sound')
TUS = ['SdAirplane', 'SdAlgo', 'SdAmbient', 'SdDetect', 'SdMenu', 'SdMusic', 'SdProxyStop', 'SdShipCtl',
       'SdSpeechCtl', 'SdSplashWave', 'SdSubCtl', 'SHSound', 'SonarCtl']

BASE = ['#include <stdio.h>', '#include <string.h>', 'KERNEL',
        '#include "../property/property.h"', '#include "TRuntime.h"', '#include "SdCommon.h"']
EXTRA = ['#include <windows.h>', '#include <math.h>', '#include <stdlib.h>', '#include <fvec.h>',
         '#include <float.h>',
         '#include <time.h>', '#include <stdarg.h>', '#include <tchar.h>', '#include <dvec.h>',
         '#include "../Utils/Utils.h"', '#include "../FileManager/FileManager.h"',
         '#include "SdAirplane.h"', '#include "SdDetect.h"', '#include "SdProxyStop.h"',
         '#include "SdShipCtl.h"', '#include "SonarCtl.h"', '#include "../Kernel/Kernel.h"', 'INLINES50', 'INLINES150', 'INLINES300']


def render(items):
    out = []
    for c in items:
        if c == 'KERNEL':
            out += ['#define KERNEL_DEFER_OPERATORS', '#include "../Kernel/Kernel.h"']
        elif c.startswith('INLINES'):
            n = int(c[7:])
            out += ['inline int ss_pch_inl%d(int x) { return x * %d + 1; }' % (i, i + 3) for i in range(n)]
        else:
            out.append(c)
    return out


def rewrite_tus(dst, tus, defer):
    """Each PCH TU includes StdAfx.h on the comment line before its first #include; with `defer`
    its first #include goes through a wrapper that includes EngOperators.h first."""
    for t in TUS:
        src = open(os.path.join(REAL, t + '.cpp'), encoding='latin1').read().split('\n')
        if t in tus:
            n = next(i for i, l in enumerate(src) if l.startswith('#include'))
            if n == 0 or not src[n - 1].startswith('//'):
                raise SystemExit('%s: no comment line before the first #include' % t)
            src[n - 1] = '#include "StdAfx.h"'
            if defer:
                w = 'ssx_%s.h' % t
                open(os.path.join(dst, w), 'w').write('#include "../Kernel/EngOperators.h"\n%s\n' % src[n])
                src[n] = '#include "%s"' % w
        open(os.path.join(dst, t + '.cpp'), 'w', encoding='latin1').write('\n'.join(src))


def write(items, dst, tus):
    open(os.path.join(dst, 'StdAfx.h'), 'w').write('// StdAfx.h - relsearch candidate\n' + '\n'.join(render(items)) + '\n')
    open(os.path.join(dst, 'StdAfx.cpp'), 'w').write('#include "StdAfx.h"\n')
    rewrite_tus(dst, tus, 'KERNEL' in items)


_ready = []


def residue(items, tus):
    if not _ready:
        ss_scratch.make('SH3Sound', NAME)
        _ready.append(1)
    dst = os.path.join(ss_scratch.ROOT, NAME, 'SH3Sound')
    write(items, dst, tus)
    r = ss_scratch.relink('SH3Sound', NAME)
    return r if r is not None else 10 ** 9


def main(argv):
    tus = TUS
    if '--tus' in argv:
        i = argv.index('--tus'); tus = argv[i + 1].split(','); argv = argv[:i] + argv[i + 2:]
    if argv[0] == 'eval':
        items = argv[1].split('|') if argv[1] else []
        print(residue(items, tus), ' | '.join(items), flush=True)
        return
    if argv[0] == 'write':
        write(argv[1].split('|'), argv[2], tus)
        return
    n, seed = int(argv[1]), int(argv[2])
    rnd = random.Random(seed)
    best = (residue(BASE, tus), BASE)
    print('start', best[0], flush=True)
    for _ in range(n):
        cur = list(best[1])
        op = rnd.random()
        if op < 0.4:
            c = rnd.choice(EXTRA)
            if c not in cur:
                cur.insert(rnd.randrange(len(cur) + 1), c)
        elif op < 0.6 and len(cur) > 1:
            cur.pop(rnd.randrange(len(cur)))
        else:
            i, j = rnd.randrange(len(cur)), rnd.randrange(len(cur))
            cur[i], cur[j] = cur[j], cur[i]
        r = residue(cur, tus)
        if r < best[0]:
            best = (r, cur)
            print(r, ' | '.join(cur), flush=True)
    print('best', best[0], ' | '.join(best[1]), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
