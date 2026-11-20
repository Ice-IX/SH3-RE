"""SH3Collisions status (eighth pass helper): sh3match per TU, the hybrid relink (splice count,
residue) and the from-source link (residue, file size, .text size).

    python re/tools/col5_status.py [--no-hybrid] [--no-src] [--no-match]

Outputs go to a temporary directory under $RELINK_TMP (default E:\\SH3\\build\\relink\\tmp;
tests/relinktmp.py), removed at exit.
"""
import io
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))


def run_link(layout, prefix):
    """Relink re/layouts/<layout> into a fresh temp dir; returns (captured stdout, image path)."""
    import relink
    import relinktmp
    out = relinktmp.mkdtemp(prefix)
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        relink.main([os.path.join(RE, 'layouts', layout), '--out', out])
    finally:
        sys.stdout = old
    return buf.getvalue(), os.path.join(out, 'SH3Collisions.act')


def main(argv):
    if '--no-match' not in argv:
        sys.path.insert(0, os.path.join(RE, 'layouts'))
        import sh3collisions
        total = n = 0
        proj = os.path.join(os.path.dirname(RE), 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Collisions')
        for tu in sh3collisions.SPLICE_TUS:
            tu = os.path.join(proj, tu)
            out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            if not m:
                print('NO RESULT', tu)
                continue
            print('%-28s %s/%s' % (os.path.basename(tu), m.group(1), m.group(2)))
            total += int(m.group(1))
            n += int(m.group(2))
        print('sh3match total %d/%d' % (total, n))
    if '--no-hybrid' not in argv:
        log, _ = run_link('sh3collisions.py', 'col5_hybrid_')
        m = re.search(r'es_splice: (\d+) functions spliced', log)
        d = re.search(r'(\d+) differing bytes', log)
        print('hybrid: spliced %s, residue %s' % (m and m.group(1), d and d.group(1)))
    if '--no-src' not in argv:
        log, path = run_link('sh3collisions_src.py', 'col5_src_')
        d = re.search(r'(\d+) differing bytes', log)
        err = [l for l in log.splitlines() if 'error' in l.lower()][:5]
        if os.path.exists(path):
            import pefile
            pe = pefile.PE(path)
            text = pe.sections[0].Misc_VirtualSize
            print('from-source: residue %s, size %d, .text 0x%x' % (d and d.group(1), os.path.getsize(path), text))
            pe.close()
        else:
            print('from-source link FAILED', err)


if __name__ == '__main__':
    main(sys.argv[1:])
