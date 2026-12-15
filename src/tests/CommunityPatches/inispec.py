"""inispec.py: the documented specification of every communitypatches.ini key, read from the shipped
dist/communitypatches.ini (every key carries a comment that ends with its type / range and its defaults:
"... Factor, 10..300. GWX: 60.0, vanilla: 1.0", "... 1/0, default 1").  Used by run_ini_fallback.py and by
src/tests/invariants/cpmod_lists.py.

keys() -> [Key]: section, name, shipped value, comment, kind, default (the value with the file present and the key
missing: "GWX: x", or "default x" in [Stability]), lo / hi (the documented range, None if none), count (list size),
choices (keywords), zero_ok ("0 or a..b").
kind: bool, int, float, color, text, ints, floats, colors, size (W,H), keyword
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
INI = os.path.join(ROOT, 'dist', 'communitypatches.ini')
DOC = os.path.join(ROOT, 'docs', 'community-patches', 'communitypatches.ini.md')


class Key:
    def __init__(self, section, name, value, comment):
        self.section, self.name, self.value, self.comment = section, name, value, comment
        self.kind = None
        self.default = None
        self.lo = self.hi = None
        self.lo2 = self.hi2 = None      # size: the height range
        self.count = 1
        self.choices = None
        self.zero_ok = False
        self.problems = []

    @property
    def id(self):
        return '%s.%s' % (self.section, self.name)

    def __repr__(self):
        return '%s kind=%s def=%r range=%s..%s count=%d choices=%s zero_ok=%s' % (
            self.id, self.kind, self.default, self.lo, self.hi, self.count, self.choices, self.zero_ok)


NUM = r'-?(?:0x[0-9a-fA-F]+|\d+(?:\.\d+)?)'
RANGE = re.compile(r'(?<![\w.])(%s)\s*\.\.\s*(%s)(?!\w|\.\d)' % (NUM, NUM))


def num(s):
    s = s.strip()
    if s.lower().startswith(('0x', '-0x')):
        return int(s, 16)
    f = float(s)
    return int(f) if f == int(f) and '.' not in s and 'e' not in s.lower() else f


def expand(text):
    """'0x222222ff x4 (vanilla)' -> '0x222222ff,0x222222ff,...'; '0x881111fe x5, 0x33333322' likewise; remarks in
    parentheses dropped; '(empty)' -> ''."""
    t = text.strip()
    if t == '(empty)':
        return ''
    t = re.sub(r'\s*\((?!empty)[^)]*\)\s*$', '', t).strip()
    parts = []
    for p in t.split(','):
        p = p.strip()
        m = re.match(r'^(\S+) x(\d+)$', p)
        parts += [m.group(1)] * int(m.group(2)) if m else [p]
    return ','.join(parts)


def classify(k):
    c = k.comment
    tail = c
    m = re.search(r'^.*GWX: (.*?), vanilla: (.*)$', c)
    if m:
        k.default = expand(m.group(1))
        tail = c[:m.start(1) - len('GWX: ')]
    else:
        m = re.search(r'^.*1/0, default ([01])\b', c)
        if m:
            k.default = m.group(1)
            k.kind = 'bool'
            return
        k.problems.append('no "GWX: ..., vanilla: ..." or "default x" at the end of the comment')
        return
    # the type sentence: the last sentence before "GWX:"
    sent = tail.rstrip().rstrip('.')
    last = re.split(r'(?<=[a-z0-9)])\.\s+(?=[A-Z0-9])', sent)[-1].strip()
    if re.search(r'(^|\s)1/0$|(^|\s)0/1$', last) or last in ('1/0', '0/1'):
        k.kind = 'bool' if last.endswith('1/0') else 'int'
        if k.kind == 'int':
            k.lo, k.hi = 0, 1
        return
    words = [w.strip() for w in last.split(',')]
    if all(re.match(r'^[A-Z][A-Za-z+]*$', w) for w in words) and len(words) >= 2:
        k.kind, k.choices = 'keyword', words
        return
    if last.endswith('Text') or not re.match(r'^-?(0x[0-9a-fA-F]+|[0-9.e-]+)(,|$)', k.default.strip()):
        k.kind = 'text'
        return
    m = re.search(r'(\d+) colours$', last)
    if m:
        k.kind, k.count = 'colors', int(m.group(1))
        return
    if last.endswith('Colour'):
        k.kind = 'color'
        return
    if 'W,H' in last:
        k.kind = 'size'
        m = re.search(r'(\d+)\.\.(\d+) x (\d+)\.\.(\d+)', last)
        k.lo, k.hi, k.lo2, k.hi2 = [int(x) for x in m.groups()]
        if 'or Auto' in last:
            k.choices = ['Auto']
        return
    m = re.search(r'(\d+) values', last)
    count = int(m.group(1)) if m else 1
    rng = RANGE.findall(last)
    if not rng:
        # a range stated in an earlier sentence of the key's comment (the dud rates: "Chance, 0..0.99. dud rate
        # of ...")
        rng = RANGE.findall(re.sub(r'\(.*?\)', '', tail))
    if rng:
        lo, hi = rng[-1]
        k.lo, k.hi = num(lo), num(hi)
    k.zero_ok = bool(re.search(r'\b0 or \d', last))
    dv = k.default.split(',')
    isfloat = any(re.match(r'^-?\d*\.\d+$|^-?\d+e-?\d+$', v.strip()) for v in dv) or \
        isinstance(k.lo, float) or isinstance(k.hi, float)
    k.count = count
    if count > 1 or len(dv) > 1:
        k.count = max(count, len(dv))
        k.kind = 'floats' if isfloat else 'ints'
    else:
        k.kind = 'float' if isfloat else 'int'


def doc_types(path=DOC):
    """{(section, key): 'int' | 'float' | 'ints' | 'floats'} from the type column of communitypatches.ini.md's
    tables (the number type the comment of the shipped file leaves implicit: '128' may be a float)"""
    out, sec = {}, None
    for line in open(path, encoding='utf-8'):
        m = re.match(r'^### \[(\w+)\]', line)
        if m:
            sec = m.group(1)
            continue
        cols = [c.strip() for c in line.split('|')]
        if sec is None or len(cols) < 4 or not re.match(r'^[A-Z]\w*', cols[1]):
            continue
        t = cols[2]
        kind = 'floats' if t.startswith('list float') else 'ints' if t.startswith('list int') else \
            'float' if t.startswith('float') else 'int' if t.startswith('int') else None
        if not kind:
            continue
        names = cols[1]
        m = re.match(r'^(\w*?)(\d)((?: / \d)+)$', names)
        if m:
            names = [m.group(1) + d for d in [m.group(2)] + re.findall(r'\d', m.group(3))]
        else:
            names = [n.strip() for n in names.split(',')]
        for n in names:
            out[(sec, n)] = kind
    return out


def keys(path=INI):
    out = []
    sec, com = None, []
    for line in open(path, encoding='latin-1'):
        line = line.rstrip('\r\n')
        m = re.match(r'^\[(\w+)\]', line)
        if m:
            sec, com = m.group(1), []
            continue
        if line.startswith(';'):
            com.append(line[1:].strip())
            continue
        m = re.match(r'^(\w+)=(.*)$', line)
        if m:
            # the key's own comment: the lines after the last blank comment line ("; " alone) or section break
            own = []
            for c in reversed(com):
                if c == '' or c.startswith('--'):
                    break
                own.insert(0, c)
            k = Key(sec, m.group(1), m.group(2), ' '.join(own))
            classify(k)
            out.append(k)
            com = []
        elif not line.strip():
            com = []
    dt = doc_types()
    for k in out:
        t = dt.get((k.section, k.name))
        if t and k.kind in ('int', 'float', 'ints', 'floats') and (t in ('ints', 'floats')) == (k.kind in ('ints', 'floats')):
            k.kind = t
    # inherit a range stated once for a group of keys (the six dud rates: "Chance, 0..0.99" at the first)
    for i, k in enumerate(out):
        if k.kind in ('float', 'int') and k.lo is None and i and out[i - 1].kind == k.kind and \
                out[i - 1].lo is not None and k.name[:3] == out[i - 1].name[:3]:
            k.lo, k.hi = out[i - 1].lo, out[i - 1].hi
            k.inherited = True
    return out


if __name__ == '__main__':
    for k in keys():
        print(k, k.problems or '')
