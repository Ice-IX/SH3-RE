r"""c2corpus.py: a corpus of c2.dll's allocation decisions over the sh3.exe functions (cl 13.10.3077), queryable by
IL property.  Docs: re/progress/c2_corpus.md (generated), re/docs/c2-internals.md, re/docs/il-oracle.md.

    c2corpus.py build [--tus SUB,SUB..] [--jobs 1] [--cache DIR] [--out FILE.jsonl.gz] [--md FILE.md]
        Traces every TU of re/progress/sh3exe (or those whose path contains a SUB) with the c2probe tracers
        (c2il = lowered IL + RegForTemp picks, c2col --splits = colourer, c2frame = frame packer), one debugged
        compile per tracer, into CACHE (raw text, reused when newer than the TU), then parses them into one record
        per function and writes the corpus and its summary.  Set C2_SCR to a private directory.
        (--jobs is accepted but ignored: the TUs are traced one after the other.)  CACHE defaults
        to $C2CORPUS_CACHE, else E:\SH3\build\c2corpus; the corpus to re/progress/c2_corpus.jsonl.gz.
    c2corpus.py parse   re-parse the cache only (no compiles).
    c2corpus.py query rft|col|fn [FIELD=VALUE ..] [--status MATCH|DIFF|any] [--limit N] [--count FIELD[,FIELD]]
        rft rows (one per RegForTemp pick):   op, src, dst, pref, how, cur, got, skip, nbusy, hit
        col rows (one per colourer node):     kind, defop, defsrc, got, why, navail, npref, hit, split, prio, refs
        fn  rows (one per function):          status, size, nrft, nrot, npref, ncol, ncand3, ntree_load, ncand_load,
                                              nvar_load, frame, fgroups, fcands, fjoin, fsort, nsplit, nnoreg, nreload, nmemuse
        FIELD=VALUE keeps rows whose field equals VALUE (VALUE may be a|b alternatives; FIELD!=VALUE negates;
        FIELD>N / FIELD<N for numbers).  sym=SUB / tu=SUB restrict to functions (substring).
        --count prints a histogram instead of rows.
    c2corpus.py show TU_SUB ADDR|SYM_SUB [il|col|frame] [--cache DIR]
        Prints that function's raw trace from the cache (default il: the lowered IL with the RegForTemp picks).
    c2corpus.py like TU_SUB ADDR tTEMP|#SYM [--limit N]
        The oracle's "this decision should have gone the other way" helper: prints the row of that temp (rft) or
        symbol (col) in the given function, then MATCH functions holding rows with the same IL signature
        (op/src/dst or kind/defop/defsrc), grouped by outcome (how/got or why/got).

Row fields
  rft: op = opcode of the instruction that first met the temp (c2 numbering: 001 mov, 012 lea, 0c2 movzx, ...);
       src/dst = shape of that instruction's first source / destination operand: reg, var (a coloured variable),
       tmp (another temp), mem[reg] mem[var] mem[tmp] mem[abs] (memory by base), imm, k2 (frame variable), k3 (address
       of a frame variable), k4..; pref = preferred register or -; how = rot (round robin), pref (preference taken),
       other / data (class-list fallbacks); cur = the cursor before the pick; got = the register; skip = 1 when the
       rotation had to pass over a busy register; nbusy = number of busy scratch registers (eax/ecx/edx);
       hit = 1 when got == pref.
  col: kind = IL symbol kind (3 optimizer temp, 4 local/param, 13 register param ..); defop/defsrc = opcode and source
       shape of the first lowered instruction that writes the variable (- if none seen); why = pref (own preference
       decided), cost (neighbour costs decided), first (all candidates cost the same: first of eax ecx edx esi edi
       ebx ebp that is available), noreg, skip (benefit <= 0); split = 1 for nodes made by the region pass (webs that
       stayed uncoloured are re-split over their blocks).  Region-pass events are rows too (n = -1, split = 1): why =
       reload (a use with no live web: a reload is placed here), memuse (a last use read from memory, no reload),
       newdef (a definition opens a new web); their defop is the opcode of that instruction.

Analysis tool of the matching side (register-allocation oracle research); not part of the build.
"""
import glob, gzip, json, os, re, subprocess, sys, collections

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
PROBE = os.path.join(RE, 'experiments', 'c2probe')
PROG = os.path.join(RE, 'progress', 'sh3exe')
SRCROOT = r'E:\SH3\src\silenthunter_root'
OUT = os.path.join(RE, 'progress', 'c2_corpus.jsonl.gz')
MD = os.path.join(RE, 'progress', 'c2_corpus.md')
CACHE = os.environ.get('C2CORPUS_CACHE', r'E:\SH3\build\c2corpus')
TRACERS = (('il', 'c2il.py', []), ('col', 'c2col.py', ['--splits']), ('frame', 'c2frame.py', []))
SCRATCH = ('eax', 'ecx', 'edx')
REGS = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')


