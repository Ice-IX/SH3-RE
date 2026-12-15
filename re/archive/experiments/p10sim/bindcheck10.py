"""bindcheck10.py [PROGRESS_DIR]: every ltcgmatch binding of the P10 TUs whose `Class::Member` (from the bound
decorated symbol) does not appear within 4 lines below its annotation: a similarity misbind (P10 found three:
the CSimUnitNet / CSimShipNet / CSimSubNet SerializeState annotations bound round-robin after an unrelated
change; fixed by `Class::Member` hints on the annotations).  Free functions are checked by name only."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
SRC = os.path.join(ROOT, '..', 'src', 'silenthunter_root', 'silenthunter3', 'src', 'SH3Sim')
TUS = ['AIAirplane', 'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'SimMessages', 'SimNet',
       'SimNetEx']


def names(sym):
    m = re.match(r'\?\?([01])([A-Za-z_0-9]+)@', sym or '')
    if m:
        return [m.group(2) + '::' + ('~' if m.group(1) == '1' else '') + m.group(2), m.group(2) + '(']
    m = re.match(r'\?([A-Za-z_0-9]+)@([A-Za-z_0-9]+)@@', sym or '')
    if m:
        return [m.group(2) + '::' + m.group(1)]
    m = re.match(r'\?([A-Za-z_0-9]+)@@', sym or '')
    if m:
        return [m.group(1) + '(']
    return []


def main(argv):
    prog = argv[0] if argv else os.path.join(ROOT, 'progress')
    bad = 0
    for tu in TUS:
        rep = json.load(open(os.path.join(prog, 'sh3sim', 'silenthunter3', 'src', 'SH3Sim', tu + '.ltcg.json')))
        lines = open(os.path.join(SRC, tu + '.cpp'), encoding='latin1').read().splitlines()
        for f in rep['functions']:
            ns = names(f.get('symbol'))
            ln = f['line']
            win = ' '.join(lines[ln - 1:ln + 4])
            if ns and not any(n in win for n in ns):
                bad += 1
                print('%s %s line %d %s %s: %s not at the annotation' % (tu, f['address'], ln, f['status'],
                                                                         f['symbol'][:70], ns[0]))
    print('%d suspect binding(s)' % bad)


if __name__ == '__main__':
    main(sys.argv[1:])
