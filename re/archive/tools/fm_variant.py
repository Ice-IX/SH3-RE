r"""Try source variants of one function in a FileManager TU (FM-B helper).

Usage: fm_variant.py <TU.cpp> <addr-hex | symbol-substring:addr-hex> <variants.py>

With symbol-substring:addr the named compiled function is compared directly (byte
diffs outside relocations), bypassing sh3match's binding.

<variants.py> defines VARIANTS = [(label, [(old, new), ...]), ...].  For every variant
the TU is copied next to the original (same directory, so build.json and includes
apply), the replacements are applied, sh3match runs on the copy, and the status line
of <addr> is printed.  The copy is removed afterwards; the original file is untouched.
Set FMV_SHOW=<label> to also print the differing lines of that variant.
Note: the scratch copy (_fmvar_<pid>.cpp) briefly lives in the live project directory.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
STATUS = re.compile(r'(MATCH|DIFF) +([0-9a-f]{8}) ')


def run(cpp, addr, label, reps):
    """Apply one variant to a temporary copy of cpp, sh3match it and print addr's status line."""
    src = open(cpp, encoding='latin1').read()
    for old, new in reps:
        if old not in src:
            print('%-30s replacement not found: %r' % (label, old[:60]))
            return
        src = src.replace(old, new, 1)
    tmp = os.path.join(os.path.dirname(cpp), '_fmvar_%d.cpp' % os.getpid())
    with open(tmp, 'w', encoding='latin1') as f:
        f.write(src)
    show = os.environ.get('FMV_SHOW') == label
    try:
        r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), tmp] + (['--show'] if show else []),
                           capture_output=True, text=True)
    finally:
        os.remove(tmp)
    lines = r.stdout.splitlines()
    idx = [i for i, ln in enumerate(lines) if (STATUS.match(ln) and int(STATUS.match(ln).group(2), 16) == addr)]
    print('%-30s %s' % (label, lines[idx[0]] if idx else (r.stdout + r.stderr)[-300:]))
    if show and idx:
        i = idx[0] + 1
        while i < len(lines) and not STATUS.match(lines[i]):
            if '!=' in lines[i] or 'reloc' in lines[i]:
                print('   ' + lines[i])
            i += 1


def run_sym(cpp, sym, addr, label, reps):
    """Compare compiled function <sym> with <addr> directly (no sh3match binding):
    number of differing bytes outside relocated fields."""
    import tempfile
    import sh3match as sm
    from coff import CoffObject
    from image import Image
    src = open(cpp, encoding='latin1').read()
    for old, new in reps:
        if old not in src:
            print('%-30s replacement not found: %r' % (label, old[:60]))
            return
        src = src.replace(old, new, 1)
    tmp = os.path.join(os.path.dirname(cpp), '_fmvar_%d.cpp' % os.getpid())
    with open(tmp, 'w', encoding='latin1') as f:
        f.write(src)
    proj, cfg = sm.find_build_json(cpp)
    out = os.path.join(tempfile.gettempdir(), 'fmvar_%d.obj' % os.getpid())
    try:
        sm.compile_tu(tmp, proj, cfg, out)
    finally:
        os.remove(tmp)
    obj = CoffObject.load(out)
    os.remove(out)
    funcs = [(n, sec) for n, sec in sm.compiled_functions(obj) if sym in n]
    if not funcs:
        print('%-30s no function %r' % (label, sym))
        return
    sec = funcs[0][1]
    orig = Image(sm.IMAGES[cfg['image']]).read(addr, len(sec.data))
    mask = set()
    for r in sec.relocs:
        mask.update(range(r.offset, r.offset + 4))
    nd = sum(1 for i in range(len(sec.data)) if i not in mask and sec.data[i] != orig[i])
    import difflib
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    ours = ['%s %s' % (i.mnemonic, i.op_str) for i in md.disasm(bytes(sec.data), 0)]
    theirs = ['%s %s' % (i.mnemonic, i.op_str) for i in md.disasm(bytes(orig), 0)]
    sm_ = difflib.SequenceMatcher(None, ours, theirs, autojunk=False)
    same = sum(b.size for b in sm_.get_matching_blocks())
    print('%-30s %d bytes, %d differing bytes, %d/%d instructions in common' % (
        label, len(sec.data), nd, same, len(ours)))


def main(argv):
    cpp, target, vfile = argv[0], argv[1], argv[2]
    ns = {}
    exec(open(vfile).read(), ns)
    for label, reps in ns['VARIANTS']:
        if ':' in target:      # SYMBOL-SUBSTRING:ADDR
            sym, addr = target.rsplit(':', 1)
            run_sym(cpp, sym, int(addr, 16), label, reps)
        else:
            run(cpp, int(target, 16), label, reps)


if __name__ == '__main__':
    main(sys.argv[1:])