# ------------------------------------------------------------------ reports
def reports():
    """{tu path: {symbol: (address, status, size)}}"""
    res = {}
    for p in sorted(glob.glob(os.path.join(PROG, '**', '*.json'), recursive=True)):
        try:
            d = json.load(open(p))
        except Exception:
            continue
        if 'tu' not in d:
            continue
        res[os.path.join(SRCROOT, d['tu'])] = {f['symbol']: (f['address'], f['status'], f.get('size') or 0)
                                               for f in d.get('functions', [])}
    return res


# ------------------------------------------------------------------ parsers
def split_ops(s):
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch == '[':
            depth += 1
        elif ch == ']':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur); cur = ''
        else:
            cur += ch
    if cur:
        out.append(cur)
    return out


def shape(op):
    """Shape class of one c2il operand string."""
    op = op.rstrip('*')
    if not op:
        return '-'
    if op[0] == '[':
        inner = op[1:-1]
        base = inner.split('+')[0] if inner else ''
        if not base or re.fullmatch(r'[0-9a-f]+', base):
            return 'mem[abs]'
        return 'mem[%s]' % shape(base)
    if op[0] == '$':
        return 'imm'
    if re.fullmatch(r'k\d+', op):
        return op
    if '=' in op:
        return 'var'
    if op in REGS:
        return 'reg'
    if re.fullmatch(r't\d+', op):
        return 'tmp'
    return '?'


IL_RE = re.compile(r'^\s+B(\d+)\s+([0-9a-f]{3})\s+(.*?)\s*<- ?(.*)$')
RFT_RE = re.compile(r'^t(\d+)\s+op (\w+) pref (\S+)\s+cursor (\w+)->(\w+) busy (\S+)\s+intf (\S+)\s+=> (\w+)\s+(\w+)')
FUNC_RE = re.compile(r'^---- function start \(cursor reset\) (\S+)')


def parse_il(text):
    """c2il output -> {func: dict(nins, rft rows, defs {var number: (op, src shape)}, loads [ntree, ncand, nvar])}"""
    res, cur, last = {}, None, None
    for line in text.splitlines():
        m = FUNC_RE.match(line)
        if m:
            cur = res.setdefault(m.group(1), dict(nins=0, rft=[], defs={}, loads=[0, 0, 0], loadvars=[]))
            last = None
            continue
        if cur is None:
            continue
        m = IL_RE.match(line)
        if m:
            op, dst, src = m.group(2), split_ops(m.group(3)), split_ops(m.group(4))
            cur['nins'] += 1
            s0 = shape(src[0]) if src else '-'
            d0 = dst[0].rstrip('*') if dst else ''
            last = (op, s0, shape(d0) if d0 else '-')
            mv = re.match(r'v(\d+)=', d0)
            if mv and mv.group(1) not in cur['defs']:
                cur['defs'][mv.group(1)] = (op, s0)
            if op == '001' and (s0.startswith('mem') or s0 == 'k2'):      # a load
                if mv:
                    cur['loadvars'].append(mv.group(1))
                elif re.fullmatch(r't\d+', d0) or re.match(r'v\d+=t', d0):
                    cur['loads'][0] += 1
            continue
        m = RFT_RE.match(line)
        if m:
            t, op, pref, c0, c1, busy, intf, got, how = m.groups()
            busy = [] if busy == '-' else busy.split(',')
            nb = sum(1 for r in busy if r in SCRATCH)
            cur['rft'].append(dict(t=int(t), op=op, src=last[1] if last else '-', dst=last[2] if last else '-',
                                   pref=pref, how=how, cur=c0, got=got, skip=int(how == 'rot' and got != c0),
                                   nbusy=nb, hit=int(pref != '-' and got == pref)))
    return res


NEW_RE = re.compile(r'^\s*NEW\s+n(\d+) #(\d+) kind (\d+)(.*)$')
POP_RE = re.compile(r'^\s*POP\s+n(\d+)\(#(\d+) k(\d+)\)\s+prio\s+(-?\d+) benefit\s+(-?\d+) tie\s+(-?\d+) refs (\d+)')
PICK_RE = re.compile(r'^\s*PICK n(\d+)\(#(\d+) k(\d+)\)\s+avail (\S*)\s+pref \[(.*?)\] cost (.*?)\s+=> (\S+)')


