"""n2merge.py EVIDENCE.json [--write]: N2's merge into re/tools/data/func_eq/sh3sim.json (in the coordinator's
write window): EVIDENCE = {original address: {"symbol": decorated name (new entries only), "evidence": [lines]}}.
Existing entries keep their evidence as a prefix and get N2's lines appended; new entries are created; no other
key is touched.  Without --write: prints what would change.  With --write: one write, then re-reads and verifies
that every other entry is byte-for-byte as before."""
import json
import os
import sys

PATH = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools', 'data',
                                     'func_eq', 'sh3sim.json'))


def main(argv):
    ev = json.load(open(argv[0]))
    before = json.load(open(PATH))
    after = json.loads(json.dumps(before))
    for a, e in ev.items():
        if a in after:
            after[a]['evidence'] = list(after[a]['evidence']) + [x for x in e['evidence']
                                                                 if x not in after[a]['evidence']]
        else:
            after[a] = {'symbol': e['symbol'], 'evidence': list(e['evidence'])}
        print('%s %s: %d -> %d evidence lines' % (a, after[a]['symbol'], len((before.get(a) or {}).get('evidence', [])),
                                                  len(after[a]['evidence'])))
    if '--write' not in argv:
        return 0
    with open(PATH, 'w', newline='\n') as f:
        json.dump(after, f, indent=1, sort_keys=True)
        f.write('\n')
    check = json.load(open(PATH))
    assert set(check) == set(before) | set(ev), 'key set'
    for k in before:
        if k not in ev:
            assert check[k] == before[k], k
        else:
            assert check[k]['evidence'][:len(before[k]['evidence'])] == before[k]['evidence'], k
    print('written and verified: %d entries (%d before)' % (len(check), len(before)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
