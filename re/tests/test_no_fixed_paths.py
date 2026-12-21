r"""No fixed drive path in the build and test harness: every folder comes from re\tools\toolpaths.py / sh3config.py
(this machine's sh3paths.ini, or the environment), so the scripts run on any machine whatever its layout
(docs/BUILDING.md "Your machine").

Checked: every tracked .py, .ps1, .cmd, .bat, .props, .targets, .vcxproj and build.json outside re\archive and
re\experiments (history and one-off experiments).  Python: string literals only (comments and docstrings may name the
project machine's folders as examples); the other files: lines that are not comments.  Allowed:
  * build.json include folders under E:/tools/ (a token: toolpaths.tool_path() moves it below the configured tools
    folder) and build.json "comment" values;
  * C:\Program Files (x86) and C:\Windows as the fallbacks of %ProgramFiles(x86)% / %SystemRoot%;
  * bytes literals (data for the emulated functions) and lines marked `# fixed-path-ok` (a made-up path that a
    test feeds to the code under test, never opened).
"""
import io
import json
import os
import re
import subprocess
import tokenize
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
DRIVE = re.compile(r'(?<![A-Za-z0-9_%$])[A-Za-z]:[\\/]{1,2}[A-Za-z_]')
ALLOWED = re.compile(r'(?i)^c:[\\/]+(program files \(x86\)|windows\b)')
SKIP_DIRS = ('re/archive/', 're/experiments/')
EXTS = ('.py', '.ps1', '.cmd', '.bat', '.props', '.targets', '.vcxproj')


def tracked():
    r = subprocess.run(['git', '-C', REPO, 'ls-files'], capture_output=True, text=True, check=True)
    for f in r.stdout.splitlines():
        if f.startswith(SKIP_DIRS):
            continue
        if f.lower().endswith(EXTS) or os.path.basename(f) == 'build.json':
            yield f


def hits(text):
    return [m.group(0) for m in DRIVE.finditer(text) if not ALLOWED.match(text[m.start():])]


def python_strings(src):
    """(line, text) of the string literals that are not docstrings / bare string statements."""
    toks = list(tokenize.generate_tokens(io.StringIO(src).readline))
    lines = src.splitlines()
    out = []
    for i, t in enumerate(toks):
        if t.type != tokenize.STRING:
            continue
        prev = next((p for p in reversed(toks[:i]) if p.type not in (tokenize.NL, tokenize.COMMENT)), None)
        nxt = next((n for n in toks[i + 1:] if n.type not in (tokenize.NL, tokenize.COMMENT)), None)
        bare = (prev is None or prev.type in (tokenize.NEWLINE, tokenize.INDENT, tokenize.DEDENT)) and \
            (nxt is None or nxt.type in (tokenize.NEWLINE, tokenize.ENDMARKER))
        if bare or re.match(r'(?i)[rfu]*b', t.string):          # docstring / bytes data
            continue
        if any('fixed-path-ok' in lines[n - 1] for n in range(t.start[0], t.end[0] + 1)):
            continue
        out.append((t.start[0], t.string))
    return out


def comment_line(f, line):
    s = line.strip().lower()
    if f.endswith(('.cmd', '.bat')):
        return s.startswith(('rem ', 'rem\t', '::')) or s == 'rem'
    if f.endswith('.ps1'):
        return s.startswith('#') or s.startswith('.parameter') or s.startswith('.synopsis')
    return s.startswith(('<!--', '-->'))


def build_json_hits(text):
    data = json.loads(text)
    out = []

    def walk(v, key=None):
        if isinstance(v, dict):
            for k, x in v.items():
                if k != 'comment':
                    walk(x, k)
        elif isinstance(v, list):
            for x in v:
                walk(x, key)
        elif isinstance(v, str) and not re.match(r'(?i)^e:[\\/]tools[\\/]', v):
            out.extend(hits(v))
    walk(data)
    return out


class NoFixedPaths(unittest.TestCase):
    def test_no_fixed_drive_paths(self):
        bad = []
        for f in tracked():
            p = os.path.join(REPO, f)
            if not os.path.exists(p):
                continue
            with open(p, encoding='utf-8', errors='replace') as fh:
                text = fh.read()
            if os.path.basename(f) == 'build.json':
                bad += ['%s: %s' % (f, h) for h in build_json_hits(text)]
            elif f.endswith('.py'):
                try:
                    strings = python_strings(text)
                except (tokenize.TokenError, IndentationError, SyntaxError):
                    continue
                bad += ['%s:%d: %s' % (f, n, h) for n, s in strings for h in hits(s)]
            else:
                in_help = False
                for n, line in enumerate(text.splitlines(), 1):
                    s = line.strip()
                    if f.endswith('.ps1') and s.startswith('<#'):
                        in_help = True
                    if in_help:
                        in_help = '#>' not in s
                        continue
                    if not comment_line(f, line) and 'fixed-path-ok' not in line:
                        bad += ['%s:%d: %s' % (f, n, h) for h in hits(line)]
        self.assertEqual(bad, [], 'fixed drive paths (use re\\tools\\toolpaths.py / sh3config.py):\n' + '\n'.join(bad))


if __name__ == '__main__':
    unittest.main()
