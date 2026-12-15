"""Relink + emission-order search over a precompiled header (cbp pass; the recipe of
tools/ss_relsearch.py / ls_relsearch.py), for the /Yu hypothesis of CameraBehavior, Particles, SH3Sound.

Every candidate StdAfx.h is written into a scratch copy (tools/cbp_scratch.py: every TU /Yu, StdAfx.obj
in a Placeholder's Rich slot), relinked through the project's from-source layout, and the objects'
emission order is scored against the original (tools/cbp_order.py).  A candidate counts only if the
ORDER improves (fewer functions out of place), not the residue alone (acceptance rule: structure, not
error cancellation).

  python re/tools/cbp_relsearch.py PROJECT IMAGE eval "<item>|<item>|.."
  python re/tools/cbp_relsearch.py PROJECT IMAGE search N SEED [--name NAME]

PROJECT: camera\\CameraBehavior, Particles, SH3Sound.  Items: see cbp_scratch.render.
"""
import io
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cbp_order  # noqa: E402
import cbp_scratch  # noqa: E402

POOL = ['#include <stdio.h>', '#include <string.h>', '#include <math.h>', '#include <float.h>',
        '#include <stdlib.h>', '#include <windows.h>', 'KERNEL', 'PROPERTY', 'INLINES20', 'INLINES100']
EXTRA = {'camera\\CameraBehavior': ['CBCOMMON', '#include "../../Utils/UtilsInterfaces.h"',
                                    '#include "../../Utils/utlObject.h"', '#include "../../Utils/UtilsMisc.h"',
                                    '#include "../../StateMachine/StateMachine.h"'],
         'Particles': ['#include "../Utils/Utils.h"', '#include "../FileManager/FileManager.h"'],
         'SH3Sound': ['#include "../Utils/Utils.h"', '#include "SdCommon.h"']}


def evaluate(project, image, name, items):
    cbp_scratch.write_pch(project, name, items)
    r = cbp_scratch.relink(project, name)
    d = cbp_scratch.project_dir(project, name)
    buf = io.StringIO()
    out, n, miss = cbp_order.score(image, d, cbp_scratch.default_tus(d), 6, False, buf)
    return (r if r is not None else 10 ** 9), out, buf.getvalue()


def main(argv):
    name = 'rs'
    if '--name' in argv:
        i = argv.index('--name'); name = argv[i + 1]; del argv[i:i + 2]
    project, image, cmd = argv[0], argv[1], argv[2]
    cbp_scratch.make(project, name, fresh=False)
    if cmd == 'eval':
        items = argv[3].split('|') if argv[3] else []
        r, out, txt = evaluate(project, image, name, items)
        print(txt + 'residue %d order-out %d  %s' % (r, out, ' | '.join(items)), flush=True)
        return
    n, seed = int(argv[3]), int(argv[4])
    rnd = random.Random(seed)
    pool = POOL + EXTRA.get(project, [])
    cur = ['#include <string.h>']
    best = evaluate(project, image, name, cur)[:2] + (cur,)
    print('start residue %d out %d' % best[:2], flush=True)
    seen = set()
    for _ in range(n):
        c = list(best[2])
        op = rnd.random()
        if op < 0.5:
            x = rnd.choice(pool)
            if x not in c:
                c.insert(rnd.randrange(len(c) + 1), x)
        elif op < 0.75 and len(c) > 1:
            c.pop(rnd.randrange(len(c)))
        elif len(c) > 1:
            i, j = rnd.randrange(len(c)), rnd.randrange(len(c))
            c[i], c[j] = c[j], c[i]
        key = '|'.join(c)
        if key in seen:
            continue
        seen.add(key)
        r, out, _ = evaluate(project, image, name, c)
        print('cand residue %d out %d  %s' % (r, out, ' | '.join(c)), flush=True)
        if (out, r) < (best[1], best[0]):        # order first, residue second
            best = (r, out, c)
            print('BEST residue %d out %d  %s' % (r, out, ' | '.join(c)), flush=True)
    print('best residue %d out %d  %s' % (best[0], best[1], ' | '.join(best[2])), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
