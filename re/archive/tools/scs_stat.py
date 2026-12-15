"""From-source link statistics for SH3Controllers / Sound (docs/sh3controllers.md, sound.md):
links re/layouts/<plugin>_src.py into a scratch dir and prints the section virtual sizes, the file
size and the residue (differing bytes at the same file position plus the length difference).

    python re/tools/scs_stat.py sh3controllers|sound [--keep DIR] [--layout PATH] [-v]

SC4_PROJECT / SOUND_PROJECT (scratch copies) are honoured by the layouts themselves.
"""
import io
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))

PLUGINS = {
    'sh3controllers': ('sh3controllers_src.py', r'E:\SH3\vanilla\steam\SH3Controllers.act', 'SH3Controllers.act'),
    'sound': ('sound_src.py', r'E:\SH3\vanilla\steam\Sound.act', 'Sound.act'),
}


def main(argv):
    import relink
    import relinktmp
    import pefile
    layout, original, name = PLUGINS[argv[0]]
    if '--layout' in argv:                      # a scratch copy of the layout
        layout = argv[argv.index('--layout') + 1]
    keep = argv[argv.index('--keep') + 1] if '--keep' in argv else None
    out = keep or relinktmp.mkdtemp('scs_stat_')
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        rc = relink.main([os.path.join(RE, 'layouts', layout), '--out', out])
    finally:
        sys.stdout = old
    path = os.path.join(out, name)
    if not os.path.exists(path):
        print(buf.getvalue()[-3000:])
        print('link failed rc=%s' % rc)
        return 1
    a = open(original, 'rb').read()
    b = open(path, 'rb').read()
    n = min(len(a), len(b))
    diffs = sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))
    pa, pb = pefile.PE(data=a), pefile.PE(data=b)
    for sa in pa.sections:
        sname = sa.Name.rstrip(b'\0').decode()
        sb = [s for s in pb.sections if s.Name == sa.Name]
        vb = hex(sb[0].Misc_VirtualSize) if sb else '-'
        print('%-8s orig %-8s src %s' % (sname, hex(sa.Misc_VirtualSize), vb))
    imps_a = {(e.dll, i.name) for e in pa.DIRECTORY_ENTRY_IMPORT for i in e.imports}
    imps_b = {(e.dll, i.name) for e in pb.DIRECTORY_ENTRY_IMPORT for i in e.imports}
    miss = sorted(imps_a - imps_b)
    print('imports missing %d, extra %d' % (len(miss), len(imps_b - imps_a)))
    if '-v' in argv:
        for d, i in miss:
            print('  missing %s %s' % (d.decode(), i.decode() if i else i))
        for d, i in sorted(imps_b - imps_a):
            print('  extra %s %s' % (d.decode(), i.decode() if i else i))
    print('size %d (orig %d)  residue %d' % (len(b), len(a), diffs))
    if not keep:
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
