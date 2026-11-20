"""Multiplayer.act (fifteenth pass): the from-source link (layouts/multiplayer_src.py) of the live tree or of the
mp15_work scratch copy, with a one-screen summary: size, residue, section sizes, Rich Import0, XCU slots, the
plan's placeholder/alias/blob-define counts and the imports that are not the original's.

Usage: python re/tools/mp15_src.py [--scratch] [--out DIR] [--keep]
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
SCRATCH = r'E:\SH3\build\mp15s\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp15'
ORIGINAL = r'E:\SH3\vanilla\steam\Multiplayer.act'


def main(argv):
    out = os.path.join(TMP, 'srcout')
    if '--out' in argv:
        out = argv[argv.index('--out') + 1]
    env = dict(os.environ, TEMP=TMP, TMP=TMP)
    if '--scratch' in argv:
        env['MULTIPLAYER_PROJECT'] = SCRATCH
    shutil.rmtree(out, ignore_errors=True)
    r = subprocess.run([sys.executable, os.path.join(HERE, 'relink.py'), os.path.join(RE, 'layouts', 'multiplayer_src.py'),
                        '--out', out], capture_output=True, text=True, env=env)
    log = r.stdout + r.stderr
    exe = os.path.join(out, 'Multiplayer.act')
    if not os.path.exists(exe):
        print(log[-4000:])
        return 1
    for ln in log.splitlines():
        if 'differing bytes' in ln or 'size differs' in ln:
            print(ln)
    import pefile
    a, b = pefile.PE(ORIGINAL), pefile.PE(exe)
    for sa, sb in zip(a.sections, b.sections):
        print('  %-8s orig 0x%05x new 0x%05x' % (sa.Name.rstrip(b'\0').decode(), sa.Misc_VirtualSize, sb.Misc_VirtualSize))
    rb = b.parse_rich_header()['values']
    print('  Import0', dict(zip(rb[0::2], rb[1::2])).get(0x10000))
    extra, missing = [], []
    for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
        ia = set(i.name for i in da.imports)
        ib = set(i.name for i in db.imports)
        extra += ['%s!%s' % (db.dll.decode(), (x or b'?').decode()) for x in ib - ia]
        missing += ['%s!%s' % (da.dll.decode(), (x or b'?').decode()) for x in ia - ib]
    print('  extra imports', extra)
    print('  missing imports', missing)
    text = open(os.path.join(out, 'Multiplayer.map'), encoding='latin1').read()
    va = {n: int(v, 16) for n, v in re.findall(r'\s(___xc_[az])\s+([0-9a-f]{8})', text)}
    print('  XCU slots', (va['___xc_z'] - va['___xc_a']) // 4 - 2)
    p = json.load(open(os.path.join(out, 'mpsrc_plan.json')))
    fill = p['fill']
    print('  placeholders %d (code/data with address %d, no address %d), aliases %d, blob defines %d' % (
        len(fill), sum(1 for v in fill.values() if v), sum(1 for v in fill.values() if not v), len(p['alias']),
        len(p['blob_defines'])))
    if '--keep' not in argv:
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
