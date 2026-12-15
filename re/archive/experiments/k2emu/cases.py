"""cases.py SET [--new OUT\\Kernel.dll]: the K2 differential-emulation case sets (docs/dll-rebuild/K2.md).

SET: light (ActivateLight 0x10006c80, 245 light/table layouts), reset (ResetLightSlots 0x10006b60),
message (sStdIDFinder::Message 0x100187b0, 80 layouts), poll (cAnswer::Poll 0x10047000, generated
cases + 32 scripted socket layouts), geometry (sGeometry::Load 0x10009d60, 34 chunks on a generated and
a zeroed object), all.  Each layout is one k2emu.py run (emucheck with fixed memory / scripted callees);
the summary line per set counts failed layouts.  Exit 1 when any layout differs.
"""
import argparse
import itertools
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import check_dll  # noqa: E402
import toolpaths  # noqa: E402

K2EMU = os.path.join(HERE, 'k2emu.py')
DEVICE = '?pD3DDevice@@3PAUIDirect3DDevice9@@A'


def dw(*v):
    return b''.join(struct.pack('<I', x & 0xffffffff) for x in v).hex()


def fl(x):
    return struct.pack('<f', x).hex()


def ret(v, pop):
    return 'B8' + dw(v) + ('C2' + struct.pack('<H', pop).hex() if pop else 'C3')


def run(label, opts, func, new, cases, extra):
    cmd = [sys.executable, K2EMU] + opts + ['--', func, '--new', new, '--cases', str(cases)] + extra
    r = subprocess.run(cmd, capture_output=True, text=True)
    out = r.stdout.strip().splitlines()
    ok = r.returncode == 0
    print(label, 'PASS' if ok else 'FAIL', out[-1].split('->')[-1].strip() if ok and out
          else '\n'.join(out[-4:]) + r.stderr[-300:])
    return ok


def set_reset(new):
    return [run('ResetLightSlots', ['--dev', DEVICE], '10006b60', new, 40, [])]


def set_light(new):
    LIGHT, LVT, TABLE = 0x830000, 0x831000, 0x840000
    vt = dw(*[0x00910000 + 16 * i for i in range(8)])
    rows = []
    for r in itertools.product((0, 1), (-1, 3, 8), (1, 0), (0, 1), (2, 8), (0xd, 0xe, 0xf, 0x10, 0x11),
                               (0, 5), (0, 1), (0, 1)):
        on, slot, owned, enabled, index, cid, order0, same_frame, dirty = r
        if not on and (cid != 0xe or order0 or same_frame or dirty):
            continue
        if on and slot == -1 and not owned:
            continue
        if on and dirty and (not owned or slot == -1):
            continue
        rows.append(r)
    offs = [r for r in rows if not r[0]]
    ons = [r for r in rows if r[0]]
    ons = ons[::3] + [r for r in ons if r[5] in (0xe, 0xf, 0x10) and r[3] == 0][::5]
    res = []
    for on, slot, owned, enabled, index, cid, order0, same_frame, dirty in offs + ons:
        i_new = 8 if cid == 0xd else order0
        mem = ['--mem', '0x%x=%s' % (LIGHT, dw(LVT)),
               '--mem', '0x%x=%s' % (LIGHT + 0xdc, dw(slot) + ('01' if dirty else '00')),
               '--mem', '0x%x=%s' % (LIGHT + 0xe4, fl(40.0) + fl(30.0)),
               '--mem', '0x%x=%s' % (LVT, vt),
               '--mem', '0x%x=%s' % (TABLE + 0x90, '%02x' % order0)]
        for s in {slot, i_new} - {-1}:
            mem += ['--mem', '0x%x=%s' % (TABLE + 16 * s, dw(index, LIGHT if (owned or s != slot) else 0x1234,
                                                                5 if same_frame else 4, 1 if enabled else 0))]
        opts = ['--dev', DEVICE, '--code', '0x910010=' + ret(cid, 0), '--reg', 'eax=%d' % (0x100 | on)] + mem
        res.append(run(('ActivateLight', on, slot, owned, enabled, index, hex(cid), order0, same_frame, dirty),
                       opts, '10006c80', new, 2, ['--ecx', 'k:0x%x' % LIGHT, '--args', 'k:0x%x,p,k:5' % TABLE]))
    return res


