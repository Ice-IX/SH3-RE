"""Helpers for package p2's evidence scripts: run cov.sh (p2emu.py + branch recorder) over input variants at
both x87 precisions and summarise."""
import struct, subprocess, sys

import os as _os
HERE = _os.path.dirname(_os.path.abspath(__file__)).replace('\\', '/')
COV = HERE + '/cov.sh'
# our builds: $P2_OUT/all/<image>/<dll> (build_all_dlls.py OUT --only cameramanager,camerabehavior,statemachinectl,sh3sound)
# package p11 (copy of p2's helpers): our Sound.act from build_dll.py sound $P11_OUT (deps in $P11_OUT/deps)
P2_OUT = _os.environ.get('P11_OUT', 'E:/SH3/build/p11/out')
DLLS = {'sound': _os.environ.get('P11_DLL', P2_OUT + '/Sound.act')}


def names():
    """--name pairs for the mpglib statics of DLLS['sound'] (pairs.py)."""
    import pairs
    return pairs.name_args(DLLS['sound'])


# A hand-made engine vftable (sVirtual .. sController slots, then SoundSource's [14..26]) whose slots point at
# distinct generated addresses (calls stubbed) with the callee pops of the real methods: generated vftables give
# unknown pop counts (P1's harness lesson), and the two builds address their frames differently after a call
# whose arguments stay on the stack.
VT = 0x21000000
SLOT_POPS = [4, 0, 4, 12, 8, 0, 0, 8, 8, 4, 0, 0, 0, 12, 12, 8, 4, 4, 4, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]


def slot_target(i):
    return 0x22000000 + 0x10 * i


def vt_args():
    """--mem for the vftable at VT and --pop for its slot targets."""
    tab = b''.join(struct.pack('<I', slot_target(i)) for i in range(len(SLOT_POPS)))
    out = ['--mem', '%08x=%s' % (VT, tab.hex())]
    for i, p in enumerate(SLOT_POPS):
        out += ['--pop', '%08x=%d' % (slot_target(i), p)]
    return out


def obj_mem(addr, size=4, fields=()):
    """--mem for an object at addr with the hand-made vftable and extra (offset, hex) fields."""
    out = ['--mem', '%08x=%s' % (addr, struct.pack('<I', VT).hex())]
    for off, h in fields:
        out += ['--mem', '%08x=%s' % (addr + off, h)]
    return out


def f32(v):
    return struct.pack('<f', v).hex()


def u32(v):
    return struct.pack('<I', v & 0xffffffff).hex()


def run_set(image, log, func, variants, common=(), cases=10, fpcws=('0x037f', '0x027f', '0x007f'), dll=None, record=False):
    dll = dll or DLLS[image]
    runs = fails = 0
    eq = 0
    for v in variants:
        for cw in fpcws:
            cmd = ['sh', COV, log, image, dll, func, '--cases', str(cases), '--fpcw', cw]
            cmd += list(common) + list(v) + list(sys.argv[2:])
            out = subprocess.run(cmd, capture_output=True, text=True).stdout.strip().splitlines()
            runs += 1
            summ = [o for o in out if ' cases: ' in o]
            if not summ or 'PASS' not in summ[-1]:
                fails += 1
                print('FAIL', cw, ' '.join(v)[:300])
                try:            # the full command of every failing run: P2_OUT/log/fails.txt (re-run it by hand)
                    with open(P2_OUT + '/log/fails.txt', 'a') as ff:
                        ff.write(' '.join("'%s'" % c for c in cmd) + '\n')
                except OSError:
                    pass
                print('\n'.join(o[:600] for o in out if 'DIFFERENT' in o or 'fault' in o or ' cases: ' in o))
            else:
                eq += int(summ[-1].split('cases:')[1].split('equal')[0])
    print('%s: %d runs, %d failed, %d equal cases' % (func, runs, fails, eq))
    tot = TOTALS.setdefault(func, [0, 0, 0, 0])        # several sets of one function in a harness: cumulative
    tot[0] += runs; tot[1] += fails; tot[2] += eq; tot[3] += runs * cases
    runs, fails, eq, ncases = tot
    cases = ncases // max(runs, 1)
    if (record or RECORD) and fails:
        # a later set of the same function failed: withdraw the evidence line an earlier set of this run wrote
        path = 'E:/SH3/re/tools/data/func_eq/%s.json' % image
        if func in RECORDED and _os.path.exists(path):
            import json
            data = json.load(open(path))
            e = data.get(func.split('=')[0].lower())
            if e:
                e['evidence'] = [x for x in e['evidence'] if not x.startswith('emucheck')]
                with open(path, 'w', newline='\n') as f:
                    json.dump(data, f, indent=1, sort_keys=True)
                    f.write('\n')
                print('withdrawn', func)
    if (record or RECORD) and fails == 0 and eq > 0:
        RECORDED.add(func)
        path ='E:/SH3/re/tools/data/func_eq/%s.json' % image
        import time as _time
        lock = path + '.p2lock'             # parallel runlist.sh shells: one writer at a time
        while True:
            try:
                fd = _os.open(lock, _os.O_CREAT | _os.O_EXCL | _os.O_WRONLY)
                break
            except FileExistsError:
                _time.sleep(0.2)
        try:
            _record(path, func, image, runs, ncases, eq, fpcws)
        finally:
            _os.close(fd)
            _os.remove(lock)
        print('recorded', func)
    return fails


TOTALS = {}
RECORDED = set()


def _record(path, func, image, runs, ncases, eq, fpcws):
    import datetime, json
    if True:
        script = _os.path.basename(sys.argv[0])
        data = json.load(open(path)) if _os.path.exists(path) else {}
        key = func.split('=')[0].lower()
        if key not in data:         # no review line yet: the symbol from the image's reports
            import glob as _glob
            sym = None
            for p in _glob.glob('E:/SH3/re/progress/%s/**/*.json' % image, recursive=True):
                for f_ in json.load(open(p))['functions']:
                    if f_['address'] == key:
                        sym = f_.get('symbol')
            data[key] = {'symbol': sym, 'evidence': []}
        e = data[key]
        # replace this harness's earlier line (and any line not written by a p2 harness); other p2 harnesses'
        # lines of the same function stay (e.g. snd_sub.py and snd_sub_creak.py)
        e['evidence'] = [x for x in e['evidence'] if not x.startswith('emucheck') or
                         ('package p11 harness' in x and ('harness %s,' % script) not in x)]
        e['evidence'].append('emucheck %s (re/tools/emucheck.py as of that date: memory reads and call arguments '
                             'compared; package p11 harness %s, hand-made inputs, x87 %s): %d runs, %d cases, %d equal, '
                             '0 different' % (datetime.date.today().isoformat(), script, '/'.join(fpcws), runs,
                                              ncases, eq))
        with open(path, 'w', newline='\n') as f:
            json.dump(data, f, indent=1, sort_keys=True)
            f.write('\n')


import os as _os
RECORD = _os.environ.get('P11_RECORD') == '1'      # P11_RECORD=1: write the evidence line after a passing set
