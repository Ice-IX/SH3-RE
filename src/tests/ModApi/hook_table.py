r"""hook_table.py DUMP OUT: writes docs/modernization/MOD_API_HOOKS.md, the mod API's hook table (MOD_API_STEP1_WORKPLAN.md
WP7), from the host's own tables and the header's documentation.

DUMP is what `test_host OUT --hook-table` wrote: the event ids and names (ModHost.cpp), the filters with their combine
rules and the override roles with their scopes (ModConflicts.cpp), the game's tunables (ModTunableTable.h).  The
descriptions come from the comments in sh3mod.h (the enums, the payload structs, the API table) and ModHooks.h (where
the game raises each event).  An id or name the host has and the header has not (or the other way round) is an
error: the two stay in step.  run_tests.py --vs2022 checks that the file in the repository is what this writes
(--write-hooks writes it).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MODAPI = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src', 'ModApi')
DOC = os.path.join(REPO, 'docs', 'modernization', 'MOD_API_HOOKS.md')


class TableError(Exception):
    pass


def read_dump(path):
    d = {'event': [], 'filter': [], 'role': [], 'tunable': []}
    for line in open(path, encoding='utf-8'):
        parts = line.rstrip('\n').split(' ', 1)
        if len(parts) == 2 and parts[0] in d:
            d[parts[0]].append(parts[1])
    return d


def enum_comments(header, prefix):
    """{name: (id, comment)} for `PREFIX_NAME = id, /* comment */` lines (comments continued on the next lines are
    joined)."""
    out = {}
    lines = header.split('\n')
    for i, line in enumerate(lines):
        m = re.match(r'\s+%s(\w+) = (\d+),\s*/\*\s*(.*?)\s*(\*/)?\s*$' % prefix, line)
        if not m or m.group(2) is None:
            continue
        text = m.group(3)
        k = i + 1
        while not m.group(4) and k < len(lines) and '*/' not in text:
            nxt = lines[k].strip()
            if nxt.startswith('SH3') or not nxt:
                break
            text += ' ' + nxt.replace('*/', '').strip()
            if '*/' in nxt:
                break
            k += 1
        out[m.group(1)] = (int(m.group(2)), re.sub(r'\s+', ' ', text).strip())
    return out


def section(comment):
    """A "/* --- 0.1: queries (WP3) */" comment of the API table: (None, title, the rest)."""
    text = re.sub(r'\s+', ' ', re.sub(r'^/\*\s*-+\s*|\s*\*/$', '', comment)).strip()
    title, _, rest = text.partition('. ')
    return (None, title.rstrip('.'), rest.strip())


def api_members(header):
    """[(name, signature, comment)] of the SH3ModApi table, in order: each member with the comment just above it and
    its comment on the same line; a "/* --- section */" comment gives (None, title, text)."""
    body = header[header.index('typedef struct SH3ModApi {'):header.index('} SH3ModApi;')].split('\n')[1:]
    out, comment, collecting, stmt = [], '', False, ''
    for raw in body:
        line = raw.strip()
        if collecting:
            comment += ' ' + re.sub(r'^\*(?!/)\s*', '', line)
            collecting = '*/' not in line
            if not collecting and comment.startswith('/* ---'):
                out.append(section(comment))
                comment = ''
            continue
        if not stmt and line.startswith('/*'):
            comment = line
            collecting = '*/' not in line
            if not collecting and comment.startswith('/* ---'):
                out.append(section(comment))
                comment = ''
            continue
        if 'SH3MOD_CALL' in line or stmt:
            stmt += ' ' + line
            if ';' not in line:
                continue
            m = re.search(r'^\s*(.*?)\(SH3MOD_CALL \*(\w+)\)\((.*?)\);\s*(/\*(.*?)\*/)?', stmt)
            stmt = ''
            if m:
                text = re.sub(r'/\*\s*(-+\s*)?|\s*\*/', ' ', comment)
                if m.group(5):
                    text += ' ' + m.group(5)
                sig = '%s %s(%s)' % (m.group(1).strip(), m.group(2), re.sub(r'\s+', ' ', m.group(3)))
                out.append((m.group(2), sig, re.sub(r'\s+', ' ', text).strip()))
            comment = ''
        elif not line:
            comment = ''
    return out


def hook_points(hooks_h):
    """The `//   SH3MOD_...   where` lines of ModHooks.h's header comment (with their continuation lines)."""
    out = []
    for line in hooks_h.split('\n'):
        if not line.startswith('//'):
            break
        m = re.match(r'//   (SH3MOD_\w+\([^)]*\))\s+(.*)$', line)
        if m:
            out.append([m.group(1), m.group(2).strip()])
        elif out and re.match(r'//\s{20,}\S', line):
            out[-1][1] += ' ' + line[2:].strip()
    return out


