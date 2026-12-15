"""ec.py FUNC --new OUR\\SH3Collisions.act [emucheck options...]: emucheck.py --image sh3collisions with the
static pairs of pairs.py (regenerated next to NEW when the map is newer) added as --name options.  Every P7
evidence run goes through this wrapper (docs/dll-rebuild/P7.md "Harness")."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.normpath(os.path.join(HERE, '..', '..', 'tools'))


def pair_args(new):
    mp = os.path.splitext(new)[0] + '.map'
    pf = os.path.splitext(new)[0] + '.pairs.txt'
    if not os.path.exists(pf) or os.path.getmtime(pf) < os.path.getmtime(mp):
        subprocess.run([sys.executable, os.path.join(HERE, 'pairs.py'), new, '--out', pf], check=True,
                       stdout=subprocess.DEVNULL)
    out = []
    for line in open(pf):
        line = line.split()
        if len(line) == 2:
            out += line
    return out


def map_addr(new, sym):
    """Our address of a map symbol (SYM or SYM+OFF)."""
    off = 0
    if '+' in sym:
        sym, o = sym.rsplit('+', 1)
        off = int(o, 0)
    for line in open(os.path.splitext(new)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym and ':' in p[0]:
            return int(p[2], 16) + off
    raise SystemExit('ec.py: %s not in our map' % sym)


def direct_callees(side, va):
    """in-image rel32 call / jmp targets outside the function at va (our extent rules: next named address)"""
    import capstone
    import re as re_
    end = side.extent(va)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for ins in md.disasm(side.pe.read(va, end - va) or b'', va):
        if ins.mnemonic == 'int3':
            break
        if ins.mnemonic in ('call', 'jmp') and re_.fullmatch(r'0x[0-9a-f]+', ins.op_str):
            t = int(ins.op_str, 16)
            if not va <= t < end and side.pe.is_code(t) and t not in out:
                out.append(t)
    return out


def follow_tree(func, new, depth, skip):
    """--follow ORIG=NEW pairs for every function reachable by direct calls from FUNC (to DEPTH levels) that has
    the same name on both sides (the original's names from the reports, ours from the map): LTCG gives such
    internal callees custom register conventions that differ between the two links (P8), so a caller is only
    comparable together with them."""
    import shutil
    import tempfile
    sys.path.insert(0, TOOLS)
    import emucheck as E
    import dll_recipes
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p8ft_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        nw = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        ova, nva, _, _ = E.find_function(func, orig, nw, 'sh3sim')
        pairs, seen = [], {ova}
        level = [(ova, nva)]
        for _ in range(depth):
            nxt = []
            for o, n in level:
                ours = {}
                for t in direct_callees(nw, n):
                    for nm in nw.pe.names.get(t, ()):
                        ours[nm] = t
                for t in direct_callees(orig, o):
                    if t in seen:
                        continue
                    nm = next((x for x in sorted(orig.pe.names.get(t, ())) if x in ours), None)
                    if nm is None or any(s in nm for s in skip):
                        continue
                    seen.add(t)
                    pairs.append((t, ours[nm], nm))
                    nxt.append((t, ours[nm]))
            level = nxt
        return pairs
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def main(argv):
    if argv[:1] == ['--argsfile']:      # (runcases.py: hand-made objects exceed the Windows command line)
        import json
        argv = json.load(open(argv[1])) + argv[2:]
    if '--host' in argv:        # (runcases' --host: run that function instead of FUNC)
        i = argv.index('--host')
        argv = [argv[i + 1]] + argv[1:i] + argv[i + 2:]
    new = argv[argv.index('--new') + 1]
    # --mapname NAME=ORIGVA,OURSYM[+OFF]: --name with our address taken from the current map
    while '--mapname' in argv:
        i = argv.index('--mapname')
        n, v = argv[i + 1].split('=', 1)
        o, s = v.split(',', 1)
        argv = argv[:i] + ['--name', '%s=%s,%08x' % (n, o, map_addr(new, s))] + argv[i + 2:]
    # --followmap ORIGVA=OURSYM: --follow with our address taken from the current map
    while '--followmap' in argv:
        i = argv.index('--followmap')
        o, s = argv[i + 1].split('=', 1)
        argv = argv[:i] + ['--follow', '%s=%08x' % (o, map_addr(new, s))] + argv[i + 2:]
    # --regmap NEWREG=ORIGREG (P8): an LTCG custom register convention of the function under test that names
    # its register inputs differently on the two sides (ToScene: the SSimPos in edx in the original, in ecx
    # in ours).  Our side's NEWREG gets the value the original side's ORIGREG has; repeat for a permutation.
    # ORIGREG may be argN: the original's stack argument N (an LTCG convention that passes `this` on the
    # stack where ours takes ecx).  --esp-delta D: the original pops D bytes more than ours (that `this`
    # argument); our esp after the return is compared as if it had popped them too.
    regmap = []
    while '--regmap' in argv:
        i = argv.index('--regmap')
        n, o = argv[i + 1].lower().split('=', 1)
        regmap.append((n, o))
        argv = argv[:i] + argv[i + 2:]
    esp_delta = 0
    if '--esp-delta' in argv:
        i = argv.index('--esp-delta')
        esp_delta = int(argv[i + 1], 0)
        argv = argv[:i] + argv[i + 2:]
    # --follow-tree DEPTH [--no-follow SUBSTR ...]: follow_tree() above
    skip = []
    while '--no-follow' in argv:
        i = argv.index('--no-follow')
        skip.append(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    if '--follow-tree' in argv:
        i = argv.index('--follow-tree')
        depth = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
        for o, n, nm in follow_tree(argv[0], new, depth, skip):
            print('  follow-tree: %s original 0x%08x, new 0x%08x' % (nm, o, n))
            argv += ['--follow', '%08x=%08x' % (o, n)]
    cmd = [sys.executable, os.path.join(TOOLS, 'emucheck.py')] + argv
    if '--image' not in argv:
        cmd += ['--image', 'sh3sim']
    if '--dlls' not in argv:       # build_dll.py puts our Kernel / property / ... builds in OUT\deps
        cmd += ['--dlls', os.path.join(os.path.dirname(os.path.abspath(new)), 'deps')]
    cmd += pair_args(new)
    sys.path.insert(0, TOOLS)          # emucheck in this process (no command-line length limit)
    import emucheck
    if regmap:
        real = emucheck.emulate

        def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
            if side.label == 'new':
                src = dict(regs)
                regs = dict(regs)
                for n, o in regmap:
                    regs[n] = args[int(o[3:])] if o.startswith('arg') else src[o]
            return real(side, fn_va, fn_end, regs, args, seed, case, opts)
        emucheck.emulate = emulate
    if esp_delta:
        real_cmp = emucheck.compare

        def compare(t, ra, rb, ret_kind, ftol):
            if rb.get('regs'):
                rb = dict(rb, regs=dict(rb['regs'], esp=rb['regs']['esp'] + esp_delta))
            return real_cmp(t, ra, rb, ret_kind, ftol)
        emucheck.compare = compare
    return emucheck.main(cmd[2:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
