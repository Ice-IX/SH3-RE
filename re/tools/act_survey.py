"""Survey the .act plugins: PE layout, Rich header, exports, imports, __FILE__ strings,
patch status against the Steam copy and a rough function count.

usage: act_survey.py [name ...]        (default: every *.act in vanilla\\steam and GWX)
       act_survey.py --tsv             one line per plugin: name, size, functions, ghidra
                                       count, exports, engine imports, unmatched engine
                                       imports, phantom imports, Rich, GWX status
Function counts include the ~15-20 CRT startup functions and are +-25% (movietex: 50 vs 39).

The vanilla reference is E:\\SH3\\vanilla\\steam\\<name>.act; the GWX copy is only compared.
Function count (no Ghidra export needed): union of E8 call targets inside .text, exported
code addresses, .rdata/.data pointers into .text that look like vtable entries, and
16-byte-aligned starts after int3/nop padding.  For movietex (Ghidra: 39 functions) it is a
sanity check, not an exact count.
An import counts as 'verified' when sh3.exe imports the same symbol (check_imports.py covers
those); 'named' when the undecorated member/function name occurs in the DLL's header.
"""
import ctypes
import os
import re
import struct
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from srcmap import file_strings  # noqa: E402
from image import Image  # noqa: E402

STEAM = r'E:\SH3\vanilla\steam'
GWX = r'E:\SH3\GWX'
ANALYSIS = r'E:\SH3\re\analysis'
SRC = r'E:\SH3\src\silenthunter_root'
SH3_IMPORTS = os.path.join(ANALYSIS, 'sh3exe_imports.tsv')
HEADERS = {
    'kernel.dll': r'silenthunter3\src\Kernel\Kernel.h',
    'messagenet.dll': r'silenthunter3\src\MessageNet\IMessageNet.h',
    'simdata.dll': r'silenthunter3\src\SimData\SimData.h',
    'filemanager.dll': r'silenthunter3\src\FileManager\FileManager.h',
    'utils.dll': r'silenthunter3\src\Utils\Utils.h',
    'drawlib.dll': r'silenthunter3\src\DrawLib\DrawLib.h',
    'statemachine.dll': r'silenthunter3\src\StateMachine\StateMachine.h',
    'missionengine.dll': r'silenthunter3\src\MissionEngine\MissionEngine.h',
    'intro.dll': r'silenthunter3\src\Intro\Intro.h',
    'movietex.act': r'silenthunter3\src\movietex\movietex.h',
    'property.dll': r'silenthunter3\src\property\property.h',
}
SYSTEM = re.compile(r'^(kernel32|user32|gdi32|advapi32|shell32|ole32|oleaut32|winmm|wsock32|'
                    r'ws2_32|msvcr71|msvcp71|d3d9|d3dx9.*|dsound|dinput8|ddraw|version|'
                    r'comctl32|comdlg32|shlwapi|dxerr9|binkw32|eax|imm32|msacm32)\.dll$', re.I)
PROD = {1: 'Import0', 15: 'masm710', 90: 'link710', 92: 'export710', 93: 'implib710',
        94: 'cvtres710', 95: 'C1310', 96: 'C++1310', 19: 'implib(old)', 105: 'oldnames-alias?'}

_dbghelp = ctypes.windll.dbghelp


def undname(s):
    buf = ctypes.create_string_buffer(2048)
    n = _dbghelp.UnDecorateSymbolName(s.encode(), buf, 2048, 0)
    return buf.value.decode('latin1') if n else s


def rich(data):
    """Decoded Rich header entries [(product id, build, count)] of a PE file's bytes."""
    end = data.find(b'Rich', 0x80, 0x400)
    if end < 0:
        return []
    key = struct.unpack_from('<I', data, end + 4)[0]
    start = data.find(struct.pack('<I', 0x536E6144 ^ key), 0x80, end)
    out = []
    for off in range(start + 16, end, 8):
        cid, cnt = struct.unpack_from('<II', data, off)
        cid ^= key
        cnt ^= key
        out.append((cid >> 16, cid & 0xffff, cnt))
    return out


def load_sh3_imports():
    s = set()
    with open(SH3_IMPORTS) as f:
        for line in f:
            p = line.rstrip('\n').split('\t')
            if len(p) >= 3:
                s.add((p[0].lower(), p[2]))
    return s


_hdr_cache = {}


