"""summ.py RUNLOG...: per function of a runcases.py log: runs, PASS, PASS-SPILL, FAIL by kind (DIFFERENT at 53-bit /
24-bit, no case returning (all faulted / timed out), HUNG), so the failing functions stand out.  (P8)"""
import collections
import re
import sys


def main(argv):
    st = collections.OrderedDict()
    for path in argv:
        for line in open(path, encoding='utf-8', errors='replace'):
            m = re.match(r'(PASS|FAIL) (\S+)\s+run (\d+) fpcw (0x[0-9a-f]+): (.*)', line)
            if not m:
                continue
            ok, fn, run, fp, rest = m.groups()
            s = st.setdefault(fn, collections.Counter())
            s['runs'] += 1
            if ok == 'PASS':
                s['spill' if 'PASS-SPILL' in rest else 'pass'] += 1
            elif 'HUNG' in rest:
                s['hung'] += 1
            elif ' 0 DIFFERENT' in rest:
                s['noreturn'] += 1
            else:
                s['diff53' if fp == '0x027f' else 'diff24'] += 1
    for fn, s in st.items():
        bad = s['hung'] + s['noreturn'] + s['diff53'] + s['diff24']
        print('%s %-10s runs %3d pass %3d spill %3d | diff53 %d diff24 %d noreturn %d hung %d' % (
            'FAIL' if bad else 'ok  ', fn, s['runs'], s['pass'], s['spill'], s['diff53'], s['diff24'],
            s['noreturn'], s['hung']))


if __name__ == '__main__':
    main(sys.argv[1:])
