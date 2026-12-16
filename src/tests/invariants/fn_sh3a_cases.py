r"""fn_sh3a_cases.py: the cases of run_fn_sh3a.py (one per function of the slice; see its docstring).

A case: {'id': functions-list id, 'sym': our decorated name, optional: 'ova' (the original's address when neither
the reports nor the source annotation give it), 'run' (our symbol of the 1.4b function actually run, for a helper
of ours checked through its caller), 'follow' ([(original address or None, our symbol)] executed for real),
'args' / 'ecx' (emucheck value classes), 'n' (inputs, default 12), 'gen' (a function of this module making the
inputs: [(regs, args, overlays[, stub returns[, image data]])]), 'ret' (emucheck return kind), 'min_equal',
'max_insns', 'pops', 'own_reads'}.
"""
import glob
import json
import os
import re
import struct

import t7emu
import check_dll

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
SRC3 = os.path.join(REPO, 'src', 'silenthunter_root', 'silenthunter3', 'src')
SEED = 3

obj, P, fbytes, ibytes = t7emu.obj, None, t7emu.fbytes, t7emu.ibytes


def P(v):
    return struct.pack('<I', v & 0xffffffff)


_REPORT = None
_ANNOT = None


def _reports():
    global _REPORT
    if _REPORT is None:
        _REPORT = {}
        for path, rep in check_dll.select_reports('sh3exe'):
            for f in rep['functions']:
                try:
                    va = int(f.get('address') or '', 16)
                except ValueError:
                    continue
                for n in [f.get('symbol')] + list(f.get('aliases') or []):
                    if n:
                        _REPORT.setdefault(n, va)
    return _REPORT


_DATA = None


def data_comments():
    """{bare name: {original address}} of our file-scope global definitions that carry their 1.4b address as a
    trailing comment (`SEquipItem g_equipment[20] = {0};   // 0x5f6058'), or an extern declaration's."""
    global _DATA
    if _DATA is None:
        _DATA = {}
        rx = re.compile(r'^(?:extern\s+|static\s+|const\s+|unsigned\s+|signed\s+)*[A-Za-z_][\w:<>]*[\s\*&]+(?:const\s+)?\**'
                        r'([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=[^;]*)?;\s*//\s*(0x[0-9a-fA-F]{6})\b')
        for p in glob.glob(os.path.join(SRC3, '**', '*.cpp'), recursive=True):
            for l in open(p, encoding='latin-1'):
                m = rx.match(l)
                if m:
                    _DATA.setdefault(m.group(1), set()).add(int(m.group(2), 16))
    return _DATA


def _annotations():
    """{qualified name: [original address]} of the `// FUNCTION: SH3 0x...` annotations of our source."""
    global _ANNOT
    if _ANNOT is None:
        _ANNOT = {}
        ann = re.compile(r'^\s*// FUNCTION: SH3 0x([0-9a-fA-F]+)')
        defn = re.compile(r'([A-Za-z_~][\w:~]*)\s*\(')
        for p in glob.glob(os.path.join(SRC3, '**', '*.cpp'), recursive=True):
            lines = open(p, encoding='latin-1').read().splitlines()
            for i, l in enumerate(lines):
                m = ann.match(l)
                if not m:
                    continue
                for j in range(i + 1, min(i + 8, len(lines))):
                    t = lines[j].strip()
                    eq = re.match(r'//\s+=\s+([A-Za-z_~][\w:~]*)', t)
                    if eq:                      # `//   = Class::Name (header)`: a function defined elsewhere
                        _ANNOT.setdefault(eq.group(1), []).append(int(m.group(1), 16))
                        break
                    if ann.match(lines[j]):
                        break
                    if not t or t.startswith('//') or t.startswith('#') or t.startswith('STAB_'):
                        continue
                    d = defn.search(t)
                    if d:
                        _ANNOT.setdefault(d.group(1), []).append(int(m.group(1), 16))
                    break
    return _ANNOT


def original_address(c):
    if c.get('ova') is not None:
        return c['ova']
    sym = c.get('run') or c['sym']
    va = _reports().get(sym)
    if va is not None:
        return va
    m = re.match(r'\?([^@?]+(?:@[^@?]+)*?)@@', sym)
    qual = '::'.join(reversed(m.group(1).split('@'))) if m else c['id'].split('!', 1)[1]
    vas = _annotations().get(qual, [])
    return vas[0] if len(vas) == 1 else None


def inputs(pair, c):
    if c.get('gen'):
        return globals()[c['gen']](pair, c)
    return t7emu.random_cases(c.get('n', 8), seed=SEED, args_spec=c.get('args', ''), ecx_spec=c.get('ecx', ''))


def gen_deckaim(pair, c):
    """CGunCrewTask::ComputeDeckGunAim(range) with an owner (this+8), a gun (m_target2) and the deck gun's target
    kind (this+0x18) c['target']: 3 = an aircraft (AimDeckGunAtTarget), 1 = a ship (AimDeckGunAtTarget1);
    everything else generated."""
    out = []
    for regs, args, ov in t7emu.random_cases(c.get('n', 8), seed=SEED):
        ov = dict(ov)
        ov[obj(0) + 0x18] = P(c['target'])
        ov[obj(0) + 0x8] = P(1)                 # an owner (the early return when none)
        ov[obj(0) + 0xa4] = P(obj(1))           # m_target2 (sAutoPointer: its +0x28 slot) -> the gun
        ov[obj(1)] = P(obj(2))
        # the virtual calls, whose argument counts the emulator cannot see: m_nRangefinder (+0xac, an
        # IZonesSweep: slot 1 Sweep(list, callback, task), 12 bytes) and m_pTargetObj (+0xa8) ->m_pZone (+0x10,
        # a CZone: slot 7 GetCenter(), slot 8 GetHalfSize(axis), 4 bytes); their code addresses: CODE_POPS
        ov[obj(0) + 0xac] = P(obj(3))
        ov[obj(3)] = P(obj(3) + 0x400)
        ov[obj(3) + 0x400] = b''.join(P(obj(3) + 0x800 + 16 * i) for i in range(16))
        ov[obj(0) + 0xa8] = P(obj(4))
        ov[obj(4) + 0x10] = P(obj(5))
        ov[obj(5)] = P(obj(5) + 0x400)
        ov[obj(5) + 0x400] = b''.join(P(obj(5) + 0x800 + 16 * i) for i in range(16))
        regs['ecx'] = obj(0)
        out.append((regs, args, ov))
    return out


DECKAIM_POPS = {obj(3) + 0x800 + 16 * 1: 12, obj(5) + 0x800 + 16 * 7: 0, obj(5) + 0x800 + 16 * 8: 4}


def make_args(spec, k):
    """The 12 stack argument dwords of input k from a comma list of classes: i:LO:HI (int), f:LO:HI (float),
    d:LO:HI (double: two dwords), k:VALUE, p (emucheck's pointer-float)."""
    import random
    rng = random.Random(SEED * 1009 + k)
    out = []
    for sp in spec.split(','):
        sp = sp.strip()
        kind, _, rest = sp.partition(':')
        lo, _, hi = rest.partition(':')
        if kind == 'i':
            out.append(rng.randint(int(lo, 0), int(hi, 0)) & 0xffffffff)
        elif kind == 'f':
            out.append(struct.unpack('<I', struct.pack('<f', rng.uniform(float(lo), float(hi))))[0])
        elif kind == 'd':
            out += list(struct.unpack('<II', struct.pack('<d', rng.uniform(float(lo), float(hi)))))
        elif kind == 'k':
            out.append(int(rest, 0) & 0xffffffff)
        else:
            out.append(rng.choice([0x3f800000, 0x40000000, 0x3e800000, 0xbf800000]))
    while len(out) < 12:
        out.append(0)
    return out[:12]


def gen_chain(pair, c):
    """Generated inputs with fixed values at the ends of pointer paths from `this` (ecx = obj(0)) or from a stack
    argument: c['chain'] = [(root, (off, off, ..., last), values)], root 'this' or an argument index; every
    pointer on the path gets an object page of its own (paths share their common prefixes), the last offset gets
    values[k % len(values)] (int; a float as 'f:X') for input k.  Bounds loop counts and selects branches.
    c['vtable']: `this' gets a vtable of fake code addresses (their callee pops: c['vpops'] {slot: bytes}).
    c['data']: [(original address, our symbol, bytes)] image data both sides start with; c['this_bytes']:
    [(offset, hex)] fixed bytes of `this'."""
    out = []
    for k, (regs, args, ov) in enumerate(t7emu.random_cases(c.get('n', 8), seed=SEED, args_spec='' if 'd:' in c.get('args', '') else c.get('args', ''),
                                                           ecx_spec=c.get('ecx', ''))):
        ov = dict(ov)
        made = {}
        nxt = [c.get('node_base', 10)]         # (past a large `this': c['node_base'])

        def node(key):
            if key not in made:
                made[key] = obj(nxt[0])
                nxt[0] += 1
            return made[key]
        args = list(args)
        if 'd:' in c.get('args', ''):          # (doubles take two argument slots: emucheck's classes have none)
            args = make_args(c['args'], k)
        if c.get('vtable'):                     # this's vtable: slot i -> the fake code obj(1) + 0x800 + 16 i
            regs['ecx'] = obj(0)
            ov[obj(0)] = P(obj(1))
            ov[obj(1)] = b''.join(P(obj(1) + 0x800 + 16 * i) for i in range(64))
        for off, h in c.get('this_bytes', ()):     # fixed bytes of `this'
            regs['ecx'] = obj(0)
            ov[obj(0) + off] = bytes.fromhex(h)
        for root, path, values in c.get('chain', ()):
            if root == 'this':
                base = obj(0)
                regs['ecx'] = base
            else:
                base = node(('arg', root))
                args[root] = base
            key = (root,)
            for off in path[:-1]:
                key = key + (off,)
                ov[base + off] = P(node(key))
                base = node(key)
            v = values[k % len(values)]
            ov[base + path[-1]] = fbytes(float(v[2:])) if isinstance(v, str) else P(v)
        if c.get('this_fill'):                  # `this' filled with one dword pattern (per input) over its size
            size, pats = c['this_fill']
            regs['ecx'] = obj(0)
            pat = pats[k % len(pats)]
            ov[obj(0)] = pat * (size // len(pat))
        if c.get('arg_sets'):                   # the leading argument dwords: one set per input (a caller's)
            row = c['arg_sets'][k % len(c['arg_sets'])]
            args[:len(row)] = [v & 0xffffffff for v in row]
        for ai, vals in c.get('arg_values', {}).items():   # a value argument: one of the values, per input
            v = vals[k % len(vals)]                         # (int; a float as 'f:X')
            args[ai] = struct.unpack('<I', fbytes(float(v[2:])))[0] if isinstance(v, str) else v & 0xffffffff
        for ai, texts in c.get('strings', {}).items():     # a text argument: one of the strings, per input
            args[ai] = obj(20 + ai)
            ov[obj(20 + ai)] = texts[k % len(texts)]
        for a, b in c.get('fixed', ()):         # fixed bytes anywhere (an object's member)
            ov[a] = b
        for a, bs in c.get('fixed_k', ()):      # bytes anywhere, one of the list per input
            ov[a] = bs[k % len(bs)]
        for root, slot_pops in c.get('vobjects', ()):      # objects with a vtable of fake code (VPOPS)
            o = obj(root)
            ov[o] = P(o + 0x400)
            ov[o + 0x400] = b''.join(P(o + 0x800 + 16 * i) for i in range(64))
        out.append((regs, args, ov, dict(c.get('rets', {})), list(c.get('data', ()))))
    return out


def vpops(root, slot_pops):
    """code_pops of vobjects' fake methods: {slot: bytes popped}."""
    return {obj(root) + 0x800 + 16 * sl: n for sl, n in slot_pops.items()}


# PB_FULL_HP (PageBarracks.cpp): our build loads g_pGame once before a crew loop for MedalHpBonus, which only the
# FixMedalHitPoints fix (SH3A-54) calls: a load whose value is unused with the fix off
# CPageMissionOrder's objective lists: the mission (g_pGame +0xd8 +0x7e4) with three objectives of types 0, 1, 0 and
# states 0, 1, 2 (g_ObjectiveColors has three); the menu strings one text
MO_TEXTS = {   # this's m_objectivesText / m_statesText (+0x6110 / +0x6114: GetAbsPos, slot 15, pops two arguments) and
               # their font (+0x40: Render, slot 2, pops fourteen; GetLineHeight, slot 4, one)
    'this_bytes': [(0x6110, (P(obj(12)) + P(obj(13))).hex())],
    'vobjects': [(12, {15: 8}), (13, {15: 8}), (14, {2: 56, 4: 4})],
    'code_pops': {**vpops(12, {15: 8}), **vpops(13, {15: 8}), **vpops(14, {2: 56, 4: 4})}}
MO_TEXT_FONTS = [(obj(12) + 0x40, P(obj(14))), (obj(13) + 0x40, P(obj(14)))]
MO_OBJECTIVES = dict(MO_TEXTS, **{
    'args': 'i:0:20,p', 'gen': 'gen_chain', 'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
    'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x7e4, P(obj(7))), (obj(7) + 0x27f4, P(3)),
              (obj(7) + 0x27f0, P(obj(8))), (obj(8), P(obj(9)) + P(obj(10)) + P(obj(11))), (obj(7) + 0x300, b'Orders\0')]
             + [(obj(9 + k) + 0x1c, P(k % 2) + P(k)) for k in range(3)] + MO_TEXT_FONTS,
    'rets': {'?GetString@CMenuStrings@@UAEPADH@Z': obj(7) + 0x300}})

# CGameInfo (0x281840 bytes) with every dword 1 or 2: the current career / patrol, every count and index small, the
# texts one character (random bytes indexed outside its arrays and counted for megabytes)
CAREER_FILL = [b'\x01\0\0\0', b'\x02\0\0\0']

HOISTED_GAME = {'known': [r'read of \?g_pGame@@3PAVCGame@@A\+0x0 by the new only'],
                'note': 'g_pGame loaded before the crew loop for MedalHpBonus (FixMedalHitPoints, SH3A-54 only): '
                        'unused with the fix off'}
# SH3A-59 (B, FixDuplicateItemRepair) gave TrainItem / TryTrainItem a fifth parameter `item' (-1: the vanilla
# path, the one the fix-off callers pass): one argument dword more, popped by the callee
ITEM_PARAM = 'the fifth parameter `item\' of TrainItem / TryTrainItem (SH3A-59, -1 with the fix off)'


# texts of the shipped menu strings (data/Menu/en_menu.txt 1, 9, 13, 14, 26, 10; an empty one; one with a line
# break): what the font functions measure and lay out (a generated pointer's bytes never end)
MENU_TEXTS = [b'GO TO GAME\0', b'Torpedo waiting in queue for loading\0',
              b'Who wants to be victorious on the sea, must always attack!\0', b"PLAYER'S RANK;BASE LOCATION\0",
              b'\0', b'Moving in %s\0', b'Yes\0', b'CREW AWARDS\nU-BOAT ACES\0']


MUSEUM_UNITS = ((1, 0), (0, -1), (3, 2), (30, 29), (5, -1), (2, 0), (10, 4), (30, 0))   # (units, the shown one)
CHAT_LINES = (3, 0, 1, 10, 60, 12, 2, 5)    # CNetChat::Action's lines per input (12: 255 characters each)


