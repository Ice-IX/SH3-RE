"""sh3match summary for a TU of a scratch copy (or the live tree) of SH3Controllers / Sound, without
touching re/progress (the report goes to SH3MATCH_REPORT_DIR under build/tmp_scs).

    python re/tools/scs_m.py DIR TU [TU ...]      (TU = file stem; DIR = project directory)
    python re/tools/scs_m.py DIR TU --all          (print every line)

Environment: SCS_REP_DIR overrides the report directory (default E:\\SH3\\build\\tmp_scs\\rep).
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REP = os.environ.get('SCS_REP_DIR', r'E:\SH3\build\tmp_scs\rep')   # SCS_REP_DIR: a private report dir


def main(argv):
    show_all = '--all' in argv
    argv = [a for a in argv if a != '--all']
    d = argv[0]
    os.makedirs(REP, exist_ok=True)
    env = dict(os.environ, SH3MATCH_REPORT_DIR=REP)
    for t in argv[1:]:
        out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), os.path.join(d, t + '.cpp')],
                             capture_output=True, text=True, env=env)
        for ln in (out.stdout + out.stderr).splitlines():
            if show_all or (not ln.startswith('MATCH') and 'note:' not in ln):
                print(ln)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
