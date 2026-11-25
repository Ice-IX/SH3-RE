r"""iniworld.py KEY=VALUE...: prints p1ec.py arguments for CIniFile::CreateIniData (package P1,
docs/dll-rebuild/P1.md): a hand-made CIniFile at 0x50000000 (m_bCrypted +0x115), the file name, and a file whose
bytes fgetc returns (real x86 code through --code: a cursor at CUR, the end at CUR + 4; -1 at the end).
NewSection is replaced by code that sets m_pLastSection (+0x108), as the real one does, so that the
"comment line inside a section" branch is reachable; AddEntry stays a stub.  With cb=1 GetFileCallback returns a
callback object (hand-made vftable, Message pops 12).  Pass --deref 64 to compare the line buffers passed to
NewSection / AddEntry, and --follow for DecodeChar / ResetData (the scrambler) when crypt=1.
Keys: name (0 NULL, 1 "a.ini", 2 ""), crypt (m_bCrypted), fopen (0: fails), cb, text (a key of TEXTS).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from p1lib import ENGINE_POPS, vtable, memargs, d  # noqa: E402

O, NAME, BUF, CUR, CBO, CBV, CBS = 0x50000000, 0x50001000, 0x50100000, 0x50200000, 0x50003000, 0x50004000, 0x50005000
TEXTS = {
    'plain': b'[sec]\r\nkey=val\r\n;comment\r\nk2=a|b\n[s2] ;c\nx\n=y\nnoeq\n[unterminated\n]x\n[a]b]=c;d=e\n'
             b'\n;top\nk[=]v\r\nlast=1',
    'nosec': b';c1\nk=v\n;c2\n',
    'dbl': b';a;b\n[[x]]\nk=v;c;d\n[s];x;y\n',     # a second ';' inside a comment, a second '['
    'empty': b'',
    'eol': b'k=v\n',
    'long': b'k=' + b'v' * 0x2b20 + b'\nz=1\n',
    'crypt': bytes([0xae, 0x55]) + bytes(range(1, 200)) + b'\n\r=[];|' * 8,
    'crypt1': bytes([0xae]),
    'crypt2': bytes([0xae, 0x10]),
    'notcrypt': b'k=v\n',
}
DEF = dict(name=1, crypt=0, fopen=1, cb=0, text='plain', nscode=1)


def main(argv):
    p = dict(DEF)
    for kv in argv:
        k, v = kv.split('=', 1)
        p[k] = v if k == 'text' else int(v, 0)
    data = TEXTS[p['text']]
    mem = [('%08x' % (O + 0x115), '%02x' % p['crypt']),
           ('%08x' % NAME, '612e696e6900'), ('%08x' % (NAME + 0x10), '00'),
           ('%08x' % BUF, data.hex()), ('%08x' % CUR, d(BUF) + d(BUF + len(data))),
           ('%08x' % CBO, d(CBV))]
    vm, vp = vtable(CBV, CBS, ENGINE_POPS)
    mem += vm
    fgetc = ('a1' + d(CUR) + '3b05' + d(CUR + 4) + '730c' + '0fb608' + '40' + 'a3' + d(CUR) + '89c8' + 'c3' +
             '83c8ff' + 'c3')
    # NewSection(line, start, end, comment): m_pLastSection = a section (thiscall, 4 arguments)
    newsec = 'c78108010000' + d(0x50006000) + 'c21000'
    out = ['--ecx', 'k:0x%08x' % O, '--args', {0: 'z', 1: 'k:0x%08x' % NAME, 2: 'k:0x%08x' % (NAME + 0x10)}[p['name']]]
    out += memargs(mem) + vp
    out += ['--code', 'imp:msvcr71.dll!fgetc=' + fgetc]
    if p['nscode']:     # (--code callees are recorded without arguments: nscode=0 runs compare NewSection's)
        out += ['--code', '?NewSection@CIniFile@@IAEXPADHHH@Z=' + newsec]
    if not p['fopen']:
        out += ['--ret-of', 'imp:msvcr71.dll!fopen=0']
    if p['cb']:
        # GetFileCallback(sVirtual **cb, unsigned *param): *cb = CBO, *param = 7 (cdecl)
        out += ['--code', '?GetFileCallback@@YAXPAPAUsVirtual@@PAI@Z=' +
                '8b442404c700' + d(CBO) + '8b442408c70007000000c3']
    print(' '.join(out))


if __name__ == '__main__':
    main(sys.argv[1:])
