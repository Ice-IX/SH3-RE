"""p2rev.py IMAGE ADDR SYMBOL TEXT : add a review evidence line to re/tools/data/func_eq/IMAGE.json
(replaces an earlier 'review' line of package p2 for that address)."""
import json, os, sys
image, addr, sym, text = sys.argv[1:5]
path = os.path.join('E:/SH3/re/tools/data/func_eq', image + '.json')
data = json.load(open(path)) if os.path.exists(path) else {}
e = data.setdefault(addr.lower(), {'symbol': sym, 'evidence': []})
e['symbol'] = sym
e['evidence'] = [x for x in e['evidence'] if not x.startswith('review 2026-11-21 P2')]
e['evidence'].insert(0, 'review 2026-11-21 P2: ' + text)
with open(path, 'w', newline='\n') as f:
    json.dump(data, f, indent=1, sort_keys=True)
    f.write('\n')
print('ok', path, addr)
