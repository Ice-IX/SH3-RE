"""Run sh3match (or another sh3match-based tool) on one TU with extra compiler flags
appended to its build.json flags.  build.json itself is not touched, so concurrent runs by
other agents are unaffected.

Usage: sh3_flagtry.py "<extra flags>" [--tool sh3_regdiff|sh3_listing|sh3_tucheck] <tool args...>
e.g.   sh3_flagtry.py "/Ob2" Pages\\PageComMain.cpp
       sh3_flagtry.py "/Ob2" --tool sh3_regdiff Pages\\PageComMain.cpp ??1?$CAtlREMatch 0x4893a0
(worker S)
"""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match  # noqa: E402

_orig_find = sh3match.find_build_json


def main(argv):
    extra = argv[0]
    argv = argv[1:]
    tool = 'sh3match'
    if argv and argv[0] == '--tool':
        tool = argv[1]
        argv = argv[2:]

    def find(cpp):
        proj, cfg = _orig_find(cpp)
        cfg = dict(cfg)
        cfg['flags'] = cfg.get('flags', sh3match.DEFAULT_FLAGS) + ' ' + extra
        return proj, cfg

    sh3match.find_build_json = find
    mod = sh3match if tool == 'sh3match' else importlib.import_module(tool)
    mod.main(argv)


if __name__ == '__main__':
    main(sys.argv[1:])
