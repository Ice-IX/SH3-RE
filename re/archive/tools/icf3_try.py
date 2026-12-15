"""Relink a ss_scratch copy and summarise what matters for ICF experiments (docs/link710-icf.md).

  python re/tools/icf3_try.py <Project> <scratch name> [--all]

Prints the residue (relink.py differing bytes), the .reloc VirtualSize and block size of the
relink against the original (dead DIR32 fixups: 2 bytes each), and the icf_want_from_image audit
of the scratch build (wrong / undecided / order).  The relink goes to <scratch root>/<name>/_out
(ss_scratch.py).  Relinking experiment.
"""
import contextlib
import io
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ss_scratch  # noqa: E402
import icf_want_from_image as W  # noqa: E402


def reloc(path):
    """(.reloc section VirtualSize, base-relocation directory size) of a PE file, or (None, None)."""
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = struct.unpack_from('<H', d, pe + 20)[0]
    o = pe + 24 + opt
    for i in range(nsec):
        name = d[o + 40 * i:o + 40 * i + 8].rstrip(b'\0')
        if name == b'.reloc':
            vs = struct.unpack_from('<I', d, o + 40 * i + 8)[0]
            # data directory 5: base relocation table size (the blocks)
            dd = pe + 24 + 96 + 5 * 8
            return vs, struct.unpack_from('<I', d, dd + 4)[0]
    return None, None


def main(argv):
    project, name = argv[0], argv[1]
    var, layout = ss_scratch.LAYOUT[project]
    out = os.path.join(ss_scratch.ROOT, name, '_out')
    res = ss_scratch.relink(project, name, out)
    lname = os.path.splitext(os.path.basename(layout))[0]
    image = W.layout_image(lname)
    ours = [f for f in os.listdir(out) if f.lower().endswith(os.path.splitext(image)[1].lower())]
    ov, ob = reloc(image)
    nv, nb = reloc(os.path.join(out, ours[0])) if ours else (None, None)
    print('residue %s' % res)
    print('.reloc VirtualSize orig 0x%x ours 0x%x (dead DIR32 orig-ours %+d); blocks orig 0x%x ours 0x%x'
          % (ov, nv, (ov - nv) // 2, ob, nb))
    with contextlib.redirect_stdout(io.StringIO()):
        r = W.audit(lname, out)
    buf = io.StringIO()
    W.report(r, show_all='--all' in argv, out=buf)
    lines = buf.getvalue().splitlines()
    for ln in lines:
        if '--all' in argv or ln.startswith(('BAD', 'ORDER', '?', lname)) or ln.startswith('        '):
            print(ln)


if __name__ == '__main__':
    main(sys.argv[1:])