def header_text(dll):
    """Concatenated text of every .h next to the DLL's public header (cached), or None."""
    rel = HEADERS.get(dll)
    if rel is None:
        return None
    if dll not in _hdr_cache:
        d = os.path.dirname(os.path.join(SRC, rel))
        txt = ''
        for fn in os.listdir(d):
            if fn.lower().endswith('.h'):
                txt += open(os.path.join(d, fn), encoding='latin1').read()
        _hdr_cache[dll] = txt
    return _hdr_cache[dll]


def member_name(dec):
    m = re.match(r'\?+([0-9A-Za-z_]+)@', dec)
    if dec.startswith('??0') or dec.startswith('??1'):
        m = re.match(r'\?\?[01]([0-9A-Za-z_]+)@', dec)
    if m:
        return m.group(1)
    return dec.lstrip('_?')


def func_count(img, pe, exports):
    """Rough function count of .text (see the module docstring for the evidence used)."""
    text = [s for s in img.sections if s[0] == '.text']
    if not text:
        return 0
    name, va, vs, raw, rs = text[0]
    code = img.raw[raw:raw + min(vs, rs)]
    lo, hi = va, va + len(code)
    starts = set(a for a in exports if lo <= a < hi)
    for i in range(len(code) - 5):
        if code[i] == 0xE8:
            t = va + i + 5 + struct.unpack_from('<i', code, i + 1)[0]
            if lo <= t < hi:
                starts.add(t)
    # pointers to .text from other sections (vtables, function tables)
    for sname, sva, svs, sraw, srs in img.sections:
        if sname == '.text':
            continue
        blob = img.raw[sraw:sraw + min(svs, srs)]
        for off in range(0, len(blob) - 3, 4):
            p = struct.unpack_from('<I', blob, off)[0]
            if lo <= p < hi and p % 16 == 0:
                starts.add(p)
    # padding-delimited starts
    for i in range(1, len(code)):
        if (va + i) % 16 == 0 and code[i - 1] in (0xCC, 0x90) and code[i] not in (0xCC, 0x90, 0):
            j = i - 1
            while j > 0 and code[j] in (0xCC, 0x90):
                j -= 1
            if code[j] in (0xC3, 0xC2, 0xE9, 0xEB) or code[j - 2] == 0xC2:
                starts.add(va + i)
    return len(starts)


def sect_of_off(pe, off):
    for s in pe.sections:
        if s.PointerToRawData <= off < s.PointerToRawData + s.SizeOfRawData:
            return s.Name.rstrip(b'\0').decode(), pe.OPTIONAL_HEADER.ImageBase + s.VirtualAddress + off - s.PointerToRawData
    return 'hdr', off


