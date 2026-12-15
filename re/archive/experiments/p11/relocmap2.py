"""relocmap2.py REPORT.json...: for the byte-identical functions (byte_diffs 0) only, every relocation target
symbol and the original address(es) it stands for; flags a symbol with two addresses or two symbols sharing
one address (a data reference that would be a real difference)."""
import collections
import json
import sys

m = collections.defaultdict(set)
users = collections.defaultdict(set)
for p in sys.argv[1:]:
    for f in json.load(open(p))['functions']:
        if f.get('byte_diffs') != 0:
            continue
        for e in f.get('reloc_errors', []):
            if len(e) >= 4 and e[3] not in (None, 'None'):
                m[e[1]].add(int(e[3]))
                users[e[1]].add(f['address'])
rev = collections.defaultdict(set)
for s, v in m.items():
    for a in v:
        rev[a].add(s)
bad = 0
for s, v in sorted(m.items()):
    flag = ''
    if len(v) > 1:
        flag = '  <-- several addresses'
        bad += 1
    print('%-50s %s%s   (%s)' % (s, ' '.join('%08x' % a for a in sorted(v)), flag, ','.join(sorted(users[s]))))
for a, ss in rev.items():
    if len(ss) > 1:
        print('address %08x shared by %s' % (a, ' '.join(sorted(ss))))
        bad += 1
print('problems:', bad)
