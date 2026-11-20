"""Relink-driven search over LipsSync.act's StdAfx.h include list (docs/lipssync.md, "Head-node
_Buynode()"; the Utils recipe of build/probes/buynode/relsearch.py).

Every candidate is written to a scratch copy of the project (E:\\SH3\\build\\ls_relsearch\\LipsSync,
whose build.json adds the real project directory to /I so that "../Kernel/..." still resolves) and
relinked through layouts/lipssync.py with LIPSSYNC_PROJECT pointing at the copy: the real source
tree is never touched.

  python re/tools/ls_relsearch.py eval  "<item>|<item>|..."     residue of one include list
  python re/tools/ls_relsearch.py search N SEED                 random search, prints the best

Items: KERNEL (= #define KERNEL_DEFER_OPERATORS + Kernel.h), or any '#include ...' line.
"""
import json
import os
import random
import re
import shutil
import subprocess
import sys

REAL = r'E:\SH3\src\silenthunter_root\silenthunter3\src\LipsSync'
WORK = r'E:\SH3\build\ls_relsearch'
COPY = os.path.join(WORK, 'LipsSync')
RELINK = [sys.executable, r'E:\SH3\re\tools\relink.py', r'E:\SH3\re\layouts\lipssync.py']

BASE = ['#include <windows.h>', '#include <math.h>', 'KERNEL', '#include "LipsSync.h"', '#include <fvec.h>',
        '#include <map>', '#include <list>', '#include <string>', '#include "LipsSyncCtl.h"']
EXTRA = ['#include <stdio.h>', '#include <stdlib.h>', '#include <string.h>', '#include <vector>',
         '#include <set>', '#include <algorithm>', '#include <assert.h>', '#include <float.h>',
         '#include <time.h>', '#include <stdarg.h>', '#include <memory>', '#include <functional>',
         '#include <utility>', '#include <limits.h>', '#include <malloc.h>',
         '#include "../property/property.h"', '#include "EyeBall.h"', '#include "FacialExpression.h"',
         '#include "LipsSyncMng.h"', '#include <dvec.h>', '#include <ivec.h>', '#include <tchar.h>',
         '#include "../MessageNet/IMessageNet.h"', '#include "../Utils/Utils.h"']
HEAD = '// StdAfx.h - relsearch candidate\n'


def setup():
    if os.path.isdir(COPY):
        shutil.rmtree(COPY)
    shutil.copytree(REAL, COPY)
    cfg = json.load(open(os.path.join(REAL, 'build.json')))
    cfg['includes'] = list(cfg.get('includes', [])) + [REAL]
    json.dump(cfg, open(os.path.join(COPY, 'build.json'), 'w'), indent=1)


def render(items):
    out = []
    for c in items:
        out += ['#define KERNEL_DEFER_OPERATORS', '#include "../Kernel/Kernel.h"'] if c == 'KERNEL' else [c]
    return out


_n = [0]


def residue(items):
    open(os.path.join(COPY, 'StdAfx.h'), 'w').write(HEAD + '\n'.join(render(items)) + '\n')
    _n[0] += 1
    out = os.path.join(WORK, 'out%d' % (_n[0] % 2))
    if os.path.isdir(out):
        shutil.rmtree(out, ignore_errors=True)
    env = dict(os.environ, LIPSSYNC_PROJECT=COPY)
    p = subprocess.run(RELINK + ['--out', out], capture_output=True, text=True, env=env)
    m = re.search(r'(\d+) differing bytes', p.stdout + p.stderr)
    return int(m.group(1)) if m else 10 ** 9


def main():
    setup()
    if sys.argv[1] == 'eval':
        items = sys.argv[2].split('|')
        print(residue(items), ' | '.join(items))
        return
    n, seed = int(sys.argv[2]), int(sys.argv[3])
    rnd = random.Random(seed)
    best = (residue(BASE), BASE)
    print('start', best[0], flush=True)
    for _ in range(n):
        items = list(best[1]) if rnd.random() < 0.5 else list(BASE)
        for _k in range(rnd.randint(1, 3)):
            r = rnd.random()
            if r < 0.35 and len(items) > 1:
                a, b = rnd.randrange(len(items)), rnd.randrange(len(items))
                items[a], items[b] = items[b], items[a]
            elif r < 0.7:
                e = rnd.choice(EXTRA)
                if e not in items:
                    items.insert(rnd.randint(0, len(items)), e)
            else:
                rem = [x for x in items if x not in ('KERNEL', '#include "LipsSyncCtl.h"')]
                if rem:
                    items.remove(rnd.choice(rem))
        # Kernel.h needs windows.h-free order? keep KERNEL before the headers that include it
        k = items.index('KERNEL') if 'KERNEL' in items else None
        if k is None:
            items.insert(0, 'KERNEL')
        for h in list(items):
            if h.startswith('#include "') and items.index(h) < items.index('KERNEL'):
                items.remove(h)
                items.insert(items.index('KERNEL') + 1, h)
        r = residue(items)
        print(r, ' | '.join(items), flush=True)
        if r < best[0]:
            best = (r, items)
            print('BEST', r, flush=True)
    print('final', best[0], ' | '.join(best[1]), flush=True)


if __name__ == '__main__':
    main()
