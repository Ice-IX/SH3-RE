"""Derive the import pull order that reproduces an original IAT, using the
link.exe 7.10 model (linkorder.py) and a /VERBOSE log of a trial relink.

The trial link fixes the *sequence of DLLs* in .idata$5 load order (which DLL
each loaded import member / null thunk belongs to).  link.exe orders the IAT by
an unstable qsort over that sequence, so inverting the original IAT through the
same sequence gives the exact symbol pull order needed.  Feed that order back
into the layout as the order of each piece's import references.

Usage: iatfit.py <verbose.log> <original image> <out.json>
       iatfit.py --hint-name <original image> <out.json>

--hint-name (preferred) reads the pull order directly from the original's
hint/name table: link.exe emits .idata$6 in load order, and imports dropped by
/OPT:REF (referenced only from discarded COMDATs) leave no entry, so the
table's address order IS the original load order of the surviving imports
(tests/test_comdat_imports.py).  Ordinal imports (no hint/name entry) are placed
before their DLL's name string.  The IAT inversion above is exact only when the
model also knows the discarded ("phantom") imports, so it is kept for analysis.
"""
import json
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(__file__))
from linkorder import invert_iat  # noqa: E402

LOADED = re.compile(r'^\s+Loaded (.+?)\((.+?)\)\s*$')
DECORATED = re.compile(r'\(([^()\s]+)\)\s*$')


def found_symbol(text):
    """/VERBOSE prints C++ symbols as 'demangled (decorated)'; return the decorated name."""
    m = DECORATED.search(text)
    return m.group(1) if m and ' ' in text else text.strip()


def load_sequence(log_text):
    """[(member DLL name, is_null_thunk)] for import members in load order.

    /VERBOSE prints 'Loaded <lib>(<member>)' for each member; import members are
    named after their DLL.  A DLL's null thunk member (\\x7f<dll>_NULL_THUNK_DATA)
    is loaded once, after its descriptor; descriptor and NULL_IMPORT_DESCRIPTOR
    members carry no .idata$5 and are skipped.
    """
    seq = []
    pending = None
    for line in log_text.splitlines():
        if 'Found ' in line:
            pending = found_symbol(line.split('Found ', 1)[1])
            continue
        m = LOADED.match(line)
        if not m or pending is None:
            continue
        member = m.group(2)
        if not member.lower().endswith(('.dll', '.act', '.exe')):
            pending = None
            continue
        if pending.startswith('__IMPORT_DESCRIPTOR_') or pending == '__NULL_IMPORT_DESCRIPTOR':
            pending = None
            continue
        if pending.startswith('\x7f') or pending.endswith('_NULL_THUNK_DATA'):
            seq.append((member, True))
        else:
            seq.append((member, False))
        pending = None
    return seq


def hint_name_order(image):
    """[(dll, name)] of the image's imports in .idata$6 (load) order."""
    pe = pefile.PE(image)
    rows, ordinals = [], {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        dll = d.dll.decode('latin1')
        for k, imp in enumerate(d.imports):
            v = pe.get_dword_at_rva(d.struct.OriginalFirstThunk + 4 * k)
            name = '#%d' % imp.ordinal if imp.import_by_ordinal else imp.name.decode('latin1')
            if v & 0x80000000:
                ordinals.setdefault(dll, []).append(name)
            else:
                rows.append((v, dll, name))
        rows.append((d.struct.Name, dll, None))
    pe.close()
    out = []
    for v, dll, name in sorted(rows):
        if name is None:
            out += [(dll, n) for n in ordinals.pop(dll, [])]
        else:
            out.append((dll, name))
    return out


def main(argv):
    if argv[0] == '--hint-name':
        image, out = argv[1:]
        order = hint_name_order(image)
        with open(out, 'w') as f:
            json.dump([[d, n] for d, n in order], f, indent=0)
        print('pull order for %d imports written to %s' % (len(order), out))
        return
    log, image, out = argv
    seq = load_sequence(open(log, encoding='latin1').read())
    pe = pefile.PE(image)
    # ordinal imports are keyed '#<ordinal>' (pefile resolves some to names; see layoututil)
    iat = {d.dll.decode('latin1'): ['#%d' % i.ordinal if i.import_by_ordinal else i.name.decode('latin1')
                                    for i in d.imports]
           for d in pe.DIRECTORY_ENTRY_IMPORT}
    keyseq = [(m, None) if null else m for m, null in seq]
    counts = {}
    for m, null in seq:
        if not null:
            counts[m] = counts.get(m, 0) + 1
    bad = {m: (counts.get(m, 0), len(v)) for m, v in iat.items() if counts.get(m, 0) != len(v)}
    if bad:
        raise SystemExit('trial link loads a different number of imports per DLL: %s' % bad)
    order = invert_iat(keyseq, iat)
    with open(out, 'w') as f:
        json.dump([[m, e] for m, e in order if e is not None], f, indent=0)
    print('pull order for %d imports written to %s' % (sum(1 for m, e in order if e), out))


if __name__ == '__main__':
    main(sys.argv[1:])
