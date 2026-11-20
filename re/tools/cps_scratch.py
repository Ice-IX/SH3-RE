"""cbp_scratch.py with its scratch root in E:\\SH3\\build\\tmp_cps (cps pass) and Sound support.

Same commands as cbp_scratch.py (make / relink / order / drop / reset); PROJECT may also be `Sound`
(layouts/sound_src.py through $SOUND_PROJECT).  The copy's project path has the live path's length
and contains no `silenthunter_root\\` component.  SH3MATCH_REPORT_DIR is set to a private directory so
sh3match runs on the copy never overwrite the tree's progress reports.

Usage: python re/tools/cps_scratch.py make|pch|order|relink|reset|drop ARGS... (as cbp_scratch.py)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('SH3MATCH_REPORT_DIR', r'E:\SH3\build\tmp_cps\reports')
import cbp_scratch  # noqa: E402

cbp_scratch.ROOT = r'E:\SH3\build\tmp_cps'
cbp_scratch.LAYOUT.setdefault('Sound', ('SOUND_PROJECT', r'E:\SH3\re\layouts\sound_src.py'))

if __name__ == '__main__':
    cbp_scratch.main(sys.argv[1:])
