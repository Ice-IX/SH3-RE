"""Relink Kernel.dll once per configuration of compiled TUs and record the residue by region.

Usage: kernel_sweep.py [--out results.json] CONFIG [CONFIG ...]
  CONFIG: a KERNEL_COMPILED value (comma list of TUs, 'none' or 'all'); 'singles' expands to
  every TU with a source alone, 'prefixes' to Kernel, Kernel+UserInput, ... in link order.
Each relink goes to E:\\SH3\\build\\relink\\kernel_sweep\\<config>.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
SOURCES = ['Kernel', 'UserInput', 'Lights', 'Load', 'Math', 'Object', 'Runtime']


def expand(cfgs):
    out = []
    for c in cfgs:
        if c == 'singles':
            out += SOURCES
        elif c == 'prefixes':
            out += [','.join(SOURCES[:k]) for k in range(1, len(SOURCES) + 1)]
        else:
            out.append(c)
    return out


def run(cfg):
    """Relink layouts/kernel.py with KERNEL_COMPILED=cfg (KERNEL_OUT = the config's directory)
    and return kernel_residue.py's JSON result (or {'config', 'error'})."""
    tag = cfg.replace(',', '+')
    outdir = os.path.join(r'E:\SH3\build\relink\kernel_sweep', tag)
    env = dict(os.environ, KERNEL_COMPILED=cfg, KERNEL_OUT=outdir)
    p = subprocess.run([sys.executable, os.path.join(HERE, 'relink.py'), os.path.join(RE, 'layouts', 'kernel.py'),
                        '--out', outdir], capture_output=True, text=True, env=env)
    dll = os.path.join(outdir, 'Kernel.dll')
    if not os.path.exists(dll) or 'Traceback' in p.stderr:
        return {'config': cfg, 'error': (p.stdout + p.stderr)[-2000:]}
    r = subprocess.run([sys.executable, os.path.join(HERE, 'kernel_residue.py'), dll, '--json',
                        os.path.join(outdir, 'residue.json')], capture_output=True, text=True)
    res = json.load(open(os.path.join(outdir, 'residue.json')))
    res['config'] = cfg
    return res


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('configs', nargs='+')
    ap.add_argument('--out')
    a = ap.parse_args(argv)
    results = []
    for cfg in expand(a.configs):
        r = run(cfg)
        results.append(r)
        top = sorted(r.get('regions', {}).items(), key=lambda kv: -kv[1])[:4]
        print('%-45s %s  %s' % (cfg, r.get('total', 'ERROR'), ', '.join('%s %d' % kv for kv in top)), flush=True)
    if a.out:
        with open(a.out, 'w') as f:
            json.dump(results, f, indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
