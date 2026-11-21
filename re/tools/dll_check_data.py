r"""dll_check_data.py [IMAGE ...] [--check]: the committed reference data of check_dll.py
(re/tools/data/dll_check/<image>.json; docs/dll-rebuild/DLL_OVERVIEW.md "Build tooling").

check_dll.py names the ORIGINAL's functions and data (vftable slot targets, the extents of exported data
and vftables) by the re/progress reports, which are git-ignored: a clone of the public repository has
none, and every exported vftable slot failed there ("original target has no known name", s1a fix
2026-11-21).  This tool writes, per image, what the check needs from those reports, as names and numbers
only (no byte of the game):

  names     {"<va hex>": [decorated names]} of the reports' names at every address of the original's
            non-code sections and at every code address a relocated dword of a non-code section points to
            (vftable slots, function pointers in data): exactly the names check() consults
  vftables  {exported ??_7 name: slot count} and data {exported datum: extent in bytes}, as the check
            measures them with the reports' names (check() uses these for the original, so the lengths do
            not depend on which names are present)
  original  size, PE TimeDateStamp and SHA-256 of the original the data was made from (check_dll.py
            warns when it is given another file)

IMAGE: dll_recipes.py keys (default: every recipe whose image has reports and whose original exists).
--check: regenerate in memory and compare with the committed files (exit 1 on a difference).
Maintainer step after a report change that renames functions; reads re/progress and the originals
(read as data).  Pipeline role: data generator for check_dll.py.
"""
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import check_dll  # noqa: E402
import dll_recipes  # noqa: E402

DATA = os.path.join(HERE, 'data', 'dll_check')


def make(key):
    r = dll_recipes.RECIPES[key]
    A = check_dll.PE(r['original'])
    n = check_dll.name_original(A, r['image'])
    if not n:
        raise SystemExit('%s: no report names (re/progress/%s missing?)' % (key, r['image']))
    want = set(va for va in A.names if not A.is_code(va) and A.section_of(va))
    for rv in A.relocs:
        if not A.is_code(rv):
            t = A.u32(rv)
            if t is not None and A.is_code(t):
                want.add(t)
    names = {'%08x' % va: sorted(A.names[va]) for va in sorted(want) if va in A.names}
    vft, data = {}, {}
    for name, (o, va) in sorted(A.exports.items()):
        if A.is_code(va):
            continue
        if name.startswith('??_7'):
            vft[name] = len(check_dll.vft_slots(A, va))
        else:
            nx = A.next_named(va)
            data[name] = min((nx - va) if nx else check_dll.DATA_CAP, check_dll.DATA_CAP)
    raw = open(r['original'], 'rb').read()
    return {'_comment': 'check_dll.py reference data, written by re/tools/dll_check_data.py from the re/progress '
                        'reports: names and numbers of the original image only (no code or data bytes)',
            'image': r['image'], 'dll': r['dll'],
            'original': {'size': len(raw), 'sha256': hashlib.sha256(raw).hexdigest(),
                         'timestamp': '%08x' % A.pe.FILE_HEADER.TimeDateStamp},
            'names': names, 'vftables': vft, 'data': data}


def path_of(image):
    return os.path.join(DATA, image + '.json')


def main(argv):
    check = '--check' in argv
    keys = [a for a in argv if not a.startswith('-')]
    if not keys:
        import progress
        keys = [k for k, r in dll_recipes.RECIPES.items()
                if os.path.exists(r['original']) and progress.select_reports(r['image']) and not r.get('missing')]
    os.makedirs(DATA, exist_ok=True)
    bad = 0
    for k in keys:
        d = make(k)
        p = path_of(dll_recipes.RECIPES[k]['image'])
        if check:
            old = json.load(open(p)) if os.path.exists(p) else None
            same = old == d
            bad += not same
            print('%-16s %s' % (k, 'same' if same else 'DIFFERS (regenerate)'))
            continue
        with open(p, 'w', newline='\n') as f:
            json.dump(d, f, indent=0, sort_keys=True)
            f.write('\n')
        print('%-16s %d names, %d vftables, %d data items -> %s' % (k, len(d['names']), len(d['vftables']),
                                                                   len(d['data']), os.path.relpath(p, HERE)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
