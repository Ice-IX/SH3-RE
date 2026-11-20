"""Scratch probe compile (gap2 work): compile one .cpp with the given cl flags (cltmp TMP) and
print the size of every COMDAT function in the object, in section order, with its calls.

    python re/tools/gap2_probe.py FILE.cpp [--flags "/nologo /c /O2 /MD /W3"] [--calls] [--grep SUB]

Read-only for the tree: the object goes to a temporary directory that is removed afterwards.
"""
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import cltmp  # noqa: E402
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
from coff import CoffObject  # noqa: E402


def main(argv):
    flags = '/nologo /c /O2 /MD /W3'
    calls = '--calls' in argv
    argv = [a for a in argv if a != '--calls']
    grep = None
    if '--flags' in argv:
        i = argv.index('--flags')
        flags = argv[i + 1]
        del argv[i:i + 2]
    if '--grep' in argv:
        i = argv.index('--grep')
        grep = argv[i + 1]
        del argv[i:i + 2]
    src = os.path.abspath(argv[0])
    out = tempfile.mkdtemp(prefix='gap2p_', dir=os.environ.get('TEMP'))
    try:
        obj = os.path.join(out, 'p.obj')
        env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES))
        env['PATH'] = os.path.join(VC, 'bin') + os.pathsep + env.get('PATH', '')
        args = [os.path.join(VC, 'bin', 'cl.exe')] + flags.split() + ['/Fo' + obj, src]
        r = cltmp.run(args, env=env, capture_output=True, text=True)
        if r.returncode:
            print(r.stdout[-3000:])
            return 1
        co = CoffObject.load(obj)
        for sec, name in function_sections(co):
            if grep and grep not in name:
                continue
            print('%5d  %s' % (len(sec_data(co, sec)), name))
            if calls:
                for off, tgt in sec_calls(co, sec):
                    print('        %04x -> %s' % (off, tgt))
    finally:
        shutil.rmtree(out, ignore_errors=True)
    return 0


def function_sections(co):
    """[(section index, first public/static symbol at offset 0 or '?')] for every .text* section."""
    res = []
    for i, s in enumerate(co.sections):
        if not s.name.startswith('.text'):
            continue
        name = None
        for sym in co.symbols_in(i + 1):
            if sym.value == 0 and sym.sclass in (2, 3) and not sym.name.startswith('.') \
                    and not sym.name.startswith('$'):
                name = sym.name
                break
        res.append((i, name or '?'))
    return res


def sec_data(co, i):
    return co.sections[i].data


def sec_calls(co, i):
    """[(offset of the E8 call, target symbol)] of section i."""
    s = co.sections[i]
    d = s.data
    out = []
    for r in s.relocs:
        if r.offset >= 1 and d[r.offset - 1] == 0xE8:
            out.append((r.offset - 1, co.symbol_by_index[r.symidx].name))
    return out


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
