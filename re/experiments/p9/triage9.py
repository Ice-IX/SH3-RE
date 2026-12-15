r"""triage9.py [ADDR ...] [--cases N] [--log FILE]: first triage of P9's DIFF functions with generic inputs
(no hand-made objects) at 53- and 24-bit precision.  Prints one line per function and precision."""
import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import h9  # noqa: E402

TUS = ('BoldsLauncher Cannon DCRack Hedgehog KGun Searchlight SubTorpedoSys Turret Bold Bomb DepthCharge Shell '
       'Torpedo LuTorpedo FaTorpedo AcousticTorpedo').split()


def diff_functions():
    import check_dll
    out = []
    for p, rep in check_dll.select_reports('sh3sim'):
        tu = os.path.basename(p).split('.')[0]
        if tu not in TUS:
            continue
        for f in rep['functions']:
            if f.get('status') != 'MATCH':
                out.append((tu, f['address'], f['symbol']))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('addrs', nargs='*')
    ap.add_argument('--cases', type=int, default=10)
    ap.add_argument('--max-insns', type=int, default=30000)
    ap.add_argument('--fpcw', default='both')
    ap.add_argument('--log')
    a = ap.parse_args()
    fs = diff_functions()
    if a.addrs:
        fs = [f for f in fs if f[1] in a.addrs or f[2] in a.addrs]
    log = open(a.log, 'a') if a.log else None
    for tu, addr, sym in fs:
        for fpcw in ((0x037f, 0x027f, 0x007f) if a.fpcw == 'both' else (int(a.fpcw, 0),)):
            t0 = time.time()
            try:
                names = h9.vtable_names() + h9.vtables_in(addr) + h9.pair_all(addr, 'op%s' % addr)
                r = h9.run(addr, cases=a.cases, fpcw=fpcw, quiet=True, names=names, max_insns=a.max_insns)
                line = '%s %s %s fpcw %04x: eq %d close %d to %d fault %d DIFF %d w %d calls %d (%.0fs)' % (
                    tu, addr, sym, fpcw, r['equal'], r['close'], r['timeout'], r['fault'], r['different'],
                    r.get('bytes_written', 0), r.get('calls_seen', 0), time.time() - t0)
                if r['examples']:
                    line += '\n    ' + ' | '.join(r['examples'][0]['diffs'])[:600]
            except BaseException as e:   # noqa: BLE001
                line = '%s %s %s fpcw %04x: ERROR %r' % (tu, addr, sym, fpcw, e)
            print(line, flush=True)
            if log:
                log.write(line + '\n')
                log.flush()


if __name__ == '__main__':
    main()
