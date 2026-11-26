r"""covmerge.py IMAGE[,IMAGE...] [--out RESULTS.json] [--notes F,...] [--fix FIX.json]: the final coverage of the
FUNC-EQ records of each IMAGE for covlines.py.  Runs cov.py over the package's evidence logs re-run on b2 (LOGS
below) plus the added runs' logs (eosB/cov/extra_<image>.jsonl and the notes' "logs"), and attaches each record's
note (forkA/B/C notes.json ...) and harness name.  FIX.json: {image: {addr: {"symbol": ..., "add": [lines]}}}
(symbol corrections and other evidence lines, coordinator-agreed).  Writes {image: {addr: {...}}}."""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
B = 'E:/SH3/build/eosB'
P1 = ['missionengine', 'movietex', 'bezierwaypoint', 'anim', 'filemanager', 'messagenet', 'lipssync', 'eventcamera']
LOGS = {i: (['%s/b2/cov/%s.jsonl' % (B, i)], 'P1 runs.sh') for i in P1}
P2C = B + '/p2/cov/'
LOGS.update({
    'cameramanager': ([P2C + 'cm_cases.jsonl'], 'P2 runall.sh'),
    'statemachinectl': ([P2C + x + '.jsonl' for x in ('smc_small', 'exec_cases', 'say_cases', 'wait_cases')],
                        'P2 runall.sh'),
    'camerabehavior': ([P2C + 'cb_*.jsonl'], 'P2 runall.sh'),
    'sh3sound': ([P2C + 'snd_*.jsonl'], 'P2 runall.sh'),
    'utils': ([B + '/p3w/cov/ev_utils.jsonl'], 'P3 ev_utils.sh'),
    'effectmanagers': ([B + '/p3w/cov/ev_em*.jsonl'], 'P3 ev_em*.sh'),
    'simdata': ([B + '/p3w/cov/ev_sd*.jsonl'], 'P3 ev_sd*.sh'),
    'particles': ([B + '/cov/p4_*.jsonl'], 'P4 runs*.sh'),
    'envsim': ([B + '/cov/p4_*.jsonl'], 'P4 runs*.sh'),
    'sh3controllers': ([B + '/p5/cov/*.jsonl'], 'P5 cases.sh'),
    'sound': ([B + '/p11/log/cov_*.log', B + '/p11s1/log/cov_*.log'], 'P11 runall.sh'),   # p11s1: after the fixes
    'multiplayer': ([B + '/p12/cov/p12*.jsonl'], 'P12 runall.sh'),
    'kernel': ([B + '/cov/kernel*.jsonl'], 'kread reverify.sh + k4emu cases'),
    'sh3collisions': ([B + '/cov/p6.jsonl*', B + '/cov/p7.jsonl*'], 'P6 cases6.py + P7 runcases.py'),
    'sh3sim': ([B + '/cov/p8.jsonl*', B + '/cov/p9.jsonl*', B + '/cov/p10.jsonl*'],
               'P8 / P10 runcases.py + P9 cases9.py'),
})


def main(argv):
    images = argv[0].split(',')
    out = argv[argv.index('--out') + 1] if '--out' in argv else B + '/results.json'
    notes = {}
    nf = argv[argv.index('--notes') + 1].split(',') if '--notes' in argv else sorted(glob.glob(B + '/fork*/notes.json'))
    for p in nf:
        for image, recs in json.load(open(p)).items():
            for a, r in recs.items():
                notes.setdefault(image, {})[a.lower()] = r
    fix = json.load(open(argv[argv.index('--fix') + 1])) if '--fix' in argv else {}
    res = json.load(open(out)) if os.path.exists(out) else {}
    for image in images:
        logs, harness = LOGS[image]
        extra = ['%s/cov/extra_%s.jsonl' % (B, image)]
        for r in notes.get(image, {}).values():
            extra += r.get('logs', [])
        spec = ','.join(sorted(set(g for g in logs + extra if glob.glob(g))))     # patterns (cov.py globs them)
        js = '%s/covres/%s.final.json' % (B, image)
        p = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'cov.py'), B + '/b2', image, spec, '--json', js],
                           capture_output=True, text=True, timeout=3600)
        print(p.stdout.strip().splitlines()[-1] if p.stdout.strip() else p.stderr[-400:])
        cov = json.load(open(js))
        out_i = {}
        for a, c in cov.items():
            n = notes.get(image, {}).get(a, {})
            h = harness + (' + eosB added runs' if any(glob.glob(x) for x in extra if os.path.exists(x)) and n else '')
            r = {'original': c['original'], 'harness': h}
            if n.get('note'):
                r['note'] = n['note']
            elif image in P1 and (c['original']['one'] or c['original']['never']):
                r['note'] = 'the one-way / unreached jccs reviewed in P1.md 2.2 (the same figures)'
            f = fix.get(image, {}).get(a, {})
            r.update(f)
            out_i[a] = r
        res[image] = out_i
    json.dump(res, open(out, 'w'), indent=1)
    print('written', out)


if __name__ == '__main__':
    main(sys.argv[1:])
