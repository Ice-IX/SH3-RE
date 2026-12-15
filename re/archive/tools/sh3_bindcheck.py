"""sh3_bindcheck.py <TU.cpp> -- list annotations that the sh3match global binder (first pass)
binds to a function other than the one defined right below the annotation (worker AD).

For each mis-bound annotation prints: address, own function and its score at that address,
the function that took it and its score, and where the own function went instead.
Useful when STUB bodies steal each other's addresses and byte-identical callers show
reloc errors.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402


def main(argv):
    cpp = argv[0]
    proj_dir, cfg = sh3match.find_build_json(cpp)
    img = Image(sh3match.IMAGES[cfg.get('image', 'sh3exe')])
    out_obj = os.path.join(os.environ.get('TEMP', '.'), 'sh3bind_%d.obj' % os.getpid())
    sh3match.compile_tu(cpp, proj_dir, cfg, out_obj)
    obj = CoffObject.load(out_obj)
    funcs = sh3match.compiled_functions(obj)
    annots = sh3match.annotations(cpp)
    lines = sh3match.function_lines(cpp, obj, funcs)
    likely = {n for n, s in sh3match.binding_candidates(obj, funcs, lines, [ln for k, ad, ln in annots])}
    pairs = []
    scores = {}
    for ai, (kind, addr, line) in enumerate(annots):
        for fi, (name, sec) in enumerate(funcs):
            score = sh3match.similarity(sec, sh3match.read_upto(img, addr, len(sec.data)))
            if name.startswith(('??_H', '??_I', '??_L', '??_M')) and score < 1.0:
                continue
            scores[ai, fi] = score
            fl = lines.get(name)
            dist = (fl - line) if fl is not None and fl >= line else 10 ** 6
            phase = 0 if score == 1.0 else (1 if name in likely else 2)
            pairs.append((phase, -score, dist, ai, fi))
    pairs.sort()
    ta, tf = {}, {}
    for p in pairs:
        ai, fi = p[-2], p[-1]
        if ai in ta or fi in tf:
            continue
        ta[ai] = fi
        tf[fi] = ai
    for ai, (kind, addr, line) in enumerate(annots):
        own = None
        best = None
        for fi, (name, sec) in enumerate(funcs):
            fl = lines.get(name)
            if fl is not None and fl > line and (best is None or fl < best):
                best, own = fl, fi
        fi = ta.get(ai)
        if own is None or fi == own:
            continue
        ownname = funcs[own][0]
        went = tf.get(own)
        print('%08x %-5s line %-5d own %-45s %.2f | taken by %-40s %.2f | own bound to %s' % (
            addr, kind, line, ownname[:45], scores.get((ai, own), -1),
            funcs[fi][0][:40] if fi is not None else '-', scores.get((ai, fi), -1) if fi is not None else -1,
            '%08x' % annots[went][1] if went is not None else '-'))
    os.remove(out_obj)


if __name__ == '__main__':
    main(sys.argv[1:])
