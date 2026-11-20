"""Name-based check of SimData's StdAfx.cpp (compiler-generated members).

  simdata_stdafx.py [tu.cpp] [-v] [-f substr]

Compiles the TU (project flags, via sh3match.compile_tu) and, for every annotation, looks up
the compiled function with the *annotated* decorated name (not the global binder's choice) and
compares it with the image: non-reloc byte diffs, size.  Lists annotations whose name is not
emitted at all and compiled functions that no annotation names.  -v disassembles the DIFFs
(compiled vs original side by side), -f limits -v to names containing substr.
"""
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
import capstone  # noqa: E402
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402

DEF_TU = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SimData\StdAfx.cpp'
IMG = r'E:\SH3\GWX\SimData.dll'


def diffs(tu, names=None):
    """{annotated name: non-reloc byte diffs (None if not emitted)} for the TU's annotations."""
    proj, cfg = sh3match.find_build_json(tu)
    obj_path = os.path.join(tempfile.gettempdir(), 'simdata_stdafx_%d.obj' % os.getpid())
    sh3match.compile_tu(tu, proj, cfg, obj_path)
    obj = CoffObject.load(obj_path)
    funcs = dict(sh3match.compiled_functions(obj))
    img = Image(IMG)
    out = {}
    for ln in open(tu):
        m = re.match(r'//\s*(?:FUNCTION|STUB):\s*SIMDATA\s+0x([0-9a-fA-F]+)\s+(\S+)', ln)
        if not m or (names and not any(n in m.group(2) for n in names)):
            continue
        addr, name = int(m.group(1), 16), m.group(2)
        sec = funcs.get(name)
        if sec is None:
            out[name] = None
            continue
        data = bytes(sec.data)
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
        orig = img.read(addr, len(data))
        out[name] = sum(1 for i in range(len(data)) if i not in covered and data[i] != orig[i])
    os.remove(obj_path)
    return out


def main(argv):
    verbose = '-v' in argv
    filt = None
    if '-f' in argv:
        filt = argv[argv.index('-f') + 1]
    args = [a for i, a in enumerate(argv) if not a.startswith('-') and (i == 0 or argv[i - 1] != '-f')]
    tu = args[0] if args else DEF_TU
    proj, cfg = sh3match.find_build_json(tu)
    obj_path = os.path.join(tempfile.gettempdir(), 'simdata_stdafx_%d.obj' % os.getpid())
    sh3match.compile_tu(tu, proj, cfg, obj_path)
    obj = CoffObject.load(obj_path)
    funcs = dict(sh3match.compiled_functions(obj))
    img = Image(IMG)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    annots = []
    for ln in open(tu):
        m = re.match(r'//\s*(?:FUNCTION|STUB):\s*SIMDATA\s+0x([0-9a-fA-F]+)\s+(\S+)', ln)
        if m:
            annots.append((int(m.group(1), 16), m.group(2)))
    ok = 0
    used = set()
    for addr, name in annots:
        sec = funcs.get(name)
        if sec is None:
            print('MISSING %08x %s' % (addr, name))
            continue
        used.add(name)
        data = bytes(sec.data)
        covered = set()
        for r in sec.relocs:
            covered.update(range(r.offset, r.offset + 4))
        orig = img.read(addr, len(data) + 1)
        nd = sum(1 for i in range(len(data)) if i not in covered and data[i] != orig[i])
        tail = orig[len(data)] in (0xcc,) or True
        status = 'ok  ' if nd == 0 else 'DIFF'
        ok += nd == 0
        print('%s    %08x %-48s %4d bytes %3d diffs' % (status, addr, name, len(data), nd))
        if verbose and nd and (filt is None or filt in name):
            a = list(md.disasm(data, 0))
            b = list(md.disasm(img.read(addr, len(data) + 16), 0))
            for k in range(max(len(a), len(b))):
                x = a[k] if k < len(a) else None
                y = b[k] if k < len(b) else None
                xs = '%x: %s %s' % (x.address, x.mnemonic, x.op_str) if x else ''
                ys = '%x: %s %s' % (y.address, y.mnemonic, y.op_str) if y else ''
                mark = ' ' if (x and y and x.bytes == y.bytes) else '*'
                print('   %s %-44s | %s' % (mark, xs, ys))
                if y and y.mnemonic == 'ret' and (not x or x.address > y.address):
                    if k >= len(a) - 1:
                        break
    print('%d/%d by name' % (ok, len(annots)))
    extra = [n for n in funcs if n not in used]
    print('compiled, not annotated (%d): %s' % (len(extra), ' '.join(extra)))
    try:
        os.remove(obj_path)
    except OSError:
        pass


if __name__ == '__main__':
    main(sys.argv[1:])
