"""matchcheck.py NEW [--tus A,B] [--json OUT] [-v]: every function of the SH3Sim ltcgmatch reports compared by
code in the FUNCTIONAL build NEW (build_dll.py; its link map) against the original (a copy, read as data), with
check_dll.same_code (equal instructions, relocated operands / call targets by name).  ltcgmatch's MATCH is of its
own scratch link (the 36 TUs plus the FITTED SimRefs.cpp); this shows whether the functional build (36 TUs, no
SimRefs) has the same code.  Prints per TU: report MATCH / DIFF, and functional same / differing, and lists the
report-MATCH functions whose functional copy differs (or is missing).  (P8, docs/dll-rebuild/P8.md)"""
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import check_dll  # noqa: E402
import dll_recipes  # noqa: E402
import progress  # noqa: E402


def main(argv):
    new_path = argv[0]
    tus = None
    if '--tus' in argv:
        tus = set(argv[argv.index('--tus') + 1].split(','))
    verbose = '-v' in argv
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p8mc_')
    out = {}
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        tot = [0, 0, 0, 0]
        for p, rep in progress.select_reports('sh3sim'):
            tu = os.path.splitext(os.path.splitext(os.path.basename(p))[0])[0]
            if tus and tu not in tus:
                continue
            c = [0, 0, 0, 0]       # report MATCH same, report MATCH differs, report DIFF same, DIFF differs
            lost = []
            for f in rep['functions']:
                ova = int(f['address'], 16)
                names = [n for n in [f.get('symbol')] + list(f.get('aliases') or []) if n]
                nva = next((new.by_name[n] for n in names if n in new.by_name), None)
                same = bool(nva) and check_dll.same_code(orig.pe, ova, new.pe, nva)
                m = f['status'] == 'MATCH'
                c[(0 if same else 1) if m else (2 if same else 3)] += 1
                out[f['address']] = {'tu': tu, 'symbol': f.get('symbol'), 'report': f['status'], 'same': same,
                                     'new': ('%08x' % nva) if nva else None}
                if m and not same:
                    lost.append('%s %s %s' % (f['address'], ('%08x' % nva) if nva else '-' * 8, f.get('symbol')))
                elif verbose and not m and same:
                    lost.append('%s %s %s (report DIFF, same code)' % (f['address'], '%08x' % nva, f.get('symbol')))
            for i in range(4):
                tot[i] += c[i]
            print('%-16s MATCH %3d (functional differs %3d)  DIFF %3d (functional same %2d)' % (
                tu, c[0] + c[1], c[1], c[2] + c[3], c[2]))
            for l in lost:
                print('    ' + l)
        print('total: MATCH %d (functional differs %d), DIFF %d (functional same %d)' % (
            tot[0] + tot[1], tot[1], tot[2] + tot[3], tot[2]))
        if '--json' in argv:
            with open(argv[argv.index('--json') + 1], 'w', newline='\n') as fh:
                json.dump(out, fh, indent=1, sort_keys=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
