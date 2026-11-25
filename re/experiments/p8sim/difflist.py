"""difflist.py NEW [--all]: the DIFF functions of P8's SH3Sim TUs (ltcgmatch reports) with the original's
address / extent and ours in the functional build NEW (its link map); "-" = no out-of-line copy in NEW (inlined
everywhere or dropped by /OPT:REF).  --all lists every report entry of the P8 TUs.  (P8, docs/dll-rebuild/P8.md)"""
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import emucheck as E  # noqa: E402
import dll_recipes  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
TUS = 'Sim Airplane CostalDefense Hydro Ship Submarine SimUnit Extensible Funnel Sensor SimLabel'.split()
REP = os.path.join(ROOT, 're', 'progress', 'sh3sim', 'silenthunter3', 'src', 'SH3Sim', '%s.ltcg.json')


def p8_functions(all_=False):
    for tu in TUS:
        for f in json.load(open(REP % tu))['functions']:
            if all_ or f['status'] != 'MATCH':
                yield tu, f


def main(argv):
    new_path = argv[0]
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p8dl_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        for tu, f in p8_functions('--all' in argv):
            ova = int(f['address'], 16)
            names = [f['symbol']] + list(f.get('aliases') or [])
            nva = next((new.by_name[n] for n in names if n in new.by_name), None)
            osz = orig.extent(ova) - ova
            nsz = (new.extent(nva) - nva) if nva else 0
            print('%-13s %08x %5d  %s %5s  %-5s %s' % (tu, ova, osz, ('%08x' % nva) if nva else '-' * 8,
                                                     nsz or '-', f['status'], f['symbol']))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
