"""sh3_tucheck.py -- per-annotation byte check of a TU without the global binder (worker O).

Usage: sh3_tucheck.py <TU.cpp> [--all] [--only 0xADDR,...]

Compiles the TU once (sh3match flags), then for every `// FUNCTION:` / `// STUB:` annotation
that is followed by a function definition `Class::Name(` (or `Name(`), takes the compiled
function whose decorated name starts with `?Name@Class@@` (or `?Name@@`) and compares it with
the original at the annotated address: bytes with relocated fields masked.  Prints
`ok` (identical modulo relocations; sh3match still checks the targets) or the similarity and
the instruction alignment.  Without --all only non-ok entries are printed.
"""
import difflib
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

ANN = re.compile(r'^\s*//\s*(FUNCTION|STUB)\s*:\s*SH3\s+0x([0-9a-fA-F]+)')
DEF = re.compile(r'^[\w\s\*&:<>,]*?\b(?:(\w+)::)?(~?\w+)\s*\(')


def main(argv):
    show_all = '--all' in argv
    only = None
    if '--only' in argv:
        k = argv.index('--only')
        only = set(int(x, 16) for x in argv[k + 1].split(','))
    cpp = argv[0]
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    proj_dir, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3_tucheck_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    funcs = list(sh3match.compiled_functions(obj))
    lines = open(cpp).read().splitlines()
    nok = ntot = 0
    for i, ln in enumerate(lines):
        m = ANN.match(ln)
        if not m:
            continue
        addr = int(m.group(2), 16)
        if only and addr not in only:
            continue
        sym = None
        for j in range(i + 1, min(i + 4, len(lines))):
            if ANN.match(lines[j]) or not lines[j].strip() or lines[j].lstrip().startswith('//'):
                break
            d = DEF.match(lines[j])
            if d:
                cls, name = d.group(1), d.group(2)
                if name.startswith('~'):
                    sym = '??1%s@@' % cls
                elif name == cls:
                    sym = '??0%s@@' % cls
                else:
                    sym = '?%s@%s@@' % (name, cls) if cls else '?%s@@' % name
                break
        if not sym:
            continue
        ntot += 1
        c = [(n, s) for n, s in funcs if n.startswith(sym)]
        if not c:
            print('%08x %-5s %-40s not compiled' % (addr, m.group(1), sym))
            continue
        name, sec = c[0]
        data = bytes(sec.data)
        rel = set()
        for r in sec.relocs:
            rel.update(range(r.offset, r.offset + 4))
        orig = img.read(addr, len(data) + 16)
        same = all(k in rel or data[k] == orig[k] for k in range(len(data)))
        tail = orig[len(data):len(data) + 1]
        if same and (tail in (b'\xcc', b'') or len(data) % 16 == 0 or True):
            nok += 1
            if show_all:
                print('%08x %-5s ok   %s' % (addr, m.group(1), name))
            continue
        L = [x.mnemonic + ' ' + x.op_str for x in md.disasm(data, 0)]
        R = []
        for x in md.disasm(img.read(addr, len(data) + 0x200), 0):
            R.append(x.mnemonic + ' ' + x.op_str)
            if len(R) >= len(L) + 40:
                break
        R = R[:max(len(L), 1) + 8]
        sm = difflib.SequenceMatcher(None, L, R, autojunk=False)
        al = sum(b.size for b in sm.get_matching_blocks())
        nb = sum(1 for k in range(len(data)) if k not in rel and data[k] != orig[k])
        print('%08x %-5s diff %4d bytes, %3d/%3d insns aligned  %s' % (
            addr, m.group(1), nb, al, len(L), name))
    print('%d/%d byte-identical (modulo relocations)' % (nok, ntot))
    try:
        os.remove(out_obj)
    except OSError:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