def survey(name, sh3imp, verbose=True):
    """Collect the survey record (dict) of one plugin; sh3imp is load_sh3_imports()."""
    steam = os.path.join(STEAM, name)
    gwx = os.path.join(GWX, name)
    ref = steam if os.path.exists(steam) else gwx
    data = open(ref, 'rb').read()
    pe = pefile.PE(ref)
    img = Image(ref)
    r = {'name': name, 'ref': ref, 'size': len(data), 'base': pe.OPTIONAL_HEADER.ImageBase,
         'linker': '%d.%d' % (pe.OPTIONAL_HEADER.MajorLinkerVersion, pe.OPTIONAL_HEADER.MinorLinkerVersion),
         'ts': pe.FILE_HEADER.TimeDateStamp}
    r['sections'] = [(s.Name.rstrip(b'\0').decode(), s.Misc_VirtualSize, s.SizeOfRawData) for s in pe.sections]
    r['rich'] = rich(data)
    exps = []
    if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
        for e in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            exps.append((e.ordinal, pe.OPTIONAL_HEADER.ImageBase + e.address,
                         (e.name or b'').decode('latin1')))
    r['exports'] = exps
    imps = {}
    for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
        dll = d.dll.decode()
        imps[dll] = [(i.name or b'').decode('latin1') if i.name else '#%d' % i.ordinal for i in d.imports]
    r['imports'] = imps
    r['files'] = sorted(set(file_strings(img).values()))
    r['funcs'] = func_count(img, pe, [e[1] for e in exps])
    r['ghidra'] = None
    for d in os.listdir(ANALYSIS):
        if d.lower() == name[:-4].lower() and os.path.isdir(os.path.join(ANALYSIS, d)):
            fj = os.path.join(ANALYSIS, d, 'functions.jsonl')
            if os.path.exists(fj):
                r['ghidra'] = sum(1 for _ in open(fj))
    # patch status
    r['gwx'] = None
    if os.path.exists(gwx) and os.path.exists(steam):
        g = open(gwx, 'rb').read()
        if g == data:
            r['gwx'] = 'identical'
        elif len(g) != len(data):
            r['gwx'] = 'size %d vs %d' % (len(g), len(data))
        else:
            diffs = [i for i in range(len(g)) if g[i] != data[i]]
            runs = []
            for i in diffs:
                if runs and i - runs[-1][1] <= 8:
                    runs[-1][1] = i
                else:
                    runs.append([i, i])
            locs = []
            for a, b in runs:
                sn, va = sect_of_off(pe, a)
                locs.append('%s:%x+%d' % (sn, va, b - a + 1))
            r['gwx'] = '%d bytes in %d runs: %s' % (len(diffs), len(runs), ', '.join(locs))
    elif not os.path.exists(steam):
        r['gwx'] = 'no Steam copy (GWX only)'
    # import coverage
    cov = {}
    for dll, names in imps.items():
        dl = dll.lower()
        if SYSTEM.match(dl):
            cov[dll] = ('system', len(names), 0, 0)
            continue
        hdr = header_text(dl)
        ver = sum(1 for n in names if (dl, n) in sh3imp)
        named = 0
        missing = []
        for n in names:
            if (dl, n) in sh3imp:
                continue
            if hdr is not None and re.search(r'\b%s\b' % re.escape(member_name(n)), hdr):
                named += 1
            else:
                missing.append(n)
        cov[dll] = ('engine' if hdr is not None else 'no-header', len(names), ver, named, missing)
    r['cov'] = cov
    i0 = [c for p, b, c in r['rich'] if p == 1]
    r['phantoms'] = (i0[0] - sum(len(v) for v in imps.values())) if i0 else None
    if verbose:
        report(r)
    return r


def report(r):
    print('=' * 78)
    print('%s  (%s)  %d bytes  base %#x  linker %s  ts %#x' % (r['name'], r['ref'], r['size'], r['base'], r['linker'], r['ts']))
    print('  sections: ' + ', '.join('%s v%#x r%#x' % s for s in r['sections']))
    print('  rich: ' + ', '.join('%d/%d x%d (%s)' % (p, b, c, PROD.get(p, '?')) for p, b, c in r['rich']))
    print('  functions (scan): %d   ghidra export: %s' % (r['funcs'], r['ghidra']))
    print('  GWX vs Steam: %s' % r['gwx'])
    print('  Rich Import0 minus imports (phantom imports): %s' % r['phantoms'])
    print('  exports: %d' % len(r['exports']))
    for o, a, n in r['exports']:
        print('    %3d %08x %s' % (o, a, undname(n) if n.startswith('?') else n))
    for dll, c in r['cov'].items():
        if c[0] == 'system':
            print('  import %-18s %3d (system)' % (dll, c[1]))
        else:
            print('  import %-18s %3d  %s: sh3-verified %d, name-in-header %d, missing %d'
                  % (dll, c[1], c[0], c[2], c[3], len(c[4])))
            for n in c[4]:
                print('        - %s' % (undname(n) if n.startswith('?') else n))
    print('  __FILE__: ' + '; '.join(r['files']))


def main(argv):
    names = [a for a in argv if not a.startswith('--')]
    if not names:
        names = sorted(set(f for d in (STEAM, GWX) for f in os.listdir(d) if f.lower().endswith('.act')),
                       key=str.lower)
    sh3imp = load_sh3_imports()
    tsv = '--tsv' in argv
    for n in names:
        r = survey(n, sh3imp, verbose=not tsv)
        if tsv:
            imp = ' '.join('%s:%d' % (d.split('.')[0], c[1]) for d, c in r['cov'].items() if c[0] != 'system')
            miss = sum(len(c[4]) for c in r['cov'].values() if c[0] != 'system')
            rc = ' '.join('%d/%dx%d' % x for x in r['rich'])
            print('\t'.join(map(str, [n, r['size'], r['funcs'], r['ghidra'], len(r['exports']), imp,
                                      miss, r['phantoms'], rc, r['gwx'][:60] if r['gwx'] else '-'])))


if __name__ == '__main__':
    main(sys.argv[1:])
