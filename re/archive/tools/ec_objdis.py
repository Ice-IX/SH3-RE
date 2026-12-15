"""Disassemble the code sections of a COFF object (or compile a C++ file first) - experiment aid.

Usage: ec_objdis.py <file.obj|file.cpp> [name-substring ...] [--flags "/nologo /c /O2 /Ob1 /MD"]
                    [--build-json]
Prints every .text section in section-table (= emission) order with its symbol names; relocated
fields are shown as `<sym>`.  With substrings, only matching functions are disassembled (the
others are listed by name only).  A .cpp is compiled with cl 13.10 ($SH3_VC71, default
E:\\tools\\vc71) in its own directory, the object written next to it; --build-json takes the
flags, defines and includes of the project's build.json as sh3match does.
"""
import argparse
import os
import subprocess
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from coff import CoffObject  # noqa: E402
import cltmp  # noqa: E402

VC = os.environ.get('SH3_VC71', r'E:\tools\vc71')


def compile_cpp(cpp, flags, build_json):
    """Compile cpp to <cpp>.obj (next to it) and return the object path."""
    out = os.path.splitext(cpp)[0] + '.obj'
    if build_json:
        import json
        import sh3match
        proj = os.path.dirname(os.path.abspath(cpp))
        cfg = json.load(open(os.path.join(proj, 'build.json')))
        sh3match.compile_tu(os.path.abspath(cpp), proj, cfg, out)
        return out
    env = dict(os.environ)
    env['PATH'] = os.path.join(VC, 'bin') + os.pathsep + env.get('PATH', '')
    env['INCLUDE'] = os.path.join(VC, 'include')
    p = cltmp.run([os.path.join(VC, 'bin', 'cl.exe')] + flags.split() + ['/Fo' + out, cpp],
                  env=env, capture_output=True, text=True, cwd=os.path.dirname(os.path.abspath(cpp)))
    if p.returncode:
        sys.stderr.write(p.stdout + p.stderr)
        raise SystemExit(1)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('file')
    ap.add_argument('names', nargs='*')
    ap.add_argument('--flags', default='/nologo /c /O2 /Ob1 /MD /W3')
    ap.add_argument('--build-json', action='store_true')
    a = ap.parse_args(argv)
    path = a.file
    if path.lower().endswith('.cpp'):
        path = compile_cpp(path, a.flags, a.build_json)
    obj = CoffObject.load(path)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for sec in obj.sections:
        if not sec.name.startswith('.text'):
            continue
        syms = [s.name for s in obj.symbols_in(sec.index) if s.sclass == 2 or s.type == 0x20]
        name = ' / '.join(syms) or sec.name
        show = not a.names or any(n in name for n in a.names)
        print('[%d] %s (%d bytes, %d relocs)' % (sec.index, name, sec.size, len(sec.relocs)))
        if not show or not a.names:
            continue
        rel = {}
        for r in sec.relocs:
            s = obj.symbol_by_index.get(r.symidx)
            rel[r.offset] = s.name if s else '?'
        for ins in md.disasm(bytes(sec.data), 0):
            tag = ''
            for o in range(ins.address, ins.address + ins.size):
                if o in rel:
                    tag = '  <%s>' % rel[o]
            print('  %04x  %-20s %s %s%s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str, tag))


if __name__ == '__main__':
    main(sys.argv[1:])
