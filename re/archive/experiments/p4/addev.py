r"""addev.py IMAGE ORIGADDR "TEXT": add (or replace, same first word + package tag) a written evidence line to
re/tools/data/func_eq/IMAGE.json, in emucheck.record's format (P4 review package, docs/dll-rebuild/P4.md).
Lines starting with 'review ' replace an earlier 'review ... P4' line of the same entry."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PATH = os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq')


def main(argv):
    image, addr, text = argv[0], argv[1].lower().replace('0x', ''), argv[2]
    path = os.path.join(PATH, image + '.json')
    data = json.load(open(path)) if os.path.exists(path) else {}
    if addr not in data:
        if len(argv) < 4:
            raise SystemExit('addev: %s not in %s and no symbol given' % (addr, path))
        data[addr] = {'symbol': argv[3], 'evidence': []}
    e = data[addr]
    tag = text.split(' ')[0]
    e['evidence'] = [x for x in e['evidence'] if not (x.startswith(tag + ' ') and ' P4' in x and tag != 'emucheck')]
    e['evidence'].append(text)
    with open(path, 'w', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')


if __name__ == '__main__':
    main(sys.argv[1:])
