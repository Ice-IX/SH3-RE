"""vtcmp.py NEW [--objs A,B,...]: every vftable of our map defined in the given objects (default: the P10 TUs)
compared slot by slot with the original's (ec.vt_orig: the original's own name, else the table whose slots carry
our slots' names).  A slot is equal when the targets share a name, or are import thunks of the same import, or
are the same code (check_dll.same_code: equal instructions, relocated operands by name).  Prints the slots that
differ - an override missing on one side shows here (P10: cmdr_AIAirplane / cmdr_AIHumanSub slot 32,
amun_AcousticTorpedo slot 29)."""
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
sys.path.insert(0, os.path.join(HERE, '..', 'p10sim'))     # (p9b copy: p10's ec / p10env are used as they are)
import p10env  # noqa: E402,F401
import emucheck as E  # noqa: E402
import check_dll  # noqa: E402
import dll_recipes  # noqa: E402
import ec  # noqa: E402

TUS = ('BoldsLauncher Cannon DCRack Hedgehog KGun Searchlight SubTorpedoSys Turret Bold Bomb DepthCharge Shell '
       'Torpedo LuTorpedo FaTorpedo AcousticTorpedo').split()     # (p9b: the P9 TUs)


def thunk_import(side, t):
    b = side.pe.read(t, 6) or b''
    if len(b) == 6 and b[:2] == b'\xff\x25':
        return side.pe.iat.get(struct.unpack('<I', b[2:])[0])
    return None


def main(argv):
    new_path = argv[0]
    objs = set(argv[argv.index('--objs') + 1].split(',')) if '--objs' in argv else set(TUS)
    src = dll_recipes.RECIPES['sh3sim']['original']
    tmp = tempfile.mkdtemp(prefix='p10vt_')
    try:
        copy = os.path.join(tmp, os.path.basename(src))
        shutil.copyfile(src, copy)
        orig = E.Side('original', copy, image='sh3sim')
        new = E.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        tables = []
        for line in open(os.path.splitext(new_path)[0] + '.map', encoding='latin1'):
            p = line.split()
            if len(p) >= 4 and p[1].startswith('??_7') and p[-1].endswith('.obj') and p[-1][:-4] in objs:
                tables.append(p[1])
        bad = 0
        for sym in sorted(set(tables)):
            try:
                oa = ec.vt_orig(orig, sym, new_path)
            except SystemExit as e:
                print('%s: %s' % (sym, e))
                continue
            na = new.by_name[sym]
            for i in range(60):
                if i and any(n.startswith('??_7') for n in new.pe.names.get(na + 4 * i, ())):
                    break
                tn, to = new.pe.u32(na + 4 * i), orig.pe.u32(oa + 4 * i)
                if not new.pe.is_code(tn):
                    break
                nn, on = set(new.pe.names.get(tn, ())), set(orig.pe.names.get(to, ()))
                if nn & on:
                    continue
                ni, oi = thunk_import(new.pe and new, tn), thunk_import(orig, to)
                if ni and oi and ni == oi:
                    continue
                if orig.pe.is_code(to) and check_dll.same_code(orig.pe, to, new.pe, tn):
                    continue
                bad += 1
                print('%s slot %d: original %08x %s | ours %08x %s' % (
                    sym, i, to, sorted(on)[:1] or (oi and [oi]) or [], tn, sorted(nn)[:1] or (ni and [ni]) or []))
        print('%d differing slot(s)' % bad)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
