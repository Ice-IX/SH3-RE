"""Multiplayer.act scratch work copy (fourteenth pass): mp9_work.py with its own scratch and temp directories.

Usage: as mp9_work.py (init, reroot, run TU [ADDR..], push FILE.., clean); scratch E:\\SH3\\build\\mp14s,
reports and temp files under E:\\SH3\\build\\tmp_mp14.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mp9_work  # noqa: E402

mp9_work.SCRATCH = r'E:\SH3\build\mp14s\Multiplayer'
mp9_work.TMP = r'E:\SH3\build\tmp_mp14'

if __name__ == '__main__':
    mp9_work.main(sys.argv[1:])
