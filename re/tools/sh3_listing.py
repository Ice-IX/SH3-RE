r"""Compile one TU with its build.json flags plus /FAsc and print the listing of the
functions whose decorated name contains a substring (or list all function names).

Usage: sh3_listing.py <path\to\File.cpp> [name-substring]
(worker I; uses sh3match.compile_tu so the flags are identical.)
"""
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402


def main(argv):
    cpp = argv[0]
    pat = argv[1] if len(argv) > 1 else None
    proj_dir, cfg = sh3match.find_build_json(cpp)
    cfg = dict(cfg)
    tmp = tempfile.mkdtemp(prefix='sh3lst_')
    asm = os.path.join(tmp, 'out.cod')
    cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' /FAsc /Fa' + asm
    sh3match.compile_tu(cpp, proj_dir, cfg, os.path.join(tmp, 'out.obj'))
    text = open(asm, encoding='latin1').read()
    procs = re.findall(r'^(\S+)\s+PROC NEAR.*?^\1\s+ENDP', text, re.S | re.M)
    blocks = re.findall(r'^(\S+\s+PROC NEAR.*?^\S+\s+ENDP)', text, re.S | re.M)
    for name, block in zip(procs, blocks):
        if pat is None:
            print(name)
        elif pat in name:
            print(block)


if __name__ == '__main__':
    main(sys.argv[1:])