def node_list(head, counts, base=40, nxt=4):
    """fixed_k entries of a linked list per input: `head' points at obj(base), node i (obj(base + i)) links obj(base
    + i + 1) at +nxt, the last one 0; counts[k] nodes for input k (0: head 0).  The nodes' other members stay
    generated."""
    out = [(head, [P(obj(base)) if n else P(0) for n in counts])]
    for i in range(max(counts)):
        out.append((obj(base + i) + nxt, [P(obj(base + i + 1)) if i + 1 < n else P(0) for n in counts]))
    return out


def map_tree(head, counts, values):
    """fixed_k entries of a VC7.1 std::map<int, T *> per input (counts[k] elements): the head node at `head', the
    elements after it (0x20 bytes each) as a right-leaning chain, element i the pair (i + 1, values + 0x40 i).
    A node: _Left +0, _Parent +4, _Right +8, the pair +0xc, _Color +0x14, _Isnil +0x15 (_Inc 0x509710)."""
    def node(i):
        return head + 0x20 * (i + 1)

    def nb(left, parent, right, key, val, isnil):
        return struct.pack('<IIIIIBBH', left, parent, right, key, val, 1, isnil, 0)
    out = [(head, [nb(node(0) if n else head, node(0) if n else head, node(n - 1) if n else head, 0, 0, 1)
                   for n in counts])]
    for i in range(max(counts)):
        out.append((node(i), [nb(head, node(i - 1) if i else head, node(i + 1) if i + 1 < n else head, i + 1,
                                 values + 0x40 * i, 0) for n in counts]))
    return out


def counted_yes(counter, pop=4):
    """x86 code of a callee that answers yes (al 1) while the dword at `counter' (an overlay, per input) is above
    0, counting it down: mov eax, [counter]; dec dword [counter]; test eax, eax; setg al; ret pop.  A loop over
    `while (ini.SectionExists(...))' then sees as many sections as the input's file has."""
    return ('a1' + P(counter).hex() + 'ff0d' + P(counter).hex() + '85c0' + '0f9fc0' + 'c2' +
            struct.pack('<H', pop).hex())


