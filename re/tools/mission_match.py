r"""sh3match.py with a better binding step (Mission project helper).

sh3match binds annotations to compiled functions greedily in source order, so an
annotation whose function does not match yet can steal a small unrelated COMDAT
(an inline ctor/dtor) or a sibling function.  This variant binds globally: all
(annotation, function) pairs are scored and assigned best-first, with a bonus for
equal size and a penalty for import relocations that point at a different IAT
slot.  Verification is identical to sh3match.py.

The report is NOT written to the progress tree (re/progress), which belongs to sh3match.py.
Both tools used to write the same <tu>.json there, so whichever ran last won, and
mission_match's binding of body-less markers produced a false CONFLICT in progress.py
(0x4bb720, MisUnitsConfig, 2026-10-28).  mission_match writes its report and object below
MISSION_MATCH_DIR (default E:\SH3\build\mission_match; env var of the same name overrides).
Run sh3match.py to record progress.  tests/test_mission_match_report.py.

Usage: mission_match.py <path\to\File.cpp> [--show]
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as sm  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402
from match import match_object, show_diff  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402

# report/object root, deliberately outside sm.PROGRESS (see the module docstring)
MISSION_MATCH_DIR = os.environ.get('MISSION_MATCH_DIR') or r'E:\SH3\build\mission_match'


def report_dir(image_key, tu, root=None):
    """Directory for this TU's mission_match report and object; never inside the progress tree."""
    d = os.path.join(root or MISSION_MATCH_DIR, image_key, os.path.dirname(tu))
    prog = os.path.normcase(os.path.abspath(sm.PROGRESS)).rstrip('\\/') + os.sep
    if (os.path.normcase(os.path.abspath(d)).rstrip('\\/') + os.sep).startswith(prog):
        raise ValueError('mission_match report dir %s lies inside the progress tree %s' % (d, sm.PROGRESS))
    return d


def import_mismatch(obj, sec, orig, db):
    """Fraction of __imp_ relocations whose original IAT slot differs (tie-breaker: two
    `jmp [__imp_X]` stubs are byte-identical apart from the reloc)."""
    import struct
    from coff import IMAGE_REL_I386_DIR32
    n = bad = 0
    for r in sec.relocs:
        sym = obj.symbol_by_index[r.symidx]
        if r.type != IMAGE_REL_I386_DIR32 or not sym.name.startswith('__imp_') or r.offset + 4 > len(orig):
            continue
        want = db.address_of(sym.name)
        if want is None:
            continue
        n += 1
        field = struct.unpack_from('<I', sec.data, r.offset)[0]
        bad += ((struct.unpack_from('<I', orig, r.offset)[0] - field) & 0xFFFFFFFF) != want
    return float(bad) / n if n else 0.0


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('--show', action='store_true')
    a = ap.parse_args(argv)
    proj_dir, cfg = sm.find_build_json(a.cpp)
    image_key = cfg.get('image', 'sh3exe')
    img = Image(sm.IMAGES[image_key])
    tu = os.path.relpath(os.path.abspath(a.cpp), os.path.join(sm.SRC_ROOT, 'silenthunter_root'))
    out_dir = report_dir(image_key, tu)
    os.makedirs(out_dir, exist_ok=True)
    out_obj = os.path.join(out_dir, os.path.splitext(os.path.basename(tu))[0] + '.obj')
    sm.compile_tu(a.cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    funcs = sm.compiled_functions(obj)
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(sm.IMAGES[image_key]))
    anns = sm.annotations(a.cpp)
    from mission_funcs import starts
    pairs = []
    for i, (kind, addr, line) in enumerate(anns):
        try:
            st = starts(addr, addr + 0x1000)
            osize = st[0][1] if st and st[0][0] == addr else None
        except Exception:
            osize = None
        for j, (name, sec) in enumerate(funcs):
            n = len(sec.data)
            orig = img.read(addr, n)
            score = sm.similarity(sec, orig) - 0.5 * import_mismatch(obj, sec, orig, db)
            weight = 1.0
            if osize:
                weight = min(n, osize) / float(max(n, osize))
            pairs.append((score * weight, i, j, score))
    pairs.sort(key=lambda p: -p[0])
    used_a, used_f, binding = set(), set(), {}
    for _, i, j, score in pairs:
        if i in used_a or j in used_f:
            continue
        used_a.add(i)
        used_f.add(j)
        binding[i] = (j, score)
    report = {'tu': tu, 'image': image_key, 'functions': []}
    bound = []
    for i, (kind, addr, line) in enumerate(anns):
        if i not in binding:
            report['functions'].append({'address': '%08x' % addr, 'line': line, 'status': 'MISSING'})
            print('MISS  %08x line %-5d' % (addr, line))
            continue
        j, score = binding[i]
        name = funcs[j][0]
        db.bind(name, addr, source='annotation')
        bound.append((kind, addr, line, name, score))
    results = {r.name: r for r in match_object(out_obj, img, db)}
    ok = 0
    for kind, addr, line, name, score in bound:
        r = results.get(name)
        status = 'MATCH' if r and r.ok else 'DIFF'
        ok += status == 'MATCH'
        entry = {'address': '%08x' % addr, 'line': line, 'symbol': name, 'kind': kind, 'status': status,
                 'similarity': round(score, 3)}
        if r:
            entry['size'] = r.size
            entry['inferred'] = {k: '%08x' % v for k, v in r.inferred.items() if not k.startswith('<')}
            entry['byte_diffs'] = len(r.byte_diffs)
            entry['reloc_errors'] = [[o, s, str(e), str(f)] for o, s, e, f in r.reloc_errors]
        report['functions'].append(entry)
        print('%-5s %08x line %-5d %s %s %s' % (status, addr, line, kind[0], name,
                                                '' if status == 'MATCH' else '(similarity %.0f%%, %d byte diffs, %d reloc errors)' % (
                                                    score * 100, len(r.byte_diffs) if r else -1,
                                                    len(r.reloc_errors) if r else -1)))
        if a.show and r and not r.ok and kind == 'FUNCTION':
            show_diff(out_obj, img, r)
            for o, s, e, f in r.reloc_errors:
                print('      reloc @+%#x %s expected %s found %s' % (o, s, e, f))
    with open(os.path.join(out_dir, os.path.splitext(os.path.basename(tu))[0] + '.json'), 'w') as f:
        json.dump(report, f, indent=1)
    total = len(report['functions'])
    print('  (mission_match report in %s; progress json untouched: run sh3match.py to record progress)' % out_dir)
    print('%s: %d/%d annotated functions match' % (tu, ok, total))
    return 0 if ok == total else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
