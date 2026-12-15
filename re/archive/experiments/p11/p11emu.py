"""p2emu.py emucheck-args... : emucheck.py with one extension for package p2: FUNC may be
ORIGVA=NEW[@SYMBOL] (NEW: our address or map symbol; SYMBOL: the name to report/record), for original
functions the sh3match report binds to the wrong compiled function (compiler-generated code)."""
import os, re, sys
sys.path.insert(0, 'E:/SH3/re/tools')
import emucheck

_orig_find = emucheck.find_function


_inited = set()


def run_inits(orig, new, image):
    """P11_INIT=SYM[,SYM...]: run these functions (the mpglib table initialisers) for real on each side first and
    keep what they write in that side's image data, so the function under test sees initialised tables."""
    names = [n for n in os.environ.get('P11_INIT', '').split(',') if n]
    for s in (orig, new):
        if id(s) in _inited or not names:
            continue
        _inited.add(id(s))
        buf = bytearray(s.image_bytes)
        keep = emucheck.MAX_WRITES
        emucheck.MAX_WRITES = 1 << 23
        for n in names:
            n, _, arg = n.partition('|')        # SYM|ARG: one stack argument (make_decode_tables|32767)
            fo, fn, _, _ = _orig_find(n, orig, new, image)
            va = fo if s is orig else fn
            s.image_bytes = bytes(buf)
            r = emucheck.emulate(s, va, s.extent(va), {k: 0 for k in ('eax', 'ecx', 'edx', 'ebx', 'esi', 'edi',
                                                                      'ebp')},
                                 [int(arg, 0) if arg else 0] + [0] * 11, 1, 0, {'fill': 'mixed', 'max_insns': 60000000, 'pops': {},
                                                  'fpcw': 0x027f})
            if r['outcome'] != 'return':
                raise SystemExit('p11emu: init %s did not return on the %s side (%s)' % (n, s.label, r['outcome']))
            k = 0
            for a, v in r['writes'].items():
                if s.lo <= a < s.hi:
                    buf[a - s.lo] = v
                    k += 1
            print('  init %s on the %s side: %d bytes of image data' % (n, s.label, k))
        emucheck.MAX_WRITES = keep
        s.image_bytes = bytes(buf)


def find_function(func, orig, new, image):
    run_inits(orig, new, image)
    m = re.fullmatch(r'(?:0x)?([0-9a-fA-F]{8})=([^#]+)(?:#(.+))?', func)
    if not m:
        return _orig_find(func, orig, new, image)
    ova = int(m.group(1), 16)
    n = m.group(2)
    nva = int(n, 16) if re.fullmatch(r'(0x)?[0-9a-fA-F]{8}', n) else new.by_name[n]
    sym = m.group(3) or (n if not re.fullmatch(r'(0x)?[0-9a-fA-F]{8}', n) else None)
    status = None
    import progress
    for p, rep in progress.select_reports(image):
        for f in rep['functions']:
            if int(f['address'], 16) == ova:
                status = f.get('status')
                sym = sym or f.get('symbol')
    return ova, nva, sym, status


emucheck.find_function = find_function

# P11_FTOL=1 (ftol.py): our image's real __ftol2 code runs (followed) where the original's MSVCR71 _ftol import
# is emulated by emucheck's truncating _ftol model; neither is recorded in the call trace, and a read of an IAT
# slot (VC6 calls an import through its thunk, cl 13.10 through `call [__imp_X]`) is not a difference.
if os.environ.get('P11_FTOL') == '1':
    emucheck.SILENT |= {'__ftol2', 'imp:msvcr71.dll!_ftol'}
    _orig_tr = emucheck.Translator

    class _Tr(_orig_tr):
        def __init__(self, orig, new):
            _orig_tr.__init__(self, orig, new)
            va = new.by_name['__ftol2']
            emucheck.FOLLOW_RANGES.setdefault(new.label, []).append((va, new.extent(va)))
            print('  following our __ftol2 at 0x%08x (real code)' % va)

    emucheck.Translator = _Tr
    _orig_cmp = emucheck.compare

    def _cmp(t, ra, rb, rkind, ftol):
        diffs, nclose = _orig_cmp(t, ra, rb, rkind, ftol)
        keep = []
        for d in diffs:
            if d.startswith('reads') and 'of iat ' in d and d.count('; ') == 0:
                continue
            keep.append(d)
        return keep, nclose

    emucheck.compare = _cmp
sys.exit(emucheck.main(sys.argv[1:]))