def parse_col(text):
    """c2col output -> {func: [node rows]}"""
    res, cur, nodes, lastpop = {}, None, None, None
    for line in text.splitlines():
        if line.startswith('==== '):
            cur = res.setdefault(line[5:].strip(), [])
            nodes = {}
            lastpop = None
            continue
        if cur is None:
            continue
        if line.lstrip().startswith('RGN'):
            # region pass (c2col --splits): `RGN use #S at Bn op X: no live web -> new web (reload here)` /
            # `.. last use read from memory (no reload)` / `RGN def #S ..: new web`
            m = re.match(r'\s*RGN\s+(use|def)\s+#(\d+) at B(\d+) op (\w+): (.*)$', line)
            if m:
                what = 'reload' if 'reload here' in m.group(5) else 'memuse' if 'read from memory' in m.group(5) else 'newdef'
                cur.append(dict(n=-1, s=int(m.group(2)), kind=-1, split=1, got='-', why=what, navail=0, npref=0, hit=0,
                                prio=0, refs=0, rgnop=m.group(4)))
            continue
        m = NEW_RE.match(line)
        if m:
            n, s, k, rest = m.groups()
            nodes[n] = dict(n=int(n), s=int(s), kind=int(k), split=int('SPLIT' in rest or 'RGN' in rest), got='-',
                            why='-', navail=0, npref=0, hit=0, prio=0, refs=0)
            cur.append(nodes[n])
            continue
        m = POP_RE.match(line)
        if m:
            n = m.group(1)
            nd = nodes.get(n)
            if nd is None:
                nd = nodes[n] = dict(n=int(n), s=int(m.group(2)), kind=int(m.group(3)), split=0, got='-', why='-',
                                     navail=0, npref=0, hit=0, prio=0, refs=0)
                cur.append(nd)
            nd['prio'], nd['refs'] = int(m.group(4)), int(m.group(7))
            lastpop = nd
            continue
        m = PICK_RE.match(line)
        if m:
            n, s, k, avail, pref, cost, got = m.groups()
            nd = nodes.get(n)
            if nd is None:
                continue
            av = [r for r in avail.split(',') if r]
            prefs = re.findall(r'(\w+) x\d+', pref)
            costs = dict((r, int(v)) for r, v in re.findall(r'(\w+):(-?\d+)', cost))
            nd['navail'], nd['npref'], nd['got'] = len(av), len(prefs), got
            nd['hit'] = int(got in prefs)
            cs = [costs.get(r, 0) for r in av]
            if got in prefs and costs.get(got, 0) < 0:
                nd['why'] = 'pref'
            elif cs and min(cs) == max(cs):
                nd['why'] = 'first'
            else:
                nd['why'] = 'cost'
            continue
        if lastpop is not None and '->' in line:
            if 'skip' in line:
                lastpop['why'] = 'skip'
            elif 'no-reg' in line:
                lastpop['why'] = 'noreg'
    return res


def parse_frame(text):
    """c2frame output -> {func: dict(fcands, fgroups, fjoin, fsort, frame)}"""
    res, cur = {}, None
    for line in text.splitlines():
        if line.startswith('==== '):
            cur = res.setdefault(line[5:].strip(), dict(fcands=0, fgroups=0, fjoin=0, fsort=0, frame=0, _np=0))
            continue
        if cur is None:
            continue
        w = line.split()
        if not w:
            continue
        if w[0] == 'cand':
            cur['fcands'] += 1
            if 'k5' in w:
                cur['_np'] += 1
        elif w[0] == 'sort':
            cur['fsort'] = 1
        elif w[0] == 'final':
            m = re.search(r'off (-?\d+)', line)
            if m and int(m.group(1)) < 0:
                cur['frame'] = max(cur['frame'], -int(m.group(1)))
        elif w[0] == 'group':
            m = re.search(r'groups so far (\d+)', line)
            if m:
                cur['_g'] = int(m.group(1)) + 1
    for f in res.values():
        f['fgroups'] = f.pop('_g', 0)
        f['fjoin'] = max(0, f['fcands'] - f.pop('_np') - f['fgroups'])
    return res


