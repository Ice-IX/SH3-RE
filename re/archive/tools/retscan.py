r"""Return-value scan of the non-matching functions of any image (SH3Collisions size pass, 2026-11-09).

Usage: retscan.py IMAGE [TU.cpp ...] [-v]

The byte matchers cannot see a wrong constant return value inside a function that does not match
anyway (`return false;` where the original has `mov al, 1`): sh3_audit's immediates miss it because
`xor al, al` has no immediate.  For every annotated, non-MATCH function of the image's TUs (default:
every TU with a progress report; run sh3match first) this compiles the TU, disassembles our copy and
the original (extent as literal_scan), and collects the *kinds of constant return values*:
for each `ret`, the epilogue (pops, add esp, leave) is skipped and every path into it (fall-through,
jumps into the epilogue) is followed back to the instruction that last wrote al/ax/eax (or loaded
st0 for fldz/fld1).  Kinds: `0`, `1`, `-1`, other immediates by value, `f0`/`f1` (fldz/fld1);
anything else is not constant and ignored.  A function is reported when the *set* of kinds differs
(sets, not counts, so that tail duplication does not count).  A triage list: read each hit.
"""
import argparse
import bisect
import re
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import capstone  # noqa: E402

RETREG = ('al', 'ax', 'eax')
EPILOGUE = ('pop', 'leave')
STOP = ('jmp', 'ret', 'call', 'int3')
# a void function's mangled name: `@@` + access/convention letters + `X` (QAEX, UAEX, SAX, YAX, YGX, ...)
VOID = re.compile(r'@@(?:[A-Z]A[AEGI]?|Y[AGI])X')


def disasm(code, base=0):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [(i.address, i.mnemonic, i.op_str, i.size) for i in md.disasm(bytes(code), base)]


def _writer_kind(mn, ops, relocated=False):
    """None: does not write the return register; 'var': writes it with a non-constant; else the kind."""
    if mn in ('fldz', 'fld1'):
        return 'f0' if mn == 'fldz' else 'f1'
    if mn.startswith('fld') or mn.startswith('fild'):
        return 'var'
    first = ops.split(',')[0].strip()
    if first not in RETREG or mn in ('cmp', 'test', 'push'):
        return None
    if mn == 'xor' and ops.replace(' ', '') in ('al,al', 'ax,ax', 'eax,eax'):
        return '0'
    if mn == 'or' and ops.split(',')[1].strip() in ('0xffffffff', '-1'):
        return '-1'
    if mn == 'mov':
        if relocated:                       # an address (our object's relocation field)
            return 'var'
        src = ops.split(',', 1)[1].strip()
        try:
            v = int(src, 0)
        except ValueError:
            return 'var'
        if first == 'al':
            v = v - 0x100 if v >= 0x80 else v
        elif first == 'eax':
            v = v - 0x100000000 if v >= 0x80000000 else v
        if abs(v) >= 0x10000:               # an address or a multiplier, not a return constant
            return 'var'
        return str(v)
    return 'var'


def _back(ins, i, relocs=(), limit=12):
    """Kind of the value the return register holds when control reaches index i (exclusive),
    following straight-line code backwards; None if unknown."""
    n = 0
    while i > 0 and n < limit:
        i -= 1
        n += 1
        a, mn, ops, size = ins[i]
        if mn in STOP or mn.startswith('j'):
            return None if mn != 'call' else 'var'
        k = _writer_kind(mn, ops, any(a <= o < a + size for o in relocs))
        if k is not None:
            return k
    return None


