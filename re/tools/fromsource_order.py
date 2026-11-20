"""fromsource_order.py PREV_OUT ORDER_FILE [--tail VA]: the /ORDER file of the link from source (opus-build1).

FITTED link device (no byte of the original): every function the match reports bind below TAIL (the end of the
game code in front of the import thunks and msvcrt's members, 0x517586) is listed in sh3.exe's address order, so
link places each compiled COMDAT at the address sh3.exe has it, whatever the object order, the emission order
inside an object or the /OPT:ICF survivor gives.  PREV_OUT is an earlier fullarray.py link (its map supplies
the linked spelling of each name: `NAME$s_MEMBER` for a static that fullarray.py --order made external,
`NAME$TU` for a duplicate fullarray.py renamed) and the fold mates: every name the earlier link put at the same
address as a listed one is listed right behind it, so the group lands at sh3.exe's place whichever copy survives.
Functions the earlier link kept in the ordered range without a report row are listed behind their predecessor in
that link (printed).  Run fullarray.py OUT --order ORDER_FILE, then this tool again on OUT until nothing changes.
The code from TAIL on (import thunks, msvcrt, atls.lib, piece C) is left in link's own order.

--thunks OBJ: also write OBJ, the import thunks sh3.exe has below TAIL as COMDATs (write_thunks), and order
them like functions; pass the same OBJ to fullarray.py --thunks.  Function rows come from re/progress
(sh3match reports); the original image is E:\\SH3\\vanilla\\sh3.exe.vanilla.
Pipeline role: from-source link (FITTED device generator; its output is recorded by build_sh3exe_record.py).
"""
import glob
import json
import os
import re
import sys

YC = 0x51a250          # sh3.exe's .text$yc (Main's first initializer); .text$x in front is left alone
TEXT_X = 0x51a0c0      # sh3.exe's .text$x (the end of .text proper)
YC_LINKED = 0
STATIC_TAG = '$s_'     # fullarray.externalize_statics
THUNK_OWNERS = ('.dll', '.act', 'thunks.obj')     # map object fields of import thunks (thunks.obj: write_thunks)
PROGRESS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'progress', 'sh3exe')


