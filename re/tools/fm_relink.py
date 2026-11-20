r"""FileManager.dll relink diagnostics (re/layouts/filemanager.py, docs/filemanager.md).

  fm_relink.py place [N]     compare the relinked map's code symbols with the addresses the
                                  sh3match annotations bind (re/progress/filemanager); print the first
                                  N displaced functions in original address order
  fm_relink.py exports       compare the export tables (names, ordinals, addresses)
  fm_relink.py rich          print both Rich headers
  fm_relink.py diff          differing bytes by section, and inside .text by original
                                  function (annotation binding), split into status MATCH/other

Defaults: original E:\SH3\vanilla\steam\FileManager.dll, relinked build\relink\filemanager\FileManager.dll.
Environment: FM_MAP overrides the link map (default FileManager.map next to the relinked DLL).
No command means `place`.
"""
import glob
import json
import os
import re
import sys

import pefile

ORIG = r'E:\SH3\vanilla\steam\FileManager.dll'
NEW = r'E:\SH3\build\relink\filemanager\FileManager.dll'
MAP = os.environ.get('FM_MAP', os.path.join(os.path.dirname(NEW), 'FileManager.map'))
PROG = r'E:\SH3\re\progress\filemanager\silenthunter3\src\FileManager'
TUS = ('BigFile', 'CfgCrypt', 'FileManager', 'fmutil', 'FolderManager', 'IniFile', 'Archive',
       'LocalProto', 'StdFile', 'UserPath')


def annotations():
    """{address: (symbol, status, size, tu)} from the sh3match progress files."""
    out = {}
    for tu in TUS:
        d = json.load(open(os.path.join(PROG, tu + '.json')))
        for f in d['functions']:
            out[int(f['address'], 16)] = (f.get('symbol'), f['status'], f.get('size') or 0, tu)
    return out


def map_symbols(path=MAP):
    """[(va, name, object)] for section-1 publics and statics of the link map."""
    out = []
    pat = re.compile(r'^\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')
    for line in open(path, encoding='latin1'):
        m = pat.match(line)
        if m:
            out.append((int(m.group(3), 16), m.group(2), m.group(4)))
    return out


def place(n=40):
    """Annotated functions at / away from their original address in the relinked map."""
    ann = annotations()
    syms = map_symbols()
    by_name = {}
    for va, name, obj in syms:
        by_name.setdefault(name, va)
    ok = bad = 0
    shown = 0
    for addr in sorted(ann):
        sym, st, size, tu = ann[addr]
        if not sym:
            continue
        va = by_name.get(sym)
        if va == addr:
            ok += 1
            continue
        bad += 1
        if shown < n:
            print('%08x %-8s %-14s %-60s new %s' % (addr, st, tu, sym[:60], '%08x (%+d)' % (va, va - addr) if va else '-'))
            shown += 1
    print('%d annotated functions at their address, %d displaced/missing' % (ok, bad))
    # relative placement: same distance to the previous annotated function as in the original
    rel = 0
    prev = None
    for addr in sorted(ann):
        sym = ann[addr][0]
        va = by_name.get(sym) if sym else None
        if prev and va is not None and va - prev[1] == addr - prev[0]:
            rel += 1
        prev = (addr, va) if va is not None else None
    print('%d annotated functions at the original distance from their predecessor' % rel)


def exports():
    """Export names present in only one image, and exports whose address moved."""
    a = pefile.PE(ORIG)
    b = pefile.PE(NEW)
    ea = [(s.ordinal, s.name, s.address) for s in a.DIRECTORY_ENTRY_EXPORT.symbols]
    eb = [(s.ordinal, s.name, s.address) for s in b.DIRECTORY_ENTRY_EXPORT.symbols]
    na, nb = {x[1] for x in ea}, {x[1] for x in eb}
    print('original %d exports, relinked %d' % (len(ea), len(eb)))
    for x in sorted(na - nb):
        print('  only original:', x.decode())
    for x in sorted(nb - na):
        print('  only relinked:', x.decode())
    da = {x[1]: x[2] for x in ea}
    moved = [(da[x[1]], x[2], x[1]) for x in eb if x[1] in da and da[x[1]] != x[2]]
    print('%d exports at a different address' % len(moved))
    for o, nn, name in sorted(moved)[:30]:
        print('  %08x -> %08x %s' % (o + 0x10000000, nn + 0x10000000, name.decode()))


def rich():
    for p in (ORIG, NEW):
        pe = pefile.PE(p, fast_load=True)
        v = pe.parse_rich_header()['values']
        print(p, hex(pe.DOS_HEADER.e_lfanew), [(v[i] >> 16, v[i] & 0xffff, v[i + 1]) for i in range(0, len(v), 2)])


def diff():
    """Differing bytes per section and, in .text, per annotated original function."""
    a = open(ORIG, 'rb').read()
    b = open(NEW, 'rb').read()
    pe = pefile.PE(data=a, fast_load=True)
    n = min(len(a), len(b))
    diffs = [i for i in range(n) if a[i] != b[i]]
    print('sizes %d / %d, %d differing bytes in the common part' % (len(a), len(b), len(diffs)))
    secs = [(s.Name.rstrip(b'\0').decode(), s.PointerToRawData, s.SizeOfRawData, s.VirtualAddress) for s in pe.sections]
    per = {}
    for i in diffs:
        for name, raw, size, va in secs:
            if raw <= i < raw + size:
                per[name] = per.get(name, 0) + 1
                break
        else:
            per['headers'] = per.get('headers', 0) + 1
    print(per)
    ann = annotations()
    text = [s for s in secs if s[0] == '.text'][0]
    starts = sorted(ann)
    import bisect
    byfunc = {}
    for i in diffs:
        if not text[1] <= i < text[1] + text[2]:
            continue
        va = 0x10000000 + text[3] + i - text[1]
        k = bisect.bisect_right(starts, va) - 1
        key = starts[k] if k >= 0 else None
        byfunc[key] = byfunc.get(key, 0) + 1
    match = sum(c for k, c in byfunc.items() if k is not None and ann[k][1] == 'MATCH')
    other = sum(c for k, c in byfunc.items() if k is None or ann[k][1] != 'MATCH')
    print('.text: %d bytes in MATCH functions, %d in DIFF/STUB functions' % (match, other))
    for k in sorted(byfunc, key=lambda k: k or 0):
        sym, st, size, tu = ann.get(k, ('?', '?', 0, '?'))
        print('  %08x %-6s %4d  %-14s %s' % (k or 0, st, byfunc[k], tu, sym))


def main(argv):
    cmd = argv[0] if argv else 'place'
    if cmd == 'place':
        place(int(argv[1]) if len(argv) > 1 else 40)
    elif cmd == 'exports':
        exports()
    elif cmd == 'rich':
        rich()
    elif cmd == 'diff':
        diff()
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
