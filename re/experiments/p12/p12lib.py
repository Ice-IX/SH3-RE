"""p12lib.py: helpers of package P12's emucheck harnesses (Multiplayer.act, docs/dll-rebuild/P12.md); modelled on
re/experiments/p2/p2lib.py.

run_set(log, func, variants, common, cases, fpcws): one cov.sh run per variant and x87 precision (53-bit 0x027f
and the game's 24-bit 0x007f), with the branch-edge log; prints the failing runs and a summary, and with
P12_RECORD=1 (or record=True) writes the emucheck evidence line of a fully passing function into
re/tools/data/func_eq/multiplayer.json (the line names the harness script).

obj(addr, fields): --mem for a hand-made object; vt(addr, pops): a hand-made vftable whose slot i is the stub
address SLOT(addr, i) with its real callee pop (generated vftables give unknown pops: P1 / P2 lesson)."""
import datetime
import json
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/')
COV = HERE + '/cov.sh'
P12_OUT = os.environ.get('P12_OUT', 'E:/SH3/build/p12/out')
DLL = P12_OUT + '/Multiplayer.act'
FUNC_EQ = 'E:/SH3/re/tools/data/func_eq/multiplayer.json'
RECORD = os.environ.get('P12_RECORD') == '1'
TOTALS = {}

d = lambda x: struct.pack('<I', x & 0xffffffff).hex()
w = lambda x: struct.pack('<H', x & 0xffff).hex()
b = lambda x: '%02x' % (x & 0xff)
f32 = lambda x: struct.pack('<f', x).hex()


def cstr(s, n=None):
    raw = s.encode('latin1') + b'\0'
    if n:
        raw = raw.ljust(n, b'\0')
    return raw.hex()


def mem(addr, hexdata):
    return ['--mem', '%08x=%s' % (addr, hexdata)]


def obj(addr, fields):
    """fields: [(offset, hex)]"""
    out = []
    for off, h in fields:
        out += mem(addr + off, h)
    return out


def SLOT(vtaddr, i):
    return 0x2f000000 + ((vtaddr >> 4) & 0xfff000) + 0x10 * i


def vt(vtaddr, pops):
    """a vftable at vtaddr: slot i -> SLOT(vtaddr, i), popping pops[i] bytes"""
    out = mem(vtaddr, ''.join(d(SLOT(vtaddr, i)) for i in range(len(pops))))
    for i, p in enumerate(pops):
        out += ['--pop', '%08x=%d' % (SLOT(vtaddr, i), p)]
    return out


def mapaddr(sym):
    """our build's address of a map symbol"""
    for line in open(DLL[:-4] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym:
            return int(p[2], 16)
    raise KeyError(sym)


# the empty string literal: the original's "" (0x1004ec9e) is a zero byte after "%s/%s" that emucheck's
# literal-by-content translation does not pair (it reports a different pointer); name it on both sides
EMPTY_STR = lambda: ['--name', 'lit_empty=1004ec9e,%08x' % mapaddr('??_C@_00CNPNBAHC@?$AA@')]


def run_set(log, func, variants, common=(), cases=8, fpcws=('0x037f', '0x027f', '0x007f'), record=False, show=True):
    runs = fails = eq = 0
    only = os.environ.get('P12_ONLYV')          # debugging: one variant (its index)
    for vi, v in enumerate(variants):
        if only is not None and str(vi) != only:
            continue
        for cw in fpcws:
            cmd = ['sh', COV, log, DLL, func, '--cases', str(cases), '--fpcw', cw] + list(common) + list(v)
            p = subprocess.run(cmd, capture_output=True, text=True)
            out = (p.stdout + p.stderr).strip().splitlines()
            runs += 1
            summ = [o for o in out if ' cases: ' in o]
            if not summ or '-> PASS' not in summ[-1]:
                fails += 1
                print('FAIL variant %d' % vi, cw, ' '.join(v)[:400])
                if show:
                    print('\n'.join(o[:700] for o in out[-25:]))
            else:
                eq += int(summ[-1].split('cases:')[1].split('equal')[0])
                if os.environ.get('P12_VERBOSE'):
                    print('  ', summ[-1].strip()[:400])
    print('%s: %d runs, %d failed, %d equal cases' % (func, runs, fails, eq))
    t = TOTALS.setdefault(func, [0, 0, 0, 0, set()])
    t[0] += runs
    t[1] += fails
    t[2] += eq
    t[3] += runs * cases
    t[4].update(fpcws)
    return fails


def finish(script):
    """after all sets of a harness: record every function whose sets all passed (P12_RECORD=1)"""
    bad = 0
    for func, (runs, fails, eq, ncases, cws) in TOTALS.items():
        print('TOTAL %s: %d runs, %d failed, %d equal of %d cases' % (func, runs, fails, eq, ncases))
        bad += fails
        if RECORD and fails == 0 and eq > 0:
            _record(func, script, runs, ncases, eq, sorted(cws))
    return 1 if bad else 0


def _record(func, script, runs, ncases, eq, cws):
    data = json.load(open(FUNC_EQ)) if os.path.exists(FUNC_EQ) else {}
    key = func.split('=')[0].lower().replace('0x', '')
    e = data.get(key)
    if e is None:
        print('no review entry for', key, '(write the review line first); not recorded')
        return
    line = ('emucheck %s (re/tools/emucheck.py as of that date: memory reads and call arguments compared; package '
            'p12 harness %s, hand-made inputs, x87 %s): %d runs, %d cases, %d equal, 0 different'
            % (datetime.date.today().isoformat(), os.path.basename(script), '/'.join(cws), runs, ncases, eq))
    e['evidence'] = [x for x in e['evidence'] if not (x.startswith('emucheck') and ('harness %s,' % os.path.basename(script)) in x)]
    e['evidence'].append(line)
    with open(FUNC_EQ, 'w', newline='\n') as fh:
        json.dump(data, fh, indent=1, sort_keys=True)
        fh.write('\n')
    print('recorded', key)
