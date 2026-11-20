"""Multiplayer.act probe helper: try source variants of one function in a scratch copy of a TU.

Usage: python re/tools/mp3_probe.py TU.cpp VARIANTS.py [--show ADDR]

VARIANTS.py defines OLD (the exact text of the function in TU.cpp) and VARIANTS (a list of
replacement texts).  For each variant the TU is copied to <project>/_scratch/ (with a build.json
whose includes are re-rooted one level down, same flags), the text is replaced, sh3match runs
with its report sent to E:\\SH3\\build\\tmp_mp3, and the MATCH/DIFF line of ADDR (or every DIFF
line) is printed.  The live tree is never touched.
"""
import json
import os
import re
import shutil
import subprocess
import sys

TMP = r'E:\SH3\build\tmp_mp3'


CRLF, LF = chr(13) + chr(10), chr(10)


def main(argv):
    tu, var = argv[0], argv[1]
    addr = argv[argv.index('--show') + 1].lower().replace('0x', '') if '--show' in argv else None
    ns = {}
    exec(open(var).read(), ns)
    tu = os.path.abspath(tu)
    proj = os.path.dirname(tu)
    while not os.path.exists(os.path.join(proj, 'build.json')):
        proj = os.path.dirname(proj)
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    if os.path.basename(os.path.dirname(proj)) == 'Multiplayer':
        # nested library project (GameService): a sibling scratch project of the same depth keeps
        # the include paths and __FILE__ (.\Source\X.cpp) unchanged
        scratch = os.path.join(os.path.dirname(proj), '_scratch')
        shutil.rmtree(scratch, ignore_errors=True)
        shutil.copytree(proj, scratch)
    else:
        scratch = os.path.join(proj, '_scratch')
        os.makedirs(scratch, exist_ok=True)
        cfg['includes'] = [('../' + i) if not os.path.isabs(i) else i for i in cfg.get('includes', [])] + ['..']
        for f in os.listdir(proj):
            if f.endswith('.h') or f == (cfg.get('pch') or {}).get('source'):   # + the PCH source (/Yc)
                shutil.copy(os.path.join(proj, f), scratch)
    json.dump(cfg, open(os.path.join(scratch, 'build.json'), 'w'), indent=1)
    dst = os.path.join(scratch, os.path.relpath(tu, proj))
    src = open(tu, newline='').read()
    if CRLF in src:
        ns['OLD'] = ns['OLD'].replace(CRLF, LF).replace(LF, CRLF)
        ns['VARIANTS'] = [v.replace(CRLF, LF).replace(LF, CRLF) for v in ns['VARIANTS']]
    if ns['OLD'] not in src:
        raise SystemExit('OLD text not found')
    env = dict(os.environ, TEMP=TMP, TMP=TMP, SH3MATCH_REPORT_DIR=TMP)
    for k, v in enumerate(ns['VARIANTS']):
        open(dst, 'w', newline='').write(src.replace(ns['OLD'], v))
        r = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), 'sh3match.py'), dst],
                           capture_output=True, text=True, env=env)
        out = r.stdout + r.stderr
        lines = [l for l in out.splitlines() if (addr and l[6:14] == addr) or (not addr and l.startswith('DIFF'))]
        tot = re.search(r'(\d+/\d+) annotated', out)
        print('variant %d: %s' % (k, tot.group(1) if tot else 'compile failed'))
        for l in lines:
            print('   ', l)
        if not tot:
            print(out[-1500:])
    shutil.rmtree(scratch, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
