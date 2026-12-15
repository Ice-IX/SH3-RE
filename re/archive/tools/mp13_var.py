"""Multiplayer.act (thirteenth pass): mp11_var.py on the mp13_work scratch copy (E:\\SH3\\build\\mp13s).

Usage: python re/tools/mp13_var.py TU VARIANTS.py ADDR [ADDR..]   (as mp11_var.py)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mp11_var  # noqa: E402

mp11_var.SCRATCH = r'E:\SH3\build\mp13s\Multiplayer'
mp11_var.TMP = r'E:\SH3\build\tmp_mp13'

if __name__ == '__main__':
    mp11_var.main(sys.argv[1:])
