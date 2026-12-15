"""fpforms.py FUNC... --new OUR.act: the x87 compare forms of a function on both sides, in order: each
`fnstsw ax; test ah, MASK; jcc` (and `sahf` forms) as MASK/jcc, so NaN-aware compare differences (`a < b` against
`!(a >= b)`) stand out (P7 review aid; the forms decide only NaN cases and the equality case of <= / <)."""
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, HERE)
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402
import capstone  # noqa: E402


def forms(side, va, end):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    ins = list(md.disasm(side.pe.read(va, end - va) or b'', va))
    out = []
    for i, x in enumerate(ins):
        if x.mnemonic == 'fnstsw':
            t = ins[i + 1] if i + 1 < len(ins) else None
            j = next((y for y in ins[i + 1:i + 5] if y.mnemonic.startswith('j')), None)
            out.append('%s/%s' % (t.op_str.replace('ah, ', '') if t is not None and t.mnemonic == 'test' else
                                  (t.mnemonic if t is not None else '?'), j.mnemonic if j is not None else '?'))
    return out


def main(argv):
    i = argv.index('--new')
    new = argv[i + 1]
    funcs = argv[:i] + argv[i + 2:]
    src = dll_recipes.RECIPES['sh3collisions']['original']
    tmp = tempfile.mkdtemp()
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        o = E.Side('original', copy, image='sh3collisions')
        n = E.Side('new', new, map_path=os.path.splitext(new)[0] + '.map')
        for f in funcs:
            ova, nva, sym, st = E.find_function(f, o, n, 'sh3collisions')
            if ova is None or nva is None:
                print('%s: not found (original %s, new %s)' % (f[:70], ova, nva))
                continue
            a, b = forms(o, ova, o.extent(ova)), forms(n, nva, n.extent(nva))
            print('%s: %d / %d compares%s' % (sym[:70], len(a), len(b), '' if a == b else '  DIFFER'))
            if a != b:
                print('   original: ' + ' '.join(a))
                print('   ours    : ' + ' '.join(b))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