def md(text):
    """Table cell text: no HTML ("<save>" stays visible), no column breaks."""
    return text.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;').replace('|', '\\|')


def check(kind, host, header):
    hn = {(i, n) for i, n in host}
    hd = {(v[0], k) for k, v in header.items()}
    if hn != hd:
        raise TableError('%s: the host has %s, the header %s' % (kind, sorted(hn - hd), sorted(hd - hn)))


def generate(dump_path):
    header = open(os.path.join(MODAPI, 'sh3mod.h'), encoding='utf-8').read()
    hooks_h = open(os.path.join(MODAPI, 'ModHooks.h'), encoding='utf-8').read()
    d = read_dump(dump_path)
    events = [(int(e.split()[0]), e.split()[1]) for e in d['event']]
    filters = [e.split() for e in d['filter']]
    roles = [e.split() for e in d['role']]
    ev_doc = enum_comments(header, 'SH3EV_')
    ev_doc.pop('COUNT_', None)
    f_doc = enum_comments(header, 'SH3F_')
    f_doc.pop('COUNT_', None)
    r_doc = enum_comments(header, 'SH3OV_')
    r_doc.pop('COUNT_', None)
    check('events', events, ev_doc)
    check('filters', [(int(f[0]), f[1]) for f in filters], f_doc)
    check('override roles', [(int(r[0]), r[1]) for r in roles], r_doc)
    m = re.search(r'#define SH3MOD_API_VERSION_MAJOR (\d+)\s+#define SH3MOD_API_VERSION_MINOR (\d+)', header)
    version = '%s.%s' % m.groups()

    o = []
    o.append('# The mod API hook table (API %s)' % version)
    o.append('')
    o.append('Generated by `src/tests/ModApi/hook_table.py` from the host\'s own tables (event ids, filters with their '
             'combine rules, override roles with their scopes, the game\'s tunables) and the comments of '
             '`ModApi/sh3mod.h` and `ModApi/ModHooks.h`. Do not edit: change the sources and run '
             '`python -I src/tests/ModApi/run_tests.py --vs2022 --write-hooks`. The guide for mod authors is '
             '[MOD_API_GUIDE.md](MOD_API_GUIDE.md); the design is [MOD_API_DESIGN.md](MOD_API_DESIGN.md).')
    o.append('')
    o.append('## Events')
    o.append('')
    o.append('`OnEvent(id, fn, user)`; every mod that registered gets the event, in load order. The payload starts '
             'with its size.')
    o.append('')
    o.append('| Id | Event | When | Payload |')
    o.append('|---|---|---|---|')
    for i, name in events:
        text = ev_doc[name][1]
        pm = re.search(r'\s+(SH3Ev\w+)$', text)
        payload = pm.group(1) if pm else ''
        when = text[:pm.start()].strip() if pm else text
        o.append('| %d | `SH3EV_%s` | %s | %s |' % (i, name, md(when), '`%s`' % payload if payload else ''))
    o.append('')
    o.append('### Where the game raises them')
    o.append('')
    o.append('| Hook (ModHooks.h) | Where |')
    o.append('|---|---|')
    for name, where in hook_points(hooks_h):
        o.append('| `%s` | %s |' % (name, md(where)))
    o.append('')
    o.append('## Filters')
    o.append('')
    o.append('`OnFilter(id, fn, user)`. Combine rules: multiply (factors multiply the game\'s value), min / max (the '
             'lowest / highest proposal), chain (each mod gets the value after the earlier ones, in load order), '
             'replace (one mod only). "Hooked" gives the value type and the context struct of the game hook in this '
             'build, or "no": until there is a hook a registration answers `SH3MOD_E_UNSUPPORTED`.')
    o.append('')
    o.append('| Id | Filter | Rule | Class | Meaning | Hooked |')
    o.append('|---|---|---|---|---|---|')
    for fid, name, rule, cls, value, ctx in filters:
        meaning = re.sub(r'^\w+(, pres\.)?:\s*', '', f_doc[name][1])
        hooked = 'no' if value == '-' else '`%s`, %s' % (value, 'no context' if ctx == '-' else '`%s`' % ctx)
        o.append('| %s | `SH3F_%s` | %s | %s | %s | %s |' % (fid, name, rule, cls, md(meaning), hooked))
    o.append('')
    o.append('## Override roles')
    o.append('')
    o.append('`ClaimOverride(role, scope, callbacks, size)` / `ReleaseOverride(claim)`: one owner per role and scope, '
             'the first in load order; the owner\'s callbacks may return `SH3MOD_DEFAULT` to leave a case to the game. '
             'A role without a hook in this build answers `SH3MOD_E_UNSUPPORTED`.')
    o.append('')
    o.append('| Id | Role | Scope fields | Class | What the owner replaces | Hooked |')
    o.append('|---|---|---|---|---|---|')
    for rid, name, scopes, cls, callbacks in roles:
        what = re.sub(r'^(-|[a-z]+(, [a-z]+)*)\s+(\(pres\.\)\s*)?', '', r_doc[name][1]).strip()
        hooked = 'no' if callbacks == '-' else '`%s`' % callbacks
        o.append('| %s | `SH3OV_%s` | %s | %s | %s | %s |' % (rid, name, scopes.replace(',', ', '), cls, md(what),
                                                            hooked))
    o.append('')
    o.append('## Tunables')
    o.append('')
    o.append('`SetTunable(name, value)` / `GetTunable(name, &value)`; the player sets them in `communitypatches.ini` '
             '`[ModTunables]`. The game\'s table is `ModApi/ModTunableTable.h`.')
    o.append('')
    if not d['tunable']:
        o.append('None registered yet: constants are registered as mods ask for them.')
    else:
        o.append('| Name | Type | Default | Range | Class | Meaning |')
        o.append('|---|---|---|---|---|---|')
        for t in d['tunable']:
            name, typ, default, lo, hi, cls, meaning = t.split(' ', 6)
            o.append('| `%s` | %s | %s | %s .. %s | %s | %s |' % (name, typ, default, lo, hi, cls, md(meaning)))
    o.append('')
    o.append('## The API table')
    o.append('')
    o.append('`SH3ModApi`, in its order (append-only; `SH3MOD_HAS(api, fn)` tells whether a game build has a '
             'function).')
    o.append('')
    o.append('| Function | Signature | Notes |')
    o.append('|---|---|---|')
    for name, sig, text in api_members(header):
        if name is None:
            o.append('| **%s** | | %s |' % (md(sig), md(text)))
        else:
            o.append('| `%s` | `%s` | %s |' % (name, sig, md(text)))
    o.append('')
    return '\n'.join(o)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    try:
        text = generate(sys.argv[1])
    except TableError as e:
        print('hook_table: %s' % e)
        return 1
    open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())