def records(tu, syms, il, col, frame):
    """One corpus record per reported function of a TU, joining the il, col and frame traces."""
    il, col, frame = parse_il(il), parse_col(col), parse_frame(frame)
    out = []
    for sym in il.keys() | col.keys():
        addr, status, size = syms.get(sym, (None, 'NONE', 0))
        if addr is None:
            continue
        i = il.get(sym, dict(nins=0, rft=[], defs={}, loads=[0, 0, 0], loadvars=[]))
        nodes = col.get(sym, [])
        kinds = {}
        for nd in nodes:
            if nd['kind'] < 0:                      # a region-pass event row: kind of its symbol's first node
                nd['kind'] = kinds.get(str(nd['s']), -1)
                nd['defop'], nd['defsrc'] = nd.pop('rgnop'), '-'
                continue
            kinds[str(nd['s'])] = nd['kind']
            op, src = i['defs'].get(str(nd['s']), ('-', '-'))
            nd['defop'], nd['defsrc'] = op, src
        nodes = [nd for nd in nodes if 'defop' in nd]
        loads = list(i['loads'])
        for v in i['loadvars']:
            loads[1 if kinds.get(v) == 3 else 2] += 1
        fr = frame.get(sym, dict(fcands=0, fgroups=0, fjoin=0, fsort=0, frame=0))
        rec = dict(sym=sym, tu=os.path.basename(tu), dir=os.path.basename(os.path.dirname(tu)), addr=addr,
                   status=status, size=size, nins=i['nins'], rft=i['rft'], col=nodes, loads=loads)
        rec.update(fr)
        out.append(rec)
    return out


# ------------------------------------------------------------------ build
def trace_tu(tu, cache, jobs_env=None):
    """({tracer key: trace text}, None) for a TU, running each c2probe tracer whose cached output
    is missing or older than the TU; (None, error tail) when a tracer fails."""
    base = os.path.join(cache, os.path.basename(os.path.dirname(tu)) + '_' + os.path.splitext(os.path.basename(tu))[0])
    res = {}
    for key, script, extra in TRACERS:
        p = base + '.' + key + '.txt.gz'
        if not os.path.exists(p) or os.path.getmtime(p) < os.path.getmtime(tu):
            r = subprocess.run([sys.executable, os.path.join(PROBE, script), '--tu', tu] + extra,
                               capture_output=True, text=True, errors='replace', env=jobs_env)
            txt = r.stdout
            if 'function start' not in txt and '==== ' not in txt and not re.search(r'^exit 0\s*$', txt, re.M):   # (a TU without functions is fine)
                return None, (r.stdout + r.stderr)[-300:]
            with gzip.open(p, 'wt', encoding='utf8') as f:
                f.write(txt)
        res[key] = gzip.open(p, 'rt', encoding='utf8').read()
    return res, None


def build(argv, do_trace=True):
    """The `build` command (do_trace=False: `parse`, cache only): write the corpus and its summary."""
    subs, cache, outp, md = None, CACHE, OUT, MD
    k = 0
    while k < len(argv):
        if argv[k] == '--tus': subs = [s.lower() for s in argv[k + 1].split(',')]
        elif argv[k] == '--cache': cache = argv[k + 1]
        elif argv[k] == '--out': outp = argv[k + 1]
        elif argv[k] == '--md': md = argv[k + 1]
        elif argv[k] == '--jobs': pass
        else: raise SystemExit('bad arg ' + argv[k])
        k += 2
    os.makedirs(cache, exist_ok=True)
    rep = reports()
    tus = [t for t in rep if not subs or any(s in t.lower() for s in subs)]
    recs, failed = [], []
    for n, tu in enumerate(tus):
        if do_trace:
            tr, err = trace_tu(tu, cache)
        else:
            base = os.path.join(cache, os.path.basename(os.path.dirname(tu)) + '_' + os.path.splitext(os.path.basename(tu))[0])
            try:
                tr, err = {k: gzip.open(base + '.' + k + '.txt.gz', 'rt', encoding='utf8').read() for k, _, _ in TRACERS}, None
            except OSError:
                tr, err = None, 'not cached'
        if tr is None:
            failed.append((tu, (err or '').strip().splitlines()[-1:] or ['?']))
            print('FAIL %s' % tu, flush=True)
            continue
        r = records(tu, rep[tu], tr['il'], tr['col'], tr['frame'])
        recs += r
        print('%3d/%d %-28s %4d functions' % (n + 1, len(tus), os.path.basename(tu), len(r)), flush=True)
    with gzip.open(outp, 'wt', encoding='utf8') as f:
        for r in recs:
            f.write(json.dumps(r, separators=(',', ':')) + '\n')
    total = sum(len(v) for t, v in rep.items())
    open(md, 'w', encoding='utf8', newline='\n').write(summary(recs, rep, tus, failed))
    print('%d records (%d MATCH) of %d annotated; %d TUs failed' % (len(recs), sum(r['status'] == 'MATCH' for r in recs),
                                                                    total, len(failed)))


