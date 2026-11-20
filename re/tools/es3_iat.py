"""es3_iat.py: print import names for IAT addresses and dump vftables/strings of an .act image.
Usage: python es3_iat.py IMAGE addr... | vt:ADDR[:N] | s:ADDR
IMAGE: a path or a name under E:\\SH3\\vanilla\\steam (EnvSim, SH3Collisions)."""
import os
import re
import subprocess
import sys

import pefile

arg0 = sys.argv[1]
path = arg0 if os.path.exists(arg0) else os.path.join(r'E:\SH3\vanilla\steam', arg0 + '.act')
pe = pefile.PE(path)
base = pe.OPTIONAL_HEADER.ImageBase
iat = {}
for d in pe.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports:
        iat[i.address] = (d.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal)


def und(n):
    if not n.startswith('?'):
        return n
    r = subprocess.run([r'E:\tools\psdk2003\bin\win64\undname.exe', n], capture_output=True, text=True).stdout
    m = re.search(r'is :- "(.*?)"', r)
    return m.group(1) if m else n


def dw(a):
    return pe.get_dword_at_rva(a - base)


for arg in sys.argv[2:]:
    if arg.startswith('vt:'):
        p = arg.split(':')
        a = int(p[1], 16)
        n = int(p[2]) if len(p) > 2 else 12
        for k in range(n):
            v = dw(a + 4 * k)
            print('  %08x [%d] %08x %s' % (a + 4 * k, k, v, und(iat[v][1]) if v in iat else ''))
    elif arg.startswith('s:'):
        a = int(arg[2:], 16)
        print(hex(a), pe.get_string_at_rva(a - base))
    else:
        a = int(arg, 16)
        d, n = iat.get(a, ('?', '?'))
        print(hex(a), d, und(n))
