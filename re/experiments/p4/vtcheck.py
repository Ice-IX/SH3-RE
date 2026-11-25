r"""vtcheck.py ORIG_COPY NEW_DLL ORIGVA=OURSYM ...: compare vftables slot by slot (P4b, the constructors' stored
vftable pointer): each slot's target named on the original side by the re/progress/envsim reports (original
addresses), the import thunks (jmp [IAT]) by import name, and on our side by our link map.  Slots are read
until either side's dword stops pointing into code.  Prints each slot, '!=' on a mismatch, exit 1 on any."""
import glob
import json
import os
import re
import struct
import sys

import pefile

RE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')


class Img:
    def __init__(self, path):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.raw = self.pe.get_memory_mapped_image()
        t = [s for s in self.pe.sections if s.Name.startswith(b'.text')][0]
        self.t0, self.t1 = self.base + t.VirtualAddress, self.base + t.VirtualAddress + t.Misc_VirtualSize
        self.iat = {}
        for d in getattr(self.pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for imp in d.imports:
                self.iat[imp.address] = '%s!%s' % (d.dll.decode().lower(), (imp.name or b'?').decode())

    def dword(self, va):
        return struct.unpack_from('<I', self.raw, va - self.base)[0]

    def code(self, v):
        return self.t0 <= v < self.t1

    def thunk(self, v):
        b = self.raw[v - self.base:v - self.base + 6]
        if b[:2] == b'\xff\x25':
            return self.iat.get(struct.unpack('<I', b[2:6])[0])
        return None


def orig_names():
    out = {}
    for f in glob.glob(os.path.join(RE, 'progress', 'envsim', '**', '*.json'), recursive=True):
        for x in json.load(open(f))['functions']:
            out[int(x['address'], 16)] = x['symbol']
    return out


def map_names(mp):
    out, byname = {}, {}
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            out.setdefault(int(m.group(2), 16), m.group(1))
            byname[m.group(1)] = int(m.group(2), 16)
    return out, byname


def main(argv):
    o, n = Img(argv[0]), Img(argv[1])
    on = orig_names()
    nn, byname = map_names(os.path.splitext(argv[1])[0] + '.map')
    bad = 0
    for spec in argv[2:]:
        ova, sym = spec.split('=', 1)
        ova, nva = int(ova, 16), byname[sym]
        print('== %s: original %08x, ours %08x' % (sym, ova, nva))
        k = 0
        while True:
            a, b = o.dword(ova + 4 * k), n.dword(nva + 4 * k)
            if not (o.code(a) and n.code(b)):
                if o.code(a) != n.code(b):
                    print('  slot %d: length differs (%08x / %08x)' % (k, a, b))
                    bad += 1
                break
            x = on.get(a) or o.thunk(a) or 'orig:%08x' % a
            y = nn.get(b) or n.thunk(b) or 'ours:%08x' % b
            ok = x == y or (n.thunk(b) and o.thunk(a) == n.thunk(b))
            print('  slot %2d %s %-60s %s' % (k, '  ' if ok else '!=', x[:60], y[:60]))
            bad += 0 if ok else 1
            k += 1
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
