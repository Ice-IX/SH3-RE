r"""ccec_va.py ORIGVA=NEWVA[:LABEL] [emucheck options]: as callcheck/ccec.py, but our side is given by address
(for TU-local names the map has more than once, e.g. _$E2 of Replay.obj).  Read only; mpcheck triage helper."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import emucheck as E  # noqa: E402

pair, rest = sys.argv[1], sys.argv[2:]
ova_s, nva_s = pair.split('=', 1)
label = nva_s.split(':', 1)[1] if ':' in nva_s else 'pair'
OVA, NVA = int(ova_s, 16), int(nva_s.split(':', 1)[0], 16)
_orig_find = E.find_function


def find_function(func, orig, new, image):
    if func == pair:
        return OVA, NVA, label, 'DIFF'
    return _orig_find(func, orig, new, image)


E.find_function = find_function
sys.exit(E.main([pair] + rest))
