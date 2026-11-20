"""Multiplayer.act PCH probe: compile controller TUs of a scratch copy of the project with a
precompiled header (or without one) and print sh3match's totals and DIFF lines.

Usage: python re/tools/mp7_pch.py STDAFX_H|none TU.cpp [TU.cpp ...] [--show ADDR] [--keep]
                                  [--sub TU.cpp OLDFILE NEWFILE]...

The top-level files of src/.../Multiplayer are copied to E:\\SH3\\build\\mp7s\\Multiplayer (outside the
source tree; the relative includes are re-rooted to absolute paths, the original project directory is
appended as an include so that "../Kernel/Kernel.h" resolves).  With a STDAFX_H file, it becomes the
scratch StdAfx.h, StdAfx.cpp is written (`#include "StdAfx.h"`), build.json gets
"pch": {"users": [the TUs]} (sh3match's PCH support: /Yc then /Yu), and each TU gets
`#include "StdAfx.h"` in place of its first line (a comment line, so __LINE__ is kept).  --sub
replaces the text of OLDFILE by that of NEWFILE in the scratch copy of TU.cpp.  Reports go to
E:\\SH3\\build\\tmp_mp7\\rep.  The live tree is never touched; the scratch copy is deleted unless --keep.
Environment: MP7_LINES (lines of each --show block printed, default 60).
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Multiplayer'
SCRATCH = r'E:\SH3\build\mp7s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp7'


def main(argv):
    keep = '--keep' in argv
    argv = [a for a in argv if a != '--keep']
    show = None
    if '--show' in argv:
        i = argv.index('--show')
        show = argv[i + 1].lower().replace('0x', '')
        argv = argv[:i] + argv[i + 2:]
    subs = []
    while '--sub' in argv:
        i = argv.index('--sub')
        subs.append(tuple(argv[i + 1:i + 4]))
        argv = argv[:i] + argv[i + 4:]
    stdafx, tus = argv[0], argv[1:]
    shutil.rmtree(SCRATCH, ignore_errors=True)
    os.makedirs(SCRATCH)
    for f in os.listdir(PROJ):
        p = os.path.join(PROJ, f)
        if os.path.isfile(p):
            shutil.copy(p, SCRATCH)
    cfg = json.load(open(os.path.join(PROJ, 'build.json')))
    cfg['includes'] = [os.path.normpath(os.path.join(PROJ, i)) + '\\' for i in cfg.get('includes', [])] + [PROJ]
    if stdafx != 'none':
        shutil.copy(stdafx, os.path.join(SCRATCH, 'StdAfx.h'))
        open(os.path.join(SCRATCH, 'StdAfx.cpp'), 'w').write('#include "StdAfx.h"\n')
        cfg['pch'] = {'header': 'StdAfx.h', 'source': 'StdAfx.cpp', 'users': [os.path.basename(t) for t in tus]}
        for t in tus:
            p = os.path.join(SCRATCH, os.path.basename(t))
            src = open(p, newline='').read()
            first, rest = src.split('\n', 1)
            if not first.startswith('//'):
                raise SystemExit('%s: first line is not a comment' % t)
            open(p, 'w', newline='').write('#include "StdAfx.h"' + ('\r' if first.endswith('\r') else '') + '\n' + rest)
    for t, old, new in subs:
        p = os.path.join(SCRATCH, os.path.basename(t))
        src = open(p, newline='').read()
        o, n = open(old, newline='').read(), open(new, newline='').read()
        if '\r\n' in src:
            o = o.replace('\r\n', '\n').replace('\n', '\r\n')
            n = n.replace('\r\n', '\n').replace('\n', '\r\n')
        if o not in src:
            raise SystemExit('--sub: text of %s not found in %s' % (old, t))
        open(p, 'w', newline='').write(src.replace(o, n))
    json.dump(cfg, open(os.path.join(SCRATCH, 'build.json'), 'w'), indent=1)
    os.makedirs(TMP, exist_ok=True)
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=os.path.join(TMP, 'rep'))
    total = 0
    for t in tus:
        r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'),
                            os.path.join(SCRATCH, os.path.basename(t))] + (['--show'] if show else []),
                           capture_output=True, text=True, env=env)
        out = r.stdout + r.stderr
        if show:   # the listing of ADDR (sh3match --show), differing lines only
            blk, on = [], False
            for ln in out.splitlines():
                if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST'):
                    on = ln[6:14] == show and not ln.startswith('MATCH')
                elif on and ('!=' in ln or ln.startswith('      ')):
                    blk.append(ln[:150])
            print('\n'.join(blk[:int(os.environ.get('MP7_LINES', '60'))]))
        m = re.search(r'(\d+)/(\d+) annotated', out)
        print('%s: %s' % (os.path.basename(t), m.group(0) if m else 'FAILED'))
        if m:
            total += int(m.group(1))
        else:
            print(out[-2000:])
        for ln in out.splitlines():
            if (show and ln[6:14] == show) or (not show and not ln.startswith('MATCH') and ln[:4] in ('DIFF', 'STUB', 'CONS', 'MISS')):
                print('   ', ln)
    print('total MATCH', total)
    shutil.rmtree(os.path.join(TMP, 'rep'), ignore_errors=True)
    if not keep:
        shutil.rmtree(os.path.dirname(SCRATCH), ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
