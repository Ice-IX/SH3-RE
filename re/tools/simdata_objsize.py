"""SimData.dll: per-object .text extent, original (TU_MAP ranges) vs relinked (link map).

  simdata_objsize.py        start/size of every object's code in both images and the drift;
                            when the sizes agree, the next object starts at its original
                            address and only in-object order differences remain

SIMDATA_MAP selects another link map (as simdata_relink.py).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import simdata_relink as R  # noqa: E402

# original object code ranges (TU_MAP.md)
ORIG = [
    ('MissionObjects', 0x10001000, 0x10004c30), ('Sides', 0x10004c30, 0x100054b0),
    ('Equipment', 0x100054b0, 0x100062c0), ('Mission', 0x100062c0, 0x1000b8c0),
    # UnitNames.obj starts with logic_error::what (0x1000b8c0, <map> outside the PCH; simdata.md)
    ('UnitNames', 0x1000b8c0, 0x1000ce70), ('OrdnanceUnit', 0x1000ce70, 0x1000d5a0),
    ('Platforms', 0x1000d5a0, 0x1000fd50), ('RandomUnits', 0x1000fd50, 0x10011690),
    ('UnitsRoster', 0x10011690, 0x10013840), ('SimData', 0x10013840, 0x10014660),
    ('StdAfx', 0x10014660, 0x10017670), ('Units', 0x10017670, 0x100194b0),
]


def main():
    pat = re.compile(r'^\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')
    syms = []
    for line in open(R.MAP, encoding='latin1'):
        if 'Static symbols' in line:      # publics only: statics (e.g. Ini()) blur the extents
            break
        m = pat.match(line)
        if m:
            syms.append((int(m.group(3), 16), m.group(4)))
    syms.sort()
    # an ICF-folded address carries names from several objects: only addresses whose names all
    # come from one object count
    owners = {}
    for va, obj in syms:
        owners.setdefault(va, set()).add(obj)
    lo = {}
    for va, obj in syms:
        if len(owners[va]) == 1:
            lo.setdefault(obj, va)
    starts = sorted(set(lo.values()) | {va for va, o in syms if o.startswith('msvcrt')})
    nxt = {o: min([x for x in starts if x > v] or [v]) for o, v in lo.items()}
    for name, a, b in ORIG:
        obj = name + '.obj'
        s = lo.get(obj)
        size = nxt[obj] - s if s else 0
        print('%-15s orig %08x size %5x   new %08x size %5x   start %+6d size %+6d'
              % (name, a, b - a, s or 0, size, (s or 0) - a, size - (b - a)))


if __name__ == '__main__':
    main()
