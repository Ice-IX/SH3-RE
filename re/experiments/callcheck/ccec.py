r"""ccec.py ORIGVA=OURSYMBOL [emucheck options]: emucheck.py for a pair the reports do not annotate (a function
callcheck's coverage pass found, e.g. the original's CDamageMessage deleting destructor 0x10005f60).  The pair
is given explicitly; everything else is emucheck as is (the tool itself is not changed: emucheck is frozen,
this wrapper only answers its function lookup for that one pair)."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import emucheck as E  # noqa: E402

pair, rest = sys.argv[1], sys.argv[2:]
ova_s, sym = pair.split('=', 1)
OVA = int(ova_s, 16)
_orig_find = E.find_function


def find_function(func, orig, new, image):
    if func == pair:
        return OVA, new.by_name.get(sym), sym, 'DIFF'
    return _orig_find(func, orig, new, image)


E.find_function = find_function
sys.exit(E.main([pair] + rest))
