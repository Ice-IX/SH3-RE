r"""BezierWaypoint.act helper: which import reference order the original object had.

Reads a relink's link.log (/VERBOSE Found lines = pull order), inverts link's IAT qsort for the
original image (linkorder.invert_iat) and prints, per DLL, the original pull order next to ours.
A difference means the object's first-reference order of that DLL's imports differs.

Usage: bw_iat.py [build_dir]     (default E:\SH3\build\relink\bezierwaypoint)
       BW_IAT_IMAGE=<relinked image> bw_iat.py   self-check: inverting our own IAT must give "same"
"""
import os
import re
import sys

import pefile

sys.path.insert(0, os.path.dirname(__file__))
import linkorder  # noqa: E402

ORIG = os.environ.get('BW_IAT_IMAGE', r'E:\SH3\vanilla\steam\BezierWaypoint.act')


def main(argv):
    d = argv[0] if argv else r'E:\SH3\build\relink\bezierwaypoint'
    log = open(os.path.join(d, 'link.log'), encoding='latin1').read().splitlines()
    imp_dll, iat = {}, {}
    pe = pefile.PE(ORIG)
    for desc in pe.DIRECTORY_ENTRY_IMPORT:
        dll = desc.dll.decode()
        iat[dll] = [i.name.decode() for i in desc.imports]
        for n in iat[dll]:
            imp_dll[n] = dll
    keyseq, ours = [], []
    for line in log:
        m = re.search(r'Found .*\((?:__imp_)?(.+)\)\s*$', line) or re.search(r'Found (?:__imp_)?(\S+)\s*$', line)
        if m:
            name = m.group(1)
            if name not in imp_dll and name.startswith('_'):     # C names: _name, _name@n
                name = re.sub(r'@\d+$', '', name[1:])
            if name in imp_dll and (imp_dll[name], name) not in ours:
                keyseq.append(imp_dll[name])
                ours.append((imp_dll[name], name))
            continue
        m = re.search(r'Found \x7f?(\w+)_NULL_THUNK_DATA', line)
        if m:
            dll = [k for k in iat if k.split('.')[0].lower() == m.group(1).lower()][0]
            keyseq.append((dll, None))
            ours.append((dll, None))
    # The qsort permutation only depends on the DLL label sequence, which is the same for the
    # original link and ours: take it from our own (pull order -> IAT) pair and apply its
    # inverse to the original IAT.
    our_iat = {}
    rel = os.path.join(d, os.path.basename(ORIG))
    for desc in pefile.PE(rel).DIRECTORY_ENTRY_IMPORT:
        our_iat[desc.dll.decode()] = [i.name.decode() for i in desc.imports]
    for dll in iat:
        u = [n for m, n in ours if m == dll and n]
        perm = [u.index(n) for n in our_iat[dll]]          # IAT slot k holds pull #perm[k]
        o = [None] * len(u)
        for k, p in enumerate(perm):
            o[p] = iat[dll][k]
        print('== %s: %s' % (dll, 'same' if o == u else 'DIFFERENT'))
        if o != u:
            for i, (a, b) in enumerate(zip(o, u)):
                print('  %2d %s %-60s %s' % (i, ' ' if a == b else '*', a[:60], b[:60]))


if __name__ == '__main__':
    main(sys.argv[1:])