def set_message(new):
    vt = dw(*[0x00910000 + 16 * i for i in range(8)])
    A, B = 0x1234, 0x5678
    res = []
    for id0, id1, mode, (oid0, oid1) in itertools.product((0, A), (0, B), (0, 1, 2, 3, 0xfe),
                                                         ((A, B), (A, 7), (9, B), (9, 7))):
        opts = ['--mem', '0x810000=' + dw(0x00811000, id0, id1, mode),
                '--mem', '0x820000=' + dw(0x00821000, 0, 0, oid0, oid1), '--mem', '0x821000=' + vt]
        res.append(run(('Message', id0, id1, mode, oid0, oid1), opts, '100187b0', new, 3,
                       ['--ecx', 'k:0x810000', '--args', 'x,k:0x820000,x', '--pop', '910000=4',
                        '--pop', '910010=0', '--pop', '910020=4', '--pop', '910040=8']))
    return res


def timeout_static(new):
    """Our address of cServer's unnamed `static timeval timeout` (select's 5th argument in Poll)."""
    import capstone
    pe = check_dll.PE(new)
    va = next(v for v, n in check_dll.read_map(os.path.splitext(new)[0] + '.map') if n == '?Poll@cAnswer@@QAE_NXZ')
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for ins in md.disasm(pe.read(va, 0x100), va):
        if ins.mnemonic == 'push' and ins.op_str.startswith('0x') and int(ins.op_str, 16) > pe.base:
            return int(ins.op_str, 16)
    raise SystemExit('cases.py: the timeval static of Poll not found')


def set_poll(new):
    THIS, VT = 0x850000, 0x851000
    name = ['--name', 'k2:timeout=1006ba38,%08x' % timeout_static(new)]
    res = [run('Poll generated', name, '10047000', new, 100, [])]
    vt = dw(*[0x00920000 + 16 * i for i in range(8)])
    rows = [(sock, sret, bret, 1, 0, 0, 0x20, 0, 0, 0x10, 1)
            for sock, sret, bret in itertools.product((-1,), (-1, 7), (0, -1))]
    for sel, flag, acc, rv, ln, buf, ans, sendok in itertools.product(
            (1, 0), (0, 1), (0, 1), (4, 0x20), (0, 0x30), (0, 0x860000), (0x10, 0, 0x3000), (1, 0)):
        if sel == 0 and (flag or acc or rv != 4 or ln or buf or ans != 0x10 or not sendok):
            continue
        if flag == 0 and (rv != 4 or ln or buf or ans != 0x10 or not sendok):
            continue
        if flag == 1 and acc:
            continue
        if rv == 4 and (ln or buf or ans != 0x10 or not sendok):
            continue
        rows.append((5, 0, 0, sel, flag, acc, rv, ln, buf, ans, sendok))
    for row in rows:
        sock, sret, bret, sel, flag, acc, rv, ln, buf, ans, sendok = row
        opts = name + [
            '--mem', '0x%x=%s' % (THIS, dw(VT, sock, 0x1234, 0xaaaa, 0xbbbb, ln)),
            '--mem', '0x%x=%s' % (THIS + 0x2010, dw(buf, 0) + '%02x' % flag), '--mem', '0x%x=%s' % (VT, vt),
            '--code', 'imp:wsock32.dll!socket=' + ret(sret, 12),
            '--code', 'imp:wsock32.dll!htons=0FB7442404C20400',
            '--code', 'imp:wsock32.dll!bind=' + ret(bret, 12),
            '--code', 'imp:wsock32.dll!listen=' + ret(0, 8),
            '--code', 'imp:wsock32.dll!select=' + ret(sel, 20),
            '--code', 'imp:wsock32.dll!accept=' + ret(9, 12),
            '--code', 'imp:wsock32.dll!closesocket=' + ret(0, 4),
            '--code', 'imp:wsock32.dll!recv=' + ret(rv, 16),
            '--code', 'imp:wsock32.dll!send=' + ('8B44240CC21000' if sendok else ret(-1, 16)),
            '--code', '0x920030=' + ret(acc, 0), '--code', '0x920010=' + ret(ans, 12)]
        res.append(run(('Poll',) + row, opts, '10047000', new, 2, ['--ecx', 'k:0x%x' % THIS]))
    return res


