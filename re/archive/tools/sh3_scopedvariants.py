"""sh3_scopedvariants.py <TU.cpp> <symbol-substring> <addr> <variants.py> [--frame] (worker AO)

Like sh3_multivariants.py, but each replacement applies to the FIRST occurrence of `old`
after the anchor text ANCHOR (defined in variants.py, e.g. "void CPageUboat::ShowBoatType(").
So common code lines that occur in several functions can be replaced in one function only.
variants.py defines ANCHOR and VARIANTS = {name: [(old, new), ...]}.  Line endings of old/new
are adapted to the file.  With --frame, also prints the frame order (sh3_frame.py).
The TU is restored afterwards.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    frame = '--frame' in argv
    argv = [a for a in argv if a != '--frame']
    cpp, sym, addr, vfile = argv
    ns = {}
    exec(open(vfile, encoding='latin1').read(), ns)
    orig = open(cpp, encoding='latin1', newline='').read()
    crlf = '\r\n' in orig

    def fix(t):
        return t.replace('\r\n', '\n').replace('\n', '\r\n') if crlf else t

    anchor = fix(ns['ANCHOR'])
    base = orig.find(anchor)
    assert base >= 0, 'anchor not found'
    try:
        for name, reps in ns['VARIANTS'].items():
            text = orig
            ok = True
            for old, new in reps:
                old, new = fix(old), fix(new)
                k = text.find(old, base)
                if k < 0:
                    print('%-24s OLD not found after anchor: %r' % (name, old[:60]))
                    ok = False
                    break
                text = text[:k] + new + text[k + len(old):]
            if not ok:
                continue
            with open(cpp, 'w', encoding='latin1', newline='') as f:
                f.write(text)
            r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_symdiff.py'), cpp, sym, addr],
                               capture_output=True, text=True)
            first = (r.stdout.splitlines() or [r.stderr.strip()[-300:]])[0]
            r2 = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_regdiff.py'), cpp, sym, addr, '--regs'],
                                capture_output=True, text=True)
            second = (r2.stdout.splitlines() or [''])[0].split(': ', 1)[-1]
            print('%-24s %s | regs: %s' % (name, first.split(' ', 3)[-1], second))
            if frame:
                r3 = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_frame.py'), cpp, sym],
                                    capture_output=True, text=True)
                print('    frame: ' + ' '.join(l.split()[-1] + l.split()[0] for l in r3.stdout.splitlines() if l.strip()))
            sys.stdout.flush()
    finally:
        with open(cpp, 'w', encoding='latin1', newline='') as f:
            f.write(orig)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