# ------------------------------------------------------------------ query
def load(path=None):
    with gzip.open(path or OUT, 'rt', encoding='utf8') as f:
        return [json.loads(l) for l in f]


def fn_row(r):
    rft, col = r['rft'], r['col']
    return dict(status=r['status'], size=r['size'], nins=r['nins'], nrft=len(rft),
                nrot=sum(x['how'] == 'rot' for x in rft), npref=sum(x['how'] == 'pref' for x in rft), ncol=len(col),
                ncand3=sum(x['kind'] == 3 for x in col), ntree_load=r['loads'][0], ncand_load=r['loads'][1],
                nvar_load=r['loads'][2], frame=r['frame'], fgroups=r['fgroups'], fcands=r['fcands'], fjoin=r['fjoin'],
                fsort=r['fsort'], nsplit=sum(x['split'] for x in col if x['n'] >= 0), nnoreg=sum(x['why'] == 'noreg' for x in col),
                nreload=sum(x['why'] == 'reload' for x in col), nmemuse=sum(x['why'] == 'memuse' for x in col))


def match(row, preds):
    """True when the row satisfies every (field, op, value) predicate (=, !=, <, >; a|b alternatives)."""
    for f, op, v in preds:
        x = row.get(f)
        if op in '<>':
            try:
                if not ((float(x) < float(v)) if op == '<' else (float(x) > float(v))):
                    return False
            except (TypeError, ValueError):
                return False
        else:
            ok = str(x) in v.split('|')
            if ok != (op == '='):
                return False
    return True


def parse_preds(args):
    preds, fpreds = [], []
    for a in args:
        m = re.match(r'^(\w+)(!=|=|<|>)(.*)$', a)
        if not m:
            raise SystemExit('bad predicate ' + a)
        f, op, v = m.groups()
        (fpreds if f in ('sym', 'tu', 'dir') else preds).append((f, op, v))
    return preds, fpreds


def fmatch(r, fpreds):
    for f, op, v in fpreds:
        ok = any(s.lower() in r[f].lower() for s in v.split('|'))
        if ok != (op == '='):
            return False
    return True


def rows_of(r, table):
    if table == 'rft':
        return r['rft']
    if table == 'col':
        return r['col']
    return [fn_row(r)]


def query(argv, recs=None, out=print):
    """The `query` command: print matching rows (or a --count histogram); returns (rows, functions)."""
    table = argv[0]
    status, limit, count, rest = 'MATCH', 40, None, []
    k = 1
    while k < len(argv):
        if argv[k] == '--status': status = argv[k + 1]; k += 2
        elif argv[k] == '--limit': limit = int(argv[k + 1]); k += 2
        elif argv[k] == '--count': count = argv[k + 1].split(','); k += 2
        else: rest.append(argv[k]); k += 1
    preds, fpreds = parse_preds(rest)
    recs = load() if recs is None else recs
    hist, shown, nfun, nrow = collections.Counter(), 0, 0, 0
    for r in recs:
        if status != 'any' and r['status'] != status:
            continue
        if not fmatch(r, fpreds):
            continue
        hits = [x for x in rows_of(r, table) if match(x, preds)]
        if not hits:
            continue
        nfun += 1
        nrow += len(hits)
        if count:
            for x in hits:
                hist[tuple(str(x.get(c)) for c in count)] += 1
        elif shown < limit:
            shown += 1
            if table == 'fn':
                out('%s %-22s %-6s %s' % (r['addr'], r['tu'], r['status'], r['sym']))
                out('    ' + ' '.join('%s=%s' % kv for kv in hits[0].items()))
            else:
                key = 't' if table == 'rft' else 's'
                out('%s %-22s %-6s %5d  %s  x%d: %s' % (r['addr'], r['tu'], r['status'], r['size'], r['sym'], len(hits),
                                                      ' '.join(('t%d' if table == 'rft' else '#%d') % x[key] for x in hits[:8])))
    if count:
        for kv, n in hist.most_common(limit):
            out('%7d  %s' % (n, '  '.join('%s=%s' % (c, v) for c, v in zip(count, kv))))
    out('%d rows in %d functions' % (nrow, nfun))
    return nrow, nfun