def geo_chunk(nv, faces, tex, extra, flags):
    b = struct.pack('<II', 0x11112222, 0x33334444) + bytes([flags]) + struct.pack('<i', nv)
    b += b''.join(struct.pack('<fff', i + 0.5, -i, 2.0 * i) for i in range(nv))
    b += struct.pack('<i', len(faces))
    for a, c, d, m in faces:
        b += struct.pack('<HHHHHH', a, c, d, d, c, a) + bytes([m])
    b += struct.pack('<i', tex)
    b += b''.join(struct.pack('<ff', 0.25 * i, 1 - 0.25 * i) for i in range(tex))
    for e in extra:
        if e == 'NORM':
            b += b'NORM' + b''.join(struct.pack('<fff', 0, 1, i) for i in range(nv))
        elif e.startswith('TMAP'):
            ks = [int(x) for x in e[4:].split('/')]
            b += b'TMAP' + bytes([len(ks)])
            for k in ks:
                b += bytes([k]) + b''.join(struct.pack('<HHH', i, i + 1, i + 2) for i in range(len(faces)))
        elif e == 'JUNK':
            b += b'JUNKJUNK'
    return b


def set_geometry(new):
    DATA = 0x870000
    faces = [(0, 1, 2, 2), (2, 1, 0, 0), (1, 2, 0, 2), (0, 2, 1, 1)]
    cases = [(tex, extra, fl_, faces) for tex in (0, 3)
             for extra in ([], ['NORM'], ['TMAP1/5'], ['TMAP2'], ['NORM', 'TMAP1/3/9'], ['TMAP4', 'NORM'],
                           ['JUNK'], ['NORM', 'JUNK'])
             for fl_ in (0x5, 0x0)]
    cases += [(0, [], 0x3, [(0, 1, 2, 0)]), (2, ['TMAP1'], 0x3, [(0, 1, 2, 7), (0, 1, 2, 7)])]
    # set numbers 0 and >= 0x80 (signed char): k = -1 / negative passes `k < 4` (original bug, kept)
    cases += [(0, ['TMAP0'], 0x5, faces), (3, ['TMAP200/2'], 0x5, faces)]
    res = []
    for zero in (False, True):
        for tex, extra, fl_, fc in cases:
            b = geo_chunk(3, fc, tex, extra, fl_)
            size = len(b) - (8 if 'JUNK' in extra else 0)
            opts = ['--mem', '0x%x=%s' % (DATA, b.hex())] + (['--mem', '0x890000=' + '00' * 0xc0] if zero else [])
            res.append(run(('sGeometry::Load', tex, extra, hex(fl_), len(fc), 'zeroed' if zero else 'generated'),
                           opts, '10009d60', new, 3,
                           ['--args', 'k:0x%x,k:%d' % (DATA, size)] + (['--ecx', 'k:0x890000'] if zero else [])))
    return res


SETS = {'reset': set_reset, 'light': set_light, 'message': set_message, 'poll': set_poll,
        'geometry': set_geometry}


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('set', choices=sorted(SETS) + ['all'])
    ap.add_argument('--new', default=os.path.join(toolpaths.BUILD, 'kernel', 'Kernel.dll'))
    a = ap.parse_args(argv)
    bad = 0
    for name in (sorted(SETS) if a.set == 'all' else [a.set]):
        res = SETS[name](a.new)
        print('set %s: %d layouts, %d failed' % (name, len(res), res.count(False)))
        bad += res.count(False)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
