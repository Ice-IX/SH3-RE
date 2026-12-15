r"""bfworld.py KEY=VALUE...: prints p1ec.py arguments for CBigFileManager::OpenBigFile (package P1,
docs/dll-rebuild/P1.md): a hand-made manager at 0x50000000 (+0x04 m_nArchives, +0x08 m_ppArchives), the index
path, GetFileAttributesExA / fread / SplitFilePath as real x86 code (--code) giving a .BFI index of `n` entries.
Keys: attr (GetFileAttributesEx's result), size0 (a zero file size), short (fread returns one byte less), n
(index entries), narch (archives already open), dir (SplitFilePath gives a directory), usedir (the bool argument).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import memargs, d, engalloc, logger, appender  # noqa: E402

O, PATH, ARR, FILEBUF, LOG = 0x50000000, 0x50001000, 0x50002000, 0x50100000, 0x50200000
DEF = dict(attr=1, size0=0, short=0, n=3, narch=2, dir=1, usedir=1, nomem=0, failat=0)


def main(argv):
    p = dict(DEF)
    for kv in argv:
        k, v = kv.split('=', 1)
        p[k] = int(v, 0)
    idx = struct.pack('<I', p['n'])
    for i in range(p['n']):
        idx += b'file%d.dat\0' % i + struct.pack('<i', 100 * (i + 1))
    size = 0 if p['size0'] else len(idx)
    acode, amem = engalloc(fail_at=p['failat'])     # failat=N: the N-th EngAlloc returns NULL
    fcode, fmem = appender('imp:kernel.dll!?EngFree@@YAXPAX@Z', LOG + 0x80, LOG + 0x100)
    acode, amem = acode + fcode, amem + fmem
    mem = [('%08x' % (O + 4), d(p['narch']) + d(ARR)),
           ('%08x' % ARR, ''.join(d(0x50003000 + 0x10 * i) for i in range(p['narch']))),
           ('%08x' % PATH, b'data\\pack.bfi\0'.hex()),
           ('%08x' % FILEBUF, idx.hex())]
    # every --code callee logs its arguments at LOG (compared as writes)
    lg = lambda i, k: '8b4424%02x' % (4 + 4 * i) + 'a3' + d(LOG + k)
    gfa = lg(0, 0) + lg(1, 4) + '8b44240cc74020' + d(size) + 'b8' + d(p['attr']) + 'c20c00'
    fread = (lg(0, 0x10) + lg(1, 0x14) + lg(2, 0x18) + lg(3, 0x1c) + '5657' + '8b7c240c' + 'be' + d(FILEBUF) +
             '8b4c2414' + 'f3a4' + 'b8' + d(size - p['short']) + '5f5e' + 'c3')
    split = (lg(0, 0x20) + lg(1, 0x24) + lg(2, 0x28) + '8b442408' +
             ('66c700645c' + 'c6400200' if p['dir'] else 'c60000') + 'c3')
    out = ['--ecx', 'k:0x%08x' % O, '--args', 'k:0x%08x,k:%d' % (PATH, p['usedir'])] + memargs(mem + amem)
    out += ['--code', 'imp:kernel32.dll!GetFileAttributesExA=' + gfa,
            '--code', 'imp:msvcr71.dll!fread=' + fread,
            '--code', '?SplitFilePath@@YA_NPBDPAD1@Z=' + split]
    out += logger('imp:msvcr71.dll!fopen', 2, LOG + 0x30, ret=0x50005000) + \
        logger('imp:msvcr71.dll!fclose', 1, LOG + 0x38, ret=0)
    out += ['--ret-of', 'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z=0'] if p['nomem'] else acode
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