def like(argv, recs=None, out=print):
    """The `like` command: rows of MATCH functions with the same IL signature as one temp/symbol,
    grouped by outcome; returns {outcome: [(record, row)]}."""
    tu, addr, what = argv[0], argv[1].lower().lstrip('0'), argv[2]
    limit = int(argv[argv.index('--limit') + 1]) if '--limit' in argv else 12
    recs = load() if recs is None else recs
    me = [r for r in recs if tu.lower() in r['tu'].lower() and r['addr'].lstrip('0') == addr]
    if not me:
        raise SystemExit('function not in the corpus')
    me = me[0]
    if what[0] == 't':
        rows = [x for x in me['rft'] if x['t'] == int(what[1:])]
        table, sig, outcome = 'rft', ('op', 'src', 'dst'), ('how', 'skip')
    else:
        rows = [x for x in me['col'] if x['s'] == int(what[1:])]
        table, sig, outcome = 'col', ('kind', 'defop', 'defsrc'), ('why', 'got')
    if not rows:
        raise SystemExit('no such row')
    row = rows[0]
    out('%s %s %s: %s' % (me['tu'], me['addr'], what, ' '.join('%s=%s' % kv for kv in row.items())))
    groups = collections.defaultdict(list)
    for r in recs:
        if r['status'] != 'MATCH':
            continue
        for x in rows_of(r, table):
            if all(x.get(f) == row.get(f) for f in sig):
                groups[tuple(x.get(f) for f in outcome)].append((r, x))
    for key, lst in sorted(groups.items(), key=lambda kv: -len(kv[1])):
        mark = ' (same outcome)' if all(row.get(f) == v for f, v in zip(outcome, key)) else ''
        out('%s: %d rows in %d functions%s' % (' '.join('%s=%s' % kv for kv in zip(outcome, key)), len(lst),
                                               len({r['sym'] for r, _ in lst}), mark))
        seen = set()
        for r, x in sorted(lst, key=lambda rx: rx[0]['size']):
            if r['sym'] in seen:
                continue
            seen.add(r['sym'])
            if len(seen) > limit:
                break
            out('    %s %-22s %5d  %s  %s' % (r['addr'], r['tu'], r['size'], r['sym'][:60],
                                             ('t%d' % x['t']) if table == 'rft' else ('#%d' % x['s'])))
    return groups


def section(text, key, sym):
    """The lines of one function in a tracer output (il: `---- function start ..`, col/frame: `==== ..`)."""
    head = '---- function start (cursor reset) ' if key == 'il' else '==== '
    out, on = [], False
    for line in text.splitlines():
        if line.startswith(head):
            on = line[len(head):].strip() == sym
        if on:
            out.append(line)
    return out


def show(argv, out=print):
    """The `show` command: print one function's raw trace from the cache."""
    cache = argv[argv.index('--cache') + 1] if '--cache' in argv else CACHE
    tu, what = argv[0], argv[1]
    key = argv[2] if len(argv) > 2 and argv[2] in ('il', 'col', 'frame') else 'il'
    for path, syms in reports().items():
        if tu.lower() not in os.path.basename(path).lower():
            continue
        for sym, (addr, status, size) in syms.items():
            if what.lower().lstrip('0') == addr.lstrip('0') or (not re.fullmatch(r'[0-9a-fA-F]+', what) and what in sym):
                base = os.path.join(cache, os.path.basename(os.path.dirname(path)) + '_' + os.path.splitext(os.path.basename(path))[0])
                text = gzip.open(base + '.' + key + '.txt.gz', 'rt', encoding='utf8').read()
                out('== %s %s %s (%s, %d bytes)' % (os.path.basename(path), addr, sym, status, size))
                for line in section(text, key, sym):
                    out(line)


