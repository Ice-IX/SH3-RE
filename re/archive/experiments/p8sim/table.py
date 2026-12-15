"""table.py ENTRIES.json RUNLOG...: the per-function table of docs/dll-rebuild/P8.md (markdown on stdout) from
the entries of entries.py and the runcases logs.  (P8)"""
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import difflist  # noqa: E402
import entries as EN  # noqa: E402


def main(argv):
    ent = json.load(open(argv[0]))
    st = collections.defaultdict(collections.Counter)
    for path in argv[1:]:
        for line in open(path, encoding='utf-8', errors='replace'):
            m = re.match(r'(PASS|FAIL) (\S+)\s+run (\d+) fpcw (0x[0-9a-f]+): (.*)', line)
            if m:
                s = st[m.group(2)]
                s['runs'] += 1
                s['spill'] += 'PASS-SPILL' in m.group(5)
                s['fail'] += m.group(1) == 'FAIL'
    print('| TU | address | function | runs | spill | fail 53 / 24 | verdict |')
    print('|---|---|---|---|---|---|---|')
    for tu, f in difflist.p8_functions():
        va = f['address']
        s = st[va]
        sym = f['symbol']
        verdict = 'FUNC-EQ' if va in ent else 'DIFF'
        if va in EN.EXCEPTION:
            verdict += ', 53-bit exception'
        note = EN.REVIEW.get(va, '')
        print('| %s | %s | `%s` | %d | %d | %s | %s%s |' % (tu, va, sym, s['runs'], s['spill'],
                                                         ('%d / 0' % s['fail']) if s['fail'] else '0', verdict,
                                                         (': ' + note) if note else ''))


if __name__ == '__main__':
    main(sys.argv[1:])
