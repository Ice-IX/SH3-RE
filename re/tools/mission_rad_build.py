"""Compile a Mission TU (same flags/paths as sh3match.py) and keep the .obj for mission_cmp.py.

Usage: mission_rad_build.py <tu.cpp> <out.obj>
(sh3match.py now deletes its per-process .obj after matching.)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as sm  # noqa: E402


def main(argv):
    proj_dir, cfg = sm.find_build_json(argv[0])
    sm.compile_tu(argv[0], proj_dir, cfg, os.path.abspath(argv[1]))
    print(argv[1])


if __name__ == '__main__':
    main(sys.argv[1:])
