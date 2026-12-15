"""p2emu.py emucheck-args... : emucheck.py with one extension for package p2: FUNC may be
ORIGVA=NEW[@SYMBOL] (NEW: our address or map symbol; SYMBOL: the name to report/record), for original
functions the sh3match report binds to the wrong compiled function (compiler-generated code)."""
import os, re, sys
sys.path.insert(0, 'E:/SH3/re/tools')
import emucheck

_orig_find = emucheck.find_function


def find_function(func, orig, new, image):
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
sys.exit(emucheck.main(sys.argv[1:]))
