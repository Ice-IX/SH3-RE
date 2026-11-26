r"""covlines.py RESULTS.json [--write] [--date D]: adds the end-of-stage-1 branch-coverage evidence line to FUNC-EQ
records (re/tools/data/func_eq/<image>.json).  RESULTS: {image: {addr: {"original": {...cov.py counts...},
"harness": "...", "note": "..."}}} (merged cov.py --json output plus the per-record notes of EOS1_eosB.md).
Line: "eosB coverage DATE: B of the original's N conditional jumps taken both ways, O one way only, U not
reached in the evidence runs re-run with branch logging (HARNESS)[; partial coverage: B/N][; NOTE]".  A
record's earlier eosB line is replaced, nothing else is touched.  Without --write: prints what would change.
With --write (only in a coordinator-granted window): one image file at a time, fresh read, only the listed
addresses changed, one write, re-read and every other entry verified byte-equal (as JSON) to the fresh read."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FE = os.path.normpath(os.path.join(HERE, '..', '..', 'tools', 'data', 'func_eq'))


def line(r, date):
    c = r['original']
    if not c['jcc']:
        s = 'eosB coverage %s: no conditional jumps in the original (straight-line code)' % date
    else:
        s = ("eosB coverage %s: %d of the original's %d conditional jumps taken both ways, %d one way only, %d not "
             "reached in the evidence runs re-run with branch logging" % (date, c['both'], c['jcc'], c['one'],
                                                                           c['never']))
    if r.get('harness'):
        s += ' (%s)' % r['harness']
    if c['jcc'] and (c['one'] or c['never']):
        s += '; partial coverage: %d/%d' % (c['both'], c['jcc'])
    if r.get('note'):
        s += '; ' + r['note']
    return s


def main(argv):
    res = json.load(open(argv[0]))
    write = '--write' in argv
    date = argv[argv.index('--date') + 1] if '--date' in argv else '2026-11-25'
    for image, recs in sorted(res.items()):
        path = os.path.join(FE, image + '.json')
        raw = open(path, encoding='utf-8').read()
        fresh = json.loads(raw)
        new = json.loads(raw)
        n = 0
        for addr, r in sorted(recs.items()):
            if addr not in new:
                print('%s %s: no such record (skipped)' % (image, addr))
                continue
            ev = [e for e in new[addr]['evidence'] if not e.startswith('eosB ')     # earlier eosB lines replaced
                  and not any(e.startswith(d) for d in r.get('drop', ()))]       # lines a re-proof supersedes
            ev.extend(r.get('add', ()))          # other eosB evidence lines (fixes re-proved, added runs)
            if r.get('original'):
                ev.append(line(r, date))
            changed = ev != new[addr]['evidence']
            if r.get('symbol') and r['symbol'] != new[addr].get('symbol'):
                if not write:
                    print('%s %s: symbol %s -> %s' % (image, addr, new[addr].get('symbol'), r['symbol']))
                new[addr]['symbol'] = r['symbol']
                changed = True
            if changed:
                new[addr]['evidence'] = ev
                n += 1
                if not write:
                    for e in ev[len(ev) - len(r.get('add', ())) - (1 if r.get('original') else 0):]:
                        print('%s %s: %s' % (image, addr, e))
        print('== %s: %d records changed%s' % (image, n, '' if write else ' (dry run)'))
        if write and n:
            nl = '\r\n' if '\r\n' in raw else '\n'
            text = json.dumps(new, indent=1, ensure_ascii=False)       # the files' format (all 23 checked)
            if nl != '\n':
                text = text.replace('\n', nl)
            if raw.endswith(nl):
                text += nl
            with open(path, 'w', encoding='utf-8', newline='') as f:
                f.write(text)
            back = json.load(open(path, encoding='utf-8'))
            for k in fresh:
                if k in recs:
                    continue
                if back.get(k) != fresh[k]:
                    print('VERIFY FAILED %s %s' % (image, k))
                    return 1
            if set(back) != set(fresh):
                print('VERIFY FAILED %s: key set changed' % image)
                return 1
            print('   verified: %d other entries intact' % (len(fresh) - len(recs)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
