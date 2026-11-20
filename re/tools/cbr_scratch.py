"""cbp_scratch.py with its scratch root in E:\\SH3\\build\\tmp_cbr (cbr pass, docs/camerabehavior.md).

Same commands as cbp_scratch.py (make / relink / order / drop / reset).  The copy's project path has the
live path's length, so its residue is comparable with copies (not with the live tree: __FILE__ content).
Also sets SH3MATCH_REPORT_DIR to a private directory so sh3match runs on the copy never overwrite the
tree's progress reports (which stay readable for the other TUs' bindings).

Usage: python re/tools/cbr_scratch.py make|pch|order|relink|reset|drop ARGS... (as cbp_scratch.py)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('SH3MATCH_REPORT_DIR', r'E:\SH3\build\tmp_cbr\reports')
import cbp_scratch  # noqa: E402

cbp_scratch.ROOT = r'E:\SH3\build\tmp_cbr'

if __name__ == '__main__':
    cbp_scratch.main(sys.argv[1:])
