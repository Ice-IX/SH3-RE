r"""cases9.py [--cov LOG] [--save JSONL] [--cases N] [--fpcw both|0x027f|0x007f] [--max-runs N] FUNC...: the P9
evidence runs (docs/dll-rebuild/P9.md) with hand-made objects (h9.py).  FUNC: an original address or `all`.
Each function's runs are the product of the flag / small-enum values its code tests (both values of every bool
and flag member), at 53- and 24-bit x87 precision.  --save appends one JSON line per function (the merge into
re/tools/data/func_eq/sh3sim.json is p9merge.py, in the coordinator's write window).
Environment: H9_NEW (our SH3Sim.act), EMUCHECK_FPX=1 (x87 value multiset; the evidence runs set it).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9  # noqa: E402
from c9lib import CASES, NOTES  # noqa: E402
import cases9_defs  # noqa: E402,F401  (the per-function generators register themselves in CASES)


def main(argv):
    ncases, fpcws, cov, want, maxruns, save = 16, (0x037f, 0x027f, 0x007f), None, [], 200, None
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--save':
            save = argv[i + 1]; i += 2
        elif a == '--max-runs':
            maxruns = int(argv[i + 1]); i += 2
        elif a == '--cases':
            ncases = int(argv[i + 1]); i += 2
        elif a == '--fpcw':
            fpcws = (0x037f, 0x027f, 0x007f) if argv[i + 1] == 'both' else (int(argv[i + 1], 0),); i += 2
        elif a == '--cov':
            cov = argv[i + 1]; i += 2
        else:
            want.append(a); i += 1
    if cov:
        import shutil
        copy = os.path.splitext(cov)[0] + '.orig.act'
        shutil.copyfile(h9.ORIG, copy)
        h9.cov_start(cov, copy)
    funcs = list(CASES) if not want or want == ['all'] else want
    bad = 0
    for f in funcs:
        tot = {'equal': 0, 'close': 0, 'timeout': 0, 'fault': 0, 'different': 0, 'cases': 0, 'bytes': 0, 'calls': 0}
        last = None
        nruns = 0
        runs = list(CASES[f]())
        if os.environ.get('CASES9_LABEL'):      # p9b: only the runs whose label contains this text
            runs = [r for r in runs if os.environ['CASES9_LABEL'] in r[0]]
        if len(runs) > maxruns:
            step = -(-len(runs) // maxruns)
            # (p9c: made visible; the default cap silently subsampled two generators, P9.md "audit")
            print('%s: subsampled %d of %d combos (--max-runs %d; pass a larger --max-runs for all)'
                  % (f, len(runs[::step]), len(runs), maxruns))
            runs = runs[::step]
        for label, kw in runs:
            for cw in fpcws:
                kk = dict(kw)
                kk['names'] = h9.all_names(f, kk.get('names', ()))
                res = h9.run(f, cases=kk.pop('cases', ncases), fpcw=cw, quiet=True, **kk)
                nruns += 1
                last = res
                for k in ('equal', 'close', 'timeout', 'fault', 'different'):
                    tot[k] += res[k]
                tot['cases'] += res['cases']
                tot['bytes'] += res.get('bytes_written', 0)
                tot['calls'] += res.get('calls_seen', 0)
                if not res['ok']:
                    bad += 1
                    print('  FAIL %s fpcw %#x %s: %s' % (f, cw, label, res['examples'][:1] or
                                                         '%d returned' % (res['equal'] + res['close'])))
        ok = tot['different'] == 0 and tot['equal'] + tot['close'] > 0
        print('%s %s: %d runs, %d cases: %d equal, %d close, %d timeout, %d fault, %d DIFFERENT (orig: %d bytes '
              'written, %d calls) -> %s' % (f, last and last['function'], nruns, tot['cases'], tot['equal'],
                                            tot['close'], tot['timeout'], tot['fault'], tot['different'],
                                            tot['bytes'], tot['calls'], 'PASS' if ok else 'FAIL'))
        sys.stdout.flush()
        if save:
            with open(save, 'a') as fh:
                fh.write(json.dumps({'original': f, 'function': last and last['function'],
                                     'runs': nruns // len(fpcws), 'fpcw': [hex(c) for c in fpcws], 'ok': ok,
                                     'fpx': os.environ.get('EMUCHECK_FPX') == '1', 'new': h9.NEW, 'tot': tot,
                                     'note': NOTES.get(f, ''),
                                     'reads': bool(last and last.get('reads')),
                                     'call_args': last and last.get('call_args')}) + '\n')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
