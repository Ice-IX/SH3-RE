r"""cbp_scratch.py with its scratch root in E:\SH3\build\tmp_cbo (cbo pass: emission order).

Same commands as cbp_scratch.py (make / relink / order / drop / reset).  SH3MATCH_REPORT_DIR is set
to a private directory so sh3match runs on the copy never overwrite the tree's progress reports.

Usage: python re/tools/cbo_scratch.py make|pch|order|relink|reset|drop ARGS... (as cbp_scratch.py)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('SH3MATCH_REPORT_DIR', r'E:\SH3\build\tmp_cbo\reports')
import cbp_scratch  # noqa: E402

cbp_scratch.ROOT = r'E:\SH3\build\tmp_cbo'

if __name__ == '__main__':
    cbp_scratch.main(sys.argv[1:])
