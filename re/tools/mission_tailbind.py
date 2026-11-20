"""(MisNet fork) Regenerate the annotation table for template/compiler-generated functions
of MisNet.cpp in the object's function order (sh3match binds tied candidates in that order).

Usage: mission_tailbind.py      (run sh3match once before, so MisNet.obj is current)
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from coff import CoffObject, SYM_CLASS_STATIC  # noqa: E402

CPP = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Mission\MisNet.cpp'
OBJ = r'E:\SH3\re\progress\sh3exe\silenthunter3\src\Mission\MisNet.obj'

ADJ_A = [0x55d0, 0x55c0, 0x55f0, 0x5680, 0x5660, 0x5650, 0x5630, 0x55b0, 0x5610, 0x5640, 0x5670,
         0x5600, 0x55e0, 0x5620]
B_DTOR = [0x5d20, 0x5da0, 0x5e20, 0x5eb0, 0x5f30, 0x5fb0, 0x6030, 0x60b0, 0x6130, 0x6200, 0x62d0,
          0x6350, 0x63d0, 0x6450]
B_ADJ = [0x5d10, 0x5d90, 0x5e10, 0x5ea0, 0x5f20, 0x5fa0, 0x6020, 0x60a0, 0x6120, 0x61f0, 0x62c0,
         0x6340, 0x63c0, 0x6440]
C_DT = {0x6f: (-0x5800 + 0x4ba800 - 0x4c0000 + 0x5800, -0x5800 + 0x4ba7f0 - 0x4c0000 + 0x5800), 0x70: (0x6730, 0x6720), 0x71: (0x67e0, 0x67d0), 0x72: (0x69c0, 0x69b0), 0x73: (0x6a50, 0x6a40),
        0x74: (0x6ae0, 0x6ad0), 0x75: (0x6c00, 0x6bf0), 0x76: (0x6b70, 0x6b60), 0x77: (0x6ca0, 0x6c90),
        0x78: (0x6da0, 0x6d90), 0x79: (0x6e80, 0x6e70), 0x7a: (0x7060, 0x7050), 0x7b: (0x7300, 0x72f0),
        0x7c: (0x73e0, 0x73d0), 0x7d: (0x74b0, 0x74a0)}
TYPE_ID = {0x6f: 0x4d60, 0x70: 0x4d70, 0x71: 0x4c40, 0x72: 0x4c50, 0x73: 0x4c60, 0x74: 0x4c70,
           0x75: 0x4c80, 0x76: 0x4ce0, 0x77: 0x4cf0, 0x78: 0x4d00, 0x79: 0x4d10, 0x7a: 0x4d20,
           0x7b: 0x4d30, 0x7c: 0x4d40, 0x7d: 0x4d50}
CLASSES = {}   # class name -> id, filled from creators


def tid(enc):
    """Decode a template value argument of a decorated name ('A'..'P' hex digits)."""
    v = 0
    for ch in enc:
        v = v * 16 + ord(ch) - ord('A')
    return v


def address(name):
    """(original address, kind) of a generated MisNet function by its decorated name, from the
    fixed address strides of the creator/message templates and $E initializers; None if unknown."""
    m = re.search(r'TObjectCreator@V(\w+)@@\$0(\w+)@', name)
    if m:
        i = tid(m.group(2))
        CLASSES[m.group(1)] = i
        n = i - 0x6f
        if name.startswith('??_G'):
            return 0x4c51f0 + 0x40 * n, 'creator dtor'
        if name.startswith('?Create@') or name.startswith('?CreateObject@'):
            return 0x4c7ef0 + 0x30 * n, 'creator Create'
        if name.startswith('?GetCreator@'):
            return 0x4c48d0 + 0x20 * n, 'creator GetCreator'
        if name.startswith('?GetName@'):
            return 0x4c48e0 + 0x20 * n, 'creator GetName'
        return None
    m = re.match(r'_\$E(\d+)$', name)
    if m:
        e = int(m.group(1)) - 1
        if e // 3 < 15 and e % 3 in (0, 1):
            return (0x51b410 if e % 3 == 0 else 0x51ca70) + 0x20 * (e // 3), 'dynamic initializer' if e % 3 == 0 else 'atexit destructor'
        return None
    m = re.search(r'TMisNetMsg@\$0(\w+)@', name)
    if m:
        i = tid(m.group(1))
        k = i - 0x70
        if k < 0:   # CUpdateLogicMsg: instantiated first by MisUnitsConfig.cpp (0x4b9e40-0x4ba830)
            for pre, a, what in (('??_G?$TMisNetMsg', 0x4b9e40, 'TMisNetMsg<0x6f> deleting dtor'),
                                 ('??_E?$TMisNetMsg', 0x4b9f50, 'TMisNetMsg<0x6f> adjustor'),
                                 ('??1?$TNetMessage', 0x4ba720, 'TNetMessage<0x6f> dtor'),
                                 ('??_G?$TNetMessage', 0x4ba7d0, 'TNetMessage<0x6f> deleting dtor'),
                                 ('??_E?$TNetMessage', 0x4ba7c0, 'TNetMessage<0x6f> adjustor'),
                                 ('?GetInterface@?$TNetMessage', 0x4ba790, 'TNetMessage::GetInterface (folded)')):
                if name.startswith(pre):
                    return a, what
            if name.startswith('?GetObjectType@') and 'TNetMessage' not in name:
                return 0x4c0000 + TYPE_ID[i], 'TMisNetMsg::GetObjectType (folded with creator)'
            return None
        if 'TNetMessage' in name:
            if name.startswith('??1'):
                return 0x4c0000 + B_DTOR[k], 'TNetMessage dtor'
            if name.startswith('??_G'):
                return 0x4c64c0 + 0x20 * k, 'TNetMessage deleting dtor'
            if name.startswith('??_E'):
                return 0x4c0000 + B_ADJ[k], 'TNetMessage adjustor'
            if name.startswith('?GetRole@') and k == 0:
                return 0x4c5e90, 'TNetMessage::GetRole (folded)'
            if name.startswith('?GetPhysicalDest@') and k == 0:
                return 0x4c5d00, 'TNetMessage::GetPhysicalDest<7> (folded)'
            return None
        if name.startswith('?GetObjectType@'):
            return 0x4c0000 + TYPE_ID[i], 'TMisNetMsg::GetObjectType (folded with creator)'
        if k < 0:
            return None
        if name.startswith('??_G'):
            return 0x4c4d90 + 0x50 * k, 'TMisNetMsg deleting dtor'
        if name.startswith('??_E'):
            return 0x4c0000 + ADJ_A[k], 'TMisNetMsg adjustor'
        return None
    m = re.match(r'\?\?_([GE])(\w+)@@', name)
    if m and m.group(2) in CLASSES and CLASSES[m.group(2)] in C_DT:
        d, a = C_DT[CLASSES[m.group(2)]]
        return 0x4c0000 + (d if m.group(1) == 'G' else a), m.group(2) + (' deleting dtor' if m.group(1) == 'G' else ' adjustor')
    if name == '??1CCreateAirStrikeMsg@@UAE@XZ':
        return 0x4c6ea0, 'CCreateAirStrikeMsg dtor'
    if name.startswith('?WriteDouble@CNetArchive'):
        return 0x4c61a0, 'CNetArchive::WriteDouble (MessageNet header inline)'
    if name.startswith('?ReadDouble@CNetArchive'):
        return 0x4c6270, 'CNetArchive::ReadDouble (MessageNet header inline)'
    return None


def main():
    obj = CoffObject.load(OBJ)
    names = []
    for sec in obj.sections:
        if not sec.chars & 0x20 or not sec.data:
            continue
        for s in obj.symbols:
            if s.secnum == sec.index and s.value == 0 and s.is_function and not (
                    s.sclass == SYM_CLASS_STATIC and s.name == sec.name):
                names.append(s.name)
                break
    # creators first so class ids are known
    for n in names:
        if 'TObjectCreator' in n:
            address(n)
    src = open(CPP, encoding='latin1').read()
    head, rest = src.split('// BEGIN GENERATED ANNOTATIONS\n')
    _, tail = rest.split('// END GENERATED ANNOTATIONS')
    explicit = {int(a, 16) for a in re.findall(r'//\s*(?:FUNCTION|STUB):\s*SH3\s+0x([0-9a-fA-F]+)', head)}
    lines, seen = [], set()
    for n in names:
        r = address(n)
        if not r or r[0] in explicit or r[0] in seen:
            continue
        seen.add(r[0])
        lines.append('// FUNCTION: SH3 0x%08x  %s' % r)
    open(CPP, 'w', encoding='latin1').write(head + '// BEGIN GENERATED ANNOTATIONS\n' + '\n'.join(lines) +
                                            '\n// END GENERATED ANNOTATIONS' + tail)
    print('%d generated annotations' % len(lines))


if __name__ == '__main__':
    main()