# ------------------------------------------------------------------ summary
def summary(recs, rep, tus, failed):
    """Markdown text of re/progress/c2_corpus.md (coverage and decision statistics)."""
    M = [r for r in recs if r['status'] == 'MATCH']
    D = [r for r in recs if r['status'] != 'MATCH']
    total_match = sum(1 for v in rep.values() for s in v.values() if s[1] == 'MATCH')
    L = []
    w = L.append
    w('# c2 decision corpus over sh3.exe (cl 13.10.3077)\n')
    w('Generated by `python re/tools/c2corpus.py build` (do not edit; regenerate).  One record per function that c2')
    w('compiled and that has an annotation: the RegForTemp picks (scratch-register rotation), the colourer nodes and the')
    w('frame packer result, each with the IL shape of the instruction that made it.  Data: `re/progress/c2_corpus.jsonl.gz`.')
    w('Query with `python re/tools/c2corpus.py query ...` / `like ...` (see the script docstring for the fields).\n')
    w('## Coverage\n')
    w('* TUs traced: %d of %d (%d failed%s).' % (len(tus) - len(failed), len(tus), len(failed),
                                               ': ' + ', '.join(os.path.basename(t) for t, _ in failed) if failed else ''))
    w('* Functions: %d records, %d MATCH (of %d MATCH in re/progress = %.1f%%), %d not MATCH.' % (
        len(recs), len(M), total_match, 100.0 * len(M) / max(1, total_match), len(D)))
    w('* Decisions: %d RegForTemp picks and %d colourer nodes in MATCH functions; %d and %d in the others.\n' % (
        sum(len(r['rft']) for r in M), sum(len(r['col']) for r in M), sum(len(r['rft']) for r in D), sum(len(r['col']) for r in D)))

    def table(title, rows, cols, key, top=25, note=None):
        w('## ' + title + '\n')
        if note:
            w(note + '\n')
        h = collections.Counter()
        hd = collections.Counter()
        for r in M:
            for x in rows(r):
                h[key(x)] += 1
        for r in D:
            for x in rows(r):
                hd[key(x)] += 1
        w('| ' + ' | '.join(cols) + ' | MATCH rows | not-MATCH rows |')
        w('|' + '---|' * (len(cols) + 2))
        for kv, n in h.most_common(top):
            w('| ' + ' | '.join(str(v) for v in kv) + ' | %d | %d |' % (n, hd.get(kv, 0)))
        w('')

    table('RegForTemp picks by outcome', lambda r: r['rft'], ['how', 'skip (passed a busy register)'],
          lambda x: (x['how'], x['skip']),
          note='`rot` moves the round-robin cursor, `pref` does not.  A DIFF that is "one rotation step off" needs one '
               'temp to change class (rot <-> pref, or tree temp <-> colourer variable).')
    table('RegForTemp picks by IL shape (op, source, destination) and outcome', lambda r: r['rft'],
          ['op', 'src', 'dst', 'how'], lambda x: (x['op'], x['src'], x['dst'], x['how']), top=40,
          note='op 001 mov, 012 lea, 0c2 movzx, 0c1 movsx, 032 cmp-class ...; the shape tells which source construct '
               'makes a rotation temp: e.g. `001 mem[var] tmp rot` is a load through a register variable into a '
               'single-use tree temp.')
    table('Preference outcomes', lambda r: [x for x in r['rft'] if x['pref'] != '-'],
          ['op', 'src', 'pref taken (hit)', 'how'], lambda x: (x['op'], x['src'], x['hit'], x['how']), top=20,
          note='Temps that had a preferred register: taken (hit 1) or not (the register was busy or interfering).')
    table('Colourer nodes by symbol kind and decision', lambda r: r['col'], ['kind', 'why', 'split'],
          lambda x: (x['kind'], x['why'], x['split']), top=25,
          note='kind 3 = optimizer temp (a CSE / hoisted value: "the loaded value became a colourer candidate"), '
               '4 = named local or parameter.  why: pref / cost / first / skip / noreg.')
    table('Kind-3 colourer candidates by defining instruction', lambda r: [x for x in r['col'] if x['kind'] == 3],
          ['defop', 'defsrc', 'why'], lambda x: (x['defop'], x['defsrc'], x['why']), top=30,
          note='Which lowered instruction first writes an optimizer temp that the colourer handles.')
    table('Register chosen by `first` (no preference, equal costs)', lambda r: [x for x in r['col'] if x['why'] == 'first'],
          ['kind', 'got', 'available registers'], lambda x: (x['kind'], x['got'], x['navail']), top=25)
    w('## Loads: tree temp or colourer variable\n')
    w('Per function, loads (`mov x, [mem]` / frame variable) by destination class, summed over MATCH functions:\n')
    w('| destination | loads |')
    w('|---|---|')
    for name, k in (('tree temp (RegForTemp)', 0), ('optimizer temp, coloured (kind 3)', 1), ('named variable, coloured (kind 4/5/13)', 2)):
        w('| %s | %d |' % (name, sum(r['loads'][k] for r in M)))
    w('')
    w('## Frames\n')
    fr = [r for r in M if r['fcands']]
    w('* MATCH functions with frame candidates: %d; with at least one joined group: %d; sorted (packed total > 0x80): %d.' % (
        len(fr), sum(1 for r in fr if r['fjoin']), sum(1 for r in fr if r['fsort'])))
    w('* Not-MATCH functions: %d with candidates, %d joined, %d sorted.' % (
        sum(1 for r in D if r['fcands']), sum(1 for r in D if r['fjoin']), sum(1 for r in D if r['fsort'])))
    w('* Region pass (re-split of uncoloured webs): %d MATCH functions have split nodes (%d nodes, %d reloads, %d uses read '
      'from memory); %d not-MATCH functions (%d nodes, %d reloads, %d memory uses).' % (
        sum(1 for r in M if any(x['split'] for x in r['col'])), sum(x['split'] and x['n'] >= 0 for r in M for x in r['col']),
        sum(x['why'] == 'reload' for r in M for x in r['col']), sum(x['why'] == 'memuse' for r in M for x in r['col']),
        sum(1 for r in D if any(x['split'] for x in r['col'])), sum(x['split'] and x['n'] >= 0 for r in D for x in r['col']),
        sum(x['why'] == 'reload' for r in D for x in r['col']), sum(x['why'] == 'memuse' for r in D for x in r['col'])))
    w('* Nodes left in memory (`noreg`): %d in MATCH functions, %d in the others.\n' % (
        sum(x['why'] == 'noreg' for r in M for x in r['col']), sum(x['why'] == 'noreg' for r in D for x in r['col'])))
    w('## Enrichment: not-MATCH against MATCH\n')
    w('Share of functions having the property (functions of at least 100 bytes only, so sizes are comparable):\n')
    w('| property | MATCH | not MATCH |')
    w('|---|---|---|')
    Mb, Db = [r for r in M if r['size'] >= 100], [r for r in D if r['size'] >= 100]

    def share(lst, pred):
        return '%.1f%% (%d/%d)' % (100.0 * sum(1 for r in lst if pred(r)) / max(1, len(lst)), sum(1 for r in lst if pred(r)), len(lst))
    props = (('sorted frame (> 0x80)', lambda r: r['fsort']), ('joined frame groups', lambda r: r['fjoin']),
             ('region-pass split (an uncoloured web)', lambda r: any(x['split'] for x in r['col'])),
             ('a region-pass reload', lambda r: any(x['why'] == 'reload' for x in r['col'])),
             ('a node left in memory', lambda r: any(x['why'] == 'noreg' for x in r['col'])),
             ('a rotation pick passing a busy register', lambda r: any(x['skip'] for x in r['rft'])),
             ('a preference not taken', lambda r: any(x['pref'] != '-' and not x['hit'] for x in r['rft'])),
             ('>= 20 rotation picks', lambda r: sum(x['how'] == 'rot' for x in r['rft']) >= 20),
             ('a kind-3 node decided by `first`', lambda r: any(x['kind'] == 3 and x['why'] == 'first' for x in r['col'])),
             ('a kind-4 node decided by `first`', lambda r: any(x['kind'] == 4 and x['why'] == 'first' for x in r['col'])),
             ('x87 / no integer picks at all', lambda r: not r['rft'] and not r['col']))
    for name, pred in props:
        w('| %s | %s | %s |' % (name, share(Mb, pred), share(Db, pred)))
    w('')
    w('## Using it for a DIFF\n')
    w('1. Run the oracle (`re/experiments/c2probe/ilbatch.py`, docs/il-oracle.md): it names the forced decision, e.g. `adv:549`')
    w('   (a rotation pick should not have happened / an extra one is missing before temp 549) or `col:15:ebp`.')
    w('2. `c2corpus.py show TU ADDR` prints the function\'s IL with the picks; find the temp or symbol.')
    w('3. `c2corpus.py like TU ADDR t549` (or `#15`) lists MATCH functions with a pick of the same IL shape, grouped by')
    w('   outcome; read the source of the smallest ones with the outcome you need.')
    w('4. `c2corpus.py query rft op=001 src=var dst=tmp how=pref --count got` style histograms tell how often a shape')
    w('   takes that outcome at all (never = the lever is elsewhere: block order, a merged tail, a value\'s use count).')
    w('')
    w('Read with docs/codegen-recipes.md item 147: invisible rotation picks are picks made in blocks that c2 merges')
    w('afterwards, so a missing `adv:` step is usually a statement the original wrote once per arm.')
    w('')
    return '\n'.join(L) + '\n'


def main():
    a = sys.argv[1:]
    if not a:
        raise SystemExit(__doc__)
    if a[0] == 'build':
        build(a[1:])
    elif a[0] == 'parse':
        build(a[1:], do_trace=False)
    elif a[0] == 'query':
        query(a[1:])
    elif a[0] == 'like':
        like(a[1:])
    elif a[0] == 'show':
        show(a[1:])
    else:
        raise SystemExit(__doc__)


if __name__ == '__main__':
    main()
