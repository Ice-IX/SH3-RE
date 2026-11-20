"""Splice reconstructed TUs into an es_actblob relink (EnvSim, SH3Collisions, Multiplayer).

For every TU listed in the layout's cfg['splice'], the TU is compiled exactly as sh3match.py
compiles it, and each function its sh3match report (re/progress/<image>/...json) marks MATCH is
taken from the compiled object: its section (bytes and relocations as cl emitted them) replaces
the original bytes at its original address (hybrid.matched_sections).  es_actblob binds the
compiled relocations by the original target address, like the blob's own, so a correct splice
leaves the image unchanged while link.exe now resolves the compiled code's relocations.

cfg keys:
  splice        [path to TU.cpp]
  match_image   sh3match IMAGES key of the image (for the report path)

Functions not inside one of the layout's code ranges (e.g. in a CRT range) are skipped.
Usage (diagnostics): python re/tools/es_splice.py <layout.py>   lists what would be spliced.
"""
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def report_functions(image_key, cpp):
    """{symbol: va} of the MATCH functions in the TU's sh3match report (None if no report)."""
    import sh3match
    tu = os.path.relpath(os.path.abspath(cpp), os.path.join(sh3match.SRC_ROOT, 'silenthunter_root'))
    p = os.path.join(sh3match.PROGRESS, image_key, os.path.splitext(tu)[0] + '.json')
    if not os.path.exists(p):
        return None
    with open(p) as f:
        fs = json.load(f)['functions']
    return {r['symbol']: int(r['address'], 16) for r in fs if r.get('status') == 'MATCH' and r.get('symbol')}


def compile_obj(cpp, outdir):
    import sh3match
    proj, bcfg = sh3match.find_build_json(cpp)
    out = os.path.join(outdir, 'splice_%s.obj' % os.path.splitext(os.path.basename(cpp))[0])
    sh3match.compile_tu(cpp, proj, bcfg, out)
    return out


def splices(cfg, model, outdir, log):
    """[hybrid.Spliced] for cfg['splice'], sorted by address, non-overlapping."""
    import hybrid
    tus = list(cfg.get('splice', ()))
    key = cfg['match_image']
    code = [(a, b) for a, b, g, n, al in model.ranges if g in ('text', 'text_tail')]
    import splice_fresh   # missing/stale sh3match reports are regenerated first (re/progress is not in git)
    splice_fresh.ensure_sh3match(key, tus, log)
    funcs = {cpp: report_functions(key, cpp) for cpp in tus}
    todo = [cpp for cpp in tus if funcs[cpp]]
    with ThreadPoolExecutor(max_workers=min(8, max(1, len(todo)))) as ex:
        objs = dict(zip(todo, ex.map(lambda c: compile_obj(c, outdir), todo)))
    out = []
    for cpp in tus:
        name = os.path.basename(cpp)
        if not funcs[cpp]:
            log.write('es_splice: %s: no sh3match report with MATCH functions\n' % name)
            continue
        sps, rejected = hybrid.matched_sections(model.m, objs[cpp], funcs[cpp], name)
        sps = [sp for sp in sps if any(a <= sp.va and sp.end <= b for a, b in code)]
        out += sps
        if rejected:
            log.write('es_splice: %s: %d spliced, %d rejected (%s)\n' % (
                name, len(sps), len(rejected), ', '.join(rejected[:4])))
    out.sort(key=lambda sp: sp.va)
    kept = []
    for sp in out:
        if kept and sp.va < kept[-1].end:
            continue      # the same function proven by two TUs (an inline in both)
        kept.append(sp)
    return kept


def main(argv):
    from relink import load_layout
    lay = load_layout(argv[0])
    sh = lay.PIECES[0].shared
    outdir = os.path.join(r'E:\SH3\build', 'relink', 'splice_' + os.path.splitext(os.path.basename(argv[0]))[0])
    os.makedirs(outdir, exist_ok=True)
    lib_paths = [p.build(None, outdir) for p in sh.libs]
    import es_actblob
    model = es_actblob.Model(sh.cfg, lib_paths)
    sps = splices(sh.cfg, model, outdir, sys.stdout)
    total = 0
    for sp in sps:
        total += sp.end - sp.va
        print('%#x-%#x %s' % (sp.va, sp.end, sp.tag))
    print('%d functions, %d bytes spliced' % (len(sps), total))


if __name__ == '__main__':
    main(sys.argv[1:])
