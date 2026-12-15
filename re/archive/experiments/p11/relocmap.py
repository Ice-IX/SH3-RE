"""relocmap.py REPORT.json...: per symbol, the original addresses its relocations point at (reloc_errors 'found')
across the reports, to check that a byte-identical function's data references map one symbol to one object."""
import collections
import json
import sys

m = collections.defaultdict(set)
for p in sys.argv[1:]:
    for f in json.load(open(p))['functions']:
        for e in f.get('reloc_errors', []):
            if len(e) >= 4 and e[3] not in (None, 'None'):
                m[e[1]].add((int(e[3]), f['address']))
for s, v in sorted(m.items()):
    addrs = sorted({a for a, _ in v})
    print('%-40s %s' % (s, ' '.join('%08x' % a for a in addrs)))
