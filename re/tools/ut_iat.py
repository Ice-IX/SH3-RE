r"""Utils.dll relink: the IAT (.idata$5) qsort, ours vs the original (docs/utils.md "IAT order").

  ut_iat.py [link.log]

Reads the load sequence of import members from the relink's /VERBOSE log (first library
search), labels each .idata$5 contribution with its DLL (imports and null thunks; descriptors
contribute nothing), sorts it with linkorder.sort_idata (link's unstable CRT qsort), drops
the imports that are not in our image (phantoms: pulled, then discarded by /OPT:REF) and
checks the result against our IAT.  Then prints, per DLL, how many IAT slots differ from the
original.  API: sequence(), check(labels) for what-if label sequences.
"""
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import linkorder  # noqa: E402

LOG = r'E:\SH3\build\relink\utils\link.log'
ORIG = r'E:\SH3\GWX\Utils.dll'
OURS = r'E:\SH3\build\relink\utils\Utils.dll'


def sequence(log=LOG):
    """[(dll, symbol or None for the null thunk)] in load order (import members only)."""
    out = []
    found = None
    for line in open(log, errors='replace'):
        if line.startswith('Generating .exp') or line.startswith('Finished searching'):
            break
        m = re.match(r'\s+Found (?:".*" \()?(\S+?)\)?$', line.rstrip())
        if m:
            found = m.group(1)
            continue
        m = re.match(r'\s+Loaded (\S+)\((.+)\)\s*$', line)
        if m and m.group(2).lower().endswith('.dll'):
            dll = m.group(2)
            if found.startswith('__IMPORT_DESCRIPTOR') or found == '__NULL_IMPORT_DESCRIPTOR':
                continue
            if 'NULL_THUNK_DATA' in found:
                out.append((dll, None))
            else:
                name = found[6:] if found.startswith('__imp_') else found
                if not name.startswith('?'):        # C names: decoration -> the hint/name string
                    name = re.sub(r'@\d+$', '', name[1:] if name.startswith('_') else name)
                out.append((dll, name))
    return out


def iat(path):
    pe = pefile.PE(path)
    out = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        out[d.dll.decode()] = [(i.name or b'#%d' % i.ordinal).decode() for i in sorted(d.imports, key=lambda i: i.address)]
    pe.close()
    return out


def hint_order(path):
    pe = pefile.PE(path)
    out = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in sorted(d.imports, key=lambda i: i.hint_name_table_rva or 0):
            out.setdefault(d.dll.decode(), []).append((i.name or b'#%d' % i.ordinal).decode())
    pe.close()
    return out


def sort_visible(seq, visible):
    res, _ = linkorder.sort_idata(seq)
    return {d: [x for x in v if x in visible.get(d, ())] for d, v in res.items()}


def main(argv):
    seq = sequence(argv[0] if argv else LOG)
    ours, orig = iat(OURS), iat(ORIG)
    vis = {d: set(v) for d, v in ours.items()}
    model = sort_visible(seq, vis)
    print('model vs our IAT:', 'exact' if all(model[d] == ours[d] for d in ours) else
          {d: sum(a != b for a, b in zip(model[d], ours[d])) for d in ours})
    from collections import Counter
    print('labels:', dict(Counter(d for d, _ in seq)))
    for d in orig:
        n = sum(a != b for a, b in zip(orig[d], ours[d]))
        print('  %-16s %3d entries, %3d slots differ from the original' % (d, len(orig[d]), n))


if __name__ == '__main__':
    main(sys.argv[1:])