def crew_slots(n, comps=11, slots=15):
    """CGameInfo's compartment crew slots (comps x slots ints): crew 0 .. n-1 spread over the compartments, each
    once, the other slots -1 (empty)."""
    t = [-1] * (comps * slots)
    for i in range(n):
        t[(i % comps) * slots + (i // comps) * 3 % slots + (i // comps) // 5] = i
    return struct.pack('<%di' % len(t), *t)


def int_array(arg, n, lo, hi, mul=3):
    """gen_chain chains: stack argument `arg' points at n ints in lo..hi, different per element and input."""
    return [(arg, (4 * e,), [lo + (e * mul + k * 5) % (hi - lo + 1) for k in range(8)]) for e in range(n)]


# MapGrid's drawing callbacks (g_pGridMoveTo / LineTo / Text / Label; 1.4b 0x53cd30..3c, NoGridText / CamMoveTo /
# CamLineTo at load): on both sides fake code addresses (stubs: the calls are compared with their arguments)
GRID_PTRS = [(0x53cd30 + 4 * i, sym, P(0x2fff0000 + 0x10 * i)) for i, sym in enumerate((
    '?g_pGridMoveTo@@3P6AXMMI@ZA', '?g_pGridLineTo@@3P6AXMMI@ZA', '?g_pGridText@@3P6AXPADMM@ZA',
    '?g_pGridLabel@@3P6AXPADMM@ZA'))]


CASES = [
    {'id': 'sh3!AddAngles', 'sym': '?AddAngles@@YAMMM@Z'},
    {'id': 'sh3!AimDeckGunAtTarget', 'sym': '?AimDeckGunAtTarget@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z',
     'run': '?ComputeDeckGunAim@CGunCrewTask@@QAEXM@Z', 'follow': [(None, '?AimDeckGunAtTarget@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z')],
     'gen': 'gen_deckaim', 'target': 3, 'code_pops': DECKAIM_POPS},     # (1.4b: inline in ComputeDeckGunAim, deck target 3)
    {'id': 'sh3!AimDeckGunAtTarget1', 'sym': '?AimDeckGunAtTarget1@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z',
     'run': '?ComputeDeckGunAim@CGunCrewTask@@QAEXM@Z', 'follow': [(None, '?AimDeckGunAtTarget1@@YA_NPAVCGunCrewTask@@PAX1PAMAAM3@Z')],
     'gen': 'gen_deckaim', 'target': 1, 'code_pops': DECKAIM_POPS},     # (1.4b: inline in ComputeDeckGunAim, deck target 1)
    {'id': 'sh3!AngleDiff', 'sym': '?AngleDiff@@YAMMM@Z'},
    {'id': 'sh3!AngleDifference', 'sym': '?AngleDifference@@YAMMM@Z'},
    {'id': 'sh3!AngleToVolume', 'sym': '?AngleToVolume@@YAHM@Z'},
    {'id': 'sh3!BearingTo', 'sym': '?BearingTo@@YAMPAVCEarthCoords@@M0@Z'},
    {'id': 'sh3!BezierPatch', 'sym': '?BezierPatch@@YAXPAM0H@Z', 'gen': 'gen_chain',
     # n = the upsample factor - 1: 4 (UpsampleHeights' only caller 0x507d85 pushes k = 5; 0x507851 passes k - 1),
     # and the edges 0 .. 5 (n 0: the t = 0 / 0 samples)
     'arg_values': {2: [4, 0, 1, 4, 2, 3, 5, 4]}},
    {'id': 'sh3!BmpLineTo', 'sym': '?BmpLineTo@@YAXMMI@Z', 'known': [r'imp:msvcr71\.dll!sprintf'],
     'note': 'the debug message of a slanted line passes its distances as double (cleanup C8 step 6, 6400319b, the '
             'user\'s decision 2026-12-14: 1.4b passed ints to %.1f)'},
    {'id': 'sh3!BmpMoveTo', 'sym': '?BmpMoveTo@@YAXMMI@Z'},
    {'id': 'sh3!CAirStrikeSettings::Load', 'sym': '?Load@CAirStrikeSettings@@QAEXXZ'},
    {'id': 'sh3!CAttackMapView::CAttackMapView', 'sym': '??0CAttackMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CAttackMapView::DrawAttackView', 'sym': '?DrawAttackView@CAttackMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CAttackMapView::Project', 'sym': '?Project@CAttackMapView@@QAEXPAMMM@Z', 'site_pops': True},
    {'id': 'sh3!CAttackTask::Attack', 'sym': '?Attack@CAttackTask@@QAEXM@Z', 'site_pops': True},
    {'id': 'sh3!CAttackTask::CanAttack', 'sym': '?CanAttack@CAttackTask@@QAE_NXZ', 'gen': 'gen_chain',
     'chain': [('this', (4, 0x118, 0x84, 0x324), [0, 1, 2, 3, 4, 5, 6, 9])]},     # the sub's m_nRecs
    {'id': 'sh3!CAttackTask::Turn', 'sym': '?Turn@CAttackTask@@QAEXH@Z', 'site_pops': True},
    {'id': 'sh3!CContactsManager::Action', 'sym': '?Action@CContactsManager@@UAEXM@Z'},
    {'id': 'sh3!CContactsManager::FindNearest', 'sym': '?FindNearest@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMP6A_NH@Z@Z'},
    {'id': 'sh3!CContactsManager::FindNearestEx', 'sym': '?FindNearestEx@CContactsManager@@QAEPAUsUnitContact@@PAVCEarthCoords@@HIMPAXP6A_NH@ZP6A_NPAU2@1@Z@Z'},
    # its virtual calls pop their own arguments (site_pops): without, inputs 6 and 7 ran into generated code
    {'id': 'sh3!CContactsManager::UpdateContact', 'sym': '?UpdateContact@CContactsManager@@QAEPAUsUnitContact@@PAVCTypeID@@KPAVCEarthCoords@@PAMMMIHHH@Z', 'site_pops': True},
    {'id': 'sh3!CCrewFigure::DrawRank', 'sym': '?DrawRank@CCrewFigure@@QAEXHH@Z'},
    {'id': 'sh3!CDial::GetValue', 'sym': '?GetValue@CDial@@QAEMPAH@Z'},
    {'id': 'sh3!CDial::Init', 'sym': '?Init@CDial@@QAEXPADPAMHMMMMIM@Z'},
    {'id': 'sh3!CDial::SetAngle', 'sym': '?SetAngle@CDial@@QAEMPAMPAH_N@Z'},
    {'id': 'sh3!CDial::Update', 'sym': '?Update@CDial@@QAEXI_N@Z'},
    {'id': 'sh3!CEarthCoords::AngleTo', 'sym': '?AngleTo@CEarthCoords@@QAEMAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::DistanceTo', 'sym': '?DistanceTo@CEarthCoords@@QAENAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::FastDistanceTo', 'sym': '?FastDistanceTo@CEarthCoords@@QAEMAAV1@@Z'},
    {'id': 'sh3!CEarthCoords::NormalizeCoords', 'sym': '?NormalizeCoords@CEarthCoords@@QAEXXZ'},
    {'id': 'sh3!CFontBase::ComputeLines', 'sym': '?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z', 'gen': 'gen_chain',
     # the text (argument 4) one of the menu texts (a generated pointer's bytes are a text of megabytes), the
     # cursor's Next / Prev run for real (stubs never move it: the loop at 0x50e320 runs until the NUL)
     'strings': {4: MENU_TEXTS},
     'follow': [(0x50dcc0, '?Next@CTextCursor@@QAEAAV1@XZ'), (0x50dd30, '?Prev@CTextCursor@@QAEAAV1@XZ')]},
    {'id': 'sh3!CFontBase::DrawString', 'sym': '?DrawString@CFontBase@@UAEXPAUsCamera@@MMPADIMM_N@Z',
     'gen': 'gen_chain', 'follow': [(0x50dcc0, '?Next@CTextCursor@@QAEAAV1@XZ')], 'strings': {3: [b'Kaleun\0', b'U-47 \x01\x02x\0', b'\tTab,\nzwei\0', b'\0']}},
    {'id': 'sh3!CFontBase::GetLineHeight', 'sym': '?GetLineHeight@CFontBase@@UAEHM@Z'},
    {'id': 'sh3!CFontBase::GetLinesFit', 'sym': '?GetLinesFit@CFontBase@@QAEHMM@Z', 'gen': 'gen_chain', 'vtable': 1,
     'vpops': {4: 4}},     # GetLineHeight(scale)
    {'id': 'sh3!CFontBase::GetTextWidth', 'sym': '?GetTextWidth@CFontBase@@QAEHPADM@Z', 'gen': 'gen_chain',
     # (as ComputeLines: a menu text, the cursor's Next for real: the loop 0x50ec55 runs until the NUL)
     'strings': {0: MENU_TEXTS}, 'follow': [(0x50dcc0, '?Next@CTextCursor@@QAEAAV1@XZ')]},
    {'id': 'sh3!CFontBase::GetWordWidth', 'sym': '?GetWordWidth@CFontBase@@QAEHPADM@Z', 'gen': 'gen_chain',
     # (as GetTextWidth: the loop 0x50e224 runs until the NUL or the word's end)
     'strings': {0: MENU_TEXTS}, 'follow': [(0x50dcc0, '?Next@CTextCursor@@QAEAAV1@XZ')]},
    {'id': 'sh3!CFontBase::Render', 'sym': '?Render@CFontBase@@UAEHPAUsCamera@@MMMMPADGIMM_NPAH3H@Z',
     # (the text, argument 5, one of a few short texts: a random pointer's bytes made texts of megabytes)
     'gen': 'gen_chain', 'args': 'p,f:0:800,f:0:600,f:10:400,f:10:200,p,i:0:8,x,f:0.5:2,f:0.5:2,i:0:1,p,p,i:0:3',
     'strings': {5: [b'Hello\0', b'Two words\nand a line\0', b'\0', b'A\0']},
     'follow': [(0x50dcc0, '?Next@CTextCursor@@QAEAAV1@XZ'), (0x50e280, '?ComputeLines@CFontBase@@QAEHMMMMPADGMM@Z')]},
    {'id': 'sh3!CGame::CreateControl', 'sym': '?CreateControl@CGame@@UAEPAVMenuItem@@HPAV2@PBDI@Z'},
    {'id': 'sh3!CGame::Update', 'sym': '?Update@CGame@@QAEXM_N@Z', 'site_pops': True},
    {'id': 'sh3!CGameInfo::ApplyAcademyBonus', 'sym': '?ApplyAcademyBonus@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::CheckContactDistance', 'sym': '?CheckContactDistance@CGameInfo@@QAE_NPAVCGameSim@@HPAH11@Z'},
    {'id': 'sh3!CGameInfo::CheckDamageReports', 'sym': '?CheckDamageReports@CGameInfo@@QAEXHHPAVCGameSim@@_N@Z', 'gen': 'gen_chain',
     'chain': [(2, (0x948,), [0x2fff1000])]},     # sim->m_getString: a fake function (a stub)
    {'id': 'sh3!CGameInfo::CheckDepthReports', 'sym': '?CheckDepthReports@CGameInfo@@QAEXPAVCGameSim@@M@Z'},
    {'id': 'sh3!CGameInfo::CheckHullReports', 'sym': '?CheckHullReports@CGameInfo@@QAEXHPAVCGameSim@@_N@Z',
     'gen': 'gen_chain',
     'chain': [(1, (0x948,), [0x2fff1000])]},     # sim->m_getString: a fake function (a stub)
    {'id': 'sh3!CGameInfo::ComputeCrewQualification', 'sym': '?ComputeCrewQualification@CGameInfo@@QAEXXZ',
     # the compartments' crew slots (+0x1da0c8: 11 compartments 0x4f0074 of 3 x 5 slots 0x4effd1, a crew index or
     # negative = empty 0x4effd9) hold 0 .. 44 crew (the crew loop's 44, 0x4f00c6), each once; generated slots
     # filled with pointer values ran the 44 x 11 x count search past the limit
     'gen': 'gen_chain', 'ecx': 'k:%d' % obj(0), 'fixed_k': [(obj(0) + 0x1da0c8, [crew_slots(n) for n in (0, 5, 12, 20, 30, 44, 44, 8)])]},
    {'id': 'sh3!CGameInfo::EvolveCrewExperience', 'sym': '?EvolveCrewExperience@CGameInfo@@QAEXXZ'},
    {'id': 'sh3!CGameInfo::Init', 'sym': '?Init@CGameInfo@@QAEXXZ',
     # the configuration's counts (careers, patrols, flotillas ...) small: GetPrivateProfileInt returns 2
     'gen': 'gen_chain', 'rets': {'imp:filemanager.dll!?GetPrivateProfileIntA@CIniFile@@UAEHPBD0H@Z': 2},
     'max_insns': 400000,
     # m_nCareerSlots (+0x1d9ce4) and m_nPatrols (+0x1d9b04) as the only caller, the constructor, sets them before
     # Init: the .cfg [INIT] Size or 75 (0x4fe071 / 0x4fdf9a); the edge 0 takes a grow path (0x4f118a / 0x4f3a90:
     # the configured count 2 >= the slots), one at a time.  Not 1 or more slots in a grow path: its copies of 111
     # careers' records (0x4f11ee / 0x4f128e rep movsd, 2 x 0x5d0 x 111 bytes) pass emucheck's write limit; not both
     # 0: the two paths' 2 x 2775 record resets pass its call limit.  (Generated counts, negative or ~1e9, copied
     # gigabytes.)
     'chain': [('this', (0x1d9ce4,), [75, 75, 0, 75, 0, 75, 75, 75]), ('this', (0x1d9b04,), [75, 75, 75, 0, 75, 75, 0, 75])],
     # (1.4b's g_5f5fc8 is our g_daysAtBase + g_awardedMedals[9] since cleanup C6: one name for each part)
     'names': [(0x5f5fc8, '?g_daysAtBase@@3HA'), (0x5f5fcc, '?g_awardedMedals@@3PAUSAwardedMedal@@A')]},
    {'id': 'sh3!CGameInfo::IsPeriscopeDepth', 'sym': '?IsPeriscopeDepth@CGameInfo@@QAE_NPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::IsPlayerSubmerged', 'sym': '?IsPlayerSubmerged@CGameInfo@@QAEHPAVCGameSim@@@Z'},
    {'id': 'sh3!CGameInfo::PlayerAwardMedals', 'sym': '?PlayerAwardMedals@CGameInfo@@QAEXXZ', 'gen': 'gen_chain', 'this_fill': (0x281840, CAREER_FILL)},
    {'id': 'sh3!CGameInfo::UpdateExamScore', 'sym': '?UpdateExamScore@CGameInfo@@QAEXPAVCGameSim@@_N@Z', 'gen': 'gen_chain', 'this_fill': (0x281840, CAREER_FILL),
     # (sim->m_units, +0x7ec: the destroyed-unit list's count, +0x27fc, 0 .. 5; random counts walked garbage nodes)
     # (sim->m_mission, +0x7e4: its objectives, +0x27f0 / count +0x27f4, at most one, state 1 or 0 at +0x20)
     'chain': [(0, (0x7ec, 0x27fc), [0, 1, 3, 5]), (0, (0x7e4, 0x27f4), [0, 1, 1]),
               (0, (0x7e4, 0x27f0, 0, 0x20), [1, 1, 0, 1])], 'node_base': 0x40},
    {'id': 'sh3!CGameInfo::UpdateRenownForTest', 'sym': '?UpdateRenownForTest@CGameInfo@@QAEXPAVCGameSim@@@Z', 'gen': 'gen_chain', 'this_fill': (0x281840, CAREER_FILL),
     # (m_patrols[career], +0x1d9944: pointers to the patrol records, obj(0x30): four records of 0x6dd8, every dword 1)
     'fixed': [(obj(0) + 0x1d9944, P(obj(0x30)) * 4), (obj(0x30), b'\x01\0\0\0' * (0x6dd8 * 4 // 4))]},
    {'id': 'sh3!CGameInfo::UpdateRenownInPatrol', 'sym': '?UpdateRenownInPatrol@CGameInfo@@QAEXPAVCGameSim@@@Z',
     # sim->m_units (+0x7ec): the destroyed-unit list's count (+0x27fc, the loop 0x4e2728 .. 0x4e2938) 0 .. 30; the
     # patrol record keeps 159 sunk units (0x40 each from +0x4600 of a 0x6dd8 record, 0x4e2787); generated counts
     # walked ~1e9 generated nodes
     'gen': 'gen_chain', 'chain': [(0, (0x7ec, 0x27fc), [0, 1, 3, 5, 12, 2, 30, 0])], 'node_base': 0x40},
    {'id': 'sh3!CGameInfo::UpdateReports', 'sym': '?UpdateReports@CGameInfo@@QAEXPAHPAVCGameSim@@M@Z',
     # (the time compression manager a fake object: SetTimeCompr slot 7, DoCommand slot 6; a random one's methods
     #  were garbage addresses read from each side's own stack left-overs)
     'gen': 'gen_chain', 'site_pops': True, 'vobjects': [(5, {6: 8, 7: 8})], 'code_pops': vpops(5, {6: 8, 7: 8}),
     'rets': {'imp:utils.dll!?GetTimeComprManager@@YAPAVITimeComprManager@@XZ': obj(5)}},
    {'id': 'sh3!CGameInfoTorpedo::Action', 'sym': '?Action@CGameInfoTorpedo@@UAEXM@Z'},
    {'id': 'sh3!CGameInput::Update', 'sym': '?Update@CGameInput@@QAEXM@Z'},
    {'id': 'sh3!CGameSim::Action', 'sym': '?Action@CGameSim@@UAEXM@Z', 'site_pops': True,
     'gen': 'gen_chain', 'vtable': 1, 'vpops': {16: 12},
     # (callee-saved registers compared raw, no known difference: with the call-site pops ('site_pops') both
     #  sides come back with ebx / esi / edi / ebp intact. Without them the fake vtable's random callees are given
     #  pop 0, the stack shifts and the saved registers come back as garbage on both sides, differently: that was
     #  the harness, not either build)
     },
    {'id': 'sh3!CGameSim::CGameSim', 'sym': '??0CGameSim@@QAE@P6APADH@Z@Z', 'site_pops': True,
     # (site_pops: the members' virtual calls (+8, +0x20, +0x30 of random vtables) pop their pushed arguments;
     #  without it the stack ended 12 bytes short, the ctor's `ret 4' went to address 0 and random code ran there,
     #  whose writes then depended on where each image was built)
     # (our build inlines the CCrewAI constructor here; 1.4b calls it: run for real)
     'follow': [(0x4c3eb0, '??0CCrewAI@@QAE@PAVCGameSim@@@Z')]},
    {'id': 'sh3!CGameSim::CreateUnitObject', 'sym': '?CreateUnitObject@CGameSim@@UAEPAUsObject@@PAVCUnit@@PAD@Z', 'site_pops': True},
    {'id': 'sh3!CGameSim::DrawMuseum', 'sym': '?DrawMuseum@CGameSim@@QAEXXZ', 'names': [(0x51760c, '_atexit'), (0x51ccd0, 'DrawMuseum dtor 1', 'scene.obj!_$E2'), (0x51ccc0, 'DrawMuseum dtor 2', 'scene.obj!_$E3')],
     # (m_loader's world (this+0xc4, +0x2240): its slots 11 (one argument) and 12 (three) pop their arguments)
     'gen': 'gen_chain', 'this_bytes': [(0xc4, P(obj(2)).hex())], 'fixed': [(obj(2) + 0x2240, P(obj(3)))],
     'vobjects': [(3, {11: 4, 12: 12})], 'code_pops': vpops(3, {11: 4, 12: 12}),
     # (input 4: both sides end up executing at address 0, a random method of another fake object with unknown pops)
     'skip_inputs': [4]},
    {'id': 'sh3!CGameSim::LoadMuseumScene', 'sym': '?LoadMuseumScene@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::LoadScene', 'sym': '?LoadScene@CGameSim@@QAEXXZ',
     # CP_SCENE_LOAD: cp::hooks::SceneLoad resets the community patches' own per-scene state (g_cps, CP_SHARED),
     # which 1.4b lacks: with the patches off nothing reads it; run as a bare return (no stub call either, which
     # would shift the emulator's stub return values, Random32's seed among them)
     'intrinsics': {'?SceneLoad@hooks@cp@@YAXXZ': 'c3'},
     # input 6 (its stub values): the generated sibling chain of the world (+0x30, +0x34 ...) runs through the CSiblingSwitch just
     # allocated (EngAlloc's stub returns one of the generated object pages), so the walk reads the vtable
     # pointer each side stored there (its own address) and goes on in different image data; a new node is
     # never on the list it is appended to.  The code of both sides is the same instruction for instruction.
     'skip_inputs': [6]},
    {'id': 'sh3!CGameSim::RenderPostEffect', 'sym': '?RenderPostEffect@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGameSim::SetupSky', 'sym': '?SetupSky@CGameSim@@QAEXXZ'},
    {'id': 'sh3!CGroupComStatus::Action', 'sym': '?Action@CGroupComStatus@@UAEXM@Z'},
    {'id': 'sh3!CGuiDials::Action', 'sym': '?Action@CGuiDials@@QAEXM@Z', 'site_pops': True},
    {'id': 'sh3!CGunCrewTask::AAGunAim', 'sym': '?AAGunAim@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunCrewTask::AAGunFire', 'sym': '?AAGunFire@CGunCrewTask@@QAEXXZ',
     # (the crew's skill level, +0x28: 0 .. 2, the index of a three-float table; random levels read past it)
     'gen': 'gen_chain', 'chain': [('this', (0x28,), [0, 1, 2])]},
    {'id': 'sh3!CGunCrewTask::DeckGunAim', 'sym': '?DeckGunAim@CGunCrewTask@@QAEXXZ'},
    {'id': 'sh3!CGunCrewTask::DeckGunFire', 'sym': '?DeckGunFire@CGunCrewTask@@QAEXXZ',
     # (the crew's skill level, +0x14: 0 .. 2, the index of a three-float table; random levels read past it)
     'gen': 'gen_chain', 'chain': [('this', (0x14,), [0, 1, 2])]},
    {'id': 'sh3!CGunSight::Draw', 'sym': '?Draw@CGunSight@@QAEXPAX0@Z', 'site_pops': True,
     # (m_count, +0: 0 .. 6 items; random counts ran the alpha loop over megabytes)
     'gen': 'gen_chain', 'chain': [('this', (0,), [0, 2, 6, 3])]},
    {'id': 'sh3!CGunSight::Init', 'sym': '?Init@CGunSight@@QAEXI@Z', 'site_pops': True,
     # m_count (+0): 4, as the constructor sets it with its 4-pointer item array (0x4aeece / 0x4aeed4), and the
     # edges 0, 1, 3, 5; generated counts created ~1e9 menu items (the loop 0x4aed80)
     'gen': 'gen_chain', 'chain': [('this', (0,), [4, 0, 4, 1, 4, 5, 4, 3])]},
    {'id': 'sh3!CLoadingPage::AddSegment', 'sym': '?AddSegment@CLoadingPage@@QAEXMMMM@Z'},
    {'id': 'sh3!CLoadingPage::Draw', 'sym': '?Draw@CLoadingPage@@UAEXPAX@Z'},
    {'id': 'sh3!CLoadingPage::LoadPath', 'sym': '?LoadPath@CLoadingPage@@QAEXPAD@Z',
     # strtok hands out nine tokens (obj(3) + 16 k, counted at obj(3) + 0x400), atoi reads their dword (& 0x1ff):
     # a path of four points
     'gen': 'gen_chain', 'this_bytes': [(0, P(obj(1)).hex())],
     'fixed': [(obj(3) + 0x400, P(0))] + [(obj(3) + 16 * (k + 1), P(v)) for k, v in
                                          enumerate((100, 50, 300, 80, 200, 400, 450, 450, 7))],
     'intrinsics': {'imp:msvcr71.dll!strtok': 'a1%s' '40' 'a3%s' '83f809' '7709' 'c1e004' '05%s' 'c3' '33c0' 'c3'
                    % (P(obj(3) + 0x400).hex(), P(obj(3) + 0x400).hex(), P(obj(3)).hex()),
                    'imp:msvcr71.dll!atoi': '8b442404' '8b00' '25ff010000' 'c3'}},
    {'id': 'sh3!CLoadingPage::Start', 'sym': '?Start@CLoadingPage@@QAEXPAD@Z',
     # (cp::tycho::LoadingPathDefault returns the vanilla default: at the option's vanilla value it formats the same
     #  six numbers into its own buffer, "59,690,250,690,550,690" for 1.4b's "59,690, 250,690, 550,690")
     'intrinsics': {'?LoadingPathDefault@tycho@cp@@YAPBDPBD@Z': '8b442404c3'},
     'names': [(0x554098, '?cls@?1??GetSoundMgrClass@@YAPAUsRuntimeClass@@XZ@4PAU2@A'),
               (0x55409c, '??_B?1??GetSoundMgrClass@@YAPAUsRuntimeClass@@XZ@51')],
     # fake objects with the pops of their methods: this (Message 3, Action 4, Show 13, ResetAlpha 23), its camera
     # (+0x7058, SetActive 17), the loading notifier GetRuntimeClass returns (slot 3), the new map bitmap (EngAlloc:
     # MoveTo 14; its bitmap array at +0x28: SetBitmap 0, nine arguments), the end zone (+0x2828: MoveTo 14) and
     # the object at +0x7234 (slot 10, three arguments)
     'gen': 'gen_chain', 'vtable': 1, 'vpops': {3: 12, 9: 4, 13: 12, 23: 0},
     'this_bytes': [(0x2828, P(obj(5)).hex()), (0x7058, P(obj(6) + 0x400).hex()), (0x7234, P(obj(9)).hex())],
     'rets': {'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z': obj(4), '??0MenuStaticBmp@@QAE@PAVMenuItem@@PBDI@Z': obj(4),
              'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z': obj(8)},
     'fixed': [(obj(4) + 0x28, P(obj(7) + 0x400))],
     'vobjects': [(4, {14: 20}), (5, {14: 20}), (6, {17: 0}), (7, {0: 36}), (8, {3: 12}), (9, {10: 12})],
     'code_pops': {**vpops(4, {14: 20}), **vpops(5, {14: 20}), **vpops(6, {17: 0}), **vpops(7, {0: 36}),
                   **vpops(8, {3: 12}), **vpops(9, {10: 12})}},
    {'id': 'sh3!CLoadingPage::UpdateProgress', 'sym': '?UpdateProgress@CLoadingPage@@QAE_NXZ'},
    {'id': 'sh3!CLocations::Load', 'sym': '?Load@CLocations@@QAEXPAD@Z', 'gen': 'gen_chain',
     # Data/Terrain/Locations.cfg (its only caller 0x50d7be): the shipped file has 209 [Location %d] sections;
     # SectionExists (0x50d49b / 0x50d6ef) says yes for 209, 0, 1, 2, 5, 50 of them (a counter at obj(30)), the
     # names (GetPrivateProfileStringPtr) the file's first, "Kiel".  A generated answer is always yes: ~1e9
     # locations.  209 locations take 74058 instructions: the limit 200000
     'max_insns': 200000,
     'intrinsics': {'imp:filemanager.dll!?SectionExists@CIniFile@@UAE_NPBD@Z': counted_yes(obj(30))},
     'fixed_k': [(obj(30), [P(n) for n in (209, 0, 1, 2, 209, 5, 50, 209)])], 'fixed': [(obj(31), b'Kiel\0')],
     'rets': {'imp:filemanager.dll!?GetPrivateProfileStringPtr@CIniFile@@UAEPADPBD0PAD@Z': obj(31)}},
    {'id': 'sh3!CManGunsTask::Update', 'sym': '?Update@CManGunsTask@@UAEXM@Z'},
    {'id': 'sh3!CMapAngle::Draw', 'sym': '?Draw@CMapAngle@@UAEXPAUsCamera@@MMPAM1M_N@Z',
     # no pending point (+0x40), shown (+0x30 0); three points (+0x24, next +4) whose objects (+0xc) lie at
     # x / z (doubles +8 / +0x10, their high dwords set) near the origin; offset (0, 0) / (10, 20), scale 1 / 0.5
     # (random lists and objects walked garbage)
     'gen': 'gen_chain', 'args': 'p,f:-200:200,f:-200:200,p,p,f:1:10,i:0:1',
     'chain': [('this', (0x40,), [0]), ('this', (0x30,), [0]),
               ('this', (0x24, 0xc, 0xc), [0x40590000, 0xc0590000]), ('this', (0x24, 0xc, 0x14), [0x40490000]),
               ('this', (0x24, 4, 0xc, 0xc), [0x40690000]), ('this', (0x24, 4, 0xc, 0x14), [0xc0490000, 0x40590000]),
               ('this', (0x24, 4, 4, 0xc, 0xc), [0xc0690000, 0x40440000]),
               ('this', (0x24, 4, 4, 0xc, 0x14), [0x40690000]), ('this', (0x24, 4, 4, 4), [0])],
     'strings': {3: [struct.pack('<ff', 0, 0), struct.pack('<ff', 10, 20)],
                 4: [struct.pack('<ff', 1, 1), struct.pack('<ff', 0.5, 0.5)]}},
    {'id': 'sh3!CMapGrid::AppendIrregularSquareA', 'sym': '?AppendIrregularSquareA@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:99:116,d:-40:105'},
    {'id': 'sh3!CMapGrid::AppendIrregularSquareBC', 'sym': '?AppendIrregularSquareBC@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:75:98,d:-40:105'},
    {'id': 'sh3!CMapGrid::AppendSubAD', 'sym': '?AppendSubAD@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAEtoAG', 'sym': '?AppendSubAEtoAG@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAHAJ', 'sym': '?AppendSubAHAJ@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAKAM', 'sym': '?AppendSubAKAM@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAL', 'sym': '?AppendSubAL@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAN', 'sym': '?AppendSubAN@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubAO', 'sym': '?AppendSubAO@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubBF', 'sym': '?AppendSubBF@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubBG', 'sym': '?AppendSubBG@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubBH', 'sym': '?AppendSubBH@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCF', 'sym': '?AppendSubCF@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCG', 'sym': '?AppendSubCG@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCH', 'sym': '?AppendSubCH@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCJ', 'sym': '?AppendSubCJ@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCK', 'sym': '?AppendSubCK@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCN', 'sym': '?AppendSubCN@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubCO', 'sym': '?AppendSubCO@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::AppendSubSquare', 'sym': '?AppendSubSquare@CMapGrid@@QAEXHN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:0:98,d:-40:105',
     'known': [r"read of unnamed image data \(value \('img', \d+\)\) by the"],
     'note': 'an empty column of g_gridNames points at a "" literal: 1.4b\'s in .data, ours in .rdata (the same '
             'text; emucheck translates literals of 2 bytes or more only)'},
    {'id': 'sh3!CMapGrid::Draw', 'sym': '?Draw@CMapGrid@@QAEXPAUsCamera@@MMMMMMMMHPAU_iobuf@@@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # m_colors (+0x14) as the constructor sets them: our Draw stores [Tycho] GridLineColors (vanilla: the same
     # four) into them again, leaving the bytes as they were
     'this_bytes': [(0x14, 'ff506c288c5a80325064' '8a3c8c5a8032')], 'own_reads': [(obj(0) + 0x14, obj(0) + 0x24)],
     'names': [(0x4c4d80, '?NoGridText@@YAXPADMM@Z')]},
    {'id': 'sh3!CMapGrid::DrawLabelsAD', 'sym': '?DrawLabelsAD@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawRow', 'sym': '?DrawRow@CMapGrid@@QAEXHHMMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:0:10,i:0:12,f:-40:70,f:-40:70,f:-110:50,f:-110:50'},
    {'id': 'sh3!CMapGrid::DrawRowNames', 'sym': '?DrawRowNames@CMapGrid@@QAEXHMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:0:10,f:-40:70,f:-40:70'},
    {'id': 'sh3!CMapGrid::DrawSquareAD', 'sym': '?DrawSquareAD@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAE', 'sym': '?DrawSquareAE@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAF', 'sym': '?DrawSquareAF@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAG', 'sym': '?DrawSquareAG@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAH', 'sym': '?DrawSquareAH@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAJ', 'sym': '?DrawSquareAJ@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAK', 'sym': '?DrawSquareAK@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAL', 'sym': '?DrawSquareAL@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAM', 'sym': '?DrawSquareAM@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAN', 'sym': '?DrawSquareAN@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareAO', 'sym': '?DrawSquareAO@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareBF', 'sym': '?DrawSquareBF@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareBG', 'sym': '?DrawSquareBG@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareBH', 'sym': '?DrawSquareBH@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCF', 'sym': '?DrawSquareCF@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCH', 'sym': '?DrawSquareCH@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCJ', 'sym': '?DrawSquareCJ@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCK', 'sym': '?DrawSquareCK@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCN', 'sym': '?DrawSquareCN@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareCO', 'sym': '?DrawSquareCO@CMapGrid@@QAEXXZ', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSquareLabels', 'sym': '?DrawSquareLabels@CMapGrid@@QAEXHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS, 'args': 'i:0:10,i:0:13'},
    {'id': 'sh3!CMapGrid::DrawSubGrid', 'sym': '?DrawSubGrid@CMapGrid@@QAEXHHHHHHMMMMHHHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # the arguments of eight of its 40 callers (every one passes constants: the counts 0 .. 9, the square's
     # corners in degrees, the edge flags): 0x49d312, 0x49d534, 0x49ded7, 0x49df35, 0x49e553, 0x49ea88, 0x49ee0a,
     # 0x49f5b6 (generated counts drew ~1e9 lines, the loops 0x49b8f0 / 0x49b940)
     'arg_sets': [[8, 3, 2, 9, 3, 3, 0xc1c47ae1, 0x422b999a, 0xc171999a, 0x420b3333, 0, 0, 0, 0],
                  [6, 3, 3, 9, 3, 3, 0xc089999a, 0x422b999a, 0x40400000, 0x420b3333, 0, 1, 0, 0],
                  [6, 3, 3, 3, 3, 3, 0xc1380000, 0x424c0000, 0xc0200000, 0x42413333, 0, 1, 0, 1],
                  [4, 2, 2, 3, 3, 3, 0xc0e00000, 0x42413333, 0xbf800000, 0x42366666, 0, 1, 0, 1],
                  [6, 2, 2, 5, 5, 5, 0xc214cccd, 0x4273999a, 0xc1d40000, 0x4261999a, 0, 0, 0, 1],
                  [9, 3, 3, 2, 2, 0, 0xc1800000, 0x425e0000, 0xc0200000, 0x4256cccd, 0, 0, 1, 0],
                  [5, 0, 0, 2, 2, 2, 0xbfaf5c29, 0x4273999a, 0x40f66666, 0x426c6666, 0, 0, 0, 1],
                  [4, 0, 0, 2, 0, 0, 0xc2320000, 0x4273999a, 0xc214cccd, 0x426c6666, 0, 0, 1, 0]]},
    {'id': 'sh3!CMapGrid::DrawSubLabels6x5', 'sym': '?DrawSubLabels6x5@CMapGrid@@QAEXMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSubLabels9', 'sym': '?DrawSubLabels9@CMapGrid@@QAEXMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x3', 'sym': '?DrawSubLabels9x3@CMapGrid@@QAEXMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x6', 'sym': '?DrawSubLabels9x6@CMapGrid@@QAEXMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSubLabels9x7', 'sym': '?DrawSubLabels9x7@CMapGrid@@QAEXMMM@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock2', 'sym': '?DrawSubLabelsBlock2@CMapGrid@@QAEXMMMHHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # (x, y, step, label, columns, rows) of its callers 0x49c548, 0x49c628 (constants), and one column / row
     # more, no column, one of each (generated counts drew ~1e9 labels)
     'arg_sets': [[0xc0a00000, 0x4273999a, 0x3fe66666, 1, 2, 5],
                  [0x40d00000, 0x4261999a, 0x3fc00000, 9, 2, 5],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 3, 5],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 2, 6],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 0, 5],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 1, 1],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 0, 5],
                  [0xc0a00000, 0x4273999a, 0x3fe66666, 1, 1, 1]]},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock3', 'sym': '?DrawSubLabelsBlock3@CMapGrid@@QAEXMMMHHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # (x, y, step, label, columns, rows) of its callers 0x49c3fe, 0x49c41a, 0x49c436, 0x49c46e, 0x49c6d8 (constants), and one column / row
     # more, no column, one of each (generated counts drew ~1e9 labels)
     'arg_sets': [[0xc1800000, 0x4261999a, 0x3fc00000, 4, 3, 3],
                  [0xc1380000, 0x4261999a, 0x3fc00000, 5, 3, 3],
                  [0xc1800000, 0x4256cccd, 0x3fc00000, 7, 3, 3],
                  [0xc0e00000, 0x4256cccd, 0x3fc00000, 9, 3, 3],
                  [0x41a26666, 0x426c6666, 0x3fe66666, 6, 2, 3],
                  [0xc1800000, 0x4261999a, 0x3fc00000, 4, 4, 3],
                  [0xc1800000, 0x4261999a, 0x3fc00000, 4, 3, 4],
                  [0xc1800000, 0x4261999a, 0x3fc00000, 4, 0, 3]]},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock4', 'sym': '?DrawSubLabelsBlock4@CMapGrid@@QAEXMMMHHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # (x, y, step, label, columns, rows) of its callers 0x49c3b6, 0x49c668 (constants), and one column / row
     # more, no column, one of each (generated counts drew ~1e9 labels)
     'arg_sets': [[0xc231999a, 0x4273999a, 0x3fe66666, 9, 4, 2],
                  [0x40f66666, 0x4273999a, 0x3fe66666, 1, 4, 2],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 5, 2],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 4, 3],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 0, 2],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 1, 1],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 0, 2],
                  [0xc231999a, 0x4273999a, 0x3fe66666, 9, 1, 1]]},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlock5', 'sym': '?DrawSubLabelsBlock5@CMapGrid@@QAEXMMMHHH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS,
     # (x, y, step, label, columns, rows) of its callers 0x49c564, 0x49c684 (constants), and one column / row
     # more, no column, one of each (generated counts drew ~1e9 labels)
     'arg_sets': [[0xbfb33333, 0x4273999a, 0x3fe66666, 2, 5, 2],
                  [0x416e6666, 0x4273999a, 0x3fe66666, 2, 5, 2],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 6, 2],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 5, 3],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 0, 2],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 1, 1],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 0, 2],
                  [0xbfb33333, 0x4273999a, 0x3fe66666, 2, 1, 1]]},
    {'id': 'sh3!CMapGrid::DrawSubLabelsBlockRight2', 'sym': '?DrawSubLabelsBlockRight2@CMapGrid@@QAEXMMMH@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapGrid::GetName', 'sym': '?GetName@CMapGrid@@QAEPADNN@Z', 'gen': 'gen_chain', 'data': GRID_PTRS},
    {'id': 'sh3!CMapMark::Draw', 'sym': '?Draw@CMapMark@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMapRange::Draw', 'sym': '?Draw@CMapRange@@UAEXPAUsCamera@@MMPAM1M_N@Z', 'site_pops': True,     # (its virtual calls pop their arguments)
     # the tool's points (+0x24, linked by +4, appended by CMapTool::NewPoint 0x4ab5f0): ranges of two points each
     # (the loop 0x4abbf8 .. 0x4abe80 steps two nodes), 1 .. 3 ranges or none; a generated list never ended
     'gen': 'gen_chain', 'fixed_k': node_list(obj(0) + 0x24, [2, 4, 0, 2, 6, 2, 4, 2]), 'ecx': 'k:%d' % obj(0)},
    {'id': 'sh3!CMapRange::OnMove', 'sym': '?OnMove@CMapRange@@UAE_NNN@Z',
     # (as Draw: 1 .. 3 ranges or none; the point moved (+0x2c) one of them, the first or the second of the first
     # range, or none)
     'gen': 'gen_chain', 'ecx': 'k:%d' % obj(0), 'fixed_k': node_list(obj(0) + 0x24, [2, 4, 0, 2, 6, 2, 4, 2]) +
     [(obj(0) + 0x2c, [P(obj(40)), P(obj(41)), P(0), P(obj(40)), P(obj(43)), P(0), P(obj(41)), P(obj(40))])]},
    {'id': 'sh3!CMapRuler::Draw', 'sym': '?Draw@CMapRuler@@UAEXPAUsCamera@@MMPAM1M_N@Z',
     # as CMapAngle::Draw, with four points (two rulers; the first pair 4 apart or far, the second far)
     'gen': 'gen_chain', 'args': 'p,f:-200:200,f:-200:200,p,p,f:1:10,i:0:1',
     'chain': [('this', (0x40,), [0]), ('this', (0x30,), [0]),
               ('this', (0x24, 0xc, 0xc), [0x40590000, 0xc0590000]), ('this', (0x24, 0xc, 0x14), [0x40490000]),
               ('this', (0x24, 4, 0xc, 0xc), [0x40598000, 0x40690000]), ('this', (0x24, 4, 0xc, 0x14), [0x40490000]),
               ('this', (0x24, 4, 4, 0xc, 0xc), [0xc0690000, 0x40440000]),
               ('this', (0x24, 4, 4, 0xc, 0x14), [0x40690000]),
               ('this', (0x24, 4, 4, 4, 0xc, 0xc), [0x40790000]), ('this', (0x24, 4, 4, 4, 0xc, 0x14), [0xc0790000]),
               ('this', (0x24, 4, 4, 4, 4), [0])],
     'strings': {3: [struct.pack('<ff', 0, 0), struct.pack('<ff', 10, 20)],
                 4: [struct.pack('<ff', 1, 1), struct.pack('<ff', 0.5, 0.5)]}},
    {'id': 'sh3!CMapView::Action', 'sym': '?Action@CMapView@@UAEXM@Z', 'site_pops': True},
    {'id': 'sh3!CMapView::AddBitmap', 'sym': '?AddBitmap@CMapView@@QAEXPADMMMMMMMMHHHM@Z'},
    {'id': 'sh3!CMapView::AddMask', 'sym': '?AddMask@CMapView@@QAEXPAUsMaterial@@MMMMI@Z'},
    {'id': 'sh3!CMapView::CMapView', 'sym': '??0CMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CMapView::Center', 'sym': '?Center@CMapView@@UAEXNN_N0@Z'},
    {'id': 'sh3!CMapView::DrawCoarseGrid', 'sym': '?DrawCoarseGrid@CMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CMapView::DrawContacts', 'sym': '?DrawContacts@CMapView@@QAEXPAUsCamera@@_N@Z'},
    {'id': 'sh3!CMapView::DrawGrid', 'sym': '?DrawGrid@CMapView@@QAEXPAUsCamera@@MHMM@Z',
     # a cell of 100 m or more (GD-17's zero cell loops forever on both sides), a map rect (+0x48: left, top,
     # right, bottom) of a few km
     'args': 'p,f:100:5000,i:10:100,f:2:10,f:2:10', 'gen': 'gen_chain',
     'chain': [('this', (0x48,), ['f:-3000', 'f:1200', 'f:-500', 'f:8000']), ('this', (0x4c,), ['f:2500', 'f:9000']),
               ('this', (0x50,), ['f:4000', 'f:5200', 'f:2500', 'f:15000']), ('this', (0x54,), ['f:-2500', 'f:3000'])],
     # this->MapToScreenX / Y (slots 16, 17: a double argument, a float result on the x87 stack): x / 4 + 100
     'vtable': 1, 'vpops': {16: 8, 17: 8},
     'intrinsics': {'indirect:0x%08x' % (obj(1) + 0x800 + 16 * sl): 'dd442404' 'd80d%s' 'd805%s' 'c20800'
                    % (P(obj(2)).hex(), P(obj(2) + 4).hex()) for sl in (16, 17)},
     'fixed': [(obj(2), struct.pack('<ff', 0.25, 100.0))]},
    {'id': 'sh3!CMapView::DrawMarker', 'sym': '?DrawMarker@CMapView@@QAE_NPAUsCamera@@MMPAM_N@Z'},
    {'id': 'sh3!CMapView::DrawRuler', 'sym': '?DrawRuler@CMapView@@QAEXPAUsCamera@@JH@Z', 'gen': 'gen_chain',
     # the divisions: 5, as its only caller passes (0x4a9162), and the edges -1, 0, 1, 6; the step (metres a
     # division: the zoom table's entry x the scale, 0x4a9099) 100 .. 5000, on both sides of the km labels' 1000
     # (0x4a5fe2); a generated count wrote ~1e9 labels
     'arg_values': {1: [500, 1000, 2000, 100, 5000, 1000, 250, 1001], 2: [5, 5, 5, 0, 5, -1, 1, 6]}},
    {'id': 'sh3!CMapView::DrawScale', 'sym': '?DrawScale@CMapView@@QAEXPAUsCamera@@J@Z'},
    {'id': 'sh3!CMapView::DrawSensorArcs', 'sym': '?DrawSensorArcs@CMapView@@QAEXPAUsCamera@@PAUsUnitContact@@MM@Z',
     # contact (obj(10)): sensors shown, kind 1 / 2, display info == info or not; its unit's controller (obj(12),
     # IsKindOf slot 2 -> 1) with sensor 0 (obj(14)) switched on, range 5000 / 20000 and bearing cosines that
     # take each branch (circle, one arc from 0, one arc to pi, two arcs); zoom 0 of 4 / 2 / 8
     'gen': 'gen_chain', 'args': 'p,p,f:-500:500,f:-500:500',
     'chain': [(1, (0x128,), [1]), (1, (0x11c,), [1, 2, 1]), (1, (0x118,), [0, 0, 1]),
               (1, (0xf4, 4, 0xd8, 0xc, 0xd8), [1]), (1, (0xf4, 4, 0xd8, 0xc, 0xb4), ['f:5000', 'f:20000']),
               (1, (0xf4, 4, 0xd8, 0xc, 0xc4), ['f:1.0', 'f:0.5', 'f:0.0', 'f:-0.5']),
               (1, (0xf4, 4, 0xd8, 0xc, 0xc0), ['f:-1.0', 'f:-0.5', 'f:0.9', 'f:1.0']),
               ('this', (0x68,), [0]), ('this', (0x70, 0), [4, 2, 8])],
     'vobjects': [(12, {2: 4})], 'code_pops': vpops(12, {2: 4}),
     'rets': {'indirect:0x%08x' % (obj(12) + 0x800 + 16 * 2): 1}},
    {'id': 'sh3!CMapView::DrawShape', 'sym': '?DrawShape@CMapView@@QAE_NPAUsCamera@@MMPADPAUsMaterial@@PAM3_N4@Z'},
    {'id': 'sh3!CMapView::DrawSymbol', 'sym': '?DrawSymbol@CMapView@@QAE_NPAUsCamera@@MMPAY0CA@DPAUsMaterial@@PAM3_N4@Z'},
    {'id': 'sh3!CMapView::DrawTerrain', 'sym': '?DrawTerrain@CMapView@@QAEXPAUsCamera@@@Z', 'site_pops': True},
    {'id': 'sh3!CMapView::DrawTorpedoes', 'sym': '?DrawTorpedoes@CMapView@@QAEXPAUsCamera@@@Z'},
    {'id': 'sh3!CMapView::DrawVector', 'sym': '?DrawVector@CMapView@@QAEXPAUsCamera@@MMMMPAMM@Z'},
    {'id': 'sh3!CMapView::LoadConfig', 'sym': '?LoadConfig@CMapView@@QAE_NPAVCIniFile@@H@Z',
     # the ini (obj(8)): GetPrivateProfileStringPtr (slot 8) returns "1,2,4,8", GetPrivateProfileInt (slot 10) a
     # random value; both pop three arguments
     'args': 'k:%d,i:600:1600' % obj(8), 'gen': 'gen_chain', 'fixed': [(obj(9), b'1,2,4,8\0')],
     'vobjects': [(8, {8: 12, 10: 12})], 'code_pops': vpops(8, {8: 12, 10: 12}),
     'rets': {'indirect:0x%08x' % (obj(8) + 0x800 + 16 * 8): obj(9)},
     # atof: 0.0 at the end of the text, else 1.0 (the zoom list loop stops at the end)
     'intrinsics': {'imp:msvcr71.dll!atof': '8b442404' '803800' 'd9ee' '7404' 'ddd8' 'd9e8' 'c3'}},
    {'id': 'sh3!CMapView::MapToScreenX', 'sym': '?MapToScreenX@CMapView@@UAEMN@Z'},
    {'id': 'sh3!CMapView::MapToScreenY', 'sym': '?MapToScreenY@CMapView@@UAEMN@Z'},
    {'id': 'sh3!CMapView::OnCommand', 'sym': '?OnCommand@CMapView@@UAEHII@Z'},
    {'id': 'sh3!CMapView::ScreenToMapX', 'sym': '?ScreenToMapX@CMapView@@UAEMM@Z'},
    {'id': 'sh3!CMapView::ScreenToMapY', 'sym': '?ScreenToMapY@CMapView@@UAEMM@Z'},
    {'id': 'sh3!CMapView::SetCursor', 'sym': '?SetCursor@CMapView@@UAEXPAM@Z', 'site_pops': True},
    {'id': 'sh3!CMapView::SetZoom', 'sym': '?SetZoom@CMapView@@UAEX_N@Z',
     # (its virtual ScreenToMap 12, Zoom 23 and Center 10 on a fake vtable; a random one faulted on both sides)
     'gen': 'gen_chain', 'vtable': 1, 'vpops': {12: 8, 23: 12, 10: 24}},
    {'id': 'sh3!CMapView::UpdateLayers', 'sym': '?UpdateLayers@CMapView@@QAEXMMMM@Z', 'gen': 'gen_chain', 'site_pops': True,
     # g_pGame -> m_sim (+0xd8): its CLocations (+0x79c) map of 209 locations (Data/Terrain/Locations.cfg's
     # sections, CLocations::Load) or 0, 1, 2, 5, 30, walked by the map iterator's _Inc (0x509710, run for real: a
     # stub never moves it, the loop 0x4a92a4 .. 0x4a9702); the mission (+0x7e4) with 0 .. 200 units (+0x27b4, the
     # loop 0x4a97a0 .. 0x4a99fb).  A generated map and count never ended.  The layer (+0xc8) starts with no old
     # objects (+0x18: the loop 0x4a9a09 deletes them, each unlinking itself in its destructor, which a stub does
     # not: a generated list never ends); its virtual calls pop their arguments (site_pops).  The zoom index
     # (+0x68) 0 .. 3 below both layers' limits (+0x80, +0x88: 4), so that both loops run
     'ecx': 'k:%d' % obj(0), 'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'chain': [('this', (0x68,), [0, 1, 2, 3, 0, 2, 1, 3])],
     'fixed': [(obj(0) + 0xc8, P(obj(12))), (obj(12) + 0x18, P(0)), (obj(0) + 0x80, P(4)), (obj(0) + 0x88, P(4)),
               (obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x79c, P(obj(7))), (obj(7) + 0x24, P(obj(50))),
               (obj(6) + 0x7e4, P(obj(8))), (obj(8) + 0x27b0, P(obj(9)))],
     'fixed_k': map_tree(obj(50), [209, 0, 1, 2, 209, 5, 30, 209], obj(52)) +
     [(obj(8) + 0x27b4, [P(n) for n in (3, 0, 1, 50, 10, 0, 200, 20)])],
     'follow': [(0x509710, '?_Inc@const_iterator@?$_Tree@V?$_Tmap_traits@HPAUCLocation@@U?$less@H@std@@V?$allocator@U?$pair@$$CBHPAUCLocation@@@std@@@3@$00@std@@@std@@QAEXXZ')]},
    {'id': 'sh3!CMapWaypoint::AddPattern', 'sym': '?AddPattern@CMapWaypoint@@QAEXHMM@Z', 'gen': 'gen_chain',
     # the search patterns (+0x4c, 0x20 each: the command key +4, the waypoints +0x10 / count +0x14) as the
     # constructor 0x4ace80 reads data/Menu/Patterns/Patterns.cfg: PatternsNb 3 (+0x48), keys
     # Search_pattern_1..3 (0xb5 .. 0xb7), 8 / 5 / 10 waypoints (Pattern1..3.mis); edges: 0, 1 and 4 patterns (a
     # fourth, 0xb8, of 3 waypoints), a key not in the list.  A generated count searched ~1e9 entries (0x4acd14).
     # The course's points so far (+0x24, linked by +4, walked to the last 0x4acd63): 0 .. 8 (a generated list
     # never ended)
     'ecx': 'k:%d' % obj(0), 'arg_values': {0: [0xb5, 0xb6, 0xb7, 0xb5, 0xb8, 0xb6, 0xb7, 0xb8]},
     'fixed_k': node_list(obj(0) + 0x24, [2, 0, 1, 5, 3, 2, 0, 8]),
     'chain': [('this', (0x48,), [3, 3, 3, 3, 3, 0, 1, 4])],
     'fixed': [(obj(0) + 0x4c, P(obj(20))),
               (obj(20), b''.join(struct.pack('<IIIIIIII', 0, 0xb5 + i, 0, 0, obj(21) + 0x400 * i, n, 0, 0)
                                  for i, n in enumerate((8, 5, 10, 3))))]},
    {'id': 'sh3!CMapWaypoint::Draw', 'sym': '?Draw@CMapWaypoint@@UAEXPAUsCamera@@MMPAM1M_N@Z'},
    {'id': 'sh3!CMenu::Update', 'sym': '?Update@CMenu@@QAEXXZ'},
    {'id': 'sh3!CMenuAnimScroll::Action', 'sym': '?Action@CMenuAnimScroll@@UAEXM@Z', 'site_pops': True},
    # its virtual calls pop their own arguments (site_pops): without, the stack went astray and ran into generated code
    {'id': 'sh3!CMenuAnimScroll::Draw', 'sym': '?Draw@CMenuAnimScroll@@UAEXPAX@Z', 'site_pops': True},
    {'id': 'sh3!CMenuInput::IsMouseOver', 'sym': '?IsMouseOver@CMenuInput@@QAE_NPAVMenuItem@@@Z'},
    {'id': 'sh3!CMenuInput::Update', 'sym': '?Update@CMenuInput@@QAEXM@Z'},
    {'id': 'sh3!CMenuMovie::Draw', 'sym': '?Draw@CMenuMovie@@UAEXPAX@Z', 'site_pops': True},
    {'id': 'sh3!CMenuProgressBar::Draw', 'sym': '?Draw@CMenuProgressBar@@UAEXPAX@Z', 'site_pops': True},
    {'id': 'sh3!CMenuTextImg::DrawPage', 'sym': '?DrawPage@CMenuTextImg@@QAEXPAXH@Z',
     # three messages (m_list +0xd4: next +4, m_nC +0xc 0..2; IsKindOf, slot 2, pops one argument), five pages,
     # this->GetAbsPos (slot 15) two, the font (+0x40) Render (slot 2) fourteen and GetLineHeight (slot 4) one
     'args': 'p,i:0:4', 'gen': 'gen_chain', 'vtable': 1, 'vpops': {15: 8},
     'this_bytes': [(0x40, P(obj(11)).hex()), (0xc8, P(5).hex()), (0xd4, P(obj(8)).hex())],
     'fixed': [(obj(8) + 4, P(obj(9))), (obj(9) + 4, P(obj(10))), (obj(10) + 4, P(0))]
              + [(obj(8 + k) + 0xc, P(k)) for k in range(3)],
     'vobjects': [(8, {2: 4}), (9, {2: 4}), (10, {2: 4}), (11, {2: 56, 4: 4})],
     'code_pops': {**vpops(8, {2: 4}), **vpops(9, {2: 4}), **vpops(10, {2: 4}), **vpops(11, {2: 56, 4: 4})}},
    {'id': 'sh3!CMineFields::AddLine', 'sym': '?AddLine@CMineFields@@QAEXNNNNNNPAVCOrdnanceUnit@@@Z'},
    {'id': 'sh3!CMineItem::Place', 'sym': '?Place@CMineItem@@QAEXPAUsObject@@0HH@Z'},
    {'id': 'sh3!CMisSelection::Update', 'sym': '?Update@CMisSelection@@QAEXMM@Z'},
    {'id': 'sh3!CMisUnitsConfig::CreateAirStrike', 'sym': '?CreateAirStrike@CMisUnitsConfig@@QAEXPAVCTypeID@@HH0HVCEarthCoords@@1@Z',
     # the base's air group (GetAirGroup -> obj(5)): squadrons 0 .. 3 (+0x14) one squadron (obj(6)) whose aircraft
     # (+0x10, obj(7)) has two loadouts (+0x48 / count +0x4c: types 2 and 5, valid at any date); one to three
     # planes.  (Random loadout lists and plane counts ran for minutes.)
     'gen': 'gen_chain', 'args': 'p,i:0:3,i:1:3,p,x',
     'fixed': [(obj(5) + 0x14, P(obj(6)) * 4), (obj(6) + 0x10, P(obj(7))),
               (obj(7) + 0x48, P(obj(8)) + P(2)), (obj(8), P(obj(9)) + P(obj(10))),
               (obj(9) + 0xc, P(0) + P(0x7fffffff) + P(2)), (obj(10) + 0xc, P(0) + P(0x7fffffff) + P(5))],
     'rets': {'imp:simdata.dll!?GetAirGroup@CSea@@QAEPAVCAirGroup@@J@Z': obj(5),
              'imp:simdata.dll!?GetAirGroup@CLand@@QAEPAVCAirGroup@@J@Z': obj(5)},
     'follow': [(None, '?StrDup@@YAPADPBD@Z')]},     # (1.4b's copy of the loadout name inline, ours a helper)
    {'id': 'sh3!CMisUnitsConfig::DistanceToPlayer', 'sym': '?DistanceToPlayer@CMisUnitsConfig@@QAENPAVCUnit@@@Z'},
    {'id': 'sh3!CMisUnitsConfig::IsInPlayerRange', 'sym': '?IsInPlayerRange@CMisUnitsConfig@@QAE_NPAVCMapZone@@@Z'},
    {'id': 'sh3!CMisUnitsConfig::OnContactReported', 'sym': '?OnContactReported@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::OnRadioMessageSent', 'sym': '?OnRadioMessageSent@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::RegisterKill', 'sym': '?RegisterKill@CMisUnitsConfig@@QAEXPAVCUnit@@H0H@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportGroup', 'sym': '?ReportGroup@CMisUnitsConfig@@QAEXPAVCUnitGroup@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportRandomGroup', 'sym': '?ReportRandomGroup@CMisUnitsConfig@@QAEXPAVCRandomUnitGroup@@HPAVCRandomUnitGroupInst@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::ReportUnit', 'sym': '?ReportUnit@CMisUnitsConfig@@QAEXPAVCUnit@@K@Z'},
    {'id': 'sh3!CMisUnitsConfig::UpdateAirStrikeOdds', 'sym': '?UpdateAirStrikeOdds@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::UpdateAirStrikes', 'sym': '?UpdateAirStrikes@CMisUnitsConfig@@QAEXXZ', 'gen': 'gen_chain',
     # g_pSim -> the mission (+0x7e4): its units (+0x27b0 / count +0x27b4, the loop 0x4bf5e0 .. 0x4bf74b) 0 .. 300,
     # past the 256 the original's lists start with (0x4bf57c), and its groups (+0x27a0 / +0x27a4, 0x4bf772) 0 .. 12,
     # each with 4 units (+0x28 / +0x2c, 0x4bf7a0).  Generated counts ran ~1e9 units.  Air strikes on (+0x2c2c),
     # the countdown (+0x24) and the mission's +0x275c at the edges of the early returns 0x4bf4ee .. 0x4bf517
     'ecx': 'k:%d' % obj(0), 'data': [(0x554a88, '?g_pSim@@3PAVCGameSim@@A', P(obj(5)))],
     'chain': [('this', (0x2c2c,), [1, 1, 1, 1, 0, 1, 1, 1]), ('this', (0x24,), [1, 0, 1, 1, 1, 2, 1, 1])],
     'fixed': [(obj(5) + 0x7e4, P(obj(8))), (obj(8) + 0x27b0, P(obj(9))), (obj(8) + 0x27a0, P(obj(10))),
               (obj(10), b''.join(P(obj(11) + 0x40 * i) for i in range(12))),
               (obj(11), b''.join(struct.pack('<10sI4sII4sI', b'', 0, b'', obj(12), 4, b'', 1).ljust(0x40, b'\0')
                                  for i in range(12)))],
     'fixed_k': [(obj(8) + 0x27b4, [P(n) for n in (20, 0, 1, 300, 50, 256, 5, 100)]),
                 (obj(8) + 0x27a4, [P(n) for n in (3, 0, 12, 1, 0, 5, 12, 2)]),
                 (obj(8) + 0x275c, [P(n) for n in (1, 0, 1, 0, 1, 1, 2, 0)])]},
    {'id': 'sh3!CMisUnitsConfig::UpdateLogic', 'sym': '?UpdateLogic@CMisUnitsConfig@@QAEXM@Z'},
    {'id': 'sh3!CMisUnitsConfig::UpdatePatrolOrders', 'sym': '?UpdatePatrolOrders@CMisUnitsConfig@@QAEXXZ'},
    {'id': 'sh3!CMisUnitsConfig::UpdateRadioReports', 'sym': '?UpdateRadioReports@CMisUnitsConfig@@QAEXM@Z', 'site_pops': True},
    # the target group's units (arg 1 +0x28 / +0x2c, the loop 0x4bcdd0 .. 0x4bce47): 0 .. 32, the largest group in
    # Data/Campaigns/Campaign/Campaign_RND.mis (sum of its RndUnits' No=), 33 just past; the escort setting (+0x1c)
    # 0 .. 3 (0x4bce58; SetDefaults 0x4bc2fe: 3), 4 past.  A generated count copied ~1e9 entries
    {'id': 'sh3!CMissionGenerator::AddEscorts', 'sym': '?AddEscorts@CMissionGenerator@@QAEXPAVCMission@@PAVCUnitGroup@@J@Z',
     'gen': 'gen_chain', 'chain': [(1, (0x2c,), [5, 0, 1, 32, 12, 33, 2, 20]), ('this', (0x1c,), [3, 0, 1, 2, 3, 4, 0, 3])]},
    # the number of player boats (+0x30, the loop 0x4bd5a3 runs max(1, it) times): 1 .. 8 (SetDefaults 0x4bc30c: 8),
    # 0 and 9 at the edges.  A generated count made ~1e9 boats
    {'id': 'sh3!CMissionGenerator::AddPlayerSubs', 'sym': '?AddPlayerSubs@CMissionGenerator@@QAEXPAVCMission@@PAVCUnitGroup@@J@Z',
     'gen': 'gen_chain', 'chain': [('this', (0x30,), [1, 8, 0, 2, 8, 4, 9, 1])]},
    # the delete through its vtable (0x4becfb) pops its argument (site_pops): without, 7 inputs ran into generated code
    {'id': 'sh3!CMissionGenerator::Generate', 'sym': '?Generate@CMissionGenerator@@QAE_NPBD@Z', 'site_pops': True},
    {'id': 'sh3!CMissionGenerator::GetStartTime', 'sym': '?GetStartTime@CMissionGenerator@@QAEXPAH0@Z'},
    {'id': 'sh3!CMissionGenerator::IsInsideZone', 'sym': '?IsInsideZone@CMissionGenerator@@QAE_NVCEarthCoords@@V?$TVector@PAVCEarthCoords@@@@V?$TVector@PAVCAirGroup@@@@@Z'},
    {'id': 'sh3!CMissionGenerator::IsNearShallows', 'sym': '?IsNearShallows@CMissionGenerator@@QAE_NVCEarthCoords@@@Z'},
    {'id': 'sh3!CMissionGenerator::PickTargetGroup', 'sym': '?PickTargetGroup@CMissionGenerator@@QAEPAVCUnitGroup@@PAVCMission@@JJ@Z',
     # a mission (argument 0) with at most one unit (+0x27b0 / count +0x27b4; side +0x5c, type +0x4c: 406 an air
     # base), one group (+0x27a0 / +0x27a4: leader +0x34, three units +0x28 / count +0x2c) and no random groups
     # (+0x27c4); our side +0x34 of `this' 1 / 2 / 0 (the enemy 2 / 1 / -1); random counts walked garbage lists
     'gen': 'gen_chain', 'args': 'p,i:0:3,i:0:86400',
     'chain': [('this', (0x34,), [1, 2, 0, 1]),
               (0, (0x27b4,), [1, 0, 1, 1]), (0, (0x27b0, 0, 0x5c), [2, 1, 1, 2]), (0, (0x27b0, 0, 0x4c), [0x196, 0x196, 3, 2]),
               (0, (0x27a4,), [1, 1, 0, 1]), (0, (0x27a0, 0, 0x34, 0x5c), [2, 2, 1, 1]),
               (0, (0x27a0, 0, 0x34, 0x4c), [2, 100, 5, 0x196]), (0, (0x27a0, 0, 0x2c), [3, 3, 2, 3]),
               (0, (0x27a0, 0, 0x28, 0, 0x4c), [0x196, 3, 2, 0x196]), (0, (0x27a0, 0, 0x28, 4, 0x4c), [2]),
               (0, (0x27a0, 0, 0x28, 8, 0x4c), [101, 2]), (0, (0x27c4,), [0])],
     # (IsNearShallows takes a CEarthCoords by value, 32 bytes of which the copy writes 28: its last dword is the
     #  padding after m_fY, stack left-overs of each image, a return address)
     'known': [r'^call \d+ \?IsNearShallows@CMissionGenerator@@QAE_NVCEarthCoords@@@Z arg 7: original 0x004[0-9a-f]+, new 0x004[0-9a-f]+$']},
    {'id': 'sh3!CMissionGenerator::PlaceNear', 'sym': '?PlaceNear@CMissionGenerator@@QAEXPAVCUnit@@MVCEarthCoords@@N@Z'},
    {'id': 'sh3!CNavMapView::CNavMapView', 'sym': '??0CNavMapView@@QAE@HPAVCIniFile@@H@Z'},
    {'id': 'sh3!CNavMapView::DrawUnits', 'sym': '?DrawUnits@CNavMapView@@QAEXPAUsCamera@@_N@Z'},
    # the chat's lines as AddLine 0x4af700 links them (text +0, id +4, time +8, prev +0xc, next +0x10; head +0x178,
    # tail +0x17c): 0 .. 60, texts of 1 .. 255 characters (a sent text is cut to 255, 0x4af8a2 / 0x4af8c0); the
    # redraw flag (+0x10188) set in most.  A generated list never ended (0x4af518 .. 0x4af574 also strlen()s the
    # whole buffer per line, so 60 short and 12 full lines rather than the 0x10000 the first loop allows)
    {'id': 'sh3!CNetChat::Action', 'sym': '?Action@CNetChat@@UAEXM@Z', 'site_pops': True, 'gen': 'gen_chain',
     'ecx': 'k:%d' % obj(0), 'chain': [('this', (0x10188,), [1, 1, 1, 0, 1, 1, 1, 1])],
     'fixed': [(obj(30), b'Ahoy\0'), (obj(31), b'x' * 255 + b'\0')],
     'fixed_k': [(obj(0) + 0x178, [P(obj(40)) if n else P(0) for n in CHAT_LINES]),
                 (obj(0) + 0x17c, [P(obj(40 + n - 1)) if n else P(0) for n in CHAT_LINES])] +
     [(obj(40 + i), [struct.pack('<IIfII', obj(30) if n != 12 else obj(31), i, 0.0 if i % 3 else 5.0,
                                 obj(40 + i - 1) if i else 0, obj(40 + i + 1) if i + 1 < n else 0)
                     for n in CHAT_LINES]) for i in range(max(CHAT_LINES))],
     'max_insns': 250000},     # 12 full lines: ~4e4 bytes strlen()ed twice, 4 instructions a byte
    {'id': 'sh3!CNetClassModel::Fill', 'sym': '?Fill@CNetClassModel@@QAEXXZ',
     # the session state through fake objects (GetRuntimeClass -> obj(13), slot 5 -> obj(14), slot 3 -> obj(15),
     # slot 15 -> obj(16), FindPlayer slot 13 -> 1: every player present) and the mission state as for
     # CNetResultsModel::Fill: player 0 with one destroyed unit, player 1 with two, the rest none
     'gen': 'gen_chain',
     'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x7ec, P(obj(7))),
               (obj(7) + 0x2818, b''.join(P(obj(8) if i == 0 else obj(9) if i == 1 else 0) + b'\0' * 28
                                          for i in range(32))),
               (obj(8) + 4, P(0)), (obj(9) + 4, P(obj(10))), (obj(10) + 4, P(0))],
     'vobjects': [(13, {5: 12}), (14, {3: 12}), (15, {15: 0}), (16, {13: 8})],
     'code_pops': {**vpops(13, {5: 12}), **vpops(14, {3: 12}), **vpops(15, {15: 0}), **vpops(16, {13: 8})},
     'rets': {'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z': obj(13),
              'indirect:0x%08x' % (obj(13) + 0x800 + 16 * 5): obj(14),
              'indirect:0x%08x' % (obj(14) + 0x800 + 16 * 3): obj(15),
              'indirect:0x%08x' % (obj(15) + 0x800 + 16 * 15): obj(16),
              'indirect:0x%08x' % (obj(16) + 0x800 + 16 * 13): 1}},
    {'id': 'sh3!CNetItem::Place', 'sym': '?Place@CNetItem@@QAEXPAUsObject@@0HH@Z'},
    {'id': 'sh3!CNetResultsModel::Fill', 'sym': '?Fill@CNetResultsModel@@QAEXXZ',
     # the mission state (g_pGame +0xd8 +0x7ec, obj(7)) with players 0 and 1 only (their file names set, the rest
     # empty), player 0 with one destroyed unit and a player object, player 1 with two units and none (its ini's
     # GetPrivateProfileString, slot 7, pops five arguments); the result vector empty
     'gen': 'gen_chain', 'this_bytes': [(0x28, '00' * 12)],
     'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x7ec, P(obj(7)))]
              + [(obj(7) + 0x23c + 0x12c * i, b'a' if i < 2 else b'\0') for i in range(32)]
              + [(obj(7) + 0x2818, P(obj(8))), (obj(8) + 4, P(0)),
                 (obj(7) + 0x2818 + 0x20, P(obj(9))), (obj(9) + 4, P(obj(10))), (obj(10) + 4, P(0)),
                 (obj(7) + 0x1b8, P(obj(11))), (obj(7) + 0x1bc, P(0)),
                 (obj(11) + 0x58, P(obj(11) + 0x100)), (obj(11) + 0x100, b'U-47\0'),
                 (obj(7) + 0x238 + 0x12c, P(obj(12) + 0x400))],
     'vobjects': [(12, {7: 20})], 'code_pops': vpops(12, {7: 20})},
    {'id': 'sh3!CNetResultsModel::FormatRow', 'sym': '?FormatRow@CNetResultsModel@@UAEXPAUCResultEntry@@AAV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@@Z', 'site_pops': True,
     # (the results' vtbl[13] takes two arguments (our build calls it once more, alone, with two); in 1.4b a
     #  sprintf argument is pushed between its calls)
     'slot_pops': {0x34: 8},
     'names': [(0x51dab8, '??_C@_0BD@JDHJCLK@Multiplayer?4Master?$AA@')]},
    {'id': 'sh3!CNets::Load', 'sym': '?Load@CNets@@QAEXPAVCMission@@@Z',
     # a mission (argument 0) with one ordnance unit (+0x2820 / count +0x2824): a net (type +0x38 501) or not,
     # with one or two waypoints (+0x28 / count +0x2c); positions (doubles +8 / +0x10, high dwords set) some
     # hundred metres apart.  (Random counts and positions made nets of millions of segments.)
     'gen': 'gen_chain',
     'chain': [(0, (0x2824,), [1, 1, 0, 1]), (0, (0x2820, 0, 0x38), [501, 501, 501, 3]),
               (0, (0x2820, 0, 0x2c), [1, 2, 1, 2]),
               (0, (0x2820, 0, 0xc), [0x40590000]), (0, (0x2820, 0, 0x14), [0x40490000, 0xc0490000]),
               (0, (0x2820, 0, 0x28, 0, 0xc), [0x407f4000, 0x40590000]),
               (0, (0x2820, 0, 0x28, 0, 0x14), [0x40590000]),
               (0, (0x2820, 0, 0x28, 4, 0xc), [0x40890000]), (0, (0x2820, 0, 0x28, 4, 0x14), [0x40690000])]},
    {'id': 'sh3!CPageAcademy::Message', 'sym': '?Message@CPageAcademy@@UAEHHII@Z'},
    {'id': 'sh3!CPageAcademy::StartExam', 'sym': '?StartExam@CPageAcademy@@QAE_NH@Z', 'args': 'i:0:4',
     # the career (g_pGame->m_sim->m_gameInfo, at obj(0x200)): its guns M01 .. S03 set (5) and two guns per section
     'gen': 'gen_chain', 'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x83c, P(obj(0x200)))]
              + [(obj(0x200) + 0x1d9e68 + 4 * i, P(5)) for i in range(1, 7)]
              + [(obj(0x200) + 0x1ffaf0 + 0x440 * i, P(2)) for i in range(7)]},
    {'id': 'sh3!CPageAttackMap::Message', 'sym': '?Message@CPageAttackMap@@UAEHHII@Z'},
    {'id': 'sh3!CPageAttackMap::UpdateMarker', 'sym': '?UpdateMarker@CPageAttackMap@@QAEXXZ'},
    {'id': 'sh3!CPageAudioSettings::Message', 'sym': '?Message@CPageAudioSettings@@UAEHHII@Z'},
    {'id': 'sh3!CPageAwards::Message', 'sym': '?Message@CPageAwards@@UAEHHII@Z'},
    {'id': 'sh3!CPageBarracks::Action', 'sym': '?Action@CPageBarracks@@UAEXM@Z'},
    {'id': 'sh3!CPageBarracks::AddFatigue', 'sym': '?AddFatigue@CPageBarracks@@QAEXHH@Z',
     'args': 'i:0:120,i:0:10'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::AddFatigue2', 'sym': '?AddFatigue2@CPageBarracks@@QAEXHH_N0@Z',
     'args': 'i:0:120,i:0:10,i:0:1,i:0:1'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::BalanceSkills', 'sym': '?BalanceSkills@CPageBarracks@@QAEXPAH00PA_N@Z',
     # cats[12] / targets[12]: category numbers or -1, counts[12] small counts
     'gen': 'gen_chain', 'chain': int_array(0, 12, -1, 11) + int_array(1, 12, 0, 5, 7) + int_array(2, 12, -1, 11, 5)},
    {'id': 'sh3!CPageBarracks::CPageBarracks', 'sym': '??0CPageBarracks@@QAE@PAVMenuItem@@PBD@Z', 'max_insns': 300000,
     # every control it makes is one fake object (EngAlloc and the control constructors return obj(4)); the pops
     # of its methods from the call sites
     # (the parent, argument 0, obj(5) with a vtable; the page name a fixed text; GetString's texts "A")
     'gen': 'gen_chain', 'site_pops': True, 'vobjects': [(4, {}), (5, {})],
     'args': 'k:%d,p' % obj(5), 'strings': {1: [b'Barracks\0']},
     'this_bytes': [(0, '00000000')],
     # (1.4b's CPageBarracks vtables after the IBaseObject one are unnamed: the MenuText and MenuMaterials ones the
     #  constructor stores at +0x3c / +0x28)
     'names': [(0x51fc38, '??_7CPageBarracks@@6BMenuText@@@'), (0x51fc54, '??_7CPageBarracks@@6BMenuMaterials@@@')],
     # (every dword of the fake control a pointer to its vtable: sub-object vtables (+0x28 the bitmap array) and
     #  member objects all reach fake code)
     'fixed': [(obj(6), b'A\0'), (obj(4) + 4, P(obj(4) + 0x400) * 255), (obj(5) + 4, P(obj(5) + 0x400) * 255)],
     'rets': {**{n: obj(4) for n in (
         'imp:kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', '??0MenuStatBmpArray@@QAE@PAVMenuItem@@PBDIH_NHH22HMH22@Z',
         '??0MenuStaticBmp@@QAE@PAVMenuItem@@PBDI@Z', '?CreateMenuText@@YAPAVMenuItem@@PAV1@IPAD@Z',
         '?CreateMenuTextA13@@YAPAVMenuItem@@PAV1@IH@Z', '?CreateMenuTextA4@@YAPAVMenuItem@@PAV1@IH@Z',
         '?CreateMenuTextA@@YAPAVMenuItem@@PAV1@IH@Z', '?CreateMenuTextB@@YAPAVMenuItem@@PAV1@IH@Z',
         '?CreateMenuTextC@@YAPAVMenuItem@@PAV1@IPAD@Z', '?CreateMenuTextID@@YAPAVMenuItem@@PAV1@IH@Z',
         '?CreateMenuTextLarge@@YAPAVMenuItem@@PAV1@IH@Z', '?CreateMenuTextOrange@@YAPAVMenuItem@@PAV1@IH@Z',
         '??0CMenuProgressBar@@QAE@PAVMenuItem@@PBDIMMMMMMM_N21MMMH@Z',
         '?CreateMenuScrollTextB@@YAPAVMenuItem@@PAV1@IPAD@Z',
         '?CreateMenuCheckBox@@YAPAVMenuCheckBox@@PAVMenuItem@@IHH@Z', '??0MenuSlider@@QAE@PAVMenuItem@@PBDIHHH_N@Z',
         '?CreateMenuBitmapButton@@YAPAVMenuButton@@PAVMenuItem@@IPAD@Z', '?CreateMenuButtonB@@YAPAVMenuItem@@PAV1@IH@Z',
         '?CreateMenuRadioRow@@YAPAVMenuRadio@@PAVMenuItem@@IHHPADH@Z')},
              '?GetString@CMenuStrings@@UAEPADH@Z': obj(6)}},
    {'id': 'sh3!CPageBarracks::CrewSkill', 'sym': '?CrewSkill@CPageBarracks@@QAEMHH@Z',
     'args': 'i:0:120,i:0:11'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::Decay', 'sym': '?Decay@CPageBarracks@@QAEXMPAM@Z'},
    {'id': 'sh3!CPageBarracks::DecayMorale', 'sym': '?DecayMorale@CPageBarracks@@QAEXMH@Z'},
    {'id': 'sh3!CPageBarracks::DecaySkill', 'sym': '?DecaySkill@CPageBarracks@@QAEXMHPAM@Z'},
    {'id': 'sh3!CPageBarracks::FatigueRate', 'sym': '?FatigueRate@CPageBarracks@@QAEMM@Z'},
    {'id': 'sh3!CPageBarracks::FormatHours', 'sym': '?FormatHours@CPageBarracks@@QAEXMPAD@Z'},
    {'id': 'sh3!CPageBarracks::FormatTime', 'sym': '?FormatTime@CPageBarracks@@QAEXMPAD@Z'},
    {'id': 'sh3!CPageBarracks::GetSkill', 'sym': '?GetSkill@CPageBarracks@@QAEMHPAM@Z',
     'args': 'i:0:11,p'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::HireFromPool', 'sym': '?HireFromPool@CPageBarracks@@QAEXHHH_N@Z',
     'args': 'i:0:29,i:13:120,i:0:200,i:0:1'},     # (pool entry 0..29, crew record 13..120)
    {'id': 'sh3!CPageBarracks::HireOfficer', 'sym': '?HireOfficer@CPageBarracks@@QAEXH@Z', 'site_pops': True,
     'args': 'i:0:9',
     # the pool: m_nSelPoolOfficer (+0x744) below m_nPoolOfficers (+0x134c, at most 32), scroll m_nPoolScroll[0]
     # (+0x1330), the faces m_nPoolFace[32] (+0x89c) 0..51
     'gen': 'gen_chain', 'chain': [('this', (0x744,), [0, 3, 7, 1]), ('this', (0x134c,), [1, 5, 12, 2]),
                                   ('this', (0x1330,), [0, 2, 0, 1])] +
                                  [('this', (0x89c + 4 * e,), [(e * 5 + n) % 52 for n in range(4)]) for e in range(32)]},     # (officer pool entry 0..9)
    {'id': 'sh3!CPageBarracks::HitCrew', 'sym': '?HitCrew@CPageBarracks@@QAEHMMH@Z',
     'args': 'f:0:1024,f:0:768,i:0:11'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::HitOfficer', 'sym': '?HitOfficer@CPageBarracks@@QAEH_N@Z'},
    {'id': 'sh3!CPageBarracks::LoadPoolFaces', 'sym': '?LoadPoolFaces@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::Message', 'sym': '?Message@CPageBarracks@@UAEHHII@Z'},
    {'id': 'sh3!CPageBarracks::PlaceCourse', 'sym': '?PlaceCourse@CPageBarracks@@QAEXXZ'},
    # a compartment row (arg 0: 0 .. 11, 0x4132d3 tests 11) and its slots first .. last (args 1, 2; 16 to a row, the
    # index row * 16 + slot at 0x413205), as the 11 callers (0x4385c3 .. ) pass them from the boat's slot tables;
    # edges: a full row, no slot, last before first.  Generated slots ran ~1e9; the buttons' virtual calls pop
    # their own arguments (site_pops: else the stack went astray)
    {'id': 'sh3!CPageBarracks::PlaceCrewSlots', 'sym': '?PlaceCrewSlots@CPageBarracks@@QAEXHHHMMHH_N@Z',
     'gen': 'gen_chain', 'site_pops': True,
     'arg_values': {0: [0, 1, 2, 11, 5, 3, 10, 4], 1: [0, 0, 3, 0, 2, 0, 5, 1], 2: [3, 1, 6, 16, 2, 15, 8, 0]}},
    {'id': 'sh3!CPageBarracks::PlaceQualSlot', 'sym': '?PlaceQualSlot@CPageBarracks@@QAEXH@Z', 'site_pops': True},
    {'id': 'sh3!CPageBarracks::RadioSkill', 'sym': '?RadioSkill@CPageBarracks@@QAEMH@Z'},
    {'id': 'sh3!CPageBarracks::RecoverCrew', 'sym': '?RecoverCrew@CPageBarracks@@QAEXMH@Z',
     'args': 'f:0:5,i:0:11'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::ReloadOfficerFaces', 'sym': '?ReloadOfficerFaces@CPageBarracks@@QAEXXZ'},
    {'id': 'sh3!CPageBarracks::ResetCrewState', 'sym': '?ResetCrewState@CPageBarracks@@QAEXXZ', **HOISTED_GAME},
    {'id': 'sh3!CPageBarracks::ResetCrewStats', 'sym': '?ResetCrewStats@CPageBarracks@@QAEXH@Z',
     'args': 'i:0:120'},     # (crew record 0..120 of g_crew[121], category 0..11 of g_CrewRanges[12])
    {'id': 'sh3!CPageBarracks::SaveScrollOrigin', 'sym': '?SaveScrollOrigin@CPageBarracks@@UAEXXZ',
     # its FindByID (slot 21 of this's fake vtable) returns one fake control, every dword of which points to the
     # control's vtable (as for the constructor); the pops from the call sites
     # (and every other dword of `this' points to that control too: the page's control members)
     'gen': 'gen_chain', 'vtable': 1, 'site_pops': True, 'vobjects': [(4, {})],
     'this_fill': (0x2c50, [P(obj(4))]), 'node_base': 0x40,
     'fixed': [(obj(0), P(obj(1))), (obj(4) + 4, P(obj(4) + 0x400) * 255)],
     'rets': {'indirect:0x%08x' % (obj(1) + 0x800 + 16 * 21): obj(4)}, 'max_insns': 100000},
    {'id': 'sh3!CPageBarracks::SetCampaignMode', 'sym': '?SetCampaignMode@CPageBarracks@@QAEXH@Z',
     'args': 'i:0:3',     # (campaign mode 0..3: g_crewSlotPos[4])
     # (every dword of `this' points to one fake control, whose dwords point to its vtable: the page's controls;
     #  random ones called garbage; the pops from the call sites)
     'gen': 'gen_chain', 'this_fill': (0x2c50, [P(obj(4))]), 'site_pops': True, 'vobjects': [(4, {})], 'n': 8,
     'fixed': [(obj(4) + 4, P(obj(4) + 0x400) * 255)], 'node_base': 0x40,
     # (GetLanguage 0, English: another value leaves the label widths unset, stack left-overs of each image, the
     #  A3-G1-32 case with the fix off)
     'rets': {'imp:utils.dll!?GetLanguage@@YAHH@Z': 0}},
    {'id': 'sh3!CPageBarracks::SetPoolOrigin', 'sym': '?SetPoolOrigin@CPageBarracks@@QAEXMM@Z', 'site_pops': True},
    {'id': 'sh3!CPageBarracks::ShowCategoryInfo', 'sym': '?ShowCategoryInfo@CPageBarracks@@QAEXH_N@Z'},
    {'id': 'sh3!CPageBarracks::ShowCrewDetails', 'sym': '?ShowCrewDetails@CPageBarracks@@QAEXPAUSCrewRec@@H_N1@Z', 'args': 'p,i:0:12,i:0:1,i:0:1', 'gen': 'gen_chain',
     # (the crew record: every dword 1, 5 or 8 (a grade within g_crewExperience, texts of one character);
     #  random bytes made sprintf copy megabytes and the grade index read outside the table)
     'strings': {0: [b'\x01\0\0\0' * 512, b'\x05\0\0\0' * 512, b'\x08\0\0\0' * 512]}, 'site_pops': True},
    {'id': 'sh3!CPageBarracks::ShowCrewPage', 'sym': '?ShowCrewPage@CPageBarracks@@SAXXZ', 'max_insns': 300000, 'n': 3},
    {'id': 'sh3!CPageBarracks::ShowItemGauge', 'sym': '?ShowItemGauge@CPageBarracks@@QAEXMHMMM@Z'},
    {'id': 'sh3!CPageBarracks::ShowPoolEntry', 'sym': '?ShowPoolEntry@CPageBarracks@@QAEXH_N@Z', 'site_pops': True,
     'args': 'i:0:29,i:0:1',
     # the pool tab m_nPoolTab (+0x1350) and its scroll position m_nPoolScroll[tab] (+0x1330)
     'gen': 'gen_chain', 'chain': [('this', (0x1350,), [0, 1, 1, 0]), ('this', (0x1330,), [0, 3, 7, 12]),
                                   ('this', (0x1334,), [2, 0, 9, 5])]},     # (pool entry 0..29)
    {'id': 'sh3!CPageBarracks::ShowWatchCrew', 'sym': '?ShowWatchCrew@CPageBarracks@@QAEX_N0@Z'},
    {'id': 'sh3!CPageBarracks::TickCategory', 'sym': '?TickCategory@CPageBarracks@@QAEXH@Z',
     'args': 'i:0:11', **HOISTED_GAME},     # (category 0..11)
    {'id': 'sh3!CPageBarracks::TickRecovery', 'sym': '?TickRecovery@CPageBarracks@@QAEXH@Z',
     'args': 'i:0:120'},     # (crew record 0..120)
    {'id': 'sh3!CPageBarracks::Train', 'sym': '?Train@CPageBarracks@@QAEXPAUSCrewRec@@HH@Z',
     'run': '?TrainCrew@CPageBarracks@@QAEXH_NHH@Z', 'follow': [(None, '?Train@CPageBarracks@@QAEXPAUSCrewRec@@HH@Z')],
     'args': 'i:0:120'},     # (crew record 0 .. 120 of g_crew[121]; past it 1.4b's and our globals differ)
    {'id': 'sh3!CPageBarracks::TrainItem', 'sym': '?TrainItem@CPageBarracks@@QAEXPAMHH0H@Z',
     'args': 'p,i:0:10,i:0:11,p,i:0:20',
     'args': 'p,i:0:10,i:0:11,p,k:-1', 'known': [r'esp after return: original \+20, new \+24'], 'note': ITEM_PARAM},     # (category 0..11, item slots)
    {'id': 'sh3!CPageBarracks::TrainOfficer', 'sym': '?TrainOfficer@CPageBarracks@@QAEXPAMH00@Z'},
    {'id': 'sh3!CPageBarracks::TrainSkill', 'sym': '?TrainSkill@CPageBarracks@@QAEXPAMH0@Z'},
    {'id': 'sh3!CPageBarracks::UpdateCategoryIcon', 'sym': '?UpdateCategoryIcon@CPageBarracks@@QAEXH@Z',
     'args': 'i:0:11'},     # (category 0..11)
    {'id': 'sh3!CPageBarracks::UpdateCompartment', 'sym': '?UpdateCompartment@CPageBarracks@@QAEXHPAMH0@Z',
     'args': 'i:0:11,p,i:0:11,p',
     # m_nCatItems[12][16] (+0x32d8): per category up to 3 item ids 0..43 (g_gaugeRecord2[44]), the count at [15]
     'gen': 'gen_chain', 'chain': [('this', (0x32d8 + 64 * k + 60,), [0, 1, 3, 2]) for k in range(12)] +
                                  [('this', (0x32d8 + 64 * k + 4 * e,), [(k * 7 + e * 11 + n) % 44 for n in range(4)])
                                   for k in range(12) for e in range(3)]},     # (compartment / category 0..11)
    {'id': 'sh3!CPageBarracks::UpdateCrew', 'sym': '?UpdateCrew@CPageBarracks@@QAEXM@Z'},
    {'id': 'sh3!CPageBarracks::UpdateItem', 'sym': '?UpdateItem@CPageBarracks@@QAEXPAVCSimAttached@@HHPAHHHMJJ@Z',
     'args': 'p,i:0:10,i:0:11,p,i:0:30,k:0,f:0:1,i:0:100000,i:0:100000',
     'known': [r'call \d+ \?TryTrainItem@CPageBarracks@@[A-Z0-9_@]*: 4 vs 5 arguments'], 'note': ITEM_PARAM},     # (item slot, category 0..11)
    {'id': 'sh3!CPageBarracks::UpdateRestMark', 'sym': '?UpdateRestMark@CPageBarracks@@QAEXHM@Z',
     'args': 'i:0:120,f'},     # (crew record 0..120)
    {'id': 'sh3!CPageBarracks::UpdateWatch', 'sym': '?UpdateWatch@CPageBarracks@@QAEXH_N@Z', 'site_pops': True,
     'args': 'i:0:3,i:0:1',
     # CP_BARRACKS_O2_TICK's arguments (CPHooks.h): &m_gameInfo->m_oxygenUsed and m_units->m_nCampaignDay are
     # evaluated before the hook returns `off': two reads, no effect
     'known': [r'\+0x7ec(\]\+0x6c)? by the new only'],
     'note': 'the reads of the community-patch O2 hook\'s arguments (g_pGame->m_sim->m_units->m_nCampaignDay)',
     # input 3: the same two reads, but the generated m_sim (0xd8) makes the emulator name them by another path
     'skip_inputs': [3]},     # (watch mode 0..3)
    {'id': 'sh3!CPageBinocular::Draw', 'sym': '?Draw@CPageBinocular@@UAEXPAX@Z'},
    {'id': 'sh3!CPageBinocular::DrawBearing', 'sym': '?DrawBearing@CPageBinocular@@QAEXPAX@Z', 'site_pops': True},
    {'id': 'sh3!CPageBinocular::DrawTargetMark', 'sym': '?DrawTargetMark@CPageBinocular@@QAEXPAUsCamera@@PAUsUnitContact@@MIHPAVMenuItem@@@Z', 'ova': 0x00475bb0,
     'args': 'p,p,f:1:50,i,i:1:4,k:0',   # (no label: its Draw would be a fake object's random method)
     # (g_pGame->m_cameraManager->Query pops three arguments)
     'gen': 'gen_chain', 'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))], 'fixed': [(obj(5) + 0xe4, P(obj(6)))],
     'vobjects': [(6, {3: 12})], 'code_pops': vpops(6, {3: 12})},
    {'id': 'sh3!CPageCampaign::Message', 'sym': '?Message@CPageCampaign@@UAEHHII@Z'},
    {'id': 'sh3!CPageCaptainLog::Message', 'sym': '?Message@CPageCaptainLog@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerHist::Message', 'sym': '?Message@CPageCareerHist@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerMain::Message', 'sym': '?Message@CPageCareerMain@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerMenu::Action', 'sym': '?Action@CPageCareerMenu@@UAEXM@Z'},
    {'id': 'sh3!CPageCareerMenu::Message', 'sym': '?Message@CPageCareerMenu@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerNew::Message', 'sym': '?Message@CPageCareerNew@@UAEHHII@Z'},
    {'id': 'sh3!CPageCareerNew::ResetAlpha', 'sym': '?ResetAlpha@CPageCareerNew@@UAEXXZ',
     # (as CPageMain::ResetAlpha: the game page's m_title MoveTo pops five arguments, this->Show three)
     'gen': 'gen_chain', 'rets': {'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(2)},
     'fixed': [(obj(2) + 0x108, P(obj(3)))], 'vobjects': [(3, {14: 20})], 'code_pops': vpops(3, {14: 20}),
     'vtable': 1, 'vpops': {13: 12},
     # (input 4: both sides end up executing at address 0, a random method of another fake object)
     'skip_inputs': [4]},
    {'id': 'sh3!CPageCredits::Message', 'sym': '?Message@CPageCredits@@UAEHHII@Z'},
    {'id': 'sh3!CPageDeckgun::Draw', 'sym': '?Draw@CPageDeckgun@@UAEXPAX@Z'},
    # the only caller (0x4789e5) passes 20 marks (arg 7: the loop 0x4780c0 .. 0x478249 runs 21 times), 100 m apart
    # (arg 8), 500 m labels (arg 9); edges: 0, 1, 21 marks, none (-1), other steps.  A generated count never ended
    {'id': 'sh3!CPageDeckgun::DrawRangeScale', 'sym': '?DrawRangeScale@CPageDeckgun@@QAEXPAUsCamera@@MHMMMMHHHMMMM@Z',
     # the page's zoom (+0x108) at 2 or more, the zoomed sight (0x477fbc: below 2 nothing is drawn); 1 (the
     # constructor's) and 1.9 in two; the label calls pop their own arguments (site_pops: else the stack went
     # astray at the first label)
     'gen': 'gen_chain', 'ecx': 'k:%d' % obj(0), 'site_pops': True,
     'fixed_k': [(obj(0) + 0x108, [fbytes(v) for v in (2.0, 4.0, 2.0, 1.0, 2.0, 2.5, 6.0, 1.9)])],
     'arg_values': {7: [20, 20, 0, 1, 20, 21, 20, -1], 8: [100, 100, 100, 100, 50, 100, 200, 100],
                                       9: [500, 500, 500, 500, 500, 500, 1000, 500]}},
    {'id': 'sh3!CPageEffects::Action', 'sym': '?Action@CPageEffects@@UAEXM@Z'},
    {'id': 'sh3!CPageEffects::OnHit', 'sym': '?OnHit@CPageEffects@@UAE_NPAUSRayHit@@@Z', 'site_pops': True},
    {'id': 'sh3!CPageEffects::OnOpen', 'sym': '?OnOpen@CPageEffects@@UAEXXZ'},
    {'id': 'sh3!CPageEventCamera::Action', 'sym': '?Action@CPageEventCamera@@UAEXM@Z'},
    {'id': 'sh3!CPageEventCamera::SaveScrollOrigin', 'sym': '?SaveScrollOrigin@CPageEventCamera@@UAEXXZ',
     # (this->FindChild (slot 21) pops three arguments; the scroll origin goes through Mod_MenuIniW / H, whose float
     #  argument rounds the x87 intermediate: 1 ulp, codegen)
     'gen': 'gen_chain', 'vtable': 1, 'vpops': {21: 12}, 'site_pops': True, 'ftol': 1e-6,
     # (inputs 1, 4: m_origin.y = y / h + (ry - y) / h cancels to ~1e-16 there, which amplifies that 1-ulp
     #  rounding of (ry - y) to a different result; codegen, not compared)
     'skip_inputs': [1, 4]},
    {'id': 'sh3!CPageFore::Message', 'sym': '?Message@CPageFore@@UAEHHII@Z'},
    {'id': 'sh3!CPageFore::ResetAlpha', 'sym': '?ResetAlpha@CPageFore@@UAEXXZ',
     # (input 1: both sides end up executing at address 0, a random method of another fake object)
     'skip_inputs': [1]},
    {'id': 'sh3!CPageGame::Action', 'sym': '?Action@CPageGame@@UAEXM@Z'},
    {'id': 'sh3!CPageGameplaySettings::Message', 'sym': '?Message@CPageGameplaySettings@@UAEHHII@Z'},
    {'id': 'sh3!CPageLayout::Action', 'sym': '?Action@CPageLayout@@UAEXM@Z'},
    {'id': 'sh3!CPageLayout::Draw', 'sym': '?Draw@CPageLayout@@UAEXPAX@Z'},
    {'id': 'sh3!CPageLayout::HitButton', 'sym': '?HitButton@CPageLayout@@QAEIMM@Z',
     # (FindByID, slot 21 of this's fake vtable, returns a fake button whose GetAbsPos is slot 15; random vtables
     #  faulted on both sides)
     'gen': 'gen_chain', 'args': 'f:0:1024,f:0:768', 'vtable': 1, 'vpops': {21: 12},
     'vobjects': [(4, {15: 8})], 'code_pops': vpops(4, {15: 8}),
     'rets': {'indirect:0x%08x' % (obj(1) + 0x800 + 16 * 21): obj(4)}},
    {'id': 'sh3!CPageLayout::ShowHint', 'sym': '?ShowHint@CPageLayout@@QAEXH@Z',
     # (the empty text "" it sets: 1.4b's copy at 0x51da7c, too short to be paired by its bytes)
     'names': [(0x51da7c, '??_C@_00CNPNBAHC@?$AA@')],
     # (FindByID, slot 21 of this's fake vtable, returns a fake control whose dwords point to its vtable: the
     #  text sub-object at +0x3c, SetText slot 3; a random one's unknown pops shifted the stack)
     'gen': 'gen_chain', 'args': 'i:-1:40', 'vtable': 1, 'vpops': {21: 12},
     'vobjects': [(4, {3: 4})], 'code_pops': vpops(4, {3: 4}), 'fixed': [(obj(4) + 4, P(obj(4) + 0x400) * 255)],
     'rets': {'indirect:0x%08x' % (obj(1) + 0x800 + 16 * 21): obj(4)}},
    {'id': 'sh3!CPageLayout::UpdateClock', 'sym': '?UpdateClock@CPageLayout@@QAEX_N@Z'},
    {'id': 'sh3!CPageLayout::UpdateCrewGroups', 'sym': '?UpdateCrewGroups@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLayout::UpdateCursor', 'sym': '?UpdateCursor@CPageLayout@@QAEXXZ'},
    {'id': 'sh3!CPageLayout::UpdateDials', 'sym': '?UpdateDials@CPageLayout@@QAEXM@Z',
     # bound (+0x110); every other dword of `this' points to one fake control (dwords to its vtable: SetText slot 3
     # of the text sub-object); g_pGuiDials a page of random dial values; the time compression manager a fake
     # (IsLimited slot 8).  (Random members chased pointers through hundreds of pages: 285 s.)
     'gen': 'gen_chain', 'site_pops': True, 'this_fill': (0x800, [P(obj(4))]), 'node_base': 0x40,
     'vobjects': [(4, {3: 4}), (5, {8: 0})], 'code_pops': {**vpops(4, {3: 4}), **vpops(5, {8: 0})},
     'fixed': [(obj(0) + 0x110, b'\x01'), (obj(4) + 4, P(obj(4) + 0x400) * 255)],
     'data': [(0x5543dc, '?g_pGuiDials@@3PAUCGuiDials@@A', P(obj(6)))],
     'rets': {'imp:utils.dll!?GetTimeComprManager@@YAPAVITimeComprManager@@XZ': obj(5)}},
    {'id': 'sh3!CPageLayout::UpdateFlash', 'sym': '?UpdateFlash@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLayout::UpdateZoomMarks', 'sym': '?UpdateZoomMarks@CPageLayout@@QAEXM@Z'},
    {'id': 'sh3!CPageLoadCareer::Message', 'sym': '?Message@CPageLoadCareer@@UAEHHII@Z'},
    {'id': 'sh3!CPageLoadInMission::Message', 'sym': '?Message@CPageLoadInMission@@UAEHHII@Z'},
    {'id': 'sh3!CPageLoadMenu::UpdateBar', 'sym': '?UpdateBar@CPageLoadMenu@@QAE_NXZ'},
    {'id': 'sh3!CPageLogs::Message', 'sym': '?Message@CPageLogs@@UAEHHII@Z'},
    {'id': 'sh3!CPageMain::ResetAlpha', 'sym': '?ResetAlpha@CPageMain@@UAEXXZ',
     # a player name set: with g_PlayerName empty ours copies string 0x60 through StabCopy with a NULL test
     # (SH3B-52, made unconditional by cleanup C9b: two MenuStr calls, at most 0x30 characters) where 1.4b
     # strcpy'd it; that deliberate change is not compared here
     'gen': 'gen_chain', 'data': [(0x5f5f60, '?g_PlayerName@@3PADA', b'Kaleun\0')],
     # the game page FindByID returns: obj(2), its m_title (+0x108) obj(3), a MenuItem whose MoveTo (slot 14)
     # pops five arguments
     'rets': {'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(2)},
     'fixed': [(obj(2) + 0x108, P(obj(3)))], 'vobjects': [(3, {14: 20})], 'code_pops': vpops(3, {14: 20}),
     'vtable': 1, 'vpops': {13: 12}},     # (this: Show(bool, int, bool), slot 13)
    {'id': 'sh3!CPageMessage::CPageMessage', 'sym': '??0CPageMessage@@QAE@PAVMenuItem@@PBD@Z', 'site_pops': True,
     # (SH3B-41: m_stabLabels, +0x130, a member only ours has, set to 0)
     'gen': 'gen_chain', 'this_bytes': [(0x130, '00000000')], 'own_reads': [(obj(0) + 0x130, obj(0) + 0x134)],
     # (1.4b's CPageMessage vtables after the IBaseObject one are unnamed: MenuText +0x3c, MenuMaterials +0x28)
     'names': [(0x520728, '??_7CPageMessage@@6BMenuText@@@'), (0x520744, '??_7CPageMessage@@6BMenuMaterials@@@')]},
    {'id': 'sh3!CPageMissionOrder::DrawObjectiveStates', 'sym': '?DrawObjectiveStates@CPageMissionOrder@@QAEHHPAX@Z',
     **MO_OBJECTIVES},
    {'id': 'sh3!CPageMissionOrder::DrawObjectives', 'sym': '?DrawObjectives@CPageMissionOrder@@QAEHHPAX@Z',
     **MO_OBJECTIVES},
    {'id': 'sh3!CPageMissionOrder::DrawOrders', 'sym': '?DrawOrders@CPageMissionOrder@@QAEHHPAX@Z',
     # the mission (g_pGame +0xd8 +0x7ec) with its patrol grid's name; the menu strings one `%s' format
     'args': 'i:0:20,p', 'gen': 'gen_chain', 'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x7ec, P(obj(7))), (obj(7) + 0x64, P(obj(7) + 0x200)),
               (obj(7) + 0x200, b'AN 54\0'), (obj(7) + 0x300, b'Grid %s\0')] + MO_TEXT_FONTS,
     'rets': {'?GetString@CMenuStrings@@UAEPADH@Z': obj(7) + 0x300}, **MO_TEXTS},
    {'id': 'sh3!CPageMuseum::Message', 'sym': '?Message@CPageMuseum@@UAEHHII@Z'},
    # the museum's mission (g_pGame +0xd8 +0x7e4) with 0 .. 30 units (+0x27b0 / +0x27b4, searched for the shown one
    # at 0x467c00 .. 0x467c3c: +0x60 0 and +0xb6 1), the shown one last, first or missing.  A generated count
    # searched ~1e9 units.  The copy CUnit(template) makes (0x467d54, a stub: given as obj(58)) with 0 .. 3
    # waypoints (+0x28 / +0x2c, each given the speed at 0x467ea0; a generated count wrote ~1e9)
    {'id': 'sh3!CPageMuseum::ShowUnit', 'sym': '?ShowUnit@CPageMuseum@@QAEXXZ', 'gen': 'gen_chain', 'site_pops': True,
     'data': [(0x5449b0, '?g_pGame@@3PAVCGame@@A', P(obj(5)))],
     'fixed': [(obj(5) + 0xd8, P(obj(6))), (obj(6) + 0x7e4, P(obj(8))), (obj(8) + 0x27b0, P(obj(9))),
               (obj(9), b''.join(P(obj(60) + 0x100 * i) for i in range(30)))],
     'fixed_k': [(obj(8) + 0x27b4, [P(n) for n, _ in MUSEUM_UNITS])] +
     [(obj(60) + 0x100 * i + 0x60, [P(0 if i == w else 1) for _, w in MUSEUM_UNITS]) for i in range(30)] +
     [(obj(60) + 0x100 * i + 0xb6, [b'\1' if i == w else b'\0' for _, w in MUSEUM_UNITS]) for i in range(30)] +
     [(obj(58) + 0x28, [P(obj(59)) + P(k % 4) for k in range(8)])],
     'rets': {'imp:simdata.dll!??0CUnit@@QAE@PAV0@@Z': obj(58)}},
    {'id': 'sh3!CPageMuseum::UpdateCursor', 'sym': '?UpdateCursor@CPageMuseum@@QAEXXZ'},
    {'id': 'sh3!CPageNavalAcademy::Message', 'sym': '?Message@CPageNavalAcademy@@UAEHHII@Z'},
    # its virtual calls pop their own arguments (site_pops): without, inputs 1 and 3 ran into generated code
    {'id': 'sh3!CPageNavigationMap::UpdateTips', 'sym': '?UpdateTips@CPageNavigationMap@@QAE_NMMM@Z', 'site_pops': True},
    {'id': 'sh3!CPageNetSync::Action', 'sym': '?Action@CPageNetSync@@UAEXM@Z'},
]
