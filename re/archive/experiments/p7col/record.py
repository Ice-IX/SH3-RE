"""record.py ENTRIES.json: merges the P7 FUNC-EQ entries ({original va: {"symbol": ..., "evidence": [...]}}) into
re/tools/data/func_eq/sh3collisions.json (read, update only these addresses, write; the file is shared with P6,
so keep the window short and tell the coordinator).  Existing evidence lines of an address are kept unless they
start with "P7 " (replaced)."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.normpath(os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq', 'sh3collisions.json'))


def main(argv):
    new = json.load(open(argv[0]))
    data = json.load(open(PATH)) if os.path.exists(PATH) else {}
    for va, e in new.items():
        cur = data.setdefault(va, {'symbol': e['symbol'], 'evidence': []})
        cur['symbol'] = e['symbol']
        cur['evidence'] = [x for x in cur.get('evidence', []) if not x.startswith('P7 ')] + e['evidence']
    with open(PATH, 'w', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')
    print('%d P7 entries merged into %s (%d entries)' % (len(new), PATH, len(data)))


if __name__ == '__main__':
    main(sys.argv[1:])
