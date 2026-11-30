"""p11game.py: building blocks of package P11's Sound.act game-code harnesses.

* hand-made vftables whose slots are distinct generated stub addresses with the REAL callee pops (generated
  vftables give unknown pops: P1 / P2 lesson): the game classes' from the original's vftables (vtpops.py), the
  DirectSound / KS COM interfaces from dsound.h's method lists (stdcall, `this` included);
* fuzz(): `this` at THIS with listed members varied (one random value per member and variant, seeded), the
  other bytes generated; run through p11lib.run_set (both x87 precisions)."""
import random
import struct

import p11lib as L

THIS = 0x20000000
VT_BASE = 0x21000000          # vftables
STUBS = 0x22000000            # their slot targets (16 bytes apart, 0x1000 per table)

POPS = {
    # COM (dsound.h), `this` included
    'IDirectSoundBuffer': [12, 4, 4, 8, 12, 16, 8, 8, 8, 8, 12, 32, 16, 8, 8, 8, 8, 8, 4, 20, 4, 16, 16, 20],
    'IDirectSound3DBuffer': [12, 4, 4, 8, 12, 8, 8, 8, 8, 8, 8, 8, 12, 16, 20, 12, 12, 12, 12, 20, 20],
    'IDirectSound3DListener': [12, 4, 4, 8, 8, 8, 8, 8, 8, 8, 12, 8, 12, 32, 20, 12, 20],
    'IKsPropertySet': [12, 4, 4, 32, 28, 16],
    'IDirectSound8': [12, 4, 4, 16, 8, 12, 8, 12, 4, 8, 12, 12],
    # game classes (the original's vftables: vtpops.py)
    'CSoundFile': [4, 4, 0, 4, 0, 8],
}
_tables = {}

# callee pops of the engine imports in the game vftables (thiscall: the stack arguments' bytes)
IMPORT_POPS = {'SweepSubObjects': 8, 'Load': 8, 'GetData': 8, 'DeleteMe': 0, 'Reset': 0, 'Stop': 0, 'Assign': 12,
               'GetClassID': 0, 'IsKindOf': 4, 'Message': 12, 'Clone': 0, 'GetRuntimeClass': 0, 'Action': 4,
               'AfterRender': 12, 'GetInfo': 0, 'GetType': 0, 'GetAddr': 8, 'LoadValue': 16, 'StoreValue': 12,
               'Find': 16, 'GetElemAddr': 12, 'GetCountAddr': 8, '_purecall': 0}
# the property.dll CRuntimeProps / sRuntimeClass overloads take the instance first
IMPORT_POPS_CLS = {('Load', 'CRuntimeProps'): 12, ('GetData', 'CRuntimeProps'): 12, ('Load', 'sRuntimeClass'): 12,
                   ('GetData', 'sRuntimeClass'): 12}


def class_pops(va, n):
    """The callee pops of the original's vftable at va (n slots): Sound.act code by its `ret n`, imports by
    name."""
    import vtpops
    out = []
    for t, p in vtpops.pops(va, n):
        if isinstance(p, tuple):
            name = p[1][1] or ''
            meth, cls = name[1:].split('@')[:2] if name.startswith('?') else (name, '')
            p = IMPORT_POPS_CLS.get((meth, cls), IMPORT_POPS.get(meth))
            if p is None:
                raise KeyError(name)
        out.append(p)
    return out


CLASS_VT = {'CPlaylist': (0x1001e7a0, 14), 'SdPlaylist': (0x1001e970, 18), 'SMicrophone': (0x1001ea6c, 14),
            'SoundSourceCtl': (0x1001f0c0, 28), 'SoundList': (0x1001ed78, 21), 'SoundMgr': (0x1001ee60, 21),
            'SoundInfoProp': (0x1001e28c, 6), 'SSourceData': (0x1001e290, 5)}


def add_class(name):
    if name not in POPS:
        POPS[name] = class_pops(*CLASS_VT[name])


def vt(kind):
    """(vftable address, --mem / --pop args) of the hand-made vftable of `kind` (one per kind)."""
    if kind not in _tables:
        i = len(_tables)
        va = VT_BASE + 0x1000 * i
        pops = POPS[kind]
        tgt = [STUBS + 0x1000 * i + 0x10 * k for k in range(len(pops))]
        args = ['--mem', '%08x=%s' % (va, b''.join(struct.pack('<I', t) for t in tgt).hex())]
        for t, p in zip(tgt, pops):
            args += ['--pop', '%08x=%d' % (t, p)]
        _tables[kind] = (va, tgt, args)
    return _tables[kind][0], _tables[kind][2]


def slot(kind, k):
    """The stub address of slot k of kind's vftable (for --ret-of indirect:0x...)."""
    vt(kind)
    return _tables[kind][1][k]


def obj(addr, kind, fields=()):
    """--mem for an object at addr: its vptr -> kind's vftable, then (offset, hexbytes) fields."""
    va, a = vt(kind)
    out = list(a) + ['--mem', '%08x=%s' % (addr, struct.pack('<I', va).hex())]
    for off, h in fields:
        out += ['--mem', '%08x=%s' % (addr + off, h)]
    return out


def enc(kind, v):
    if kind == 'f':
        return struct.pack('<f', v).hex()
    if kind == 'b':
        return struct.pack('<B', v & 0xff).hex()
    if kind == 'h':
        return struct.pack('<H', v & 0xffff).hex()
    return struct.pack('<I', v & 0xffffffff).hex()


def fuzz(log, func, members=(), n=40, seed=1, common=(), cases=2, args=None, fpcws=('0x037f', '0x027f', '0x007f'),
         extra_choice=None, this=THIS):
    """members: [(offset, kind 'i'|'b'|'h'|'f', [values or None = generated])]; args: a fixed --args spec, a
    list of specs (one chosen per variant) or a callable(rng); extra_choice: [[args...], ...] lists, one chosen
    per variant (e.g. which COM return value is forced)."""
    rng = random.Random(seed)
    variants = []
    for k in range(n):
        v = ['--reg', 'ecx=0x%08x' % this]
        for off, kind, vals in members:
            x = rng.choice(vals)
            if x is not None:
                v += ['--mem', '%08x=%s' % (this + off, enc(kind, x))]
        if args:
            a = args(rng) if callable(args) else (rng.choice(args) if isinstance(args, list) else args)
            v += ['--args', a]
        for group in (extra_choice or ()):
            v += list(rng.choice(group))
        variants.append(v)
    return L.run_set('sound', L.P2_OUT + '/log/' + log, func, variants, common=list(common), cases=cases,
                     fpcws=fpcws)
