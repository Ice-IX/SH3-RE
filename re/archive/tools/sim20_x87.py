r"""SH3Sim.act: sweep the non-MATCH functions for the patterns of codegen-recipes items 13 and 32.

One ltcgmatch --keep run over sim8_lm's TU list (SH3SIM_SRC selects a scratch tree), then for every
DIFF/STUB of the reports (or of the TUs given) it counts, in the original and in ours:
  * pop  : `fstp st(0)` (item 32: a scalar kept on the x87 stack and popped -> a `double` in the source);
  * lea  : `lea r, [r2 + abs32]` with an image address in the displacement (item 13: a record of a
           global array indexed through a local alias, `T *a = g_arr; a[i].f`);
  * addi : `add r, abs32` with an image address (the in-place form of the same address).
Rows whose counts differ are printed.  Original extents: up to the next annotated address of any
report, without trailing int3.

Usage: python re/tools/sim20_x87.py [X.cpp ...] [--all] [--dis ADDR]
"""
import glob
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sim8_lm  # noqa: E402
from image import Image  # noqa: E402

ORIGINAL = r'E:\SH3\vanilla\steam\SH3Sim.act'
LO, HI = 0x10000000, 0x10050000


def counts(code, base):
    """(pop, lea, addi) counts of the module docstring's three patterns in code at base."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    pop = lea = addi = 0
    for i in md.disasm(code, base):
        if i.mnemonic == 'fstp' and i.op_str == 'st(0)':
            pop += 1
        elif i.mnemonic == 'lea':
            m = re.search(r'\[e\w\w \+ (0x[0-9a-f]+)\]', i.op_str)
            if m and LO <= int(m.group(1), 16) < HI:
                lea += 1
        elif i.mnemonic == 'add':
            m = re.match(r'e\w\w, (0x[0-9a-f]+)$', i.op_str)
            if m and LO <= int(m.group(1), 16) < HI:
                addi += 1
    return pop, lea, addi


def dis(code, base):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return ['%08x %s %s' % (i.address, i.mnemonic, i.op_str) for i in md.disasm(code, base)]


def main(argv):
    show_all = '--all' in argv
    want = None
    if '--dis' in argv:
        want = int(argv[argv.index('--dis') + 1], 16)
    tus = sim8_lm.tus([])
    sel = [a for a in argv if a.endswith('.cpp')]
    r = subprocess.run([sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + tus + ['--keep'],
                       cwd=sim8_lm.SRC, capture_output=True, text=True)
    m = re.search(r'scratch build kept in (.*)', r.stdout)
    if not m:
        print(r.stdout[-2000:], r.stderr[-2000:])
        return 1
    work = m.group(1).strip()
    try:
        scr = Image(os.path.join(work, 'ltcg.dll'))
        img = Image(ORIGINAL)
        rel = os.path.relpath(sim8_lm.SRC, r'E:\SH3\src\silenthunter_root')
        rep_dir = os.path.normpath(os.path.join(r'E:\SH3\re\progress\sh3sim', rel))
        funcs = []
        for f in glob.glob(os.path.join(rep_dir, '*.ltcg.json')):
            tu = os.path.basename(f)[:-len('.ltcg.json')]
            for fn in json.load(open(f))['functions']:
                funcs.append((int(fn['address'], 16), tu, fn))
        starts = sorted(set(a for a, t, f in funcs))
        for addr, tu, fn in sorted(funcs, key=lambda x: x[0]):
            if sel and tu + '.cpp' not in sel:
                continue
            if fn['status'] == 'MATCH' and want is None:
                continue
            k = starts.index(addr)
            end = starts[k + 1] if k + 1 < len(starts) else addr + 0x100
            orig = img.read(addr, end - addr)
            while orig and orig[-1] == 0xcc:
                orig = orig[:-1]
            ours = scr.read(int(fn['generated'], 16), fn['size']) if fn.get('generated') else b''
            if want is not None:
                if addr == want:
                    a, b = dis(ours, 0), dis(orig, 0)
                    for x in range(max(len(a), len(b))):
                        print('%-60s | %s' % (a[x][9:] if x < len(a) else '', b[x][9:] if x < len(b) else ''))
                continue
            co, cg = counts(orig, addr), counts(ours, 0x10100000)
            if show_all or co != cg:
                print('%-14s %08x %-5s %5d/%5d pop %d/%d lea %d/%d add %d/%d  %s' % (
                    tu, addr, fn['kind'], len(ours), len(orig), cg[0], co[0], cg[1], co[1], cg[2], co[2],
                    fn['symbol'][:60]))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
