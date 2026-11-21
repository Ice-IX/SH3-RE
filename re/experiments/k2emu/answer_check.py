"""answer_check.py [--new OUT\\Kernel.dll]: the control-flow check of cEngAnswer::Answer (0x100078a0) for
docs/dll-rebuild/K2.md.  Runs kernel_audit.py --sbs on the function, then
  * every paired direct branch must target the instruction paired with the original's target; the
    branches into the original's shared IsKindOf(0x12) tail (0x16e5/0x16e6/0x16eb) are listed apart
    (ours places that tail at the end; it was read by hand);
  * every entry of the six jump tables must map to the paired case target.
Exit 1 on any other mismatch.
"""
import argparse
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', 'tools')
sys.path.insert(0, TOOLS)
import check_dll  # noqa: E402
import toolpaths  # noqa: E402

ORIG_VA = 0x100078a0
SYM = '?Answer@cEngAnswer@@UAEHHHH@Z'
TABLES = [(0x1a64, 14), (0x1a9c, 4), (0x1aac, 4), (0x1abc, 8), (0x1adc, 8), (0x1afc, 12)]  # original offsets
TAIL = {0x16e5, 0x16e6, 0x16eb}


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--new', default=os.path.join(toolpaths.BUILD, 'kernel', 'Kernel.dll'))
    a = ap.parse_args(argv)
    sbs = subprocess.run([sys.executable, os.path.join(TOOLS, 'kernel_audit.py'), a.new, '--only', '%08x' % ORIG_VA,
                          '--sbs'], capture_output=True, text=True).stdout
    pair, rows = {}, []
    for line in sbs.splitlines():
        m = re.match(r'^([* ])\s*([0-9a-f]+) (.*?)\|\s*([0-9a-f]+) (.*)$', line)
        if m:
            o, n = int(m.group(2), 16), int(m.group(4), 16)
            pair[o] = n
            rows.append((o, m.group(3).strip(), n, m.group(5).strip()))
    bad = checked = tail = 0
    for o, x, n, y in rows:
        tx = re.search(r'\+0x([0-9a-f]+)$', x)
        ty = re.search(r'\+0x([0-9a-f]+)$', y)
        if x.split()[0].startswith('j') and y.split()[0].startswith('j') and tx and ty and 'ptr' not in x:
            checked += 1
            if x.split()[0] == y.split()[0] and pair.get(int(tx.group(1), 16)) == int(ty.group(1), 16):
                continue
            if int(tx.group(1), 16) in TAIL:
                tail += 1
                print('tail  %x %s | %x %s' % (o, x, n, y))
            else:
                bad += 1
                print('DIFF  %x %s | %x %s' % (o, x, n, y))
    orig = check_dll.PE(os.path.join(toolpaths.VANILLA, 'steam', 'Kernel.dll'))
    new = check_dll.PE(a.new)
    nva = next(v for v, s in check_dll.read_map(os.path.splitext(a.new)[0] + '.map') if s == SYM)
    # our tables: the operand of each `jmp dword ptr[reg*4 + table]` paired with the original's
    jt = {}
    for o, x, n, y in rows:
        mx = re.search(r'jmp dword ptr\[e.x\*4 \+ \+0x([0-9a-f]+)\]', x)
        my = re.search(r'jmp dword ptr\[e.x\*4 \+ \+0x([0-9a-f]+)\]', y)
        if mx and my:
            jt[int(mx.group(1), 16)] = int(my.group(1), 16)
    entries = 0
    for oo, cnt in TABLES:
        no = jt.get(oo)
        if no is None:
            bad += 1
            print('DIFF  jump table +%x not paired' % oo)
            continue
        for i in range(cnt):
            to = struct.unpack('<I', orig.read(ORIG_VA + oo + 4 * i, 4))[0] - ORIG_VA
            tn = struct.unpack('<I', new.read(nva + no + 4 * i, 4))[0] - nva
            entries += 1
            if pair.get(to) != tn:
                bad += 1
                print('DIFF  table +%x case %d: original +%x, ours +%x' % (oo, i, to, tn))
    print('branches checked %d (%d into the shared tail), jump-table entries %d, other mismatches %d' % (
        checked, tail, entries, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
