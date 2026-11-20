"""LipsSync.act helper: try source variants of one function and report how close it is.

Usage: python ls_try.py <TU.cpp> <addr-hex> <variants.py> [symbol-substring]
variants.py defines OLD (text in the TU) and VARIANTS (list of replacement texts).  Each variant
is substituted and compiled; without a symbol, sh3match's verdict line for <addr> is printed;
with a symbol, that compiled function is compared directly with the original at <addr>
(relocated fields masked: number of differing bytes and the size).  The file is restored.
"""
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
IMAGE = r'E:\SH3\vanilla\steam\LipsSync.act'
PCH_USERS = {'LipsSync.cpp'}        # compiled /YuStdAfx.h by layouts/lipssync.py


def run(tu, addr):
    """sh3match --show on tu: the verdict line of addr plus the TU total."""
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), tu, '--show'],
                         capture_output=True, text=True).stdout
    lines = out.splitlines()
    res = [l for l in lines if re.match(r'(MATCH|DIFF|STUB|MISSING)\s+%s' % addr.lower(), l)]
    tot = [l for l in lines if 'annotated functions match' in l]
    return (res[0] if res else '?') + '  | ' + (tot[0].split(':')[-1].strip() if tot else '')


def direct(tu, addr, sub):
    """Compile tu (with the PCH where layouts/lipssync.py uses one) and compare the function
    whose symbol contains sub with the original at addr; returns a one-line verdict."""
    import sh3match
    from coff import CoffObject
    import pefile
    proj = os.path.dirname(os.path.abspath(tu))
    cfg = json.load(open(os.path.join(proj, 'build.json')))
    tmp = tempfile.mkdtemp(prefix='lstry_', dir=os.environ.get('TEMP'))
    out = os.path.join(tmp, 'tu.obj')
    try:
        if os.path.basename(tu) in PCH_USERS:     # as layouts/lipssync.py: /Yu StdAfx.h
            pch = os.path.join(tmp, 'p.pch')
            c2 = dict(cfg)
            c2['flags'] += ' /YcStdAfx.h /Fp' + pch
            sh3match.compile_tu(os.path.join(proj, 'StdAfx.cpp'), proj, c2, os.path.join(tmp, 'StdAfx.obj'))
            cfg = dict(cfg)
            cfg['flags'] += ' /YuStdAfx.h /Fp' + pch
        sh3match.compile_tu(os.path.abspath(tu), proj, cfg, out)
    except SystemExit:
        return 'compile failed'
    obj = CoffObject.load(out)
    cands = [(n, s) for n, s in sh3match.compiled_functions(obj) if sub in n]
    if not cands:
        return 'no symbol ' + sub
    name, sec = cands[0]
    ours = bytearray(sec.data)
    mask = set()
    for r in getattr(sec, 'relocs', []) or []:
        off = r.offset if hasattr(r, 'offset') else r[0]
        mask.update(range(off, off + 4))
    pe = pefile.PE(IMAGE, fast_load=True)
    mm = pe.get_memory_mapped_image()
    a = int(addr, 16) - 0x10000000
    theirs = mm[a:a + len(ours)]
    nd = sum(1 for i in range(len(ours)) if i not in mask and ours[i] != theirs[i])
    # instruction-level similarity (operands with addresses blanked), insensitive to shifts
    import capstone
    import difflib
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    ins = lambda b: [re.sub(r'0x[0-9a-f]+', 'N', i.mnemonic + ' ' + i.op_str) for i in md.disasm(bytes(b), 0)]
    sim = difflib.SequenceMatcher(None, ins(ours), ins(mm[a:a + len(ours) + 16])[:len(ins(ours)) + 2]).ratio()
    return '%s: %d differing bytes of %d, insn sim %.3f%s' % (name, nd, len(ours), sim, '  SAME' if nd == 0 else '')


def main(argv):
    tu, addr, vf = argv[0], argv[1].lower().replace('0x', ''), argv[2]
    sub = argv[3] if len(argv) > 3 else None
    ns = {}
    exec(open(vf).read(), ns)
    src = open(tu, encoding='latin1').read()
    if ns['OLD'] not in src:
        raise SystemExit('OLD text not found')
    try:
        for i, v in enumerate(ns['VARIANTS']):
            open(tu, 'w', encoding='latin1').write(src.replace(ns['OLD'], v, 1))
            print(i, direct(tu, addr, sub) if sub else run(tu, addr))
    finally:
        open(tu, 'w', encoding='latin1').write(src)


if __name__ == '__main__':
    main(sys.argv[1:])
