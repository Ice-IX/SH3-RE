r"""savefmt_review.py [BASE] [--all]: list the source changes since BASE (default tag v1.3) that touch save or
load code, for the save-compatibility review (docs/stability/WRITING_FIXES.md "What stays forbidden" 1).

A hunk is listed when its function (git's C++ hunk header) or one of its changed lines matches the save /
load patterns below: the InstantSave / OnReceive message walk, Save / Load / Serialize functions, the ini
writers and readers (CIniFile SetValue / GetValue / SaveFile, the profile APIs), raw file I/O (fwrite /
fread / WriteBinaryFile) and the stream operators of the message classes.  It cannot decide whether the
format changed: each listed hunk needs a reader's verdict (does an old save load the same? does an original
1.4b read the new save?).  --all lists every changed hunk with its function, not only the matches.
Read-only (git diff); prints a report and exits 0.
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = 'src/silenthunter_root'
FUNC = re.compile(r'(InstantSave|OnReceive|Serialize|Deserialize|Save|Load|ReadCareer|WriteBinary|ReadBinary|'
                  r'Read[A-Z]\w*File|Write[A-Z]\w*File|ConvertFile|CReplay\w+::|CMsgList::|SSaveDate::)')
LINE = re.compile(r'(\bfwrite\b|\bfread\b|WriteBinaryFile|ReadBinaryFile|SetValue|GetValue\w*|SaveFile|'
                  r'WritePrivateProfile|GetPrivateProfile|CreateIniData|NewSection|PostMsg|SendNetChunk|'
                  r'<<|>>\s*\w+\s*;|Stream\w*\.(Write|Read)|->(Write|Read)(Int|Float|Str|Data|Bytes)\b)')


def main(argv):
    base = next((a for a in argv if not a.startswith('--')), 'v1.3')
    show_all = '--all' in argv
    attrs = tempfile.NamedTemporaryFile('w', suffix='.gitattributes', delete=False)
    attrs.write('*.cpp diff=cpp\n*.CPP diff=cpp\n*.h diff=cpp\n*.H diff=cpp\n')
    attrs.close()
    try:
        out = subprocess.run(['git', '-c', 'core.attributesFile=' + attrs.name, 'diff', '-U0', base, '--', SRC],
                             cwd=ROOT, capture_output=True, text=True, encoding='latin1').stdout
    finally:
        os.unlink(attrs.name)
    fn, hunks, cur = None, [], None
    for ln in out.splitlines():
        if ln.startswith('+++ '):
            fn = ln[6:] if ln.startswith('+++ b/') else ln[4:]
        elif ln.startswith('@@'):
            m = re.match(r'@@ -\d+(?:,\d+)? \+(\d+)(?:,\d+)? @@ ?(.*)', ln)
            cur = [fn, int(m.group(1)), m.group(2).strip(), []]
            hunks.append(cur)
        elif cur and ln[:1] in '+-' and not ln.startswith(('+++', '---')):
            cur[3].append(ln)
    listed = 0
    for fn, line, func, body in hunks:
        why = []
        if FUNC.search(func):
            why.append('function')
        hits = [b for b in body if LINE.search(b[1:])]
        if hits:
            why.append('I/O call')
        if not why and not show_all:
            continue
        listed += 1
        print('%s:%d  [%s]  %s' % (fn, line, ', '.join(why) or '-', func[:100]))
        for b in (hits or body)[:4]:
            print('    ' + b[:160])
    print('\n%d of %d changed hunks since %s touch save / load code%s' % (listed, len(hunks), base,
                                                                        ' (--all: every hunk)' if show_all else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
