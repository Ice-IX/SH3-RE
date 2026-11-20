"""Relink diagnostics for a plugin (CameraManager.act, EventCamera.act, ...): sections, Rich
header, import directory and IAT order per DLL, exports, and the differing bytes per .text
function (function starts from Ghidra's export plus int3-padded boundaries).

Usage: cm_diff.py <original> <rebuilt> [--funcs re/analysis/<X>/functions.jsonl]
"""
import argparse
import json
import os
import sys

import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def imports(pe):
    out = []
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        out.append((d.dll.decode(), [(i.address, i.hint, i.name.decode() if i.name else '#%d' % i.ordinal)
                                     for i in d.imports]))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('orig')
    ap.add_argument('new')
    ap.add_argument('--funcs', default=None)
    a = ap.parse_args(argv)
    po, pn = pefile.PE(a.orig), pefile.PE(a.new)
    print('size', len(po.__data__), len(pn.__data__))
    for so, sn in zip(po.sections, pn.sections):
        print('%-8s orig va %#x vs %#x raw %#x | new va %#x vs %#x raw %#x' % (
            so.Name.rstrip(b'\0').decode(), so.VirtualAddress, so.Misc_VirtualSize, so.SizeOfRawData,
            sn.VirtualAddress, sn.Misc_VirtualSize, sn.SizeOfRawData))
    io, inn = imports(po), imports(pn)
    print('dll order orig', [d for d, _ in io])
    print('dll order new ', [d for d, _ in inn])
    for (d, li), (d2, ln) in zip(io, inn):
        no = [x[2] for x in li]
        nn = [x[2] for x in ln]
        ok = no == nn and [x[0] for x in li] == [x[0] for x in ln]
        print('%-16s %s (%d/%d)' % (d, 'IAT identical' if ok else 'IAT DIFFERS', len(no), len(nn)))
        if not ok and set(no) != set(nn):
            print('   only orig:', sorted(set(no) - set(nn)))
            print('   only new :', sorted(set(nn) - set(no)))
    eo = {s.name: s.address for s in po.DIRECTORY_ENTRY_EXPORT.symbols}
    en = {s.name: s.address for s in pn.DIRECTORY_ENTRY_EXPORT.symbols}
    bad = [(k.decode(), hex(eo[k]), hex(en.get(k, 0))) for k in eo if en.get(k) != eo[k]]
    print('exports: %d/%d same address' % (len(eo) - len(bad), len(eo)), bad[:10])
    # per-function residue in .text
    base = po.OPTIONAL_HEADER.ImageBase
    text = po.sections[0]
    starts = set()
    if a.funcs and os.path.exists(a.funcs):
        for line in open(a.funcs):
            starts.add(int(json.loads(line)['entry'], 16))
    d_o, d_n = po.get_memory_mapped_image(), pn.get_memory_mapped_image()
    lo, hi = text.VirtualAddress, text.VirtualAddress + text.Misc_VirtualSize
    for rva in range(lo + 16, hi, 16):
        if d_o[rva - 1] == 0xCC:
            starts.add(base + rva)
    starts = sorted(s for s in starts if base + lo <= s < base + hi)
    per = {}
    for rva in range(lo, hi):
        if rva < len(d_n) and d_o[rva] != d_n[rva]:
            va = base + rva
            f = max([s for s in starts if s <= va] or [base + lo])
            per[f] = per.get(f, 0) + 1
    total = sum(1 for i in range(min(len(po.__data__), len(pn.__data__))) if po.__data__[i] != pn.__data__[i])
    print('differing file bytes:', total, '; .text by function:')
    for f in sorted(per):
        print('  %08x %5d' % (f, per[f]))


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
