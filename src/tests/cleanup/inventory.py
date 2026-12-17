r"""inventory.py [--by-module] [--json F]: the cleanup's counts (docs/cleanup/CLEANUP_WORKPLAN.md section 2), recounted
on the current sources (src/silenthunter_root/silenthunter3/src, .cpp / .h / .inl).  Each row is a regular expression
count, so the numbers track the work: a group's kind should fall to zero (or to its kept sites) when it is done.
The counts are approximate where the kind is a matter of judgement (the plan's numbers came from a fuller manual
inventory); they are comparable from run to run.
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, '..', '..', 'silenthunter_root', 'silenthunter3', 'src'))
EXT = ('.cpp', '.h', '.inl', '.c')

# (group, kind, pattern counted per line or per match, 'lines' | 'matches')
KINDS = [
    ('C1/C9', 'FITTED markers (lines)', r'\bFITTED\b', 'lines'),
    ('C9', '// FUNCTION: / STUB: address lines', r'^\s*//\s*(FUNCTION|STUB):', 'lines'),
    ('C2', 'late inlines (calls)', r'\b(?:PV|RM|NS|MN|PB|GI|MG|UA|PA|SB|MB)_L(?:ate)?\d*(?:_\d+)?\(\)\s*;', 'matches'),
    ('C2', 'if (0) references', r'\bif\s*\(\s*0\s*\)', 'lines'),
    ('C1', '#if 0 blocks', r'^\s*#\s*if\s+0\b', 'lines'),
    ('C2', 'ICF nodes', r'\b\w*(?:FittedIcfNode|IcfFit)\w*', 'matches'),
    ('C2/C7', 'volatile (lines)', r'\bvolatile\b', 'lines'),
    ('C7', '__declspec(noinline)', r'__declspec\s*\(\s*noinline\s*\)', 'matches'),
    ('C7', '__forceinline', r'\b__forceinline\b', 'matches'),
    ('C7', 'pin macros (*_PINS)', r'\b[A-Z]{2,3}_[A-Z]{2,4}_PINS\b', 'matches'),
    ('C9', '#line directives', r'^\s*#\s*line\b', 'lines'),
    ('C3', 'property-table literal offsets', r'Prop\s*\(.*\(void\s*\*\)\s*0x[0-9A-Fa-f]+', 'lines'),
    ('C4/C5', 'raw offset reads (char*)p + 0x..', r'\(\s*(?:const\s+)?char\s*\*\s*\)\s*\(?\s*\w+[\w\->.]*\s*\)?\s*\+\s*0x[0-9A-Fa-f]+', 'matches'),
    ('C4', 'own-class offset macros (PB_AT, SUB_F, TUBE_F, FLD ...)', r'\b(?:PB_AT|PB_CAREER|SUB_[FDBP]|SUBP_\w+|TUBE_[FB]|BANK_F|FLDP?|CAMF|MATF|TEX_\w+)\s*\(', 'matches'),
    ('C5', 'foreign-object macros (ENV_AT, SIMSTR, MODCAM, SHIP_F ...)', r'\b(?:ENV_AT|SIMSTR|MODCAMI?|SHIP_F|HYD_GEO|SUB_GEO|GEO_F|REC_F|CC_FIELD|GPS_FIELD)\s*\(', 'matches'),
    # C11: the map, periscope and radar views are classes of their own named "view" (not overlays of another class's
    # layout): CMapView / CAttackMapView / CNavMapView (Menu/MapView.h), CPeriscopeView (Menu/Periscope.h) and
    # CRadarView (SH3Controllers/RadarView.h, an exported name)
    ('C5', '...View / ...V structs', r'^\s*(?:struct|class)\s+(?!(?:CMapView|CAttackMapView|CNavMapView|CPeriscopeView|CRadarView)\b)\w+(?:View|V)\b(?!\s*;)', 'lines'),
    ('C9', 'placeholder members (m_xNN, m_NNN, _unk)', r'\bm_(?:x[0-9a-fA-F]+|[0-9a-f]{2,4}|unk\w*)\b|\b_unk\w*', 'matches'),
    # C12: the same placeholders with a type prefix (m_n1C, m_fA8, m_pContacts: named after the offset).  A few hits are real
    # names (m_p1 / m_p2, the two points of a segment): C12 keeps those and lists them.
    ('C12', 'typed placeholder members (m_n1C, m_fA8, m_pContacts ...)', r'\bm_(?:n|f|p|b|d|w|s|v|sz|psz|by|u|i|c|h|l|dw)(?=[0-9A-Fa-f]*[0-9])[0-9A-Fa-f]{1,4}\b', 'matches'),
    ('C9', 'address-named globals (g_ / s_ + hex)', r'\b[gs]_[0-9a-f]{6}\b', 'matches'),
    ('C9b', '#if _MSC_VER >= 1900 blocks', r'^\s*#\s*(?:el)?if\b.*_MSC_VER\s*>=?\s*19\d\d', 'lines'),
    ('C9b', 'SH3_STL_PAD uses', r'\bSH3_STL_PAD\b', 'matches'),
]


def module_of(path):
    rel = os.path.relpath(path, SRC).replace('\\', '/')
    return rel.split('/')[0] if '/' in rel else '(top)'


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--by-module', action='store_true')
    ap.add_argument('--json')
    args = ap.parse_args()
    pats = [(g, k, re.compile(p), how) for g, k, p, how in KINDS]
    total = {k: 0 for _, k, _, _ in KINDS}
    files = {k: set() for _, k, _, _ in KINDS}
    per_mod = {}
    placeholders = 0
    for root, _, names in os.walk(SRC):
        for n in names:
            if not n.lower().endswith(EXT):
                continue
            p = os.path.join(root, n)
            if re.match(r'Placeholder\d*\.cpp$', n):
                placeholders += 1
            with open(p, encoding='latin-1') as f:
                lines = f.read().split('\n')
            mod = module_of(p)
            for g, k, rx, how in pats:
                c = 0
                for l in lines:
                    if how == 'lines':
                        c += 1 if rx.search(l) else 0
                    else:
                        c += len(rx.findall(l))
                if c:
                    total[k] += c
                    files[k].add(p)
                    per_mod.setdefault(k, {}).setdefault(mod, 0)
                    per_mod[k][mod] += c
    print('%-6s %-58s %8s %6s' % ('group', 'kind', 'count', 'files'))
    for g, k, _, _ in KINDS:
        print('%-6s %-58s %8d %6d' % (g, k, total[k], len(files[k])))
        if args.by_module and total[k]:
            top = sorted(per_mod[k].items(), key=lambda x: -x[1])[:8]
            print('         ' + ', '.join('%s %d' % kv for kv in top))
    print('%-6s %-58s %8d' % ('C2', 'Placeholder*.cpp files', placeholders))
    if args.json:
        with open(args.json, 'w') as f:
            json.dump({'totals': total, 'files': {k: len(v) for k, v in files.items()},
                       'placeholders': placeholders, 'by_module': per_mod}, f, indent=1)
    return 0


if __name__ == '__main__':
    sys.exit(main())
