"""Import pull order of the movietex.act relink against the pull order the original IAT implies
(docs/link710-search-order.md: the IAT is a qsort of the pull order; linkorder.invert_iat).

Reads the relink's link.log (/VERBOSE "Found"/"Loaded" lines), builds the DLL label sequence of
the .idata$5 contributions (imports and null thunks in load order), inverts the original IAT
with it and prints, per DLL, our pull order next to the original's.

Usage: mt_iat.py [build dir]
"""
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import linkorder  # noqa: E402

BUILD = r'E:\SH3\build\relink\movietex'
ORIG = r'E:\SH3\vanilla\steam\movietex.act'


def pull_sequence(log):
    """[(dll, symbol or None)] in load order; None marks a null thunk."""
    seq = []
    found = None
    for line in open(log, errors='replace'):
        m = re.match(r'\s*Found (.*)$', line)
        if m:
            found = m.group(1)
            continue
        m = re.match(r'\s*Loaded (\S+)\((\S+)\)', line)
        if m and found:
            member = m.group(2)
            if member.lower().endswith('.dll'):
                dll = member
                sym = re.search(r'\((\S+)\)\s*$', found)
                name = sym.group(1) if sym else found.strip()
                if name.endswith('_NULL_THUNK_DATA'):
                    seq.append((dll, None))
                elif not name.startswith('__IMPORT_DESCRIPTOR') and name != '__NULL_IMPORT_DESCRIPTOR':
                    if name.startswith('__imp_'):
                        name = name[6:]
                    seq.append((dll, name))
            found = None
    # /VERBOSE lists the search more than once (e.g. after /OPT:REF): keep first occurrences
    out, seen = [], set()
    for x in seq:
        if x not in seen:
            seen.add(x)
            out.append(x)
    return out


def main(argv):
    build = argv[0] if argv else BUILD
    seq = pull_sequence(os.path.join(build, 'link.log'))
    pe = pefile.PE(ORIG)
    iat = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        iat[d.dll.decode()] = [i.name.decode() for i in d.imports]
    # match DLL spellings of the log (member names) to the image's
    canon = {k.lower(): k for k in iat}
    keyseq = [(canon.get(d.lower(), d), None) if s is None else canon.get(d.lower(), d) for d, s in seq]
    try:
        inv = linkorder.invert_iat(keyseq, iat)
    except (KeyError, IndexError) as e:
        raise SystemExit('label sequence does not fit the original IAT: %r' % e)
    ours = {}
    for d, s in seq:
        if s is not None:
            ours.setdefault(canon.get(d.lower(), d), []).append(s)
    theirs = {}
    for m, e in inv:
        if e is not None:
            theirs.setdefault(m, []).append(e)
    for dll in iat:
        o, t = ours.get(dll, []), theirs.get(dll, [])
        print('%s: %s' % (dll, 'same pull order' if o == t else 'DIFFERS'))
        if o != t:
            for i in range(max(len(o), len(t))):
                a = o[i] if i < len(o) else ''
                b = t[i] if i < len(t) else ''
                print('   %s %-62s %s' % (' ' if a == b else '!', a[:62], b[:62]))


if __name__ == '__main__':
    main(sys.argv[1:])