def ret_kinds(code, base=0, relocs=()):
    """Set of constant return-value kinds of a function's code (relocs: offsets of relocated
    fields, i.e. our object's; an instruction holding one is not a constant)."""
    ins = disasm(code, base)
    addr_idx = {x[0]: k for k, x in enumerate(ins)}
    kinds = set()
    for r, (a, mn, ops, _) in enumerate(ins):
        if mn != 'ret':
            continue
        e = r
        while e > 0 and (ins[e - 1][1] in EPILOGUE or
                         (ins[e - 1][1] == 'add' and ins[e - 1][2].startswith('esp,')) or
                         (ins[e - 1][1] == 'mov' and ins[e - 1][2].replace(' ', '') == 'esp,ebp')):
            e -= 1
        lo, hi = ins[e][0], a
        srcs = [_back(ins, e, relocs)]
        for k, (b, m2, o2, _) in enumerate(ins):
            if m2.startswith('j'):
                try:
                    t = int(o2, 0)
                except ValueError:
                    continue
                if lo <= t <= hi and t in addr_idx:
                    srcs.append(_back(ins, k, relocs))
        kinds.update(s for s in srcs if s not in (None, 'var'))
    return kinds


def scan_tu(cpp, orig, key, verbose=False):
    """Compile one TU (private workdir) and compare the return-value kinds of each non-MATCH,
    non-void annotated function with the original's; returns the report lines."""
    import sh3match
    from coff import CoffObject
    from literal_scan import ROOT
    tu = os.path.relpath(cpp, ROOT)
    base = os.path.join(sh3match.PROGRESS, key, os.path.splitext(tu)[0])
    try:
        rep = sh3match.load_json(base + '.json')
    except (OSError, ValueError):
        try:    # an LTCG image (SH3Sim): ltcgmatch's report; our code is the plain /O2 compile
            rep = sh3match.load_json(base + '.ltcg.json')
        except (OSError, ValueError):
            return ['%s: no progress report (run sh3match)' % tu]
    proj_dir, cfg = sh3match.find_build_json(cpp)
    work = sh3match.make_workdir('retscan')
    try:
        objp = os.path.join(work, 'tu.obj')
        sh3match.compile_tu(cpp, proj_dir, cfg, objp, workdir=work)
        obj = CoffObject.load(objp)
    except Exception as e:  # noqa: BLE001 (a compile failure is reported, not fatal)
        return ['%s: compile failed (%s)' % (tu, str(e).splitlines()[0][:80] if str(e) else type(e).__name__)]
    finally:
        shutil.rmtree(work, ignore_errors=True)
    funcs = dict(sh3match.compiled_functions(obj))
    out = []
    for fn in sorted(rep.get('functions', ()), key=lambda f: f.get('address', '')):
        if fn.get('status') == 'MATCH' or not fn.get('symbol'):
            continue
        if VOID.search(fn['symbol']) or fn['symbol'].startswith(('??0', '??1')):
            continue        # ours returns nothing (void, ctor, dtor): eax before ret is a leftover
        sec = funcs.get(fn['symbol'])
        if sec is None:
            continue
        ad = int(fn['address'], 16)
        ours = bytes(sec.data)
        n = orig.extent(ad, len(ours))
        i = bisect.bisect_right(orig.starts, ad)
        if i < len(orig.starts):                    # never past the next known function start
            n = min(n, orig.starts[i] - ad)
        pe = orig.padded_end(ad, n)
        theirs = sh3match.read_upto(orig.img, ad, pe or n)
        ko = ret_kinds(ours, 0, {r.offset for r in sec.relocs})
        kr = ret_kinds(theirs, ad)
        if ko != kr or verbose:
            out.append('%s %08x %s ours %s orig %s' % (os.path.basename(cpp), ad, fn['symbol'][:70],
                                                       sorted(ko), sorted(kr)))
    return out


def main(argv):
    import sh3match
    from literal_scan import Original, default_tus
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('image', choices=sorted(sh3match.IMAGES))
    ap.add_argument('tus', nargs='*')
    ap.add_argument('-v', action='store_true', help='list every non-matching function')
    a = ap.parse_args(argv)
    orig = Original(a.image)
    tus = [os.path.abspath(t) for t in a.tus] or default_tus(a.image)
    hits = 0
    for cpp in tus:
        for line in scan_tu(cpp, orig, a.image, a.v):
            print(line)
            hits += ' ours ' in line
    print('%d TU(s) scanned, %d function(s) with differing constant return kinds' % (len(tus), hits))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
