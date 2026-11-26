r"""record.py [--write]: apply func_eq_n4.json to re/tools/data/func_eq/<image>.json (N4's addresses only).  A fresh
read of each file; the file's own formatting is checked to round-trip (json indent 1) before anything is written;
new entries get the evidence line plus the byte-level note, existing ones get the line appended.  Without --write
only prints what would change.  After writing, re-reads the file and checks that every other entry is intact."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FEQ = r'E:\SH3\re\tools\data\func_eq'
BYTE_NOTE = ('N4 2026-11-26: the byte-level build stays MATCH (the hook is under the functional-build define; '
             'without it every object of the image is identical: re/experiments/cpdll/n4/objcmp.py, 69 TUs)')


def dump(d):
    return json.dumps(d, indent=1, ensure_ascii=False)


def main(write, prop_file='func_eq_n4.json'):
    prop = json.load(open(os.path.join(HERE, prop_file)))
    for image, entries in prop.items():
        path = os.path.join(FEQ, image + '.json')
        text = open(path, encoding='utf-8').read()
        d = json.loads(text)
        nl = '\n' if text.endswith('\n') else ''
        if dump(d) + nl != text:
            raise SystemExit('%s: formatting does not round-trip; not written' % path)
        before = {k: v for k, v in d.items() if k not in entries}
        for addr, e in entries.items():
            if 'evidence_append' in e:
                if addr not in d:
                    raise SystemExit('%s %s: no entry to append to' % (image, addr))
                for line in e['evidence_append']:
                    if line not in d[addr]['evidence']:
                        d[addr]['evidence'].append(line)
            else:
                if addr in d:
                    raise SystemExit('%s %s: entry exists already' % (image, addr))
                d[addr] = {'evidence': list(e['evidence']) + [BYTE_NOTE], 'symbol': e['symbol']}
            print('%s %s: %d evidence lines' % (image, addr, len(d[addr]['evidence'])))
        d = dict(sorted(d.items()))
        if write:
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write(dump(d) + nl)
            again = json.load(open(path, encoding='utf-8'))
            assert all(again[k] == v for k, v in before.items()), path
            assert len(again) == len(before) + len(entries), path
            print('  written and verified: %d entries (%d others intact)' % (len(again), len(before)))


if __name__ == '__main__':
    # an optional proposal file name (default func_eq_n4.json; the FixSpeechRepeat round: func_eq_n4_fix.json)
    files = [a for a in sys.argv[1:] if a.endswith('.json')]
    main('--write' in sys.argv, *files[:1])
