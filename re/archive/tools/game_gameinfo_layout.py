"""Re-lay out game/gameinfo.cpp so that its EngAlloc __LINE__ values match the original.

Matching helper (sh3.exe, game/ TUs): EngAlloc passes __LINE__ to the allocator, so the
line number of each allocation site is part of the compiled bytes.

The function order of the file is kept as it is (it is chosen for cl's emission order, see
game/TU_MAP.md "Pass 6"); only padding comment lines or `#line N  // layout` directives are
inserted in front of the units that hold the __LINE__ sites.  Padding is used where it fits
(0..MAXPAD lines); where the code before a site is longer than in the original (or much
shorter), a `#line N  // layout` directive sets the number instead.  Padding and directives
of a previous run are stripped first, so the script is idempotent.

Sites: constructor 417/434/445, CMsgList::Load 617, Init 2771/2774/2966/2969, CrewReport 4639,
QueueMessage 4650, PostLogMessage 4693/4696.  Init holds two sites (its 1st and 3rd __LINE__
lines; the 2nd/4th follow from the one-line copy loops): the 1st is set like any unit, the 3rd
by padding lines inside Init (in front of that statement).

Usage: python re/tools/game_gameinfo_layout.py [path-to-gameinfo.cpp]
    (default: gameinfo.cpp in the source tree).  REWRITES the file in place (latin-1, text mode)
    and prints the logical line of every __LINE__ site and the #line directives used.
"""
import re, sys
p = sys.argv[1] if len(sys.argv) > 1 else r'E:\SH3\src\silenthunter_root\silenthunter3\src\game\gameinfo.cpp'
lines = open(p, encoding='latin1').read().split('\n')
# strip previous padding / layout directives
lines = [l for l in lines if l != '//' and not l.startswith('// (padding') and not l.endswith('// layout')]
# header = up to the line before the first unit that holds an annotation
first = next(i for i, l in enumerate(lines) if re.match(r'// (FUNCTION|STUB):', l))
# walk back over comment lines directly above
while first > 0 and lines[first - 1].startswith('//'):
    first -= 1
header = lines[:first]
while header and header[-1].strip() == '':   # norm() adds the blank line in front of the first unit
    header.pop()                             # (without this every run added one more)
units = []
cur = []
for l in lines[first:]:
    cur.append(l)
    if l == '}':
        units.append(cur); cur = []
tail = cur
# drop leading blank lines inside units, ensure one blank line before each unit
def norm(u):
    while u and u[0].strip() == '':
        u = u[1:]
    return [''] + u
units = [norm(u) for u in units]
tail = norm(tail) if any(x.strip() for x in tail) else []
SITES = [('CGameInfo::CGameInfo(void *owner', 417), ('void CMsgList::Load(', 617),
         ('void CGameInfo::Init(', 2771), ('void CGameInfo::CrewReport(', 4639), ('void CGameInfo::QueueMessage(', 4650),
         ('void CGameInfo::PostLogMessage(', 4693)]
def site_of(u):
    for key, target in SITES:
        if any(key in l for l in u):
            return target
    return None
LINE_RE = re.compile(r'^#line\s+(\d+)')
def logical_next(out):
    # __LINE__ value of the line that would be appended next
    n = 1
    for l in out:
        m = LINE_RE.match(l)
        n = int(m.group(1)) if m else n + 1
    return n
def newline_idx(u, n=0):
    idx = [i for i, l in enumerate(u) if '__LINE__' in l]
    return idx[n]
out = list(header)
MAXPAD = 400
def pad_to(target, unit, n=0):
    # make unit's n-th __LINE__ line get the value target
    k = newline_idx(unit, n)
    pre = unit[:k]
    assert not any(LINE_RE.match(l) for l in pre), 'manual #line before the site in ' + str(unit[:3])
    need = target - (logical_next(out) + k)
    if 0 <= need <= MAXPAD:
        if need:
            out.append('// (padding: keeps the EngAlloc __LINE__ values of the original)')
            out.extend(['//'] * (need - 1))
    else:
        out.append('#line %d  // layout' % (target - k))
    out.extend(unit)
# further sites inside a unit: {target of the unit's first site: [(index of the __LINE__ line, target)]}
INNER = {2771: [(2, 2966)]}
def pad_inside(start, n, target):
    # the unit was appended to out at index start: pad in front of its n-th __LINE__ line (a statement
    # start) so that this line gets the value target
    k = start + newline_idx(out[start:], n)
    need = target - logical_next(out[:k])
    if 0 <= need <= MAXPAD:
        ins = (['// (padding: keeps the EngAlloc __LINE__ values of the original)'] + ['//'] * (need - 1)) if need else []
    else:
        ins = ['#line %d  // layout' % target]
    out[k:k] = ins
seen = []
for u in units:
    t = site_of(u)
    if t is None:
        out.extend(u)
    else:
        seen.append(t)
        pad_to(t, u)
        start = len(out) - len(u)
        for n, t2 in INNER.get(t, []):
            pad_inside(start, n, t2)
assert seen == [t for _, t in SITES], ('site units out of order', seen)
out.extend(tail)
# check: every __LINE__ site's logical number
def logical_numbers(out):
    res = []; n = 1
    for l in out:
        m = LINE_RE.match(l)
        if m:
            n = int(m.group(1)); res.append(None); continue
        res.append(n); n += 1
    return res
ln = logical_numbers(out)
sites = [ln[i] for i, l in enumerate(out) if '__LINE__' in l and not l.lstrip().startswith('//') and not l.lstrip().startswith('#define')]
for need in (417, 434, 445, 617, 2771, 2774, 2966, 2969, 4639, 4650, 4693, 4696):
    assert need in sites, (need, sites)
open(p, 'w', encoding='latin1').write('\n'.join(out))
print('ok', len(out), 'sites', sites)
print('layout directives:', [l for l in out if l.endswith('// layout')])