def read_map(path):
    """[(va, name, object field, is_func)] of the .text (0001:) publics of a link map."""
    syms = []        # (va, name, objfield, is_func)
    for line in open(path, encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and re.match(r'^0001:[0-9a-f]{8}$', p[0]) and re.match(r'^[0-9a-f]{8}$', p[2]):
            syms.append((int(p[2], 16), p[1], p[-1], 'f' in p[3:-1]))
    return syms


def iat_names(pe):
    """{IAT slot VA: (dll, import name)}"""
    pe.parse_data_directories(directories=[pefile_dir('IMAGE_DIRECTORY_ENTRY_IMPORT')])
    out = {}
    for e in pe.DIRECTORY_ENTRY_IMPORT:
        for i in e.imports:
            out[i.address] = (e.dll.decode().lower(), i.name.decode() if i.name else '#%d' % i.ordinal)
    return out


def pefile_dir(name):
    import pefile
    return pefile.DIRECTORY_ENTRY[name]


def thunks(orig, ours, syms, rows, tail):
    """The import thunks (`jmp [__imp_X]`) sh3.exe has below TAIL, [(VA, linked thunk name)]: link puts the
    import libraries' thunks behind all ordered code, so they are linked as COMDATs of a generated object
    (write_thunks) and ordered like functions."""
    oi, ui = iat_names(orig), iat_names(ours)
    name_of = {}          # (dll, import) -> linked thunk symbol (from the earlier link's map)
    for va, nm, of, f in syms:
        if of.lower().endswith(THUNK_OWNERS) and not nm.startswith('__imp_'):
            b = ours.get_data(va - 0x400000, 6)
            if b[:2] == b'\xff\x25':
                k = ui.get(int.from_bytes(b[2:6], 'little'))
                if k:
                    name_of[k] = nm
    covered = sorted((a, a + n) for a, nm, b, n in rows)
    text = orig.get_data(0x1000, tail - 0x401000)
    out, ci = [], 0
    i = 0
    while i + 6 <= len(text):
        va = 0x401000 + i
        while ci < len(covered) and covered[ci][1] <= va:
            ci += 1
        if ci < len(covered) and covered[ci][0] <= va:
            i = covered[ci][1] - 0x401000
            continue
        if text[i] == 0xff and text[i + 1] == 0x25:
            k = oi.get(int.from_bytes(text[i + 2:i + 6], 'little'))
            if k and k in name_of:
                out.append((va, name_of[k]))
                i += 6
                continue
        i += 1
    return out


def write_thunks(path, names):
    """Write an object with one `jmp [__imp_NAME]` COMDAT named NAME per thunk name."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import coff
    o = coff.CoffObject()
    for nm in names:
        sec = o.add_section(coff.Section('.text', coff.SCN_CNT_CODE | coff.SCN_LNK_COMDAT | coff.SCN_MEM_EXECUTE |
                                         coff.SCN_MEM_READ | coff.align_flag(2), b'\xff\x25\0\0\0\0'))
        o.add_section_symbol(sec, comdat_sel=2)
        o.add_symbol(nm, 0, sec.index, coff.SYM_CLASS_EXTERNAL, 0x20)
        imp = o.add_symbol('__imp_' + nm, 0, 0, coff.SYM_CLASS_EXTERNAL, 0)
        sec.relocs.append(coff.Reloc(2, imp, coff.IMAGE_REL_I386_DIR32))
    # SafeSEH-clean (no handlers): without it link marks the image not SafeSEH and drops msvcrt's
    # __load_config_used (the LOAD_CONFIG directory)
    o.add_symbol('@feat.00', 1, -1, coff.SYM_CLASS_STATIC)
    o.save(path)


def main(argv):
    prev, order = argv[0], argv[1]
    tail = int(argv[argv.index('--tail') + 1], 16) if '--tail' in argv else 0x517586
    global YC_LINKED
    YC_LINKED = tail      # the earlier link's game code ends near TAIL too (its thunks/msvcrt follow)
    thunk_obj = argv[argv.index('--thunks') + 1] if '--thunks' in argv else None
    syms = read_map(os.path.join(prev, 'sh3.exe.map'))
    by_name = {}
    at = {}
    for va, nm, of, f in syms:
        by_name.setdefault(nm, []).append((va, of))
        at.setdefault(va, []).append(nm)
    rows = []
    for p in glob.glob(os.path.join(PROGRESS, '**', '*.json'), recursive=True):
        try:
            d = json.load(open(p))
        except ValueError:
            continue
        b = os.path.splitext(os.path.basename(p))[0]
        fs = [r for r in d.get('functions', []) if r.get('address') and r.get('symbol')]
        # a TU of the unordered tail (piece C, behind msvcrt and atls.lib) keeps its initializers unordered too:
        # they stand behind atls.lib's in link's own order
        in_tail = any(tail <= int(r['address'], 16) < TEXT_X for r in fs)
        for r in fs:
            if True:
                a = int(r['address'], 16)
                # the game code, and the static initializers / atexit destructors (.text$yc / .text$yd, from
                # YC on; their statics are externals in fullarray.py --order's copies too)
                if 0x401000 <= a < tail or (a >= YC and not in_tail):
                    rows.append((a, r['symbol'], b, r.get('size') or 0))
    import pefile
    orig = pefile.PE(os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(PROGRESS))), 'vanilla',
                                  'sh3.exe.vanilla'), fast_load=True)
    ours = pefile.PE(os.path.join(prev, 'sh3.exe.vanilla'), fast_load=True)
    if thunk_obj:
        th = thunks(orig, ours, syms, rows, tail)
        write_thunks(thunk_obj, [nm for va, nm in th])
        rows += [(va, nm, '#thunk', 0) for va, nm in th]
        print('thunks: %d import thunks below %#x linked from %s' % (len(th), tail, thunk_obj))

    def spell(nm, b):
        # the earlier link's spelling of report symbol nm of TU b (externalized static, renamed
        # duplicate, or the name itself), None if it is not in the map
        for cand in [n for n in by_name if n.startswith(nm + '$s_')]:
            if any(o.split(':')[0].endswith('_' + b) or o.split(':')[0] == 'E.' + b for va, o in by_name[cand]) \
                    or cand.endswith('_' + b) or cand.endswith('$s_E.' + b):
                return cand
        if nm + '$' + b in by_name:
            return nm + '$' + b
        return nm if nm in by_name else None

    out, seen, missing = [], set(), []
    for a, nm, b, n in sorted(set(rows)):
        s = spell(nm, b)
        if s is None:
            missing.append((hex(a), nm, b))
            out.append(('#', a, n, nm))     # placeholder: an unreported survivor with these bytes takes the place
            continue
        for x in [s] + sorted(at.get(by_name[s][0][0], [])):
            if x not in seen and (x == s or not x.startswith('_$E')):
                seen.add(x)
                out.append(x)
    # functions of the earlier link in the ordered range that no row names: behind their predecessor
    lo_hi = [va for va, nm, of, f in syms if nm in seen and va < YC_LINKED]
    hi = max(lo_hi) if lo_hi else 0
    extra = 0
    # (in .text$yc / .text$yd too: an initializer without a row must not fall behind the ordered ones; the
    # earlier link must then be one whose initializers stand in link's own order, i.e. one with no $yc order)
    funcs = sorted((va, nm) for va, nm, of, f in syms if f and (va <= hi or (va >= YC and not of.startswith('C.')))
                   and not of.lower().endswith(THUNK_OWNERS)
                   and (not nm.startswith('_$E') or STATIC_TAG in nm)
                   and not nm.startswith('__imp_') and not nm.startswith('$'))
    pos = {x: i for i, x in enumerate(out) if isinstance(x, str)}
    holes = {i: x for i, x in enumerate(out) if not isinstance(x, str)}

    def same_code(a, va, n):
        # n bytes at sh3.exe's a and the earlier link's va equal up to address operands
        x, y = orig.get_data(a - 0x400000, n), ours.get_data(va - 0x400000, n)
        i = 0
        while i < n:
            if x[i] != y[i]:
                # an operand that is an address in both images (absolute, or a rel32 of a call / jmp)
                for j in range(max(0, i - 3), i + 1):
                    u, v = int.from_bytes(x[j:j + 4], 'little'), int.from_bytes(y[j:j + 4], 'little')
                    if j + 4 <= n and 0x400000 <= u < 0x1400000 and 0x400000 <= v < 0x1400000:
                        break
                    if j >= 1 and j + 4 <= n and x[j - 1] == y[j - 1] and x[j - 1] in (0xe8, 0xe9):
                        break
                else:
                    return False
                i = j + 4
                continue
            i += 1
        return True

    prev_listed = None
    inserts = {}
    for va, nm in funcs:
        if nm in pos:
            prev_listed = nm
        elif nm not in seen:
            # a survivor no report row names: the place of the folded-away row with its bytes, if any
            k = next((i for i, (t, a, n, rn) in holes.items() if n and same_code(a, va, n)), None)
            if k is not None:
                out[k] = [out[k][3], nm] + [x for x in sorted(at.get(va, [])) if x != nm and x not in seen
                                 and not x.startswith('$')]
                seen.update(out[k])
                del holes[k]
                print('  survivor %s takes the place of a folded row' % nm)
            else:
                inserts.setdefault(prev_listed, []).append(nm)
                extra += 1
            seen.add(nm)
    final = []
    for x in inserts.get(None, []):
        final.append(x)
    for x in out:
        if isinstance(x, tuple):        # a hole no survivor filled: the row's own name
            x = x[3]
        for y in (x if isinstance(x, list) else [x]):
            final.append(y)
            final.extend(inserts.get(y, []))
    # link reads an order-file name that does not start with '?' as a C name and adds the leading underscore
    final = [x[1:] if x.startswith('_') else x for x in final]
    with open(order, 'w') as f:
        f.write('\n'.join(final) + '\n')
    print('order: %d names (%d report rows below %#x; %d without a linked spelling; %d unreported functions '
          'placed behind their predecessor)' % (len(final), len(set(rows)), tail, len(missing), extra))
    for m in missing[:20]:
        print('  no spelling:', *m)
    for k, v in list(inserts.items())[:20]:
        print('  behind %s: %s' % (k, ' '.join(v)))


if __name__ == '__main__':
    main(sys.argv[1:])
