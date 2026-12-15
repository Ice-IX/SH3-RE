"""Locate a static library's members inside a PE image and name the addresses.

    python re/tools/libsyms.py <lib> <image> <lo> <hi> [--json out.json] [--names VA ...]

For every code section of every COFF member (relocation fields masked), find the place in
[lo, hi) of the image where it occurs exactly; report coverage, and map the external symbols
of the matched sections to image addresses ({va: name}).  Used for Kernel.dll's statically
linked d3dx9.lib (docs/kernel.md, "DirectX SDK provenance").

Analysis tool and a library for layouts/kernel.py and kernel_icfmodel.py (relinking stage).
"""
import argparse
import json
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from coff import CoffObject  # noqa: E402
import pefile  # noqa: E402


def members(path):
    """Yield (member name, body) of an archive, linker members skipped (cf. arlib.members)."""
    data = open(path, 'rb').read()
    assert data[:8] == b'!<arch>\n'
    off, longnames = 8, b''
    while off + 60 <= len(data):
        hdr = data[off:off + 60]
        name = hdr[:16].rstrip()
        size = int(hdr[48:58])
        body = data[off + 60:off + 60 + size]
        if name == b'//':
            longnames = body
        elif name not in (b'/', b''):
            if name.startswith(b'/') and name[1:].isdigit():
                i = int(name[1:])
                j = longnames.find(b'\0', i)
                name = longnames[i:j if j >= 0 else len(longnames)]
            yield name.decode('latin1'), body
        off += 60 + size + (size & 1)


def stub_names(lib):
    """External names of the 6-byte `jmp [pointer]` code sections (d3dxmath.obj dispatch stubs)."""
    out = []
    for mname, body in members(lib):
        if body[:2] != b'\x4c\x01':
            continue
        c = CoffObject.parse(body)
        for s in c.sections:
            if s.chars & 0x20 and len(s.data) == 6 and bytes(s.data[:2]) == b'\xff\x25':
                out += [y.name for y in c.symbols if y.secnum == s.index and y.sclass == 2]
    return out


def locate(lib, image, lo, hi, minlen=8):
    """Find each member code section (>= minlen bytes) at exactly one place in [lo, hi): search its
    longest relocation-free run, then confirm the masked bytes.  Returns ({va: external name},
    [(va, size, member)], sections tried, bytes covered)."""
    pe = pefile.PE(image)
    img = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    text = img[lo - base:hi - base]
    names, matched, total, covered = {}, [], 0, 0
    for mname, body in members(lib):
        if body[:2] != b'\x4c\x01':
            continue
        try:
            c = CoffObject.parse(body)
        except Exception:
            continue
        for s in c.sections:
            if not (s.chars & 0x20) or len(s.data) < minlen:
                continue
            total += 1
            d = bytes(s.data)
            mask = bytearray(len(d))
            for r in s.relocs:
                for k in range(4):
                    if r.offset + k < len(mask):
                        mask[r.offset + k] = 1
            best, i = (0, 0), 0
            while i < len(d):
                if mask[i]:
                    i += 1
                    continue
                j = i
                while j < len(d) and not mask[j]:
                    j += 1
                if j - i > best[1] - best[0]:
                    best = (i, j)
                i = j
            if best[1] - best[0] < 6:
                continue
            anchor = d[best[0]:best[1]]
            p = text.find(anchor)
            hits = []
            while p >= 0:
                st = p - best[0]
                if st >= 0 and st + len(d) <= len(text):
                    cand = text[st:st + len(d)]
                    if all(mask[k] or cand[k] == d[k] for k in range(len(d))):
                        hits.append(st)
                p = text.find(anchor, p + 1)
            if len(hits) != 1:
                continue
            va = lo + hits[0]
            matched.append((va, len(d), mname))
            covered += len(d)
            for sym in c.symbols:
                if sym.secnum == s.index and sym.sclass == 2:
                    names.setdefault(va + sym.value, sym.name)
    return names, matched, total, covered


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('lib')
    ap.add_argument('image')
    ap.add_argument('lo', type=lambda x: int(x, 16))
    ap.add_argument('hi', type=lambda x: int(x, 16))
    ap.add_argument('--json')
    ap.add_argument('--names', nargs='*', default=[])
    a = ap.parse_args(argv)
    names, matched, total, covered = locate(a.lib, a.image, a.lo, a.hi)
    print('%d code sections, %d located uniquely, %d of %d bytes covered' % (total, len(matched), covered, a.hi - a.lo))
    for v in a.names:
        va = int(v, 16)
        print(hex(va), names.get(va))
    if a.json:
        json.dump({'%08x' % k: v for k, v in sorted(names.items())}, open(a.json, 'w'), indent=0)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
