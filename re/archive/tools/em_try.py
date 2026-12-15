"""EffectManagers.act helper: compile one TU of the project the way layouts/effectmanagers.py does
(StdAfx.cpp /Yc, the TU /Yu) into a scratch directory, optionally with extra defines/flags, and
print the object path.  For quick variant experiments (copy a TU next to the original, compile it).

Usage: python em_try.py <TU.cpp> <outdir> [--flags "..."] [--D NAME ...] [--nopch]
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sh3match  # noqa: E402


def build(cpp, outdir, extra_flags='', defines=(), pch=True):
    """Compile cpp (with the project's StdAfx PCH unless pch is False) into outdir; returns
    the object path."""
    cpp = os.path.abspath(cpp)
    proj = os.path.dirname(cpp)
    os.makedirs(outdir, exist_ok=True)
    cfg = dict(json.load(open(os.path.join(proj, 'build.json'))))
    cfg['defines'] = list(cfg.get('defines', [])) + list(defines)
    cfg['flags'] = cfg['flags'] + (' ' + extra_flags if extra_flags else '')
    pchf = os.path.join(outdir, 'EffectManagers.pch')
    if pch:
        c = dict(cfg)
        c['flags'] += ' /YcStdAfx.h /Fp' + pchf
        sh3match.compile_tu(os.path.join(proj, 'StdAfx.cpp'), proj, c, os.path.join(outdir, 'StdAfx.obj'))
        cfg['flags'] += ' /YuStdAfx.h /Fp' + pchf
    out = os.path.join(outdir, os.path.splitext(os.path.basename(cpp))[0] + '.obj')
    sh3match.compile_tu(cpp, proj, cfg, out)
    return out


def main(argv):
    flags, defs, pch = '', [], True
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == '--flags':
            flags = argv[i + 1]; i += 2
        elif argv[i] == '--D':
            defs.append(argv[i + 1]); i += 2
        elif argv[i] == '--nopch':
            pch = False; i += 1
        else:
            args.append(argv[i]); i += 1
    print(build(args[0], args[1], flags, defs, pch))


if __name__ == '__main__':
    main(sys.argv[1:])
