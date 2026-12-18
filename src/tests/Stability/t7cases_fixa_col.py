r"""t7cases_fixa_col.py: emulator cases (run_t7_fixa.py) of fix_a's COL entries (SH3Collisions, SH3Controllers, EnvSim
effects, Particles, property, anim, EffectManagers): category A, run_t7.py's shape (off = 1.4b with Enabled=0, Enabled=1
on normal inputs = 1.4b, the trigger input of the FIX_STATUS row: no fault and the documented fallback).

Objects are faked with obj(n) overlays (offsets from our headers, named in each helper); the calls that fetch other
objects are stubbed (emucheck.RET_OF) or point into fake vtables (t7cases.fake_vtable / slot)."""
import struct

from t7emu import obj, fbytes, ibytes, wint, wfloat, written
from t7cases import P, regs, returned, st0, f32_, fake_vtable, slot, a_normal
from t7cases_fixa import args, with_rets, no_writes, NOARGS


def trig(items):
    """[(description, regs, args, overlays, check(ours, 1.4b)[, rets[, data]])]: a_trigger with stub return values
    (emucheck.RET_OF) and image data (pair.data) per item."""
    def run(pair, f):
        import emucheck
        out = []
        for it in items(pair) if callable(items) else items:
            desc, rg, a, ov, check = it[:5]
            rets = it[5] if len(it) > 5 else {}
            pair.data = it[6] if len(it) > 6 else ()
            emucheck.RET_OF.update(rets)
            try:
                ro = pair.run_orig(f, rg, a, ov)
                rn = pair.run_new(f, rg, a, ov, (), True)
            finally:
                for n in rets:
                    emucheck.RET_OF.pop(n, None)
                pair.data = ()
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), bool(check(rn, ro))))
        return out
    return run


def faults(r):
    return r['outcome'] != 'return'


def wrote_any(r, lo, hi):
    return any(lo <= a < hi for a in r['writes'])


# =========================================================================== SH3Controllers: BirdCtrl
MSG_ORIGIN_SHIFT = 0x4A342CBD


def _bird_msg(birds=True):
    """BirdCtrl::Message(MSG_ORIGIN_SHIFT, 0, d): m_pBirdObj[10] +0x4A0, m_Goal +0x4C8, m_Home +0x52C; sObject local.t."""
    this = obj(0)
    ov = {this + 0x4a0: b''.join(P(obj(2 + i) if birds else 0) for i in range(10)),
          obj(1): fbytes(1.5, -2.0, 0.25)}
    return regs(ecx=this), args(MSG_ORIGIN_SHIFT, 0, obj(1)), ov


CASES = [
    {'name': 'BirdCtrl::Message', 'image': 'sh3controllers', 'ova': 0x100013a0, 'sym': '?Message@BirdCtrl@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['COL-51'], 'entry': 'COL-51',
     'off': lambda: [_bird_msg(), (regs(ecx=obj(0)), args(5, 0, 0), {})],
     'trigger': trig([('no Pescarus model (every bird NULL): the origin shift moves home and goal, no fault',
                       *_bird_msg(False), lambda rn, ro: returned(rn) and wrote_any(rn, obj(0) + 0x4c8, obj(0) + 0x4d4)
                       and wrote_any(rn, obj(0) + 0x52c, obj(0) + 0x538))]),
     'partial': 'Message (the copy constructor / SyncPositions zeroing of m_pBirdObj is COL-52)',
     'fix_spec': 'trigger: MSG_ORIGIN_SHIFT with NULL birds shifts m_Home / m_Goal only'},
]


def called(r, part):
    return any(any(part in n for n in c['callee']) for c in r['calls'])


def vcalled(r, vt):
    """a call through the fake vtable at vt (fake_vtable)"""
    return any(any(n.startswith('indirect:') and vt + 0x800 <= int(n[9:], 16) < vt + 0x1000 for n in c['callee'])
               for c in r['calls'])


def call_args(r, part):
    return [c['args'] for c in r['calls'] if any(part in n for n in c['callee'])]


# =========================================================================== SH3Controllers: FadeObject
def _fade(time, left, started, deleteme=1, parent=True):
    """FadeObject: target +0x2C (sObject: parent +0x2C, objFlags +0xAE), m_fTime +0x40, m_bDeleteMe +0x44,
    m_fLeft +0x48, m_bStarted +0x4C."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x40: fbytes(time) + bytes([deleteme, 0, 0, 0]) + fbytes(left) +
          bytes([started, 0, 0, 0]), o + 0x2c: P(obj(2) if parent else 0), o + 0xac: bytes(4), o: P(obj(5)),
          obj(2): P(obj(6))}
    ov.update(fake_vtable(obj(5)))
    ov.update(fake_vtable(obj(6)))
    return regs(ecx=this), args(f32_(0.25)), ov


FADE_OK = [(0.5, 0.0, 0), (0.5, 0.4, 1), (0.5, 0.1, 1), (0.5, 0.1, 1, 0), (0.5, 0.2, 1, 1, False)]


def _fade_before(time, left):
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x40: fbytes(time) + bytes(4) + fbytes(left), o + 0xb1: bytes([1])}
    return regs(ecx=this), args(obj(3), obj(4), 1), ov


CASES += [
    {'name': 'FadeObject::Action', 'image': 'sh3controllers', 'ova': 0x10007470, 'sym': '?Action@FadeObject@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-90', 'COL-76'], 'entry': 'COL-90',
     'off': lambda: [_fade(*s) for s in FADE_OK],
     'trigger': trig([
         ('Time 0 (not started): the fade ends at once, the object is removed from its parent (1.4b: never ends)',
          *_fade(0.0, -1.0, 0), lambda rn, ro: returned(rn) and vcalled(rn, obj(6)) and not vcalled(ro, obj(6))),
         ('a parentless object at the end of its fade: the deferred delete flags 0x18, no DeleteMe inside its own '
          'controller loop', *_fade(0.5, 0.1, 1, 1, False),
          lambda rn, ro: returned(rn) and (written(rn, obj(1) + 0xae, 1) or b'\0')[0] & 0x18 == 0x18 and
          not vcalled(rn, obj(5)) and vcalled(ro, obj(5)))]),
     'normal': lambda: [_fade(*s) for s in FADE_OK if not (len(s) > 4 and not s[4])],
     'fix_spec': 'trigger: Time 0 ends the fade at once (COL-90); a parentless object gets the deferred delete flags '
                 'instead of DeleteMe (COL-76)'},
    {'name': 'FadeObject::BeforeRender', 'image': 'sh3controllers', 'ova': 0x100074f0,
     'sym': '?BeforeRender@FadeObject@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-90'], 'entry': 'COL-90', 'off': lambda: [_fade_before(0.5, 0.25), _fade_before(2.0, 1.5)],
     'trigger': trig([('Time 0: the transparency factor 0 (1.4b: 0/0 = NaN)', *_fade_before(0.0, 0.0),
                       lambda rn, ro: returned(rn) and
                       call_args(rn, 'SetGlobalTransparencyFactor')[:1] == [[0] + call_args(rn, 'SetGlobalTransparencyFactor')[0][1:]])]),
     'fix_spec': 'trigger: Time 0 gives the factor 0, not 0/0'},
]


# =========================================================================== SH3Controllers: WaterInteraction
def _water(parent=True, clone=True, lasty=1.0, worldy=-2.0, create=True, deleteme=0, anc9=True):
    """WaterInteraction::Action: target +0x2C (sObject obj(1): parent +0x2C, local +0x38 (t +0x24, flag +0x30),
    world +0x6C, renderControllers +0xA0); m_pCreateObject +0x40 (obj(3): fake vtable obj(4), Clone answers obj(5) or 0),
    m_fLastY +0x44, m_fDepth +0x48, m_bStopAllParticles +0x4C, m_bWorldLink +0x4D, m_bDeleteMe +0x4E.
    The parent obj(2) (fake vtable obj(6): IsKindOf answers anc9); the clone obj(5) (fake vtable obj(7))."""
    this, o, par, co, cl = obj(0), obj(1), obj(2), obj(3), obj(5)
    ov = {this + 0x2c: P(o), this + 0x40: P(co if create else 0) + fbytes(lasty, 0.0) + bytes([0, 1, deleteme, 0]),
          o + 0x2c: P(par if parent else 0), o + 0x38 + 0x30: bytes([0]), o + 0x6c + 0x24: fbytes(0.0, worldy, 0.0),
          o + 0xa0: P(0), par: P(obj(6)), par + 0x2c: P(0), par + 0x6c + 0x30: bytes([0]), co: P(obj(4)),
          cl: P(obj(7)), cl + 0x2c: P(par)}
    for v in (4, 6, 7):
        ov.update(fake_vtable(obj(v)))
    rets = {slot(obj(4), i): (cl if clone else 0) for i in range(24)}
    rets.update({slot(obj(6), i): (1 if anc9 else 0) for i in range(24)})
    rets.update({slot(obj(7), i): 0 for i in range(24)})
    return regs(ecx=this), args(f32_(0.1)), ov, rets


WATER_OK = [dict(), dict(lasty=-1.0), dict(worldy=3.0), dict(create=False, deleteme=1), dict(deleteme=1)]


def _water_cases():
    return [_water(**k) for k in WATER_OK]


# =========================================================================== SH3Controllers: ShellCounter
def _shell(root=True, unit=0, report=0, running=1, link=True, target=0x4321, player=0x777):
    """ShellCounter::Action: m_pRoot +0x40 (CGameSim obj(1): m_player +0x7F8, m_gameInfo +0x83C -> CGameInfo whose
    m_reportState +0x1FEA58 is obj(9)), m_pUnit +0x44, m_nUnitId +0x48; target +0x2C. HFindByID (a stub) answers the
    CSimAmmo obj(5) (running +0x3C, m_Link.m_pTarget +0x84; fake vtable obj(6): IsKindOf 0) for the shell and, for
    the firing unit's commander, obj(5) again (m_pContacts +0xE8 = 0: no point)."""
    this, rt, gi, ctl, u = obj(0), obj(1), obj(9) - 0x1fea58, obj(5), obj(7)
    ov = {this: P(obj(8)), this + 0x2c: P(obj(4)), this + 0x40: P(rt if root else 0) + P(unit) + P(0),
          rt + 0x7f8: P(player), rt + 0x83c: P(gi), obj(9): P(report),
          ctl: P(obj(6)), ctl + 0x3c: bytes([running, 0, 0, 0]), ctl + 0x84: P(u if link else 0), ctl + 0xe8: P(0),
          u + 0x2c: P(target)}
    ov.update(fake_vtable(obj(6)))
    ov.update(fake_vtable(obj(8)))
    rets = {slot(obj(6), i): 0 for i in range(24)}
    rets.update({slot(obj(8), i): 0 for i in range(24)})
    rets['imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z'] = ctl
    return regs(ecx=this), args(f32_(0.1)), ov, rets


SHELL_OK = [dict(root=False), dict(unit=0x1234), dict(report=0x4e), dict(running=0), dict(link=False)]


# =========================================================================== SH3Controllers: MeshAnimation
def _mesh(shared, src=True, faces=True, verts=True, normals=True, drawlist=True):
    """MeshAnimation::Action: target +0x2C (sObject obj(1): geometry +0x28 -> sGeometry obj(2): numVertices +0x28,
    numFaces +0x2C, vertices +0x38, normals +0x3C, faces +0x44, source +0x98, drawList +0xA0, sharedFlags +0xA6;
    the source obj(3))."""
    this, o, g, s = obj(0), obj(1), obj(2), obj(3)
    ov = {this + 0x2c: P(o), o + 0x28: P(g), g + 0x28: P(3) + P(1), g + 0x98: P(s if src else 0),
          g + 0xa0: P(obj(6) if drawlist else 0), g + 0xa6: bytes([shared]), g + 0x24: P(0), o + 0xb0: bytes([0]),
          s + 0x38: P(obj(4) if verts else 0) + P(obj(5) if normals else 0), s + 0x44: P(obj(7) if faces else 0)}
    return regs(ecx=this), args(f32_(0.1)), ov


CASES += [
    {'name': 'WaterInteraction::Action', 'image': 'sh3controllers', 'ova': 0x10012ef0,
     'sym': '?Action@WaterInteraction@@UAEXM@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-77'], 'entry': 'COL-77',
     'pops': {obj(6) + 0x800 + 16 * i: 4 for i in range(24)},     # (IsKindOf(id): thiscall, ret 4)
     'off': _water_cases,
     'trigger': trig([
         ('a parentless object: returns (1.4b reads parent->world)', *_water(parent=False)[:3],
          lambda rn, ro: returned(rn) and not rn['calls'], _water(parent=False)[3]),
         ('Clone() returns NULL at a crossing: no clone work, no fault', *_water(clone=False)[:3],
          lambda rn, ro: returned(rn), _water(clone=False)[3]),
         ('no kind-9 ancestor (WorldLink walks to the root): the clone goes under the object\'s own parent',
          *_water(anc9=False)[:3], lambda rn, ro: returned(rn) and call_args(rn, 'ChangeParent')[0][0] == obj(2) and call_args(ro, 'ChangeParent')[0][0] == 0,
          _water(anc9=False)[3])]),
     'fix_spec': 'trigger: a parentless object returns; a NULL clone is skipped; without a kind-9 ancestor the clone '
                 'is parented to the object\'s parent'},
    {'name': 'ShellCounter::Action', 'image': 'sh3controllers', 'ova': 0x10010320, 'sym': '?Action@ShellCounter@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-92'], 'entry': 'COL-92',
     'pops': {obj(6) + 0x800 + 16 * i: 4 for i in range(24)},     # (IsKindOf(id))
     'off': lambda: [_shell(**k) for k in SHELL_OK],
     'trigger': trig([('a shell of another unit (not counted): m_nUnitId 0, so the destructor does not decrement '
                       '(1.4b keeps the unit id)', *_shell()[:3],
                       lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x48) == 0 and wint(ro, obj(0) + 0x48) == 0x4321,
                       _shell()[3])]),
     'note': 'normal inputs: the paths that return before the count; a shell of a non-player unit takes the fix by '
             'design (m_nUnitId 0 instead of the unit id)',
     'fix_spec': 'trigger: an uncounted shell leaves m_nUnitId 0'},
    {'name': 'MeshAnimation::Action', 'image': 'sh3controllers', 'ova': 0x1000b480, 'sym': '?Action@MeshAnimation@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-73'], 'entry': 'COL-73',
     'off': a_normal([_mesh(1), (regs(ecx=obj(0)), args(f32_(0.1)), {obj(0) + 0x2c: P(obj(1)), obj(1) + 0x28: P(0)})]),
     'trigger': trig([('a clone whose source has no %s: returns before the private copy (1.4b memcpy from NULL)' % w,
                       *_mesh(0, **{k: False}), lambda rn, ro: returned(rn) and no_writes(rn, obj(2), obj(2) + 0x100))
                      for w, k in (('faces', 'faces'), ('vertices', 'verts'), ('normals', 'normals'))] +
                     [('a clone without a source: returns', *_mesh(0, src=False),
                       lambda rn, ro: returned(rn) and no_writes(rn, obj(2), obj(2) + 0x100))]),
     'partial': 'Action\'s guard (ComputeNormals\' normals / faces / faceIndices test not run)',
     'fix_spec': 'trigger: a clone whose source lacks faces / vertices / normals returns'},
]


def orig_mem_operands(pair, ova, n=0x400):
    """The absolute memory operands ([imm32]) of the ORIGINAL function at ova, in order (a static's address)."""
    import capstone
    o = pair.orig
    b = o.image_bytes[ova - o.lo:ova - o.lo + min(n, o.extent(ova) - ova)]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for i in md.disasm(b, ova):
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                out.append(op.mem.disp & 0xffffffff)
    return out


def static_data(pair, ova, sym, value, ko, kn):
    """Image data for a static the function reads (e.g. a file-scope pointer): the ko-th absolute memory operand of
    the original function ova and the kn-th of our sym (build/fixa/ops.py lists them):
    [(original address, our address, value)]."""
    return [(orig_mem_operands(pair, ova)[ko], pair.mem_operands(sym)[kn], value)]


# =========================================================================== SH3Controllers: COL-79's guards
def _clip(target=True, geom=True, init=1):
    """ClipPlane::Action: target +0x2C (sObject obj(1): geometry +0x28), m_bInit +0x51."""
    this, o = obj(0), obj(1)
    return regs(ecx=this), args(f32_(0.1)), {this + 0x2c: P(o if target else 0), this + 0x51: bytes([init]),
                                              o + 0x28: P(obj(2) if geom else 0)}


def _ilight(env=True, id0=0, id1=0):
    """InteriorLight::Action: m_pEnv +0x40 (CGameSim obj(1): ID[0] +0x0C, ID[1] +0x10)."""
    this, e = obj(0), obj(1)
    return regs(ecx=this), args(f32_(0.1)), {this + 0x40: P(e if env else 0), e + 0x0c: P(id0) + P(id1)}


def _city(night, day, owner=True, child=True):
    """CityLights::Action: target +0x2C (sMaterial obj(1): used +0xA6), m_pOwner +0x40 (sObject obj(2): child
    +0x30 obj(3)), m_Light +0x44 (sAutoPointer: Get answers 0 then the light 0), m_fNight +0x70, m_fDay +0x74,
    m_fScale +0x78."""
    this, mat = obj(0), obj(1)
    ov = {this + 0x2c: P(mat), mat + 0xa6: bytes([1]), this + 0x40: P(obj(2) if owner else 0),
          obj(2) + 0x30: P(obj(3) if child else 0), this + 0x70: fbytes(night, day, 0.0), this + 0x44: P(obj(8)),
          obj(8): P(0)}
    rets = {'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ': 0,
            'imp:kernel.dll!?HFindByID@sObject@@QAEPAUsRuntimeInstance@@IIEH@Z': 0}
    return regs(ecx=this), args(f32_(0.1)), ov, rets


def _city_off():
    rg, a, ov, rets = _city(0.8, 0.2)
    ov[obj(1) + 0xa6] = bytes([0])
    return rg, a, ov, rets


def _hull(pair, state=True, hull=True, a=b'50\0'):
    """HullIntegrity::Execute(owner, args): s_pDamageState (a file static: the first absolute operand) -> IDamageState
    obj(1): m_pHull +0x4C -> SHullState obj(2): m_fMax +0xB4, m_fCurrent +0xB8."""
    ov = {obj(1) + 0x4c: P(obj(2) if hull else 0), obj(2) + 0xb4: fbytes(100.0, 40.0), obj(3): a}
    data = static_data(pair, 0x10003c50, '?Execute@HullIntegrity@@UAE_NPAXPAD@Z', P(obj(1) if state else 0), 2, 1)   # (0x10009164 / ours)
    return regs(ecx=obj(0)), args(obj(4), obj(3)), ov, {}, data


def _plight(a=b'2\0', light=True):
    """PlayLightEffect::Execute(owner, args): owner obj(1) (fake vtable obj(2): GetUserData answers obj(3)); obj(3)
    subObjects +0x20 (FindByID, a stub, answers the proxy obj(4)); the proxy's m_pLightEffect +0x48 -> CLightEffect
    obj(5) (m_nSets +0x4C)."""
    ov = {obj(1): P(obj(2)), obj(3) + 0x20: P(obj(6)), obj(4) + 0x48: P(obj(5) if light else 0),
          obj(5) + 0x4c: P(3), obj(5): P(obj(8))}
    if a is not None:
        ov[obj(7)] = a
    ov.update(fake_vtable(obj(2)))
    ov.update(fake_vtable(obj(8)))      # (CLightEffect::Play, virtual: answers 1)
    rets = {slot(obj(2), i): obj(3) for i in range(24)}
    rets.update({slot(obj(8), i): 1 for i in range(24)})
    rets['imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'] = obj(4)
    return regs(ecx=obj(0)), args(obj(1), obj(7) if a is not None else 0), ov, rets


CASES += [
    {'name': 'ClipPlane::Action', 'image': 'sh3controllers', 'ova': 0x10004f30, 'sym': '?Action@ClipPlane@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-79'], 'entry': 'COL-79', 'off': a_normal([_clip()]),
     'own_reads': [(obj(0) + 0x2c, obj(0) + 0x30), (obj(1) + 0x28, obj(1) + 0x2c)],     # (the guard reads first)
     'trigger': trig([('an object without geometry: returns before the material loop', *_clip(geom=False, init=0),
                       lambda rn, ro: returned(rn) and not rn['calls']),
                      ('no target: returns', *_clip(target=False, init=0), lambda rn, ro: returned(rn) and not rn['calls'])]),
     'fix_spec': 'trigger: ClipPlane on an object without geometry (or none) returns'},
    {'name': 'InteriorLight::Action', 'image': 'sh3controllers', 'ova': 0x10009f20, 'sym': '?Action@InteriorLight@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-79'], 'entry': 'COL-79', 'off': a_normal([_ilight()]),
     'trigger': trig([('no environment (m_pEnv 0): returns (1.4b reads its ID)', *_ilight(env=False),
                       lambda rn, ro: returned(rn) and no_writes(rn))]),
     'fix_spec': 'trigger: InteriorLight without an environment returns'},
    {'name': 'CityLights::Action', 'image': 'sh3controllers', 'ova': 0x10004d90, 'sym': '?Action@CityLights@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-79'], 'entry': 'COL-79',
     'off': lambda: [_city_off()],
     'partial': 'normal input: a material whose flag +0xA6 is clear (the light path is not compared: 1.4b calls '
                'Kernel\'s sAutoPointer::Get, ours inlines it, so the call lists differ on every input reaching it)',
     'trigger': trig([('NightIntensity == DayIntensity: the scale FLT_MAX (a step), not inf', *_city(0.5, 0.5)[:3],
                       lambda rn, ro: returned(rn) and wfloat(rn, obj(0) + 0x78) == 3.4028234663852886e38,
                       _city(0.5, 0.5)[3]),
                      ('no owner: returns before the light search', *_city(0.8, 0.2, owner=False)[:3],
                       lambda rn, ro: returned(rn), _city(0.8, 0.2, owner=False)[3]),
                      ('an owner without children: returns', *_city(0.8, 0.2, child=False)[:3],
                       lambda rn, ro: returned(rn), _city(0.8, 0.2, child=False)[3])]),
     'fix_spec': 'trigger: equal night / day intensities give the scale FLT_MAX; no owner / child returns'},
    {'name': 'HullIntegrity::Execute', 'image': 'effectmanagers', 'ova': 0x10003c50,
     'sym': '?Execute@HullIntegrity@@UAE_NPAXPAD@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-79'],
     'entry': 'COL-79', 'off': lambda pair: [_hull(pair), _hull(pair, a=b'30\0'), _hull(pair, state=False)],
     'trigger': trig(lambda pair: [('a damage state without a hull (m_pHull 0): false (1.4b reads NULL->m_fCurrent)',
                                    *_hull(pair, hull=False)[:3], lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0,
                                    {}, _hull(pair, hull=False)[4])]),
     'fix_spec': 'trigger: no hull gives false'},
    {'name': 'PlayLightEffect::Execute', 'image': 'effectmanagers', 'ova': 0x10003e70,
     'sym': '?Execute@PlayLightEffect@@UAE_NPAXPAD@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-79'],
     'entry': 'COL-79', 'off': lambda: [_plight(), _plight(b'\0'), _plight(light=False)],
     'pops': {obj(8) + 0x800 + 16 * i: 4 for i in range(24)},     # (Play(set): thiscall, ret 4)
     'trigger': trig([('no arguments (args NULL): a random set is played (1.4b reads *NULL)', *_plight(None)[:3],
                       lambda rn, ro: returned(rn) and called(rn, 'RandomInt') and rn['regs']['eax'] & 0xff == 1, _plight(None)[3])]),
     'fix_spec': 'trigger: PlayLightEffect without arguments plays a random set'},
]


# =========================================================================== SH3Controllers: CRadarView::Update
def _radar_upd(ranges=True, n=2, rng=0, profile=True, nprof=3):
    """CRadarView::Update(scale, noise): m_nRangeSteps +0x50, m_nRanges +0x54, m_pRanges +0x58 (RadarRange obj(1):
    Min, Step, 8 bytes), m_nRange +0x5C, m_fLogFactor +0x60, m_nContacts +0x170 (1 contact at +0x174: dist, val),
    m_nProfile +0x1CC, m_pProfile +0x1D0 (obj(2))."""
    this = obj(0)
    ov = {this + 0x50: P(4) + P(n) + P(obj(1) if ranges else 0) + P(rng) + fbytes(2.0),
          this + 0x170: P(1) + fbytes(150.0, 0.5), this + 0x1cc: P(nprof) + P(obj(2) if profile else 0),
          obj(1): P(100) + P(50) + P(1000) + P(500)}
    return regs(ecx=this), args(f32_(1.0), f32_(0.0)), ov


CASES += [
    {'name': 'CRadarView::Update', 'image': 'sh3controllers', 'ova': 0x1000cd70, 'sym': '?Update@CRadarView@@QAEXMM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-64'], 'entry': 'COL-64',
     'off': a_normal([_radar_upd(), _radar_upd(rng=1)]),
     'own_reads': [(obj(0) + 0x54, obj(0) + 0x58)],     # (the guard's m_nRanges)
     'trigger': trig([('no Ranges (m_pRanges NULL): contacts cleared, returns (1.4b reads m_pRanges[m_nRange])',
                       *_radar_upd(ranges=False, n=0), lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x170) == 0),
                      ('m_nRange 5 of 2 ranges: contacts cleared, returns', *_radar_upd(rng=5),
                       lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x170) == 0 and no_writes(rn, obj(2), obj(2) + 0x100)),
                      ('no profile (m_pProfile NULL): contacts cleared, returns', *_radar_upd(profile=False),
                       lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x170) == 0)]),
     'partial': 'Update (NextRange / InRange, header inlines without an original address of their own, not run)',
     'fix_spec': 'trigger: no ranges, a range index outside them or no profile clear the contacts and return'},
]


# =========================================================================== SH3Controllers: EffectChoices::Action
def _effch(parent=True, choice_same=False):
    """EffectChoices::Action: target +0x2C (sObject obj(1): pprev +0x08, parent +0x2C, renderControllers +0xA0,
    objFlags +0xAE); this obj(0): next +0x04 (0), fake vtable obj(2) (Choose answers obj(5) or the object, Stop / the
    rest 0); the parent obj(3) (fake vtable obj(4): RemoveChild); the choice obj(5) (fake vtable obj(6): Clone 0)."""
    this, o = obj(0), obj(1)
    ov = {this: P(obj(2)), this + 4: P(0), this + 0x2c: P(o), o + 8: P(0), o + 0x2c: P(obj(3) if parent else 0),
          o + 0xa0: P(0), o + 0xac: bytes(4), obj(3): P(obj(4)), obj(5): P(obj(6)), this + 0x40: P(obj(7))}
    for v in (2, 4, 6, 7):
        ov.update(fake_vtable(obj(v)))
    rets = {slot(obj(2), i): (o if choice_same else obj(5)) for i in range(24)}
    rets.update({slot(obj(4), i): 0 for i in range(24)})
    rets.update({slot(obj(6), i): 0 for i in range(24)})
    rets.update({slot(obj(7), i): (o if choice_same else obj(5)) for i in range(24)})    # (IEffectChoice::Choose)
    return regs(ecx=this), args(f32_(0.1)), ov, rets


EFFCH_POPS = dict([(obj(7) + 0x800 + 16 * i, 8) for i in range(24)] +      # (Choose(def, pos))
                  [(obj(4) + 0x800 + 16 * i, 12) for i in range(24)])       # (RemoveChild(obj, b, b))

CASES += [
    {'name': 'EffectChoices::Action', 'image': 'sh3controllers', 'ova': 0x10006360, 'sym': '?Action@EffectChoices@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-79'], 'entry': 'COL-79', 'pops': EFFCH_POPS,
     'off': lambda: [_effch(), _effch(choice_same=True)],
     'trigger': trig([('a parentless object whose choice differs: the deferred delete flags 0x18, no clone (1.4b '
                       'calls NULL->RemoveChild)', *_effch(parent=False)[:3],
                       lambda rn, ro: returned(rn) and (written(rn, obj(1) + 0xae, 1) or b'\0')[0] & 0x18 == 0x18 and
                       not vcalled(rn, obj(6)), _effch(parent=False)[3])]),
     'fix_spec': 'trigger: a parentless object gets the deferred delete flags and no alternative clone'},
]


# =========================================================================== SH3Controllers: clones (copy constructors)
# The images' vtable pointers and operator new's __FILE__ / __LINE__ differ, so these use t7cases_fixa_gcd's
# allocating-function case: the trigger step compares the clone's members past the vtable with 1.4b (Enabled=0 for a
# running source; Enabled=0 and 1 for a source whose reset members already match) and checks the fix's members.
from t7cases_fixa_gcd import _alloc_case


def _station_src(t, fresh):
    ov = {obj(0) + 0x40: P(0) + P(0) + P(t)}
    if fresh:
        ov[obj(1) + 0x48] = P(t)
    return ov


def _radar_src(fresh):
    o = obj(0)
    ov = {o + 0x48: P(256) + P(4) + P(7) + P(2) + P(obj(2)) + P(1) + fbytes(2.0), o + 0x6c: b'radar.tga\0',
          o + 0x1cc: P(64) + P(obj(3)), obj(2): ibytes(100, 50, 1000, 500)}
    if fresh:
        ov[obj(1) + 0x50] = P(7)
        ov[obj(1) + 0x1cc] = bytes(8)
    return ov


BIRD_RESET = [(0x4a0, bytes(40)), (0x4f0, bytes(8)), (0x524, bytes(4)), (0x584, bytes(1)), (0x594, bytes(4)),
              (0x59c, bytes(4)), (0x5a4, bytes(1))]


def _bird_src(fresh):
    o = obj(0)
    ov = {o + 0x4a0: b''.join(P(obj(4 + i)) for i in range(10)), o + 0x4f0: P(2) + P(obj(3)), o + 0x524: fbytes(3.0),
          o + 0x584: bytes([1]), o + 0x594: fbytes(4.0), o + 0x598: bytes([1, 0, 0, 0]) + P(obj(2)) + fbytes(5.0) +
          bytes([0 if fresh else 1]), o + 0x528: bytes([1])}
    if fresh:
        for off, b in BIRD_RESET:
            ov[obj(1) + off] = b
    return ov


CASES += [
    _alloc_case('TRuntime<CSensorStation>::Clone', 'sh3controllers', 0x100101e0,
                '?Clone@?$TRuntime@VCSensorStation@@$0?DJLFFJOJ@UsController@@VCRuntimeProps@@@@UAEPAUsRuntimeInstance@@XZ',
                'COL-61', [], regs(ecx=obj(0)), [0] * 12, _station_src(3, False), _station_src(3, True), 0x4c,
                [(0x48, P(3))], ('a clone of a station (SensorType 3)', 'a clone whose allocation already holds it',
                                 'the clone\'s SensorType is the source\'s (1.4b leaves the allocation\'s garbage)')),
    _alloc_case('TRuntime<CRadarView>::Clone', 'sh3controllers', 0x1000ce90,
                '?Clone@?$TRuntime@VCRadarView@@$0?EOJJHHDJ@UsRenderController@@VCRuntimeProps@@@@UAEPAUsRuntimeInstance@@XZ',
                'COL-63', [(0x1000cc40, '??0CRadarView@@QAE@AAV0@@Z')], regs(ecx=obj(0)), [0] * 12, _radar_src(False),
                _radar_src(True), 0x1d8, [(0x50, P(7)), (0x1cc, bytes(8))],
                ('a clone of a radar view with a profile', 'a clone whose allocation already holds the reset values',
                 'm_nRangeSteps copied, m_nProfile / m_pProfile 0 (1.4b leaves the allocation\'s garbage, the profile '
                 'pointer then freed twice)'), skip=()),
    _alloc_case('BirdCtrl::Clone', 'sh3controllers', 0x10003260, '?Clone@BirdCtrl@@UAEPAUsRuntimeInstance@@XZ',
                'COL-52', [(0x10002760, '??0BirdCtrl@@QAE@AAV0@@Z')], regs(ecx=obj(0)), [0] * 12, _bird_src(False),
                _bird_src(True), 0x5a8, BIRD_RESET,
                ('a clone of a running flock', 'a clone of a fresh flock whose allocation holds the reset values',
                 'm_bInit false, the bird / sound / unit pointers and the mode fields 0 (1.4b copies m_bInit and leaves '
                 'the bird pointers of the allocation)'),
                partial='m_Tr\'s rotation (Transform3D::SetRotation, a Kernel import) is a stub: not compared; m_Tr\'s '
                        'flag +0x580 is not compared (1.4b calls Kernel\'s Transform3D(bool), a stub here; ours has '
                        'the inline header constructor, which writes the flag)', ignore=(0x580,)),
]


# =========================================================================== SH3Controllers: WatchMan::Action
def _watch(mask=3, parent=True, ref=False):
    """WatchMan::Action, the first run (m_pRef +0xA8 NULL): m_fRotSpeed +0x44, m_fLeft / m_fRight +0x48, m_fIniAngle
    +0x50, m_bActive +0x54, m_nRadMask +0xAD (ours only: SetSector / StartRotate set 2 / 1); target +0x2C sObject
    obj(1) (parent +0x2C: obj(2), fake vtable obj(3): IsKindOf answers 1, so the walk ends there)."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x44: fbytes(0.0035, -1.2, 1.4, 0.5) + bytes([1, 0, 0, 0]),
          this + 0xa8: P(obj(5) if ref else 0) + bytes([0, mask]), o + 0x2c: P(obj(2) if parent else 0),
          obj(2): P(obj(3))}
    ov.update(fake_vtable(obj(3)))
    return regs(ecx=this), args(f32_(0.1)), ov, {slot(obj(3), i): 1 for i in range(24)}


def _own_member(pair, name, addr):
    """Name the address of a member of ours only (past the original layout) so 'own_statics' leaves its writes by
    our side out of the comparison (bookkeeping only the fixes read)."""
    pair.new.by_name[name] = addr


def _watch_trig(pair, f):
    out = []
    for desc, inp, enabled, sw, chk in (
            ('FixLookoutSweepSpeed=1, RotSpeed and Left / Right set in radians by StartRotate / SetSector (mask 3): '
             'only IniAngle is converted', _watch(3), True, 1,
             lambda rn, ro: written(rn, obj(0) + 0x44) is None and written(rn, obj(0) + 0x48) is None and
             abs(wfloat(rn, obj(0) + 0x50) - 0.5 * 0.017453292) < 1e-7 and written(ro, obj(0) + 0x44) is not None),
            ('no kind-9 ancestor (parent NULL): the walk stops (1.4b reads NULL->IsKindOf)', _watch(0, parent=False),
             True, 0, lambda rn, ro: True)):
        rg, a, ov, rets = inp
        import emucheck
        emucheck.RET_OF.update(rets)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, ('FixLookoutSweepSpeed',) if sw else (), enabled)
        out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and chk(rn, ro)))
    return out


CASES += [
    {'name': 'WatchMan::Action', 'image': 'sh3controllers', 'ova': 0x10012a20, 'sym': '?Action@WatchMan@@UAEXM@Z',
     'ret': 'void', 'switches': ['FixLookoutSweepSpeed'], 'fixes': ['COL-79'], 'entry': 'COL-85',
     'pops': {obj(3) + 0x800 + 16 * i: 4 for i in range(24)},
     'off': lambda pair: _own_member(pair, '__col_WatchMan_m_nRadMask', obj(0) + 0xad) or
                         [_watch(0), _watch(3), _watch(3, ref=True)],
     'own_statics': ['__col_WatchMan_m_nRadMask'],     # (a stage-2 member past the original layout: ours only)
     'trigger': _watch_trig,
     'fix_spec': 'trigger: with FixLookoutSweepSpeed the members set in radians are not converted again; a parent '
                 'chain without a kind-9 ancestor ends the walk'},
]


# =========================================================================== SH3Controllers: Label::FindLabel (COL-81)
def _label_name(rn):
    """The new LabelEntry's name (+0x1C) is a copy of m_szLabel."""
    p = wint(rn, obj(1) + 0x1c)
    if p is None or p & 0xffffffff == obj(0) + 0x40:
        return False
    got = bytes(rn['writes'].get((p & 0xffffffff) + i, 0xff) for i in range(5))
    return got == b'Ship\0'


def _label_case():
    c = _alloc_case('Label::FindLabel', 'sh3controllers', 0x1000a470, '?FindLabel@Label@@QAEPAULabelEntry@@PAD@Z',
                    'COL-81', [], regs(ecx=obj(0)), args(obj(0) + 0x40),
                    {obj(0) + 0x40: b'Ship\0', **_label_ini()}, {obj(0) + 0x40: b'Ship\0', **_label_ini()}, 0x28, [(0x1c, _label_name)],
                    ('a label not cached yet', 'the same input (with Enabled=1 the name +0x1C is the fix\'s and not compared)',
                     'the new entry is named after m_szLabel, so the next FindByName finds it (1.4b leaves it '
                     'unnamed: every Action reads the section again and adds an entry)'),
                    skip=(0x1c, 0x1d, 0x1e, 0x1f))
    off, trig_ = c['off'], c['trigger']

    def data(pair):     # g_pLabelIni (the 9th / 10th absolute operand) -> obj(6), g_pLabels (the 1st) NULL
        o, n = orig_mem_operands(pair, 0x1000a470), pair.mem_operands(c['sym'])
        return [(o[8], n[9], P(obj(6))), (o[0], n[0], P(0))]

    def off2(pair):
        return [x + ({}, data(pair)) for x in off()]

    def trig2(pair, f):
        pair.data = data(pair)
        try:
            return trig_(pair, f)
        finally:
            pair.data = ()
    c['off'], c['trigger'] = off2, trig2
    c['pops'] = {obj(7) + 0x800 + 16 * i: 12 for i in range(24)}     # (GetPrivateProfileInt(section, key, def))
    return c


def _label_ini():
    """g_pLabelIni: obj(6), a fake CIniFile (vtable obj(7)) whose every method answers 0 (no Add / Check keys)."""
    import emucheck
    emucheck.RET_OF.update({slot(obj(7), i): 0 for i in range(24)})
    ov = {obj(6): P(obj(7))}
    ov.update(fake_vtable(obj(7)))
    return ov


CASES += [_label_case()]


# =========================================================================== SH3Collisions: CShipDamageState (COL-15)
def _dmgstate(props=True, name=True, zones=True, id_=-1):
    """CShipDamageState::HasFloodIn / HasDamageOn(compartment): this obj(0) (m_pZones +0x50: obj(2)); g_pZonesProps
    (0x10020680) -> obj(4), a fake CZonesProps (vtable obj(5): FindCompartment answers id_); the name obj(1)."""
    ov = {obj(0) + 0x50: P(obj(2) if zones else 0), obj(1): b'Bow\0', obj(4): P(obj(5))}
    ov.update(fake_vtable(obj(5)))
    rets = {slot(obj(5), i): id_ & 0xffffffff for i in range(24)}
    data = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(4) if props else 0))]
    return regs(ecx=obj(0)), args(obj(1) if name else 0), ov, rets, data


def _dmg_case(fn, ova):
    sym = '?%s@CShipDamageState@@UAE_NPAD@Z' % fn
    return {'name': 'CShipDamageState::%s' % fn, 'image': 'sh3collisions', 'ova': ova, 'sym': sym, 'ret': 'bool',
            'switches': [], 'fixes': ['COL-15'], 'entry': 'COL-15', 'pops': {obj(5) + 0x800 + 16 * i: 4 for i in range(24)},
            'off': lambda: [_dmgstate(props=False), _dmgstate(name=False), _dmgstate(zones=False)],
            'trigger': trig([('an unknown compartment name (FindCompartment -1): false with the trace, no lookup of '
                              'compartment -1 (1.4b looks up the uncategorised zones)', *_dmgstate()[:3],
                              lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and
                              not called(rn, 'FindCompartment@CShipDamageState') and called(ro, 'FindCompartment@CShipDamageState'),
                              _dmgstate()[3], _dmgstate()[4])]),
            'partial': 'normal inputs: the early returns (no zones props / name / zones controller); a known name '
                       '(FindCompartment of the std::map cache) is not compared',
            'fix_spec': 'trigger: an unknown compartment name gives false without the compartment -1 lookup'}


CASES += [_dmg_case('HasFloodIn', 0x10012b20), _dmg_case('HasDamageOn', 0x10012be0)]


# =========================================================================== SH3Collisions: CZoneCollector::Report (COL-09)
def _collect(shape, n):
    """CZoneCollector::Report(zone): this obj(0) (m_pMesh +0x04 -> CZonesMesh obj(1): m_pSpheres +0x04, m_pBoxes
    +0x08, both obj(2)), m_nBoxes +0x108, m_nSpheres +0x20C; the zone obj(2) + 0x100 (m_nShape +0x04)."""
    this = obj(0)
    z = obj(2) + 0x100
    ov = {this + 4: P(obj(1)), this + 0x108: P(n), this + 0x20c: P(n), obj(1) + 4: P(obj(2)) + P(obj(2)),
          z + 4: P(shape)}
    return regs(ecx=this), args(z), ov


CASES += [
    {'name': 'CZoneCollector::Report', 'image': 'sh3collisions', 'ova': 0x1000f6f0,
     'sym': '?Report@CZoneCollector@@UAEXPAVCZone@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-09'],
     'entry': 'COL-09', 'off': a_normal([_collect(0, 0), _collect(1, 5), _collect(0, 63), _collect(1, 63), _collect(2, 3)]),
     'trigger': trig([('a 65th sphere zone (64 stored): counted (65), not stored past m_nSphereIdx (1.4b writes '
                       'm_nSpheres itself)', *_collect(0, 64), lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x20c) == 65 and
                       not any(obj(0) + 0x10c + 0x100 <= a < obj(0) + 0x20c for a in rn['writes'])),
                      ('a 65th box zone: counted, not stored past m_nBoxIdx (1.4b overwrites m_nBoxes)', *_collect(1, 64),
                       lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x108) == 65 and
                       not wrote_any(rn, obj(0) + 0x8 + 0x100, obj(0) + 0x108))]),
     'fix_spec': 'trigger: past 64 zones of a kind the count still grows and nothing is stored past the array'},
]


# =========================================================================== EffectManagers: COL-56, COL-58, COL-80
IMAGE_LO, IMAGE_HI = 0x10000000, 0x10100000


def _image_writes(r):
    return sorted(a for a in r['writes'] if IMAGE_LO <= a < IMAGE_HI)


def _pfx(parent=True):
    """InteriorEffectsManager::PlayEffect(obj, mode 0): obj obj(1) (parent +0x2C obj(2), child +0x30 0,
    renderControllers +0xA0 0, controllers +0x24 0, subObjects +0x20 0); s_pPlaying (a static) NULL at the start."""
    o = obj(1)
    ov = {o + 0x20: P(0) + P(0), o + 0x2c: P(obj(2) if parent else 0) + P(0) + P(0), o + 0xa0: P(0),
          o + 0x1c: P(obj(3)), obj(3): b'fx\0'}
    return regs(ecx=obj(0)), args(o, 0), ov


def _prfx(cat, objs=(3, 4)):
    """InteriorEffectsManager::PlayRandomEffects(category, count 1): this obj(0) (fake vtable obj(6): PlayEffect
    answers 1; m_pCategories +0xD8 -> obj(1), m_nCategories +0xDC 2); category 1: m_pObjects obj(2) (the objects
    obj(n), n 0: NULL; refcount +0x18 2), m_nObjects; RandomInt answers 0."""
    this = obj(0)
    ov = {this: P(obj(6)), this + 0xd8: P(obj(1)) + P(2), obj(1): P(obj(2)) + P(len(objs)) + P(1) + P(0) + P(0) + P(0),
          obj(2): b''.join(P(obj(n) if n else 0) for n in objs)}
    for n in objs:
        if n:
            ov[obj(n) + 0x18] = P(2)
    ov.update(fake_vtable(obj(6)))
    rets = {slot(obj(6), i): 1 for i in range(24)}
    rets['?RandomInt@@YAHH@Z'] = 0
    return regs(ecx=this), args(cat, 1), ov, rets


def _nsym(pair, name, off=0):
    """Our address of a symbol of our build (+ off): never a fixed address, our images move with the build path."""
    return pair.new.by_name[name] + off


def _map_range(pair, o_lo, n_lo, n):
    """Enter original -> our addresses of n bytes of unnamed original data (a static) in the translator."""
    t = pair.t
    extra = t.__dict__.setdefault('_fixa_extra', {})
    for i in range(n):
        extra[o_lo + i] = n_lo + i
    if not t.__dict__.get('_fixa_wrapped'):
        base = t.orig_to_new
        t.orig_to_new = lambda va: extra[va] if va in extra else base(va)
        t._fixa_wrapped = True


def _szcomp(pair):
    """s_szComp: the original's first absolute operand of HasFloodIn::Execute, our CompName's third."""
    _map_range(pair, orig_mem_operands(pair, 0x10003cd0)[0], pair.mem_operands('?CompName@@YAPADPAD@Z')[2], 64)


def _comp(name):
    """HasFloodIn::Execute(owner, args): the name copied into s_szComp (64 bytes, a static), s_pDamageState NULL."""
    return regs(ecx=obj(0)), args(obj(2), obj(1)), {obj(1): name}


CASES += [
    {'name': 'InteriorEffectsManager::PlayEffect', 'image': 'effectmanagers', 'ova': 0x10001b70,
     'sym': '?PlayEffect@InteriorEffectsManager@@UAE_NPAUsObject@@H@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-56'], 'entry': 'COL-56', 'off': a_normal([_pfx()]),
     'trigger': trig([('an effect without a parent (no root playing): false, s_pPlaying stays NULL (1.4b keeps the '
                       'parentless object as the root, so later effects play below it)', *_pfx(False),
                       lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not _image_writes(rn) and
                       bool(_image_writes(ro)))]),
     'fix_spec': 'trigger: a parentless effect is refused without becoming the playing root'},
    {'name': 'InteriorEffectsManager::PlayRandomEffects', 'image': 'effectmanagers', 'ova': 0x10001890,
     'sym': '?PlayRandomEffects@InteriorEffectsManager@@UAE_NHH@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-58'], 'entry': 'COL-58', 'pops': {obj(6) + 0x800 + 16 * i: 8 for i in range(24)},
     'off': lambda: [_prfx(1), _prfx(2), _prfx(3)],
     'trigger': trig([('category 0 (a missing script argument): false with the warning (1.4b reads category -1)',
                       *_prfx(0)[:3], lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and
                       not vcalled(rn, obj(6)), _prfx(0)[3]),
                      ('an unresolved (NULL) object in the category: skipped, the other one played', *_prfx(1, (0, 4))[:3],
                       lambda rn, ro: returned(rn) and vcalled(rn, obj(6)), _prfx(1, (0, 4))[3])]),
     'fix_spec': 'trigger: category 0 is refused; NULL objects are skipped'},
    {'name': 'HasFloodIn::Execute', 'image': 'effectmanagers', 'ova': 0x10003cd0, 'sym': '?Execute@HasFloodIn@@UAE_NPAXPAD@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['COL-80'], 'entry': 'COL-80', 'follow': [(None, '?CompName@@YAPADPAD@Z')],
     'off': lambda pair: _szcomp(pair) or [_comp(b'Bow_torpedo_room\0'), _comp(b'\0')],
     'trigger': trig([('a 100-character name: 63 characters and the NUL copied into s_szComp (64 bytes); 1.4b '
                       'writes 101 bytes, past the static', *_comp(b'x' * 100 + b'\0'),
                       lambda rn, ro: returned(rn) and len(_image_writes(rn)) == 64 and len(_image_writes(ro)) == 101)]),
     'fix_spec': 'trigger: a long compartment name is cut at the 64-byte static'},
]


# =========================================================================== anim: AnimationObjectClass::Load (COL-97)
def _bump_on():
    """operator new (EngAlloc) as a bump allocator from obj(1) (t7cases_fixa_gcd.BUMP): no call is recorded, so the
    images' different __FILE__ / __LINE__ arguments are not compared."""
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC, BUMP
    emucheck.INTRINSICS[ENGALLOC] = BUMP


def _bump_off():
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC
    emucheck.INTRINSICS.pop(ENGALLOC, None)


def _animload(data):
    """Load(inst, data, size): inst obj(0) (name +0x1C, m_pData +0x28, m_nSize +0x2C, both NULL / 0 at the start);
    the block obj(2); allocations from obj(1) on (the cursor at t7cases_fixa_gcd.ALLOC_CUR)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0) + 0x1c: P(0), obj(0) + 0x28: P(0) + P(0), obj(2): data, ALLOC_CUR: P(obj(1)),
          obj(1): b'\x5a' * 0x40 + b'\0'}
    return regs(ecx=obj(5)), args(obj(0), obj(2), len(data)), ov


def _animload_trig(pair, f):
    _bump_on()
    try:
        out = []
        for desc, data in (('a block of 8 bytes without a terminated name: an empty name (1.4b reads past the copy)',
                            b'\x01\0\0\0ABCD'),
                           ('a block of 3 bytes: an empty name (1.4b reads the name at +4, past the block)', b'\x01\0\0')):
            rg, a, ov = _animload(data)
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), True)
            name = wint(rn, obj(0) + 0x1c)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and rn['regs']['eax'] == len(data) and
                        name is not None and rn['writes'].get(name & 0xffffffff) == 0))
        return out
    finally:
        _bump_off()


CASES += [
    {'name': 'AnimationObjectClass::Load', 'image': 'anim', 'ova': 0x10001690,
     'sym': '?Load@AnimationObjectClass@@UAEHPAUsRuntimeInstance@@PADH@Z', 'ret': 'int', 'switches': [],
     'fixes': ['COL-97'], 'entry': 'COL-97',
     'off': lambda: _bump_on() or [_animload(b'\x01\0\0\0Wave\0\x10\x20\x30'), _animload(b'\x02\0\0\0\0')],
     'trigger': _animload_trig,
     'partial': 'AnimationControl::Play\'s record walk (the other COL-97 site) is not run',
     'fix_spec': 'trigger: a block without a terminated name gets an empty name'},
]


# =========================================================================== Particles: ParticleGenerator::Action (COL-68)
def _pgen(owner=True, hidden=True, parent=True, age=0.5):
    """ParticleGenerator::Action(0.1): target +0x2C sObject obj(1) (geometry +0x28 obj(3), parent +0x2C obj(2) with
    the fake vtable obj(6), child +0x30 0, objFlags 0x80, visible +0xAF, renderFlags 4); m_RunMode +0x40 0 (stop),
    m_LifeTime +0x60 1, m_fAge +0x80, m_bDead +0x8C 0, m_NoDeleteChildren +0x8F 1, m_pOwner +0xC0 obj(4) (fake
    vtable obj(5): Message answers `hidden`), m_bInit +0x10C 1."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x40: P(0), this + 0x60: fbytes(1.0), this + 0x80: fbytes(age),
          this + 0x8c: bytes([0, 0, 0, 1]), this + 0xc0: P(obj(4) if owner else 0), this + 0x10c: bytes([1, 0]),
          o + 0x28: P(obj(3)), o + 0x2c: P(obj(2) if parent else 0) + P(0), o + 0xae: bytes([0x80, 1, 0, 4]),
          obj(4): P(obj(5)), obj(2): P(obj(6))}
    ov.update(fake_vtable(obj(5)))
    ov.update(fake_vtable(obj(6)))
    rets = {slot(obj(5), i): int(hidden) for i in range(24)}
    rets.update({slot(obj(6), i): 0 for i in range(24)})
    return regs(ecx=this), args(f32_(0.1)), ov, rets, PGEN_DATA


# the function-static materials' construction guard set (constructed by an earlier call): 1.4b's / ours
PGEN_DATA = [(0x1000e3a0, 0x1000f3e0, P(0xffffffff))]


def _pgen_off(pair):
    _map_range(pair, 0x1000e22c, 0x1000f26c, 4)     # (s_fInvDt, a file static)
    return [_pgen(), _pgen(age=0.99), _pgen(hidden=False)]


PGEN_POPS = dict([(obj(5) + 0x800 + 16 * i, 12) for i in range(24)] + [(obj(6) + 0x800 + 16 * i, 12) for i in range(24)])

CASES += [
    {'name': 'ParticleGenerator::Action', 'image': 'particles', 'ova': 0x10008960, 'sym': '?Action@ParticleGenerator@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-68'], 'entry': 'COL-68', 'pops': PGEN_POPS,
     'off': _pgen_off,
     'trigger': trig([('no owner (m_pOwner NULL): not hidden, the particles are created (1.4b calls NULL->Message)',
                       *_pgen(owner=False)[:3], lambda rn, ro: returned(rn) and called(rn, 'CreateParticles'),
                       _pgen(owner=False)[3], PGEN_DATA),
                      ('a parentless generator whose life ended: the deferred delete flags 0x18 (1.4b calls '
                       'NULL->RemoveChild)', *_pgen(parent=False, age=0.99)[:3],
                       lambda rn, ro: returned(rn) and (written(rn, obj(1) + 0xae, 1) or b'\0')[0] & 0x18 == 0x18 and
                       not vcalled(rn, obj(6)), _pgen(parent=False, age=0.99)[3], PGEN_DATA)]),
     'partial': 'FastParticleGenerator::Action / BeforeRender (the same guards) are not run',
     'fix_spec': 'trigger: no owner is "not hidden"; a parentless generator ends through the deferred flags'},
]


# =========================================================================== SH3Controllers: BirdCtrl::FindBirdUnit (COL-53)
def _birdunit(player=True, list_=True):
    """FindBirdUnit(out): g_pBirdRoot (1.4b 0x1001f184) -> the game root obj(1) (CGameSim: m_player +0x7F8 obj(2),
    controllers +0x24 obj(3)); FindBypID (a stub) answers the sim controller obj(4) or NULL; the controller's
    Get44980 (a stub) answers no unit."""
    ov = {obj(1) + 0x7f8: P(obj(2) if player else 0), obj(2) + 0x24: P(obj(3)), obj(4): P(obj(6))}
    ov.update(fake_vtable(obj(6)))     # (the sim controller: Get44980, virtual, answers 0: no units)
    rets = {**{slot(obj(6), i): 0 for i in range(24)}, 'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z': obj(4) if list_ else 0}
    data = [(0x1001f184, '?g_pBirdRoot@@3PAUsObject@@A', P(obj(1)))]
    return regs(ecx=obj(0)), args(obj(5)), ov, rets, data


CASES += [
    {'name': 'BirdCtrl::FindBirdUnit', 'image': 'sh3controllers', 'ova': 0x10002110,
     'sym': '?FindBirdUnit@BirdCtrl@@QAE_NPAPAUsObject@@@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-53'],
     'entry': 'COL-53', 'off': lambda: [_birdunit()],
     'trigger': trig([('no player unit (m_player NULL): false (1.4b reads NULL->controllers)', *_birdunit(player=False)[:3],
                       lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0, *_birdunit(player=False)[3:]),
                      ('the player without a sim controller (FindBypID NULL): false', *_birdunit(list_=False)[:3],
                       lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0, *_birdunit(list_=False)[3:])]),
     'partial': 'BirdCtrl::Action / FindBirdGroup (the same NULL tests of g_pBirdRoot / the player) are not run',
     'fix_spec': 'trigger: no player unit or sim controller gives false'},
]


# =========================================================================== BezierWaypoint: BezierWP::ClearLink (COL-94)
# With the fix on every relink clears the cached next waypoint (by design), so this case has no Enabled=1 equality
# check ('fixes' empty): off = 1.4b, then the trigger; build/fixa/dec_manual_col.tsv names it for COL-94.
def _clearlink(found=True):
    """ClearLink(): this obj(0) (m_Link +0x48 (7, 9), m_bComputed +0x68 1, m_pNext +0x70 obj(3)); sObject::globallist
    (a Kernel data import) FindByID (a stub) answers obj(1) or NULL; FindSubObjectByID (a stub) answers obj(2)
    (m_Link +0x48 (0, 0): its tangent +0x58 is cleared)."""
    ov = {obj(0) + 0x48: P(7) + P(9), obj(0) + 0x68: bytes([1, 0, 0, 0]) + P(0) + P(obj(3)), obj(2) + 0x48: P(0) + P(0),
          obj(2) + 0x58: fbytes(1.0, 2.0, 3.0)}
    rets = {'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(1) if found else 0,
            'imp:kernel.dll!?FindSubObjectByID@sRuntimeInstance@@QAEPAU1@IIE@Z': obj(2)}
    return regs(ecx=obj(0) + 0x40), NOARGS, ov, rets      # (ClearLink is a method of the base at +0x40)


CASES += [
    {'name': 'BezierWP::ClearLink', 'image': 'bezierwaypoint', 'ova': 0x10002060, 'sym': '?ClearLink@BezierWP@@UAEXXZ',
     'ret': 'void', 'switches': [], 'fixes': [], 'entry': 'COL-94', 'off': lambda: [_clearlink(), _clearlink(False)],
     'trigger': trig([('a cleared link: m_pNext 0 and m_bComputed false, so the next UpdateBezier resolves the new '
                       'link (1.4b keeps the cached next waypoint)', *_clearlink()[:3],
                       lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x70) == 0 and
                       written(rn, obj(0) + 0x68, 1) == b'\0' and written(ro, obj(0) + 0x70) is None, _clearlink()[3])]),
     'fix_spec': 'trigger: ClearLink drops the cached next waypoint'},
]


# =========================================================================== SH3Collisions: CCellGrid::CCellGrid (COL-18)
CELL_FOLLOW = [(0x100134c0, '?GrowBox@@YAXPAM0@Z'), (0x100135c0, '?GetRange@CCellGrid@@QAEXPAUsObject@@PAH111@Z'),
               (0x10013540, '?Locate@CCellGrid@@QAEXPAMPAH1@Z'), (None, '?Extreme@@YAXPAUsObject@@PAM1@Z'),
               (0x10007370, '?BoxCorner@@YAXPAM00@Z')]
IDENT = fbytes(1, 0, 0, 0, 1, 0, 0, 0, 1)


def _cellgrid(cell, children=1, size=2.0):
    """CCellGrid(obj, cell): this obj(0) (m_vMin +0x00, m_vMax +0x0C, m_fCell +0x18, m_pCells +0x1C, m_nWidth +0x20,
    m_nHeight +0x24, m_pFaces +0x28, m_nFaces +0x2C); obj obj(1) (child +0x30) with `children` children obj(2 + i)
    (sibling +0x34, geometry +0x28 obj(8): box (0, 0, 0)..(size, 1, size), local +0x38 identity at x = 2i);
    operator new / EngAlloc: the bump allocator from obj(9)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    o = obj(1)
    ov = {o + 0x30: P(obj(2) if children else 0), o + 0x1c: P(obj(10)), obj(10): b'harbour\0',
          obj(8) + 0x70: fbytes(0, 0, 0, size, 1, size), ALLOC_CUR: P(obj(9))}
    for i in range(children):
        c = obj(2 + i)
        ov[c + 0x28] = P(obj(8))
        ov[c + 0x34] = P(obj(3 + i) if i + 1 < children else 0)
        ov[c + 0x38] = IDENT + fbytes(2.0 * i, 0, 0) + bytes([1])
    return regs(ecx=obj(0)), args(o, f32_(cell)), ov


def _cellgrid_trig(pair, f):
    _bump_on()
    out = []
    try:
        for desc, inp, chk in (
                ('cell size 0: an empty grid, nothing allocated (1.4b divides by 0: an infinite width)', _cellgrid(0.0),
                 lambda rn, ro: wint(rn, obj(0) + 0x1c) == 0 and wint(rn, obj(0) + 0x20) == 0),
                ('cell size -1: an empty grid', _cellgrid(-1.0),
                 lambda rn, ro: wint(rn, obj(0) + 0x1c) == 0 and wint(rn, obj(0) + 0x20) == 0),
                ('one child covering 11 x 11 cells (more entries than the 6 per child): the overflow is caught '
                 'before the entry\'s writes', _cellgrid(1.0, 1, 10.0),
                 lambda rn, ro: wint(rn, obj(0) + 0x2c) == 7 and (wint(ro, obj(0) + 0x2c) or 0) > 7),
                ('a child of 3 x 3 cells (9 entries, room for 6): stops at 6 entries (1.4b writes entry 6, one past)',
                 _cellgrid(1.0, 1, 2.0), lambda rn, ro: wint(rn, obj(0) + 0x2c) == 7 and (wint(ro, obj(0) + 0x2c) or 0) > 7)):
            rg, a, ov = inp
            ro = pair.run_orig(f, rg, a, ov)
            rn = pair.run_new(f, rg, a, ov, (), True)
            out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and chk(rn, ro)))
    finally:
        _bump_off()
    return out


CASES += [
    {'name': 'CCellGrid::CCellGrid', 'image': 'sh3collisions', 'ova': 0x100143a0, 'sym': '??0CCellGrid@@QAE@PAUsObject@@M@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['COL-18'], 'entry': 'COL-18', 'follow': CELL_FOLLOW,
     'off': lambda: _bump_on() or [_cellgrid(1.0, 0), _cellgrid(1.0, 1, 0.5), _cellgrid(1.0, 2, 0.5), _cellgrid(0.5, 3, 0.4)],
     'trigger': _cellgrid_trig,
     'fix_spec': 'trigger: a cell size <= 0 gives an empty grid; the entry overflow is caught before the writes'},
]


# =========================================================================== SH3Collisions: CSinkingEffects::Action (COL-21)
def _sinking(listed=3, cached=3, rnd=0xffffffff):
    """CSinkingEffects::Action(0.1), started (m_bStarted +0x4C 1, m_nCovered +0x40 0.0, m_nDeckLength +0x44 20.0,
    m_nDebris +0x48 `cached`): target +0x2C sObject obj(1) (geometry +0x28 obj(3): box (-1, 0, -10)..(1, 2, 10);
    world +0x6C: row 1 (0, 0, 1), so the stern half is under water; fake vtable obj(2): IsKindOf answers 1, the
    object itself is the sector); g_DebrisList (1.4b 0x1002047c) -> `listed` nodes obj(5 + i) (next +0x04, owner
    +0x0C -> the controller obj(9), target +0x2C obj(10)); Random32 (a stub) answers rnd, so k = rnd * 2^-32 * cached."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x40: fbytes(0.0, 20.0) + P(cached) + bytes([1, 0, 0, 0]) + P(obj(4)),
          o: P(obj(2)), o + 0x28: P(obj(3)), o + 0x2c: P(0),
          o + 0x6c: fbytes(1, 0, 0, 0, 0, 1, 0, -1, 0, 0, 0, 0), obj(3) + 0x70: fbytes(-1, 0, -10, 1, 2, 10),
          obj(9) + 0x2c: P(obj(10))}
    for i in range(listed):
        ov[obj(5 + i)] = P(0) + P(obj(6 + i) if i + 1 < listed else 0) + P(0) + P(obj(9))
    ov.update(fake_vtable(obj(2)))
    rets = {slot(obj(2), i): 1 for i in range(24)}
    rets['imp:kernel.dll!?Random32@@YAIXZ'] = rnd
    data = [(0x1002047c, '?g_DebrisList@@3PAUsAutoList@@A', P(obj(5) if listed else 0))]
    return regs(ecx=this), args(f32_(0.1)), ov, rets, data


CASES += [
    {'name': 'CSinkingEffects::Action', 'image': 'sh3collisions', 'ova': 0x10012fc0, 'sym': '?Action@CSinkingEffects@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-21'], 'entry': 'COL-21', 'follow': [(0x10001160, '?RandomRange@@YAMMM@Z')],
     'pops': {obj(2) + 0x800 + 16 * i: 4 for i in range(24)},
     'off': lambda: [_sinking(), _sinking(rnd=0x40000000), _sinking(listed=1, cached=1)],
     'trigger': trig([('the debris list shorter than the cached count (1 of 3, k = 2): no spawn for that piece (1.4b '
                       'reads NULL->owner)', *_sinking(listed=1)[:3],
                       lambda rn, ro: returned(rn) and not called(rn, 'CloneObject'), *_sinking(listed=1)[3:])]),
     'fix_spec': 'trigger: a walk that runs off the debris list spawns nothing'},
]


# =========================================================================== SH3Collisions: DamageEffects::Action (COL-05)
def _dmgfx(n):
    """DamageEffects::Action(0.1), the first run (m_bStarted +0x78 0): target +0x2C sObject obj(1) (geometry +0x28 0,
    subObjects +0x20 obj(4)); FindByID (a stub) answers the zones controller obj(5) (fake vtable obj(6): every method,
    GetZoneCount among them, answers n); m_pRoot +0x90 obj(7) (fake vtable obj(8): IsKindOf 0); m_pStates +0x6C NULL,
    m_nStates +0x70; m_nState +0xAC 0, m_bMaster +0x8C 0, m_fSendTimer +0xB4 1 (no send); Flood (a stub) answers 0;
    g_pZonesProps (1.4b 0x10020680) set; operator new and
    EngAlloc: the bump allocator from obj(9)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x6c: P(0) + P(0), this + 0x78: bytes(4), this + 0x8c: bytes(4) + P(obj(7)),
          this + 0xac: P(0), this + 0xb4: fbytes(1.0), o + 0x20: P(obj(4)), o + 0x28: P(0), obj(5): P(obj(6)), obj(7): P(obj(8)),
          ALLOC_CUR: P(obj(9))}
    ov.update(fake_vtable(obj(6)))
    ov.update(fake_vtable(obj(8)))
    rets = {slot(obj(6), i): n for i in range(24)}
    rets.update({slot(obj(8), i): 0 for i in range(24)})
    rets['imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'] = obj(5)
    rets['imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'] = obj(10)
    rets['??_U@YAPAXI@Z'] = obj(13)     # (operator new[]: m_pLevels)
    rets['?Flood@DamageEffects@@QAEHM@Z'] = 0       # (still intact: no state change)
    # g_DamagePointer's ref (+0x28; 1.4b's g_DamagePointer 0x10020398, ours 0x1002146c): ours inlines sAutoPointer::Get, 1.4b calls
    # Kernel's (the stub above): both see obj(10), the pointer already set
    data = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(11))), (0x10020398 + 0x28, 0x1002146c + 0x28, P(obj(12)))]
    ov[obj(12)] = P(obj(10))
    return regs(ecx=this), args(f32_(0.1)), ov, rets, data


AUTOPTR_GET = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'


def _get_on():
    """Kernel's sAutoPointer::Get (1.4b calls it, ours has the inline header copy) as an intrinsic: return *ref
    (mov eax, [ecx+0x28]; mov eax, [eax]; ret), so neither side records a call."""
    import emucheck
    emucheck.INTRINSICS[AUTOPTR_GET] = b'\x8b\x41\x28\x8b\x00\xc3'
    emucheck.SILENT.add(AUTOPTR_GET)


def _dmgfx_off():
    _bump_on()
    _get_on()
    return [_dmgfx(12), _dmgfx(255), _dmgfx(300)]


def _dmgfx_trig(pair, f):
    _bump_on()
    _get_on()
    try:
        return trig([('256 zones: a 128-state buffer (384 bytes) and m_nStates 0 (1.4b: SetStates(0), a 0-byte buffer '
                      'that Flood writes up to state 127)', *_dmgfx(256)[:3],
                      lambda rn, ro: returned(rn) and written(rn, obj(0) + 0x70, 1) == b'\0' and
                      wrote_any(rn, obj(9), obj(9) + 0x10000) and len([a for a in rn['writes'] if obj(9) <= a < obj(9) + 0x10000 and rn['writes'][a] == 0]) >= 384,
                      *_dmgfx(256)[3:])])(pair, f)
    finally:
        _bump_off()
        import emucheck
        emucheck.INTRINSICS.pop(AUTOPTR_GET, None)
        emucheck.SILENT.discard(AUTOPTR_GET)


CASES += [
    {'name': 'DamageEffects::Action', 'image': 'sh3collisions', 'ova': 0x10006b30, 'sym': '?Action@DamageEffects@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-05'], 'entry': 'COL-05', 'follow': [(0x10005cb0, '?SetStates@CDamageMessage@@QAEXE@Z')],
     'pops': dict([(obj(6) + 0x800 + 16 * i, 0) for i in range(24)] + [(obj(8) + 0x800 + 16 * i, 4) for i in range(24)]),
     'off': _dmgfx_off, 'normal': lambda: [_dmgfx(12), _dmgfx(255)], 'trigger': _dmgfx_trig,
     'own_reads': [(0x100190c4, 0x100190c8)],     # (1.4b's IAT slot of Kernel's sAutoPointer::Get, inline in ours)
     'partial': 'the first run only (zone count, the states buffer); Flood (internal) is a stub',
     'fix_spec': 'trigger: 256 zones get a 128-state buffer'},
]


# =========================================================================== SH3Controllers: GenSpeedControl::Action (COL-87)
# With the fixes on the first run keeps Max and writes the range to the new m_fRange (by design: a clone copies the
# unconverted Max), so there is no Enabled=1 equality check ('fixes' empty); dec_manual_col.tsv names the case.
def _genspeed(init, saved=True, gens=1, mx=0.5):
    """GenSpeedControl::Action(0.1): target +0x2C sObject obj(1) (visible, renderControllers +0xA0 -> generators obj(2 +
    i), next +0x04; fake vtable obj(8): IsKindOf answers 1; scales +0x4C.., m_LocalWind +0x64, m_bStopped +0x8D 0,
    m_Velocity +0xDC (3, 0, 4)); this: m_bInit +0x40, m_fMin +0x44 0.1, m_fMax +0x48 0.5, m_Saved +0x4C (7 floats per
    generator), ours only: m_bRangeSet +0xF4 (= m_bInit), m_fRange +0xF8 (0.4 once set), m_pSavedGen +0xFC (the generators when `saved`)."""
    this = obj(0)
    ov = {this + 0x2c: P(obj(1)), this + 0x40: bytes([init, 0, 0, 0]) + fbytes(0.1, mx),
          this + 0x4c: fbytes(*[1.0 + k for k in range(42)]),
          this + 0xf4: bytes([init, 0, 0, 0]) + fbytes(0.4 if init else 0.0) + b''.join(P(obj(2 + i) if saved and i < gens else 0) for i in range(6)),
          obj(1) + 0xa0: P(obj(2))}
    for i in range(gens):
        g = obj(2 + i)
        ov[g] = P(obj(8)) + P(obj(3 + i) if i + 1 < gens else 0)
        ov[g + 0x4c] = fbytes(0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.1, 0.2, 0.3)
        ov[g + 0x8c] = bytes(4)
        ov[g + 0xdc] = fbytes(3.0, 0.0, 4.0)
    ov.update(fake_vtable(obj(8)))
    return regs(ecx=this), args(f32_(0.1)), ov, {slot(obj(8), i): 1 for i in range(24)}


def _genspeed_trig(pair, f):
    import emucheck
    out = []
    for desc, inp, chk in (
            ('the first run: Max stays 0.5, m_fRange = Max - Min = 0.4, the generator recorded and its scales '
             'zeroed (1.4b writes Max = 0.4)', _genspeed(0),
             lambda rn, ro: written(rn, obj(0) + 0x48) is None and abs(wfloat(rn, obj(0) + 0xf8) - 0.4) < 1e-6 and
             wint(rn, obj(0) + 0xfc) == obj(2) and wfloat(rn, obj(2) + 0x4c) == 0.0 and
             abs(wfloat(ro, obj(0) + 0x48) - 0.4) < 1e-6),
            ('a later run with a generator that was not recorded at the start: left as it is (1.4b applies the '
             'record of its list position)', _genspeed(1, saved=False),
             lambda rn, ro: not wrote_any(rn, obj(2), obj(2) + 0x100) and wrote_any(ro, obj(2), obj(2) + 0x100)),
            ('a later run with the recorded generators (2; 1.4b\'s Max is the range 0.4 by then, ours m_fRange): '
             'their scales as 1.4b sets them', _genspeed(1, gens=2, mx=0.4),
             lambda rn, ro: all(written(ro, obj(2 + i) + k, 4) is not None and
                                written(rn, obj(2 + i) + k, 4) == written(ro, obj(2 + i) + k, 4)
                                for i in range(2) for k in (0x4c, 0x50, 0x54, 0x5c, 0x64, 0x68, 0x6c)))):
        rg, a, ov, rets = inp
        emucheck.RET_OF.update(rets)
        ro = pair.run_orig(f, rg, a, ov)
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('%s (1.4b: %s)' % (desc, ro['outcome']), returned(rn) and chk(rn, ro)))
    return out


CASES += [
    {'name': 'GenSpeedControl::Action', 'image': 'sh3controllers', 'ova': 0x10009c00, 'sym': '?Action@GenSpeedControl@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': [], 'entry': 'COL-87', 'pops': {obj(8) + 0x800 + 16 * i: 4 for i in range(24)},
     'off': lambda: [_genspeed(0), _genspeed(1), _genspeed(1, gens=2), _genspeed(0, gens=3)],
     'trigger': _genspeed_trig,
     'fix_spec': 'trigger: the first run keeps Max (range in m_fRange); later runs use the record of the generator itself'},
]


# =========================================================================== SH3Controllers: FollowParent::Action (COL-88)
# With the fixes on the first run leaves the Default property in degrees and writes the radians to the new m_fRad (by
# design: a clone converts once), so there is no Enabled=1 equality check; dec_manual_col.tsv names the case.
DEG = (30.0, 45.0, 60.0)
RAD = tuple(d * 0.017453292 for d in DEG)


def _follow(init, rot=DEG, rad=(0.0, 0.0, 0.0), parent=True, rotmask=6):
    """FollowParent::Action(0.1): target +0x2C sObject obj(1) (parent +0x2C obj(2), local flag +0x68 0, world +0x6C);
    the parent's world flag (+0x9C) 1; this: m_bTranslation +0x40 (1, 1, 1), m_bRotation +0x43 (0, 1, 1),
    m_fDefault +0x48 (1, 2, 3, rot), m_nRotMask +0x94, m_nTransMask +0x98 7, m_bInit +0x9C, m_fRad +0xA0 (ours only)."""
    this, o = obj(0), obj(1)
    ov = {this + 0x2c: P(o), this + 0x40: bytes([1, 1, 1, 0, 1, 1, 0, 0]) + fbytes(1.0, 2.0, 3.0, *rot),
          this + 0x94: P(rotmask) + P(7) + bytes([init, 0, 0, 0]) + fbytes(*rad),
          o + 0x2c: P(obj(2) if parent else 0), o + 0x68: bytes([0]), obj(2) + 0x9c: bytes([1])}
    return regs(ecx=this), args(f32_(0.1)), ov


SETROT = 'SetRotation@Transform3D'


def _follow_trig(pair, f):
    out = []
    rg, a, ov = _follow(0)
    ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    out.append(('the first run: Default keeps its degrees, m_fRad = the radians, m_Default\'s rotation from them as '
                '1.4b (1.4b writes the radians over Default) (1.4b: %s)' % ro['outcome'],
                returned(rn) and not wrote_any(rn, obj(0) + 0x54, obj(0) + 0x60) and
                all(abs(wfloat(rn, obj(0) + 0xa0 + 4 * i) - RAD[i]) < 1e-6 for i in range(3)) and
                bool(call_args(rn, SETROT)) and call_args(rn, SETROT)[:1] == call_args(ro, SETROT)[:1] and
                wrote_any(ro, obj(0) + 0x54, obj(0) + 0x60)))
    rg, a, ov_o = _follow(1, rot=RAD)               # 1.4b later: Default holds the radians
    _, _, ov_n = _follow(1, rot=DEG, rad=RAD)       # ours later: Default in degrees, m_fRad the radians
    ro, rn = pair.run_orig(f, rg, a, ov_o), pair.run_new(f, rg, a, ov_n, (), True)
    out.append(('a later run (X rotation fixed: m_nRotMask 6): the X angle from m_fRad, as 1.4b\'s from Default '
                '(1.4b: %s)' % ro['outcome'],
                returned(rn) and bool(call_args(rn, SETROT)) and call_args(rn, SETROT)[0][0] == call_args(ro, SETROT)[0][0]))
    rg, a, ov = _follow(1, rad=RAD, parent=False)
    ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    out.append(('a later run without a parent: nothing done (1.4b reads NULL->world) (1.4b: %s)' % ro['outcome'],
                returned(rn) and not rn['calls']))
    return out


CASES += [
    {'name': 'FollowParent::Action', 'image': 'sh3controllers', 'ova': 0x10009100, 'sym': '?Action@FollowParent@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': [], 'entry': 'COL-88',
     'off': lambda: [_follow(0), _follow(1, rot=RAD), _follow(1, rot=RAD, rotmask=0), _follow(0, parent=False)],
     'trigger': _follow_trig,
     'partial': 'UnitMark and ParticleGenerator::CreateParticles (the other COL-88 sites) are not run',
     'fix_spec': 'trigger: the first run keeps Default in degrees (radians in m_fRad); later runs use m_fRad'},
]


# =========================================================================== SH3Controllers: CUnitMark::Action (COL-88)
def _unitmark(flag):
    """CUnitMark::Action(0.1): m_pOwner +0x40 0, m_bFlag +0x44, m_TgaFile +0x48, m_fXDim +0x14C 20, m_fYDim +0x150 40,
    m_fDepth +0x154 100, m_fWaterY +0x158; ours only: m_fDepthW / m_fXDimW / m_fYDimW +0x164; the texture load (a
    stub) answers NULL (no material)."""
    this = obj(0)
    ov = {this + 0x40: P(0) + bytes([flag, 0, 0, 0]) + b'mark.tga\0', this + 0x14c: fbytes(20.0, 40.0, 100.0, 0.0)}
    return regs(ecx=this), args(f32_(0.1)), ov, {'imp:filemanager.dll!?LoadTgaTexture@@YAPAUsTexture@@PADII0@Z': 0}


def _unitmark_trig(pair, f):
    import emucheck
    rg, a, ov, rets = _unitmark(0)
    emucheck.RET_OF.update(rets)
    # sInput::Input (a Kernel data import) reads as NULL in the emulator's import area and the key test reads
    # through it: the low pages are mapped for this input (the trigger is not a NULL test)
    emucheck.NULL_FAULT = False
    try:
        ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    finally:
        emucheck.NULL_FAULT = True
    w = [wfloat(rn, obj(0) + 0x164 + 4 * i) for i in range(3)]
    return [('the first run: XDim / YDim / Depth keep their property values, the world sizes (x 0.05, x 0.05, x 0.1) go '
             'to the new members (1.4b scales the properties in place) (1.4b: %s)' % ro['outcome'],
             returned(rn) and not wrote_any(rn, obj(0) + 0x14c, obj(0) + 0x158) and None not in w and
             abs(w[0] - 10.0) < 1e-5 and abs(w[1] - 1.0) < 1e-6 and abs(w[2] - 2.0) < 1e-6 and
             abs(wfloat(ro, obj(0) + 0x154) - 10.0) < 1e-5)]


CASES += [
    {'name': 'CUnitMark::Action', 'image': 'sh3controllers', 'ova': 0x10011800, 'sym': '?Action@CUnitMark@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': [], 'entry': 'COL-88', 'off': lambda: [_unitmark(0), _unitmark(1)],
     'trigger': _unitmark_trig,
     'fix_spec': 'trigger: the first run keeps the sizes in the properties (world sizes in new members)'},
]


# =========================================================================== Particles: ParticleGenerator::CreateParticles (COL-69)
def _bump_limit(limit):
    """EngAlloc as the bump allocator for sizes up to `limit`, NULL above it (out of memory)."""
    from t7cases_fixa_gcd import BUMP
    return b'\x8b\x44\x24\x04' + b'\x3d' + P(limit) + bytes([0x77, len(BUMP)]) + BUMP + b'\x31\xc0\xc3'


def _cpart(rate, rot=(0.0, 0.0, 0.0)):
    """CreateParticles(descs obj(1), 1, 0.1, update, 0x68, 0x190) (the object descriptions), the first call (m_bInit
    +0x10C 0): this obj(0): m_LifeScale +0x44 1, m_DensityScale +0x48 1, m_fAge +0x80 0, m_bStopped +0x8D 0,
    m_IsDensityModifierActive +0x94 0, m_bHidden +0x10D 1 (no emission), m_bStabRot* +0x10E 0; the description:
    m_MaxParticles +0x14 0, m_pParticles +0x18 NULL, m_Life +0x2C (2, 0), m_Creation +0x34 (rate, 0, OverLife
    scales 1), m_InitialRot +0x120 (rot, degrees); EngAlloc: the bump allocator from obj(9), NULL above 64 KB."""
    from t7cases_fixa_gcd import ALLOC_CUR
    this, d = obj(0), obj(1)
    ov = {this + 0x44: fbytes(1.0, 1.0), this + 0x80: fbytes(0.0), this + 0x8c: bytes(4), this + 0x94: bytes(4),
          this + 0x10c: bytes([0, 1, 0, 0]), d + 0x14: P(0) + P(0), d + 0x2c: fbytes(2.0, 0.0, rate, 0.0),
          d + 0x3c: fbytes(*([0.0, 1.0] * 6)), d + 0x114: fbytes(0, 1, 0, *rot, 0, 0, 0, 0, 0, 0), ALLOC_CUR: P(obj(9))}
    return regs(ecx=this), args(d, 1, f32_(0.1), 0x10006cb0, 0x68, 0x190), ov


T3D_CTOR = 'imp:kernel.dll!??0Transform3D@@QAE@_N@Z'


def _cpart_on():
    """EngAlloc: _bump_limit; Kernel's Transform3D(bool) (1.4b calls it, ours has the inline header constructor) as a
    silent intrinsic writing the flag (+0x30) as ours does."""
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC
    emucheck.INTRINSICS[ENGALLOC] = _bump_limit(0x10000)
    emucheck.INTRINSICS[T3D_CTOR] = b'\x8a\x44\x24\x04\x88\x41\x30\x8b\xc1\xc2\x04\x00'
    emucheck.SILENT.add(T3D_CTOR)


def _cpart_off(pair):
    _own_member(pair, '__col_PG_m_bStabRotBitmap', obj(0) + 0x10e)
    _own_member(pair, '__col_PG_m_bStabRotObject', obj(0) + 0x10f)
    _cpart_on()
    return [_cpart(3.0), _cpart(10.0), _cpart(3.0, (0.0, 90.0, 0.0))]


def _cpart_trig(pair, f):
    _cpart_on()
    try:
        rg, a, ov = _cpart(1e4)
        ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
        out = [('a pool of 20005 particles whose allocation fails: a one-element pool (m_pParticles set, its link -1, '
                 'm_nFree 0) and the generator stopped (1.4b writes the free list through NULL) (1.4b: %s)' % ro['outcome'],
                 returned(rn) and wint(rn, obj(1) + 0x18) == obj(9) and wint(rn, obj(9)) == -1 and
                 wint(rn, obj(1) + 0x1c) == 0 and (written(rn, obj(0) + 0x8d, 1) or b'\0')[0] == 1)]
        rg, a, ov = _cpart(3.0, (0.0, 90.0, 0.0))
        ov[obj(0) + 0x10c] = bytes([0, 1, 0, 1])       # (a clone: m_bStabRotObject, the matrix copied already)
        ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
        out.append(('COL-88: a clone\'s first call (m_bStabRotObject set): InitialRot is not converted again (1.4b '
                    'turns the copied matrix\'s first row into a rotation once more) (1.4b: %s)' % ro['outcome'],
                    returned(rn) and not called(rn, 'SetRotation') and not wrote_any(rn, obj(1) + 0x120, obj(1) + 0x144)
                    and called(ro, 'SetRotation')))
        return out
    finally:
        _bump_off()
        import emucheck
        emucheck.INTRINSICS.pop(T3D_CTOR, None)
        emucheck.SILENT.discard(T3D_CTOR)


CASES += [
    {'name': 'ParticleGenerator::CreateParticles', 'image': 'particles', 'ova': 0x10008380,
     'sym': '?CreateParticles@ParticleGenerator@@QAEXPAUParticleDesc@@HMP6AXPAUParticle@@0PAV1@M@ZHH@Z', 'ret': 'void',
     'switches': [], 'fixes': ['COL-69', 'COL-88'], 'entry': 'COL-69',
     'off': _cpart_off, 'own_statics': ['__col_PG_m_bStabRotBitmap', '__col_PG_m_bStabRotObject'],     # (ours only)
     'own_reads': [(obj(0) + 0x10e, obj(0) + 0x110),            # (m_bStabRot*: ours only)
                   (0x1000a054, 0x1000a058)],                     # (1.4b's IAT slot of Transform3D(bool), inline in ours)
     'trigger': _cpart_trig,
     'fix_spec': 'trigger: a failed pool allocation gives a one-element pool and stops the generator'},
]


# =========================================================================== Particles: FastParticleGenerator::Update (COL-59)
def _fupdate(maxp, alive=0):
    """FastParticleGenerator::Update(descs obj(6), 1, 0.1), set up already (m_bInit +0xF0 1): this obj(0): target
    +0x2C sObject obj(1) (geometry +0x28 obj(2): numVertices 4, vertices +0x38 obj(3) + 0x100, texCoords +0x60
    obj(4) + 0x100, vertexColors +0x64 obj(5) + 0x100), m_LifeScale +0x44 1, m_DensityScale +0x48 1, m_fAge +0x80 0,
    m_bStopped +0x8D 0, m_IsDensityModifierActive +0x94 0, m_fTime +0xFC 10; the description obj(6): m_Name "x",
    m_MaxParticles +0x14, m_fTime / m_fInterval 0, m_Life (2, 0), Rate 10 (OverLife scales 1), m_nParticles +0xD0
    `alive`, m_nFirst / m_nLast / m_nBase 0. One particle is due (InitParticle: a stub)."""
    this, d = obj(0), obj(6)
    ov = {this + 0x2c: P(obj(1)), this + 0x44: fbytes(1.0, 1.0), this + 0x80: fbytes(0.0), this + 0x8c: bytes(4),
          this + 0x94: bytes(4), this + 0xf0: bytes([1, 0, 0, 0]), this + 0xfc: fbytes(10.0),
          obj(1) + 0x28: P(obj(2)), obj(2) + 0x28: P(4), obj(2) + 0x38: P(obj(3) + 0x100),
          obj(2) + 0x60: P(obj(4) + 0x100) + P(obj(5) + 0x100),
          d: P(0) + b'x\0'.ljust(16, b'\0') + P(maxp) + fbytes(0.0, 0.0, 2.0, 0.0, 10.0, 0.0, *([0.0, 1.0] * 5)),
          d + 0xd0: P(alive) + P(0) + P(0) + bytes(4) + P(0) + P(0) + P(0), d + 0xf0: P(0)}
    for o in (3, 4, 5):
        ov[obj(o)] = bytes(0x200)
    return regs(ecx=this), args(d, 1, f32_(0.1)), ov


def _fupdate_front(r):
    """Writes in front of the vertex / tex coord / colour arrays (index -1)."""
    return [o for o in (3, 4, 5) if wrote_any(r, obj(o), obj(o) + 0x100)]


CASES += [
    {'name': 'FastParticleGenerator::Update', 'image': 'particles', 'ova': 0x10003930,
     'sym': '?Update@FastParticleGenerator@@QAEXPAUFastBitmapParticle@@HM@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-59'], 'entry': 'COL-59', 'off': a_normal([_fupdate(4), _fupdate(4, 2), _fupdate(1)]),
     'own_reads': [(obj(6) + 4, obj(6) + 0x14)],     # (1.4b's dead strcmp(m_Name, "btf"): ours drops it, codegen only)
     'trigger': trig([('MaxParticles 0: the spawn\'s ring index -1 goes to the scratch slots, nothing written in front '
                       'of the geometry\'s arrays (1.4b writes vertices[-1], texCoords[-1], vertexColors[-1])',
                       *_fupdate(0), lambda rn, ro: returned(rn) and not _fupdate_front(rn) and _fupdate_front(ro) == [3, 4, 5])]),
     'partial': '~FastParticleGenerator (the other COL-59 site) is not run',
     'fix_spec': 'trigger: MaxParticles 0 writes no vertex in front of the arrays'},
]


# =========================================================================== SH3Collisions: CZonesPropsData's Zones.cfg reader (COL-11)
# The reader runs once, in the first CZonesPropsData constructor, over FileManager's CIniFile (imports): its methods
# are intrinsics here that answer like a Zones.cfg with one zone type "T" (the Zones List's key 0 only), every other
# key at its default, and for the trigger FloodingTime 0 and HitPoints 0.  new CZonesProps / CZoneType[] run for real
# (followed) with the bump allocator.
FM = 'imp:filemanager.dll!?%s@CIniFile@@'
INI_STR = FM % 'GetPrivateProfileStringA' + 'UAE_NPBD00PADG@Z'
INI_INT = FM % 'GetPrivateProfileIntA' + 'UAEHPBD0H@Z'
ZP_COUNTER = obj(0x3e)


def _jmp_fix(code, at, target):
    code[at] = (target - (at + 1)) & 0xff


def _ini_str():
    """GetPrivateProfileStringA(sec, key, def, out, size): "T" for the first "Zones List" read, else ""."""
    c = bytearray(b'\x8b\x44\x24\x04' + b'\x80\x38\x5a' + b'\x75\x00' + b'\xa1' + P(ZP_COUNTER) + b'\x85\xc0' + b'\x75\x00' +
                  b'\xff\x05' + P(ZP_COUNTER) + b'\x8b\x44\x24\x10' + b'\x66\xc7\x00\x54\x00' + b'\xb0\x01' + b'\xc2\x14\x00')
    empty = len(c)
    c += b'\x8b\x44\x24\x10' + b'\xc6\x00\x00' + b'\x31\xc0' + b'\xc2\x14\x00'
    _jmp_fix(c, 8, empty)
    _jmp_fix(c, 17, empty)
    return bytes(c)


def _ini_int(trigger):
    """GetPrivateProfileIntA(sec, key, def): def; 0 for "HitPoints" in the trigger."""
    if not trigger:
        return b'\x8b\x44\x24\x0c\xc2\x0c\x00'
    return b'\x8b\x44\x24\x08' + b'\x80\x38\x48' + b'\x74\x07' + b'\x8b\x44\x24\x0c\xc2\x0c\x00' + b'\x31\xc0\xc2\x0c\x00'


INI_FLT = FM % 'GetPrivateProfileFloat' + 'UAEMPBD0M@Z'
INI_YN = FM % 'GetPrivateProfileYesNo' + 'UAE_NPBD0_N@Z'
INI_PTR = FM % 'GetPrivateProfileStringPtr' + 'UAEPADPBD0PAD@Z'
SPRINTF = 'imp:msvcr71.dll!sprintf'


def _ini_flt(trigger):
    """GetPrivateProfileFloat(sec, key, def): def; 0 for "FloodingTime" in the trigger."""
    if not trigger:
        return b'\xd9\x44\x24\x0c\xc2\x0c\x00'
    return (b'\x8b\x44\x24\x08' + b'\x80\x38\x46' + b'\x75\x09' + b'\x80\x78\x03\x6f' + b'\x75\x03' +
            b'\xd9\xee\xc3' + b'\xd9\x44\x24\x0c\xc2\x0c\x00')


def _zp_on(trigger):
    """The CIniFile reads as intrinsics (above; YesNo and StringPtr: the default); sprintf silent, writing an empty
    key (1.4b formats \"(null)ForceMultiplyer\" with sprintf, ours copies the literal: A3-COL-02, by design)."""
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC, BUMP
    emucheck.INTRINSICS[ENGALLOC] = BUMP
    emucheck.INTRINSICS[INI_STR] = _ini_str()
    emucheck.INTRINSICS[INI_INT] = _ini_int(trigger)
    emucheck.INTRINSICS[INI_FLT] = _ini_flt(trigger)
    emucheck.INTRINSICS[INI_YN] = b'\x0f\xb6\x44\x24\x0c\xc2\x0c\x00'
    emucheck.INTRINSICS[INI_PTR] = b'\x8b\x44\x24\x0c\xc2\x0c\x00'
    emucheck.INTRINSICS[SPRINTF] = b'\x8b\x44\x24\x04\xc6\x00\x00\x31\xc0\xc3'
    emucheck.SILENT.add(SPRINTF)


def _zp_off():
    import emucheck
    for k in (INI_STR, INI_INT, INI_FLT, INI_YN, INI_PTR, SPRINTF):
        emucheck.INTRINSICS.pop(k, None)
    emucheck.SILENT.discard(SPRINTF)
    _bump_off()


def _zpdata():
    """CZonesPropsData(list obj(1), owner 0): this obj(0); g_pZonesProps (1.4b 0x10020680) NULL; the allocations from
    obj(9) on (CZonesProps, its names, the CZoneType array)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {ALLOC_CUR: P(obj(9)), ZP_COUNTER: P(0)}
    data = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(0))]
    return regs(ecx=obj(0)), args(obj(1), 0), ov, {}, data


def _zp_map(pair):
    _map_range(pair, 0x10020150, _nsym(pair, '?s_bEnabled@CZonesCtrl@@2_NA', 8), 0x60)      # (s_CargoTypes[4], a file static)
    _map_range(pair, 0x10020084, _nsym(pair, '?s_fVariation@sAmmoDamageInfo@@2MA'), 8)         # (sAmmoDamageInfo::s_fVariation, s_fArmorFactor)
    for o, n in ((0x1001b45c, '??_7CZonesPropsData@@6BsRuntimeInstance@@@'), (0x1001b454, '??_7CZonesPropsData@@6BIZonesSweep@@@'),
                 (0x1001b41c, '??_7CZonesProps@@6B@'), (0x1001b63c, '??_7CZoneType@@6B@')):
        _map_range(pair, o, _nsym(pair, n), 4)                       # (the vtables: CZonesPropsData, its IZonesSweep, CZonesProps, CZoneType)


def _zp_type(r, gva):
    """The first CZoneType's m_fFloodRate (+0x0C) and m_fDamageFactor (+0x40), through g_pZonesProps (m_pTypes +0x30)."""
    import struct
    zp = wint(r, gva)
    t = zp and wint(r, zp + 0x30)
    if not t:
        return None
    return tuple(struct.unpack('<f', written(r, t + o, 4) or b'\0' * 4)[0] for o in (0x0c, 0x40))


def _zp_trig(pair, f):
    _zp_map(pair)
    _zp_on(True)
    try:
        rg, a, ov, _, pair.data = _zpdata()
        ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
        tn, to = _zp_type(rn, 0x10021708), _zp_type(ro, 0x10020680)
        return [('Zones.cfg with FloodingTime 0 and HitPoints 0: the flood rate and the damage factor are FLT_MAX, not '
                 'inf (1.4b: %s, %s)' % (ro['outcome'], to),
                 returned(rn) and tn == (3.4028234663852886e38, 3.4028234663852886e38))]
    finally:
        pair.data = ()
        _zp_off()


def _zp_off_inputs(pair):
    _zp_map(pair)
    _zp_on(False)
    return [_zpdata()]


ZP_FOLLOW = [(0x100114f0, '??0CZonesProps@@QAE@HH@Z'), (0x10011460, '??0CZoneType@@QAE@XZ'),
             (0x1000e0d0, '??_H@YGXPAXIHP6EPAX0@Z@Z')]

CASES += [
    {'name': 'CZonesPropsData::CZonesPropsData', 'image': 'sh3collisions', 'ova': 0x100115c0,
     'sym': '??0CZonesPropsData@@QAE@PAPAUsRuntimeInstance@@I@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['COL-11'],
     'entry': 'COL-11', 'follow': ZP_FOLLOW, 'off': _zp_off_inputs,
     'trigger': _zp_trig,
     'fix_spec': 'trigger: FloodingTime 0 / HitPoints 0 give FLT_MAX'},
]


# =========================================================================== SH3Collisions: the damage messages' Serialize (COL-06, COL-04, COL-07)
def _stream(data, writing=False, size=None):
    """A CColMsgStream obj(2) (buffer +0x04 obj(3), size +0x08, pos +0x0C 0, writing +0x10, error +0x18 0) over `data`."""
    s = obj(2)
    return {s + 4: P(obj(3)) + P(len(data) if size is None else size) + P(0) + bytes([int(writing), 0, 0, 0]) + bytes(8),
            obj(3): bytes(data).ljust(0x400, b'\0')}


def _dmsg(n0, data):
    """CDamageMessage::Serialize(stream) reading `data`: this obj(0) (the CMsg base, the class offsets - 4), m_pStates
    +0x28 obj(4) (3 bytes per zone, 0x40 bytes of 0xEE), m_nStates +0x2C n0."""
    ov = _stream(data)
    ov.update({obj(0) + 0x28: P(obj(4)) + bytes([n0, 0, 0, 0]), obj(4): b'\xee' * 0x40})
    return regs(ecx=obj(0)), args(obj(2)), ov


SERBYTE = '?SerializeByte@CColMsgStream@@QAE_NPAE@Z'
SERBYTE_IN = '?SerializeByteInline@CColMsgStream@@QAEXPAE@Z'

CASES += [
    {'name': 'CDamageMessage::Serialize', 'image': 'sh3collisions', 'ova': 0x10015ea0,
     'sym': '?Serialize@CDamageMessage@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-06'],
     'entry': 'COL-06', 'follow': [(0x10015db0, SERBYTE), (None, SERBYTE_IN)],
     'own_reads': [(obj(0) + 0x2c, obj(0) + 0x2d)],     # (ours keeps the local count first)
     'off': a_normal([_dmsg(2, [2, 1, 2, 3, 4]), _dmsg(3, [1, 9, 8]), _dmsg(2, [0]), _dmsg(4, [2, 1, 2, 3, 4])]),
     'trigger': trig([('a received count 5 over the local 2: m_nStates stays 2, the two local states are read, the surplus '
                       'goes to a scratch byte (1.4b sets 5 and writes 3 states past the buffer\'s 2)', *_dmsg(2, [5] + list(range(1, 11))),
                       lambda rn, ro: returned(rn) and (written(rn, obj(0) + 0x2c, 1) or b'\2')[0] == 2 and
                       [written(rn, obj(4) + k, 1) for k in range(6)] == [b'\1', None, b'\2', b'\3', None, b'\4'] and
                       not wrote_any(rn, obj(4) + 6, obj(4) + 0x40)
                       and wint(rn, obj(2) + 0xc) == 11 and wrote_any(ro, obj(4) + 6, obj(4) + 0x10))]),
     'fix_spec': 'trigger: a larger remote state count keeps the local count'},
]


def _be(*v):
    return b''.join(struct.pack('>i', x) for x in v)


FINDBYID = 'imp:kernel.dll!?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z'
IDMGR = 'imp:messagenet.dll!?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ'
SAVEDMG_FOLLOW = [(0x10015e20, '?SerializeShort@CColMsgStream@@QAE_NPAG@Z'), (0x10015db0, SERBYTE),
                  (0x10003370, '?WriteInt@CColMsgStream@@QAE_NI@Z'), (0x10002340, '?ReadInt@CColMsgStream@@QAE_NPAX@Z')]
SAVEDMG_POPS = {obj(6) + 0x800 + 16 * 21: 4, obj(8) + 0x800 + 16 * 9: 4, obj(14) + 0x800 + 16 * 11: 0}


ZCOUNT = slot(obj(14), 11)


def _savedmg_on():
    """sRuntimeInstance::FindByID (ours only: the COL-07 start-up test) as a silent intrinsic answering obj(11);
    CZonesCtrl::GetZoneCount (a getter: ours calls it once more per record, the COL-04 test) as a silent intrinsic
    answering the count at obj(13) + 0x40."""
    import emucheck
    emucheck.INTRINSICS[FINDBYID] = b'\xb8' + P(obj(11)) + b'\xc2\x0c\x00'
    emucheck.SILENT.add(FINDBYID)
    emucheck.INTRINSICS[ZCOUNT] = b'\x8b\x41\x40\xc3'
    emucheck.SILENT.add(ZCOUNT)


def _savedmg(data, started=1, nzones=3, target=True, zp=True):
    """CSaveDamageMessage::Serialize(stream) reading `data` (after the 2-byte ID and the machine byte): this obj(0)
    (m_pData +0x24, the next zone); the ID manager obj(5) (vtable obj(6), FindObject [21] -> obj(7) + 0x40); the
    DamageEffects obj(7) (vtable obj(8): Action [9] a stub; target +0x2C obj(9) with subObjects +0x20 obj(10) (FindByID:
    obj(11)) or NULL; m_bStarted +0x78; m_pZones +0x94 obj(13) (vtable obj(14), GetZoneCount [11] = nzones), m_nState
    +0xAC); the zone states obj(15) + 0x100 (0x68 bytes each, 0xEE), at m_pStates +0x38; g_pZonesProps obj(12) or NULL."""
    de, z = obj(7), obj(13)
    ov = _stream(b'\x00\x05\x00' + data)
    for v in (6, 8, 14):
        ov.update(fake_vtable(obj(v)))
    ov.update({obj(0) + 0x24: P(0), obj(5): P(obj(6)), de: P(obj(8)), de + 0x2c: P(obj(9) if target else 0),
               obj(9) + 0x20: P(obj(10)), de + 0x78: bytes([started, 0, 0, 0]), de + 0x94: P(z), de + 0xac: P(0),
               z: P(obj(14)), z + 0x38: P(obj(15) + 0x100), z + 0x40: P(nzones), obj(15): b'\xee' * 0x400})
    rets = {IDMGR: obj(5), slot(obj(6), 21): de + 0x40, slot(obj(14), 11): nzones, slot(obj(8), 9): 0}
    data_ = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(12) if zp else 0))]
    return regs(ecx=obj(0)), args(obj(2)), ov, rets, data_


def _savedmg_off():
    _savedmg_on()
    return [_savedmg(_be(0, 2, 3, 3) + _be(*range(27))), _savedmg(_be(1, 2) + _be(*range(18))),
            _savedmg(_be(0, 1, 3, 3) + _be(*range(27)), started=0), _savedmg(_be(2, 0))]


def _it(desc, x, check):
    """a trig item from an input tuple (regs, args, ov[, rets[, data]])"""
    return (desc, *x[:3], check, *x[3:])


def _savedmg_trig(pair, f):
    _savedmg_on()
    zs = lambda r: wrote_any(r, obj(15), obj(15) + 0x100) or wrote_any(r, obj(15) + 0x100 + 3 * 0x68, obj(15) + 0x400)
    act = 'indirect:0x%08x' % (obj(8) + 0x800 + 16 * 9)
    return trig([
        _it('COL-04: a record start of -1: the record goes to scratch ints, nothing is written in front of the zone '
            'states (1.4b writes zone -1)', _savedmg(_be(-1, 1) + _be(*range(9))),
            lambda rn, ro: returned(rn) and not zs(rn) and zs(ro)),
        _it('COL-04: a count of 5 for 3 zones from start 1: zones 1 and 2 are read, the rest go to scratch ints (1.4b '
            'writes zones 3 to 5 past the array)', _savedmg(_be(1, 5) + _be(*range(45))),
            lambda rn, ro: returned(rn) and not zs(rn) and zs(ro) and
            wrote_any(rn, obj(15) + 0x100 + 0x68, obj(15) + 0x100 + 3 * 0x68)),
        _it('COL-07: not started and the target NULL (no zones controller): returns without Action(0) (1.4b calls '
            'Action(0), which deletes the controller in the game)', _savedmg(_be(0, 1, 3, 3), started=0, target=False),
            lambda rn, ro: returned(rn) and not called(rn, act) and called(ro, act)),
        _it('COL-07: not started and g_pZonesProps NULL: returns without Action(0)',
            _savedmg(_be(0, 1, 3, 3), started=0, zp=False),
            lambda rn, ro: returned(rn) and not called(rn, act) and called(ro, act)),
    ])(pair, f)


CASES += [
    {'name': 'CSaveDamageMessage::Serialize', 'image': 'sh3collisions', 'ova': 0x100161e0,
     'sym': '?Serialize@CSaveDamageMessage@@UAEXPAUCMsgStream@MsgNet@@@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-04', 'COL-07'], 'entry': 'COL-04', 'follow': SAVEDMG_FOLLOW + [(None, '?SerializeIntInline@CColMsgStream@@QAEXAAH@Z')],
     'pops': SAVEDMG_POPS,
     'own_reads': [(obj(7) + 0x2c, obj(7) + 0x30), (obj(9) + 0x20, obj(9) + 0x24),      # (the COL-07 test: ours only)
                   (0x1001a048, 0x1001a04c), (0x10021708, 0x1002170c)],              # (its FindByID IAT slot, g_pZonesProps)
     'off': _savedmg_off, 'trigger': _savedmg_trig,
     'fix_spec': 'trigger: a start < 0 or a record past the zones is read into scratch; no Action(0) without zones'},
]


def _dmrecv(running=1, started=1, target=True, zp=True, n=2, nz=3):
    """CDamageMessage::OnReceive(0): this obj(0) (m_pOwner +0x24 obj(7), m_pStates +0x28 obj(4) (n * 3 bytes 1..),
    m_nStates +0x2C n); the DamageEffects obj(7) as in _savedmg (running +0x3C) with nz zones."""
    x = _savedmg(b'', started, nz, target, zp)
    ov = x[2]
    ov.update({obj(0) + 0x24: P(obj(7)) + P(obj(4)) + bytes([n, 0, 0, 0]), obj(4): bytes(range(1, 0x31)),
               obj(7) + 0x3c: bytes([running, 0, 0, 0])})
    return regs(ecx=obj(0)), args(0), ov, x[3], x[4]


ACT9 = 'indirect:0x%08x' % (obj(8) + 0x800 + 16 * 9)

CASES += [
    {'name': 'CDamageMessage::OnReceive', 'image': 'sh3collisions', 'ova': 0x10005e60,
     'sym': '?OnReceive@CDamageMessage@@UAE_NPAVIMessenger@MsgNet@@@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-07'], 'entry': 'COL-07',     # (SZoneNet::Apply: a stub, its arguments compared)
     'pops': SAVEDMG_POPS,
     'own_reads': [(obj(7) + 0x2c, obj(7) + 0x30), (obj(9) + 0x20, obj(9) + 0x24), (obj(7) + 0x78, obj(7) + 0x79),
                   ('__imp_?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z', 4), ('?g_pZonesProps@@3PAVCZonesProps@@A', 4)],   # (the COL-07 test: ours only)
     'off': lambda: _savedmg_on() or [_dmrecv(), _dmrecv(0, 0), _dmrecv(0, 1, n=5), _dmrecv(1, 0)],
     'trigger': lambda pair, f: _savedmg_on() or trig([
         _it('not started, not running and the target NULL (no zones controller): returns true without Action(0) '
             '(1.4b calls Action(0), which deletes the controller in the game)', _dmrecv(0, 0, False),
             lambda rn, ro: returned(rn) and not called(rn, ACT9) and called(ro, ACT9)),
         _it('not started, not running, g_pZonesProps NULL: no Action(0)', _dmrecv(0, 0, zp=False),
             lambda rn, ro: returned(rn) and not called(rn, ACT9) and called(ro, ACT9))])(pair, f),
     'fix_spec': 'trigger: no Action(0) when the start-up would fail'},
]


def _dehandle(running=1, started=1, target=True, zp=True, typ=0x53):
    """DamageEffects::HandleMessage(sender obj(20)) on its message interface (this = obj(7) + 0x40, the DamageEffects
    obj(7) as in _savedmg, running +0x3C): the sender's vtable obj(21), GetObjectType [1] = typ (0x53 saved damage:
    nothing to do)."""
    x = _savedmg(b'', started, 3, target, zp)
    ov = x[2]
    ov.update(fake_vtable(obj(21)))
    ov.update({obj(20): P(obj(21)), obj(7) + 0x3c: bytes([running, 0, 0, 0])})
    rets = dict(x[3], **{slot(obj(21), 1): typ})
    return regs(ecx=obj(7) + 0x40), args(obj(20)), ov, rets, x[4]


CASES += [
    {'name': 'DamageEffects::HandleMessage', 'image': 'sh3collisions', 'ova': 0x100066c0,
     'sym': '?HandleMessage@DamageEffects@@UAE_NPAVIBaseObject@MsgNet@@@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-07'], 'entry': 'COL-07', 'pops': {**SAVEDMG_POPS, obj(21) + 0x800 + 16: 0},
     'own_reads': [(obj(7) + 0x2c, obj(7) + 0x30), (obj(9) + 0x20, obj(9) + 0x24), (obj(7) + 0x78, obj(7) + 0x79),
                   ('__imp_?FindByID@sRuntimeInstance@@QAEPAU1@IIE@Z', 4), ('?g_pZonesProps@@3PAVCZonesProps@@A', 4)],   # (the COL-07 test: ours only)
     'off': lambda: _savedmg_on() or [_dehandle(), _dehandle(0, 0), _dehandle(0, 1), _dehandle(1, 0), _dehandle(typ=0x60)],
     'trigger': lambda pair, f: _savedmg_on() or trig([
         _it('not started, not running and the target NULL (no zones controller): running set, false without Action(0) '
             '(1.4b calls Action(0), which deletes the controller in the game)', _dehandle(0, 0, False),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not called(rn, ACT9) and
             (written(rn, obj(7) + 0x3c, 1) or b'\0')[0] == 1 and called(ro, ACT9)),
         _it('not started (running), g_pZonesProps NULL: false without Action(0)', _dehandle(1, 0, zp=False),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not called(rn, ACT9) and called(ro, ACT9))
     ])(pair, f),
     'fix_spec': 'trigger: no Action(0) when the start-up would fail'},
]


# =========================================================================== SH3Collisions: zone types < 0 (COL-08 / A2-SIM-01)
def _zstate(typ, level=0.5, water=10.0):
    """A CZoneState obj(0) (m_pZone +0x10 obj(1) with m_nType +0x08 typ, m_fLevel +0x14, m_fWater +0x20);
    g_pZonesProps obj(12) (m_pTypes +0x30 obj(3) + 0x100: 0x44 bytes per type, m_fCriticFlotation +0x14 = 5 + 10 k,
    5 for type -1)."""
    types = obj(3) + 0x100
    ov = {obj(0) + 0x10: P(obj(1)) + fbytes(level), obj(0) + 0x20: fbytes(water), obj(1) + 8: P(typ),
          obj(12) + 0x30: P(types)}
    for k in range(-1, 3):
        ov[types + 0x44 * k + 0x14] = fbytes(5.0 + 10 * max(k, 0))
    data = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(12)))]
    return regs(ecx=obj(0)), NOARGS, ov, {}, data


NOTYPE_FOLLOW = [(None, '?StabNoZoneType@@YAPAXXZ'), (None, '??0CZoneType@@QAE@XZ')]

CASES += [
    {'name': 'CZoneState::GetType', 'image': 'sh3collisions', 'ova': 0x100073d0,
     'sym': '?GetType@CZoneState@@UAEPAVCZoneType@@XZ', 'ret': 'ptr', 'switches': [], 'fixes': ['COL-08'],
     'entry': 'COL-08', 'follow': NOTYPE_FOLLOW, 'off': lambda: [_zstate(0), _zstate(2)],
     'trigger': trig([_it('zone type -1: the "no type" record (ours\' static), not the bytes in front of the type array '
                          '(1.4b: m_pTypes - 0x44)', _zstate(-1),
                          lambda rn, ro: returned(rn) and 0x10000000 <= rn['regs']['eax'] < 0x10040000 and
                          ro['regs']['eax'] == obj(3) + 0x100 - 0x44)]),
     'fix_spec': 'trigger: type -1 gives the no-type record'},
    {'name': 'CZoneState::GetFlood', 'image': 'sh3collisions', 'ova': 0x100073f0,
     'sym': '?GetFlood@CZoneState@@UAEMXZ', 'ret': 'float', 'switches': [], 'fixes': ['COL-08'],
     'entry': 'COL-08', 'follow': NOTYPE_FOLLOW,
     'off': lambda: [_zstate(0), _zstate(1), _zstate(1, 1.0), _zstate(0, water=2.0)],
     'trigger': trig([_it('zone type -1, water 10: compared with the no-type Critic Flotation 25: 0 (1.4b reads the '
                          'bytes in front of the type array, here 5: 10)', _zstate(-1),
                          lambda rn, ro: returned(rn) and st0(rn) == 0.0 and st0(ro) == 10.0)]),
     'fix_spec': 'trigger: type -1 uses the no-type record'},
]


def _oncol(ea, eb, zp=True):
    """SH3CollisionEffects::OnCollision(pair obj(1)): m_pA / m_pB obj(4) / obj(5), m_fEnergyA +0x40, m_fEnergyB +0x44;
    g_pZonesProps obj(12) (m_fCollisionFactor +0x44 10) or NULL.  A negative energy returns at once."""
    ov = {obj(1): P(obj(4)) + P(obj(5)), obj(1) + 0x40: fbytes(ea, eb), obj(12) + 0x44: fbytes(10.0)}
    data = [(0x10020680, '?g_pZonesProps@@3PAVCZonesProps@@A', P(obj(12) if zp else 0))]
    return regs(ecx=obj(0)), args(obj(1)), ov, {}, data


CASES += [
    {'name': 'SH3CollisionEffects::OnCollision', 'image': 'sh3collisions', 'ova': 0x10009c60,
     'sym': '?OnCollision@SH3CollisionEffects@@UAE_NPAUSColPair@@@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-08'], 'entry': 'COL-08', 'off': lambda: [_oncol(-1.0, -2.0), _oncol(1.0, -3.0)],
     'trigger': trig([_it('no Zones.cfg (g_pZonesProps NULL): false, no collision factor read (1.4b reads it through '
                          'NULL)', _oncol(-1.0, -2.0, False),
                          lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and faults(ro))]),
     'partial': 'the collision path past the energy test (two colliding ships) is not run',
     'fix_spec': 'trigger: no g_pZonesProps returns false'},
]


def _zprops(types, d):
    from t7cases_fixa_gcd import ALLOC_CUR
    return regs(ecx=obj(0)), args(types, d), {ALLOC_CUR: P(obj(9))}


def _zprops_off(pair):
    _zp_map(pair)
    from t7cases_fixa_gcd import ENGALLOC, BUMP
    import emucheck
    emucheck.INTRINSICS[ENGALLOC] = BUMP
    return [_zprops(3, 1), _zprops(2, 5), _zprops(1, 0)]


def _zprops_trig(pair, f):
    _zprops_off(pair)
    try:
        return trig([_it('Default -2 of 3 types: m_nDefault 0 (1.4b keeps -2, an index in front of the types)',
                         _zprops(3, -2), lambda rn, ro: returned(rn) and written(rn, obj(0) + 0x34, 2) == b'\0\0' and
                         written(ro, obj(0) + 0x34, 2) == b'\xfe\xff')])(pair, f)
    finally:
        _bump_off()


CASES += [
    {'name': 'CZonesProps::CZonesProps', 'image': 'sh3collisions', 'ova': 0x100114f0, 'sym': '??0CZonesProps@@QAE@HH@Z',
     'ret': 'ptr', 'switches': [], 'fixes': ['COL-08'], 'entry': 'COL-08', 'follow': ZP_FOLLOW[1:],
     'off': _zprops_off, 'trigger': _zprops_trig,
     'fix_spec': 'trigger: a negative Default is 0'},
]


# =========================================================================== SH3Collisions: COL-01
def _applydmg(ammo, hit):
    """ColisionableObject::ApplyDamage(ammo, expl obj(5), hit, false): this obj(0); ammo obj(4) (vtable obj(6))."""
    ov = fake_vtable(obj(6))
    ov[obj(4)] = P(obj(6))
    return regs(ecx=obj(0)), args(ammo, obj(5), hit, 0), ov


def _findnear(owner):
    """CZonesCtrl::FindNearest(p obj(1), 0.5, &dist obj(2), &index obj(2) + 4, flags 0 (no hierarchy), obj 0): this obj(0) (vtable obj(6),
    GetZoneCount [11] 0; m_nOwner +0x30 owner)."""
    ov = fake_vtable(obj(6))
    ov.update({obj(0): P(obj(6)), obj(0) + 0x30: P(owner), obj(1): fbytes(1, 2, 3)})
    return regs(ecx=obj(0)), args(obj(1), f32_(0.5), obj(2), obj(2) + 4, 0, 0), ov, {slot(obj(6), 11): 0}


VIT = 'VectorInverseTransform'

CASES += [
    {'name': 'ColisionableObject::ApplyDamage', 'image': 'sh3collisions', 'ova': 0x10003d60,
     'sym': '?ApplyDamage@ColisionableObject@@QAEHPAUsRuntimeInstance@@0PAUSRayHit@@_N@Z', 'ret': 'int', 'switches': [],
     'fixes': ['COL-01'], 'entry': 'COL-01', 'off': a_normal([_applydmg(obj(4), 0), _applydmg(0, 0)]),
     'trigger': trig([('no AmmoDamageInfo (a shooter gone): 0 (1.4b calls ammo->Randomize() through NULL)',
                       *_applydmg(0, obj(7)), lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and faults(ro))]),
     'partial': 'the damage path with a hit (zones, listeners, the network message) is not run',
     'fix_spec': 'trigger: no ammo returns 0'},
    {'name': 'CZonesCtrl::FindNearest', 'image': 'sh3collisions', 'ova': 0x1000ff30,
     'sym': '?FindNearest@CZonesCtrl@@QAEPAV1@PAMM0PAHIPAUsObject@@@Z', 'ret': 'ptr', 'switches': [],
     'fixes': ['COL-01'], 'entry': 'COL-01', 'pops': {obj(6) + 0x800 + 16 * 11: 0},
     'off': lambda: [_findnear(obj(3))],
     'trigger': trig([_it('zones not placed yet (m_nOwner 0): NULL at once (1.4b transforms the point by NULL->world, '
                          'the address 0x6C)', _findnear(0),
                          lambda rn, ro: returned(rn) and rn['regs']['eax'] == 0 and not called(rn, VIT) and
                          any(VIT in n and c['args'][1:2] == [0x6c] for c in ro['calls'] for n in c['callee']))]),
     'fix_spec': 'trigger: no owner returns NULL'},
]


def _colmsg(zones=True, body=True, shooter=True, flags=0):
    """ColisionableObject::HandleMessage(sender obj(20)) on its message interface (this = obj(0) + 0x48): m_bStarted
    this+0x13C 1, target this-0x1C obj(1), m_pBody this+0x80 obj(4) (vtable obj(6): Get44988 [19] -> the shooter
    obj(7) (target +0x2C obj(8), subObjects +0x20; FindByID: obj(9)) or NULL), m_pZones this+0x88 obj(3) or NULL
    (FindNearest: a stub, NULL); the sender: vtable obj(21) (GetObjectType [1] 0x50, a CAmmoDamageMessage), shooter
    +0x28 5, seed +0x2C, flags +0x30, position +0x34, attacker +0x40.  ApplyDamage / TransformPoint: stubs."""
    t = obj(0) + 0x48
    ov = fake_vtable(obj(6))
    ov.update(fake_vtable(obj(21)))
    ov.update({t + 0x13c: bytes([1, 0, 0, 0]), t - 0x1c: P(obj(1)), t + 0x80: P(obj(4) if body else 0),
               t + 0x88: P(obj(3) if zones else 0), obj(4): P(obj(6)), obj(7) + 0x2c: P(obj(8)), obj(8) + 0x20: P(obj(10)),
               obj(20): P(obj(21)), obj(20) + 0x28: P(5) + P(1234) + P(flags) + fbytes(1, 2, 3) + P(7)})
    rets = {slot(obj(21), 1): 0x50, slot(obj(6), 19): obj(7) if shooter else 0, FINDBYID: obj(9)}
    return regs(ecx=t), args(obj(20)), ov, rets


def _colmsg_off(pair):
    _map_range(pair, 0x10020330, 0x10021398, 0x60)     # (s_NetHit, a function static)
    return [_colmsg(), _colmsg(flags=2), _colmsg(zones=True, shooter=True, flags=3)]


APPLYDMG = '?ApplyDamage@ColisionableObject@@QAEHPAUsRuntimeInstance@@0PAUSRayHit@@_N@Z'


def _colmsg_trig(pair, f):
    _colmsg_off(pair)
    ad = lambda r: [c['args'] for c in r['calls'] if APPLYDMG in c['callee']]
    return trig([
        _it('a ship without zones (m_pZones NULL): the no-zone path, no FindNearest (1.4b calls it on NULL)',
            _colmsg(zones=False), lambda rn, ro: returned(rn) and not called(rn, 'FindNearest') and called(ro, 'FindNearest')),
        _it('no hydro controller (m_pBody NULL): true, no shooter lookup (1.4b calls through NULL)', _colmsg(body=False),
            lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and not ad(rn) and faults(ro)),
        _it('the shooter gone here: replayed with g_DefaultAmmoInfo (1.4b passes ammo NULL to ApplyDamage)',
            _colmsg(shooter=False),
            lambda rn, ro: returned(rn) and ad(rn) and ad(rn)[0][0] == 0x10021340 and ad(ro) and ad(ro)[0][0] == 0),
    ])(pair, f)


CASES += [
    {'name': 'ColisionableObject::HandleMessage', 'image': 'sh3collisions', 'ova': 0x100041e0,
     'sym': '?HandleMessage@ColisionableObject@@UAE_NPAVIBaseObject@MsgNet@@@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-01'], 'entry': 'COL-01', 'pops': {obj(21) + 0x800 + 16: 0, obj(6) + 0x800 + 16 * 19: 4},
     'off': _colmsg_off, 'trigger': _colmsg_trig,
     'partial': 'the message types other than 0x50 (ammo damage) are not run',
     'fix_spec': 'trigger: no zones / no body / no shooter'},
]


# =========================================================================== SH3Collisions: SH3ColManager::Explode (COL-02)
def _explode(geom=True, dist2=1e6):
    """SH3ColManager::Explode(p obj(2), radius 5, ammo obj(1) (vtable obj(11): IsKindOf [2] 0, neither SimAmmo nor
    AmmoDamageInfo), hit obj(3) (m_pHit +0x40 / m_pSource +0x44 NULL, m_pColObj +0x5C the target obj(5))): this obj(0);
    g_ColisionableObjects: one node obj(4) (next +0x04 NULL, owner +0x0C obj(6)); obj(6)'s target +0x2C obj(7)
    (geometry +0x28 obj(8) with radius +0x94 1, or NULL), m_fDist2 +0x1C8 dist2.  ApplyDamage: a stub."""
    ov = fake_vtable(obj(11))
    ov.update({obj(1): P(obj(11)), obj(2): fbytes(1, 2, 3), obj(3) + 0x40: P(0) + P(0), obj(3) + 0x5c: P(obj(5)),
               obj(4) + 4: P(0), obj(4) + 0xc: P(obj(6)), obj(6) + 0x2c: P(obj(7)), obj(6) + 0x1c8: fbytes(dist2),
               obj(7) + 0x28: P(obj(8) if geom else 0), obj(8) + 0x94: fbytes(1.0)})
    data = [(0x100202d4, '?g_ColisionableObjects@@3PAUsAutoList@@A', P(obj(4)))]
    return regs(ecx=obj(0)), args(obj(2), f32_(5.0), obj(1), obj(3)), ov, {slot(obj(11), 2): 0}, data


def _explode_off(pair):
    _map_range(pair, 0x100205d0, 0x100215d0, 0x60)     # (s_RayHit)
    return [_explode(), _explode(dist2=0.5)]


CASES += [
    {'name': 'SH3ColManager::Explode', 'image': 'sh3collisions', 'ova': 0x1000d2a0,
     'sym': '?Explode@SH3ColManager@@UAEXPAMMPAUsRuntimeInstance@@PAUSRayHit@@@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-02'], 'entry': 'COL-02', 'pops': {obj(11) + 0x800 + 32: 4}, 'off': _explode_off,
     'trigger': lambda pair, f: _explode_off(pair) and trig([
         _it('a collisionable object without geometry in the area loop (a target hit): skipped (1.4b reads '
             'NULL->geometry->radius)', _explode(False), lambda rn, ro: returned(rn) and faults(ro))])(pair, f),
     'partial': 'the objects inside the radius (IntersectSphereWithBB, ApplyDamage per object) are not run',
     'fix_spec': 'trigger: an object without geometry is skipped'},
]


# =========================================================================== SH3Collisions: CExplossive::Explode (COL-03, COL-19)
FINDCTL = 'imp:utils.dll!?FindCtl@utl@@YAPAUsController@@PAUsObject@@I_N@Z'
FINDCONTROLLER = '?FindController@@YAPAUsController@@IPAUsObject@@_N@Z'
RMOBJ = '?RemoveObject@CCellGrid@@QAEXPAUsObject@@@Z'


def _xplode(parent=False, hit=False, so=False, grid=True):
    """CExplossive::Explode(obj obj(2)): this obj(0) (m_fMaxRadius +0x28 10, m_pOwner +0x38 obj(1), the effects
    +0x44 / +0x48 NULL); FindCtl -> the collision manager obj(3) (vtable obj(13): RayCollide [14] -> the hit obj(4)
    (m_pBody +0x58 obj(5)) or NULL, Explode [16] a stub); obj(2): parent +0x2C obj(6) (vtable obj(16), RemoveChild [12])
    or NULL; FindController -> the static object obj(7) (m_pGrid +0x4C obj(8) or NULL) or NULL."""
    ov = fake_vtable(obj(13))
    ov.update(fake_vtable(obj(16)))
    ov.update({obj(0) + 0x28: fbytes(10.0), obj(0) + 0x38: P(obj(1)), obj(0) + 0x44: P(0) + P(0), obj(3): P(obj(13)),
               obj(4) + 0x58: P(obj(5)), obj(2) + 0x2c: P(obj(6) if parent else 0), obj(6): P(obj(16)),
               obj(7) + 0x4c: P(obj(8) if grid else 0)})
    rets = {FINDCTL: obj(3), slot(obj(13), 14): obj(4) if hit else 0, slot(obj(13), 16): 0, slot(obj(16), 12): 0,
            FINDCONTROLLER: obj(7) if so else 0}
    return regs(ecx=obj(0)), args(obj(2)), ov, rets


RMCHILD = slot(obj(16), 12)

CASES += [
    {'name': 'CExplossive::Explode', 'image': 'sh3collisions', 'ova': 0x10008290,
     'sym': '?Explode@CExplossive@@QAE_NPAUsObject@@@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-19', 'COL-03'],
     'entry': 'COL-19', 'pops': {obj(13) + 0x800 + 16 * 14: 0x10, obj(13) + 0x800 + 16 * 16: 0x10,
                                 obj(16) + 0x800 + 16 * 12: 0xc},
     'off': lambda: [_xplode(), _xplode(False, False, True)],
     'trigger': trig([
         _it('COL-19: a hit on a body, the exploding object without a parent: no push (1.4b reads NULL->parent->world)',
             _xplode(False, True), lambda rn, ro: returned(rn) and faults(ro)),
         _it('COL-19: a static object before its first Action (m_pGrid NULL): no RemoveObject (1.4b calls it on NULL)',
             _xplode(True, False, True, False),
             lambda rn, ro: returned(rn) and not called(rn, RMOBJ) and called(ro, RMOBJ)),
         _it('COL-03: an exploded object with a parent: m_pOwner cleared (spent) and RemoveChild(obj, true: deferred, '
             'true) (1.4b: RemoveChild(obj, false, true), m_pOwner kept)', _xplode(True),
             lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x38) == 0 and
             [c['args'][:3] for c in rn['calls'] if RMCHILD in c['callee']] == [[obj(2), 1, 1]] and
             [c['args'][:3] for c in ro['calls'] if RMCHILD in c['callee']] == [[obj(2), 0, 1]]),
     ]),
     'fix_spec': 'trigger: no push without a parent, no RemoveObject without a grid, deferred removal'},
]


# =========================================================================== SH3Collisions: CHitListeners::OnHit (COL-16)
HL_ONHIT = slot(obj(15), 1)


def _hl_unreg():
    """The listeners' OnHit [1] (vtable obj(15)): obj(5)'s unregisters itself (erases the first element of the
    listener vector at obj(0) +0x08..+0x0C, as std::vector::erase), the others do nothing."""
    L = obj(0)
    c = bytearray(b'\x81\xf9' + P(obj(5)) + b'\x75\x00' + b'\xa1' + P(L + 8) + b'\x8b\x15' + P(L + 0xc))
    loop = len(c)
    c += b'\x8d\x48\x04' + b'\x39\xd1' + b'\x73\x00'
    j2 = len(c) - 1
    c += b'\x8b\x48\x04' + b'\x89\x08' + b'\x83\xc0\x04' + b'\xeb' + bytes([(loop - (len(c) + 2)) & 0xff])
    c[j2] = len(c) - (j2 + 1)
    c += b'\x83\x2d' + P(L + 0xc) + b'\x04'
    c[7] = len(c) - 8
    c += b'\xc2\x04\x00'
    return bytes(c)


def _hl(listeners):
    """CHitListeners::OnHit(hit obj(1)): this obj(0), m_List +0x08..+0x0C over obj(2) (the listeners, vtable obj(15))."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0) + 8: P(obj(2)) + P(obj(2) + 4 * len(listeners)) + P(obj(2) + 0x40), obj(2): b''.join(P(l) for l in listeners),
          ALLOC_CUR: P(obj(9))}
    ov.update(fake_vtable(obj(15)))
    for l in (5, 6, 7):
        ov[obj(l)] = P(obj(15))
    return regs(ecx=obj(0)), args(obj(1)), ov


def _nofault(run, pair, f):
    """run a trigger with emucheck.NULL_FAULT off: ours' exception frame writes fs:[0], which the emulator maps at 0"""
    import emucheck
    emucheck.NULL_FAULT = False
    try:
        return run(pair, f)
    finally:
        emucheck.NULL_FAULT = True


def _hl_on():
    """the listener intrinsic; EngAlloc (ours' copy of the vector): the bump allocator from obj(9)"""
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC, BUMP
    emucheck.INTRINSICS[HL_ONHIT] = _hl_unreg()
    emucheck.INTRINSICS[ENGALLOC] = BUMP


_VX = '?$vector@PAVIExplosive@@V?$allocator@PAVIExplosive@@@std@@@std@@'
HL_FOLLOW = [(None, '??0' + _VX + 'QAE@ABV01@@Z'), (None, '?_Buy@' + _VX + 'IAE_NI@Z'),
             (None, '??$_Ucopy@Vconst_iterator@' + _VX + '@' + _VX + 'IAEPAPAVIExplosive@@Vconst_iterator@01@0PAPAV2@@Z'),
             (None, '??$_Uninit_copy@Vconst_iterator@?$vector@PAVIExplosive@@V?$allocator@P'
                    'AVIExplosive@@@std@@@std@@PAPAVIExplosive@@V?$allocator@PAVIExplosive@@@3@@std@@YAPAPAVIExplosive@@Vconst_iterator@?$vector@PAVIExplosive@@V?$allocator@PAVIExplosive@@@std@@@0@0PAPAV1@AAV?$allocator@PAVIExplosive@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z'),
             (None, '?construct@?$allocator@PAVIExplosive@@@std@@QAEXPAPAVIExplosive@@ABQAV3@@Z')]


CASES += [
    {'name': 'CHitListeners::OnHit', 'image': 'sh3collisions', 'ova': 0x100039f0,
     'sym': '?OnHit@CHitListeners@@QAEXPAUSRayHit@@@Z', 'ret': 'void', 'switches': [], 'fixes': [],     # (the copy: every call)
     'entry': 'COL-16', 'pops': {obj(15) + 0x800 + 16: 4},
     'follow': HL_FOLLOW, 'off': lambda: _hl_on() or [_hl([obj(6), obj(7)]), _hl([obj(7)]), _hl([])],
     'trigger': lambda pair, f: _hl_on() or _nofault(trig([
         ('the first of three listeners unregisters in its OnHit: all three are called (1.4b skips the second, which '
          'moved into the erased slot)', *_hl([obj(5), obj(6), obj(7)]),
          lambda rn, ro: returned(rn) and [c['callee'] for c in rn['calls']].count(frozenset([HL_ONHIT])) == 3 and
          [c['callee'] for c in ro['calls']].count(frozenset([HL_ONHIT])) == 2)]), pair, f),
     'fix_spec': 'trigger: a listener unregistering in OnHit does not hide the next one'},
]


# =========================================================================== SH3Collisions: CShipDamageState registry (COL-12)
COLALIVE = '?ColHitListenersAlive@@YA_NPAX@Z'


def _sds(registry=0):
    """CShipDamageState::Action(0.1), the first run (m_bFlag +0x44 0, m_pOwner +0x40 NULL): this obj(0), target +0x2C
    obj(2) (subObjects +0x20; FindByID: obj(5)); FindCtl -> the ColisionableObject obj(4) (m_fHitPoints +0xB4 100,
    vtable obj(14): Message [3] -> the hit listeners obj(3) (vtable obj(13): Register [1], Unregister [2]));
    m_pRegistry +0x6C / m_pMgrRegistry +0x70 (ours only) = registry, 0."""
    ov = fake_vtable(obj(13))
    ov.update(fake_vtable(obj(14)))
    ov.update({obj(0) + 0x2c: P(obj(2)), obj(0) + 0x40: P(0) + bytes(4), obj(0) + 0x6c: P(registry) + P(0),
               obj(2) + 0x20: P(obj(10)), obj(4): P(obj(14)), obj(4) + 0xb4: fbytes(100.0), obj(3): P(obj(13))})
    rets = {FINDCTL: obj(4), FINDBYID: obj(5), slot(obj(14), 3): obj(3), slot(obj(13), 1): 0, slot(obj(13), 2): 0}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov, rets


SDS_POPS = {obj(14) + 0x800 + 16 * 3: 0xc, obj(13) + 0x800 + 16: 4, obj(13) + 0x800 + 32: 4}


def _sds_off(pair):
    for k in range(4):
        _own_member(pair, '__col_SDS_m_pRegistry%d' % k, obj(0) + 0x6c + k)
    return [_sds()]


def _sds_trig(pair, f):
    _sds_off(pair)
    import emucheck
    out = []
    rg, a, ov, rets = _sds()
    emucheck.RET_OF.update(rets)
    try:
        rn = pair.run_new(f, rg, a, ov, (), True)
        out.append(('Action registers with the ColisionableObject\'s hit listeners and keeps them in m_pRegistry (1.4b '
                     'has no such member)', returned(rn) and wint(rn, obj(0) + 0x6c) == obj(3)))
        nva = pair.new.by_name['??1CShipDamageState@@UAE@XZ']
        fd = (f[0], f[1], nva, pair.new.extent(nva))
        unreg = 'indirect:0x%08x' % (obj(13) + 0x800 + 32)
        for alive in (1, 0):
            rg, a, ov, rets = _sds(obj(3))
            emucheck.RET_OF[COLALIVE] = alive
            rn = pair.run_new(fd, rg, NOARGS, ov, (), True)
            got = [c['args'][:1] for c in rn['calls'] if unreg in c['callee']]
            out.append(('~CShipDamageState (ours only: 1.4b has no destructor, a deleted listener stays registered): '
                        'registry %s: %s' % ('alive' if alive else 'gone', 'Unregister(this)' if alive else 'nothing'),
                        returned(rn) and got == ([[obj(0) + 0x48]] if alive else [])))
    finally:
        for n in list(rets) + [COLALIVE]:
            emucheck.RET_OF.pop(n, None)
    return out


CASES += [
    {'name': 'CShipDamageState::Action', 'image': 'sh3collisions', 'ova': 0x10012130,
     'sym': '?Action@CShipDamageState@@UAEXM@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-12'], 'entry': 'COL-12',
     'pops': {**SDS_POPS, obj(13) + 0x800 + 16 * 3: 0}, 'own_statics': ['__col_SDS_m_pRegistry%d' % k for k in range(4)],
     'own_reads': [(obj(0) + 0x74, obj(0) + 0x78)],     # (m_fCollCool, COL-13: ours only)
     'off': _sds_off, 'trigger': _sds_trig,
     'fix_spec': 'trigger: the registry is kept and the destructor unregisters while it lives'},
]


# =========================================================================== SH3Collisions: RestrictMovement (COL-20)
def _rm(radius, geom=True, move=(3.0, 0.0, 0.0), georad=1.0):
    """RestrictMovement::Action(0.1) after its first run (m_bInit +0x40 1, m_pModel +0x94 obj(3)): this obj(0),
    m_fRadius +0x44, the last position +0x88 (0, 0, 0); target +0x2C obj(1) (world.t +0x90 = move, geometry +0x28
    obj(2) (radius +0x94 georad) or NULL).  Push: a stub."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: bytes([1, 0, 0, 0]) + fbytes(radius), obj(0) + 0x88: fbytes(0, 0, 0),
          obj(0) + 0x94: P(obj(3)), obj(1) + 0x28: P(obj(2) if geom else 0), obj(1) + 0x90: fbytes(*move),
          obj(2) + 0x94: fbytes(georad)}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov


PUSH = '?Push@RestrictMovement@@QAEXPAM@Z'

CASES += [
    {'name': 'RestrictMovement::Action', 'image': 'sh3collisions', 'ova': 0x10008d90,
     'sym': '?Action@RestrictMovement@@UAEXM@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-20'], 'entry': 'COL-20',
     'off': a_normal([_rm(1.0), _rm(0.0), _rm(2.0, move=(0.5, 0.2, 0.0)), _rm(0.0, georad=0.4)]),
     'trigger': trig([
         ('Radius 0 and no geometry: returns (1.4b reads NULL->geometry->radius)', *_rm(0.0, False),
          lambda rn, ro: returned(rn) and faults(ro)),
         ('a step of 0 (Radius 0, geometry radius 0): only the final Push (1.4b steps forever)', *_rm(0.0, georad=0.0),
          lambda rn, ro: returned(rn) and [c['callee'] for c in rn['calls']].count(frozenset([PUSH])) == 1 and
          ro['outcome'] != 'return'),
         ('a negative Radius (step < 0): only the final Push (1.4b steps away forever)', *_rm(-1.0),
          lambda rn, ro: returned(rn) and [c['callee'] for c in rn['calls']].count(frozenset([PUSH])) == 1 and
          ro['outcome'] != 'return')]),
     'partial': 'the no-progress break (a step below half an ulp of s) needs some 2^24 steps; not run',
     'fix_spec': 'trigger: no geometry / a step <= 0'},
]


def _rmpush(geom=True, parent=True, hits=0):
    """RestrictMovement::Push(sphere obj(4)): this obj(0) (m_pModel +0x94 obj(3): geometry +0x28 obj(5) or NULL);
    target +0x2C obj(1) (parent +0x2C obj(6) or NULL); IntersectSphereMesh answers `hits` (a stub)."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x94: P(obj(3)), obj(3) + 0x28: P(obj(5) if geom else 0),
          obj(1) + 0x2c: P(obj(6) if parent else 0), obj(4): fbytes(0, 0, 0, 1.0)}
    return regs(ecx=obj(0)), args(obj(4)), ov, {ISM: hits}


ISM = 'imp:utils.dll!?IntersectSphereMesh@utl@@YA_NPAUsGeometry@@AAUQuat@@AAY02M2AAM@Z'
VIR = 'VectorInverseRotate'

CASES += [
    {'name': 'RestrictMovement::Push', 'image': 'sh3collisions', 'ova': 0x10008c40, 'sym': PUSH, 'ret': 'void',
     'switches': [], 'fixes': ['COL-20'], 'entry': 'COL-20',
     'off': lambda: [_rmpush(), _rmpush(hits=1), _rmpush(parent=True, hits=0)],
     'trigger': trig([
         _it('the model without geometry: returns before IntersectSphereMesh (1.4b passes it NULL)', _rmpush(False),
             lambda rn, ro: returned(rn) and not called(rn, 'IntersectSphereMesh') and called(ro, 'IntersectSphereMesh')),
         _it('a hit on a parentless object: returns before the push (1.4b rotates by NULL->parent->world)',
             _rmpush(parent=False, hits=1), lambda rn, ro: returned(rn) and not called(rn, VIR) and called(ro, VIR))]),
     'fix_spec': 'trigger: no geometry / no parent'},
]


# =========================================================================== SH3Collisions: SH3ColManager::RayCollide (COL-22)
def _raycol(terrain=True, stale=0):
    """SH3ColManager::RayCollide(from NULL, to obj(1), 1, source 0) with no collisionable object: this obj(0) (vtable
    obj(10): TerrainCollide [15] -> the terrain hit obj(3) (point +0x0C) or NULL); g_StaticObjects empty;
    s_RayHit.m_pHit (+0x40) = stale (an earlier query's object)."""
    ov = fake_vtable(obj(10))
    ov.update({obj(0): P(obj(10)), obj(1): fbytes(1, 2, 3), obj(3) + 0xc: fbytes(4, 5, 6)})
    data = [(0x100202d4, '?g_ColisionableObjects@@3PAUsAutoList@@A', P(0)),
            (0x100206dc, '?g_StaticObjects@@3PAUsAutoList@@A', P(0)), (0x10020610, 0x10021610, P(stale))]
    return regs(ecx=obj(0)), args(0, obj(1), f32_(1.0), 0), ov, {slot(obj(10), 15): obj(3) if terrain else 0}, data


def _raycol_off(pair):
    _map_range(pair, 0x100205d0, 0x100215d0, 0x60)     # (s_RayHit)
    return [_raycol(), _raycol(False), _raycol(False, obj(7))]


CASES += [
    {'name': 'SH3ColManager::RayCollide', 'image': 'sh3collisions', 'ova': 0x1000c8b0,
     'sym': '?RayCollide@SH3ColManager@@UAEPAUSRayHit@@PAM0MPAX@Z', 'ret': 'ptr', 'switches': [], 'fixes': ['COL-22'],
     'entry': 'COL-22', 'pops': {obj(10) + 0x800 + 16 * 15: 0xc}, 'off': _raycol_off,
     'trigger': lambda pair, f: _raycol_off(pair) and trig([
         _it('a terrain hit after a query that hit an object: m_pHit cleared (1.4b reports the terrain hit with the '
             'earlier object)', _raycol(True, obj(7)),
             lambda rn, ro: returned(rn) and wint(rn, 0x10021610) == 0 and wint(ro, 0x10020610) in (None, obj(7)))])(pair, f),
     'fix_spec': 'trigger: a terrain hit names no object'},
]


# =========================================================================== EnvSim: VisualDamage::OnHit (COL-25, COL-26)
def _vd(level=0.5, loaded=1, decal=True, verts=True, nfaces=0, faces=True, nmat=1, dirlen=1.0):
    """VisualDamage::OnHit(hit obj(1) (m_vDir +0x24), level): this obj(0) (m_fMaxDamage +0x40 1, m_fMinDamage +0x44
    0.1, m_bLoaded +0x9C, m_pDecal +0xA0 obj(2) (geometry +0x28 obj(3): numMaterials +0x34 nmat, vertices +0x38
    obj(8)) or NULL); target +0x2C obj(4) (geometry +0x28 obj(5): numVertices 0, numFaces nfaces, vertices obj(6) or
    NULL, faces +0x44 obj(7) or NULL).  EngAlloc: the bump allocator from obj(9)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0) + 0x2c: P(obj(4)), obj(0) + 0x40: fbytes(1.0, 0.1), obj(0) + 0x9c: bytes([loaded, 0, 0, 0]),
          obj(0) + 0xa0: P(obj(2) if decal else 0), obj(2) + 0x28: P(obj(3)), obj(3) + 0x34: P(nmat) + P(obj(8)),
          obj(4) + 0x28: P(obj(5)), obj(5) + 0x28: P(0) + P(nfaces), obj(5) + 0x38: P(obj(6) if verts else 0),
          obj(5) + 0x44: P(obj(7) if faces else 0), obj(1) + 0x24: fbytes(dirlen, 0, 0), ALLOC_CUR: P(obj(9))}
    return regs(ecx=obj(0)), args(obj(1), f32_(level)), ov


def _vd_on():
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC, BUMP
    emucheck.INTRINSICS[ENGALLOC] = BUMP


def _vd_trig(pair, f):
    _vd_on()
    nalloc = lambda r: sum(1 for c in r['calls'] if 'EngAlloc' in sorted(c['callee'])[0])
    try:
        return trig([
            ('COL-25: before the first Action (m_bLoaded 0, no decal object): false at once (1.4b goes on to '
             'NULL->geometry of the decal)', *_vd(loaded=0, decal=False),
             lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and not rn['calls'] and faults(ro)),
            ('COL-25: a mesh with faces but no face planes: false, the buffers freed (1.4b reads NULL planes)',
             *_vd(nfaces=2, faces=False), lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0 and
             called(rn, 'EngFree') and faults(ro)),
            ('COL-26: a decal with 256 materials: no new decal, three Random32 draws kept (1.4b adds material 256, '
             'whose byte index wraps)', *_vd(nmat=256), lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 0
             and [sorted(c['callee'])[0] for c in rn['calls']].count('imp:kernel.dll!?Random32@@YAIXZ') == 3 and
             nalloc(rn) == 2 and (faults(ro) or nalloc(ro) > 2)),
        ])(pair, f)
    finally:
        _bump_off()


CASES += [
    {'name': 'VisualDamage::OnHit', 'image': 'envsim', 'ova': 0x10012a20, 'sym': '?OnHit@VisualDamage@@QAE_NPAUSRayHit@@M@Z',
     'ret': 'bool', 'switches': [], 'fixes': ['COL-25', 'COL-26'], 'entry': 'COL-25',
     'own_reads': [(obj(0) + 0x9c, obj(0) + 0xa4), (obj(2) + 0x28, obj(2) + 0x2c), (obj(4) + 0x28, obj(4) + 0x2c), (obj(0) + 0x2c, obj(0) + 0x30),
                   (obj(5) + 0x28, obj(5) + 0x2c)],                                 # (the COL-25 tests: ours only)
     'off': lambda: _vd_on() or [_vd(0.05), _vd(dirlen=0.01), _vd(verts=False)],
     'trigger': _vd_trig,
     'partial': 'a decal actually built (the mesh walk, the decal geometry grown) is not run',
     'fix_spec': 'trigger: no decal object / no planes / 256 materials'},
]


# =========================================================================== EnvSim: the weather messages (COL-28)
GRC = 'imp:kernel.dll!?GetRuntimeClass@sRuntimeClass@@SAPAU1@PAD@Z'
MP_CHAIN = [GRC, slot(obj(13), 5), slot(obj(14), 3)]


def _mp_on():
    """GetMultiplayerMaster's chain as silent intrinsics (ours evaluates it twice: the COL-28 NULL test, then the
    call): sRuntimeClass::GetRuntimeClass -> the pointer at obj(12) (obj(3) or NULL), obj(3)'s [5] -> obj(4),
    obj(4)'s [3] -> the session obj(5) (vtable obj(15): GetMode [31] a stub)."""
    import emucheck
    emucheck.INTRINSICS[GRC] = b'\xa1' + P(obj(12)) + b'\xc3'
    emucheck.INTRINSICS[MP_CHAIN[1]] = b'\xb8' + P(obj(4)) + b'\xc2\x0c\x00'
    emucheck.INTRINSICS[MP_CHAIN[2]] = b'\xb8' + P(obj(5)) + b'\xc2\x0c\x00'
    emucheck.SILENT.update(MP_CHAIN)


def _mp_ov(master=True, mode=2):
    ov = {}
    for v in (13, 14, 15):
        ov.update(fake_vtable(obj(v)))
    ov.update({obj(12): P(obj(3) if master else 0), obj(3): P(obj(13)), obj(4): P(obj(14)), obj(5): P(obj(15))})
    return ov, {slot(obj(15), 31): mode}


def _tmsg(mgr=True, master=True, mode=2):
    """CNSEnvMgrTimeMsg::OnReceive(0): this obj(0) (m_pMgr +0x20 obj(1) or NULL, m_nTime +0x28 7)."""
    ov, rets = _mp_ov(master, mode)
    ov.update({obj(0) + 0x20: P(obj(1) if mgr else 0), obj(0) + 0x28: P(7)})
    return regs(ecx=obj(0)), args(0), ov, rets


def _dtmsg(mgr=True, master=True, mode=2):
    """CNSEnvMgrDateTimeMsg::OnReceive(0): this obj(0) (m_pMgr +0x20 obj(1) or NULL, m_nDate / m_nTime 1, 2)."""
    ov, rets = _mp_ov(master, mode)
    ov.update({obj(0) + 0x20: P(obj(1) if mgr else 0), obj(0) + 0x28: P(1) + P(2)})
    return regs(ecx=obj(0)), args(0), ov, rets


def _msg_case(name, ova, sym, mk):
    return {'name': name, 'image': 'envsim', 'ova': ova, 'sym': sym, 'ret': 'bool', 'switches': [], 'fixes': ['COL-28'],
            'entry': 'COL-28', 'pops': {obj(15) + 0x800 + 16 * 31: 0},
            'follow': [(None, '?GetMultiplayerMaster@@YAPAUIMultiplayerSession@@XZ')],
            'own_reads': [(obj(0) + 0x20, obj(0) + 0x24)],
            'off': lambda: _mp_on() or [mk(), mk(mode=3)],
            'trigger': lambda pair, f: _mp_on() or trig([
                _it('a type-created copy (m_pMgr NULL): true at once (1.4b writes through NULL)', mk(False),
                    lambda rn, ro: returned(rn) and rn['regs']['eax'] & 0xff == 1 and faults(ro)),
                _it('no multiplayer session: no GetMode (1.4b calls it through NULL)', mk(master=False),
                    lambda rn, ro: returned(rn) and not called(rn, 'indirect:') and faults(ro))])(pair, f),
            'fix_spec': 'trigger: no manager / no session'}


CASES += [
    _msg_case('CNSEnvMgrTimeMsg::OnReceive', 0x1000c140, '?OnReceive@CNSEnvMgrTimeMsg@@UAE_NPAVIMessenger@MsgNet@@@Z', _tmsg),
    _msg_case('CNSEnvMgrDateTimeMsg::OnReceive', 0x1000c280, '?OnReceive@CNSEnvMgrDateTimeMsg@@UAE_NPAVIMessenger@MsgNet@@@Z',
              _dtmsg),
]


# =========================================================================== EnvSim: SEnvMgr::Animate's client branch (COL-27)
def _anim(rain=True, clouds=True, idx=(1, 1, 1, 1, 1, 1)):
    """SEnvMgr::Animate(0.1) on a multiplayer client with a received weather message (m_bNetWeather +0x4D8 1,
    m_bMaster +0x4DB 0, m_bMPMode3 +0x4DC 0, m_bUseControllersWeatherData +0x60 0): this obj(0), m_pRoot +0x394
    obj(1), m_pClouds +0x388 obj(2) or NULL, m_pRain +0x390 obj(3) or NULL; the received indices (m_net +0x410):
    CloudsChange +0x74, CloudsCurrent +0x80, CloudsFrom / To +0x90, FogCurrent / Target +0xA0 = idx."""
    n = obj(0) + 0x410
    ov = {obj(0) + 0x60: bytes(4), obj(0) + 0x388: P(obj(2) if clouds else 0), obj(0) + 0x390: P(obj(3) if rain else 0),
          obj(0) + 0x394: P(obj(1)), obj(0) + 0x4d8: bytes([1, 0, 0, 0, 0, 0, 0, 0]),
          n + 0x74: P(idx[0]), n + 0x80: P(idx[1]), n + 0x90: P(idx[2]) + P(idx[3]), n + 0xa0: P(idx[4]) + P(idx[5])}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov


CASES += [
    {'name': 'SEnvMgr::Animate', 'image': 'envsim', 'ova': 0x1000d8c0, 'sym': '?Animate@SEnvMgr@@QAEXM@Z', 'ret': 'void',
     'switches': [], 'fixes': ['COL-27'], 'entry': 'COL-27',
     'own_reads': [('?g_cpEnvSim@@3UCPEnvSimGate@@A', 0x1c)],      # (g_cpEnvSim: the community patch gates, ours only, all off)
     'off': a_normal([_anim(), _anim(idx=(0, 2, 0, 2, 0, 3)), _anim(idx=(2, 0, 2, 0, 3, 0))]),
     'trigger': trig([
         ('a client without the Rain / Clouds objects: the received values are not written through NULL (1.4b '
          'writes through NULL)', *_anim(False, False), lambda rn, ro: returned(rn) and faults(ro)),
         ('received indices out of range (clouds 7, -1, 5, 9; fog 6, -2): clamped to 0..2 / 0..3 (1.4b stores them, '
          'indices into the weather and fog tables)', *_anim(idx=(7, -1, 5, 9, 6, -2)),
          lambda rn, ro: returned(rn) and wint(rn, obj(0) + 0x2b8) == 3 and wint(rn, obj(0) + 0x2bc) == 0 and
          wint(ro, obj(0) + 0x2b8) == 6)]),
     'partial': 'the master branch (no COL-27 site) is run only as far as the client takes it',
     'fix_spec': 'trigger: no Rain / Clouds, indices out of range'},
]


# =========================================================================== EnvSim: Rain (COL-30)
RAIN_WRAP = '?Wrap@Rain@@QAE_NPAURainDrop@@PAM@Z'


def _rain(drops, intensity=1.0):
    """Rain::Action(0.1) after its first run (m_bInit +0xFAB0 1): this obj(0), m_nDrops +0x58, m_fIntensity /
    m_fTargetIntensity +0x74 = intensity, m_fHalfHeight +0xFAA8 0.2, the wind timer +0xFAC4 5 (no new random wind),
    m_pRoot +0xFAC8 NULL; the drops +0x84 (2000 of 0x20 bytes) zero.  Wrap: a stub (true: no new size)."""
    ov = {obj(0) + 0x58: P(drops), obj(0) + 0x74: fbytes(intensity, intensity, 1.0) + P(1),
          obj(0) + 0x84: bytes(0x20 * 2000), obj(0) + 0xfa84: fbytes(7, 7, 7), obj(0) + 0xfaa8: fbytes(0.2, 0.4),
          obj(0) + 0xfab0: bytes([1, 0, 0, 0]) + fbytes(0, 0, 0, 0, 5.0) + P(0)}
    return regs(ecx=obj(0)), args(f32_(0.1)), ov, {RAIN_WRAP: 1}


CASES += [
    {'name': 'Rain::Action', 'image': 'envsim', 'ova': 0x10005a20, 'sym': '?Action@Rain@@UAEXM@Z', 'ret': 'void',
     'switches': [], 'fixes': ['COL-30'], 'entry': 'COL-30', 'off': lambda: [_rain(3), _rain(0), _rain(-5), _rain(3, 0.0)],
     'own_reads': [(0x100150b4, 0x100150b8)],   # (1.4b loads the Random32 IAT slot early; codegen)
     'trigger': lambda pair, f: _nofault(trig([_it('DropsNumber 2002: the drop loop stops at the array\'s 2000 (1.4b moves drops 2000 and 2001, '
                          'the bytes after the array: m_vWind, m_vCamPos)', _rain(2002),
                          lambda rn, ro: returned(rn) and not wrote_any(rn, obj(0) + 0xfa84, obj(0) + 0xfa90) and
                          (faults(ro) or wrote_any(ro, obj(0) + 0xfa84, obj(0) + 0xfa90)))]), pair, f),
     'fix_spec': 'trigger: at most 2000 drops (NULL_FAULT off: sCamera::camlist, an import, reads as NULL here)'},
]


def _rainbr(drops, intensity=1.0):
    """Rain::BeforeRender(cam obj(1), tr 0, true): this obj(0) as _rain, m_pRoot NULL; the camera's methods are
    imports (stubs: ProjectToViewport 0, so no line is drawn)."""
    x = _rain(drops, intensity)
    return regs(ecx=obj(0)), args(obj(1), 0, 1), x[2], {PTV: 0}


PTV = 'imp:kernel.dll!?ProjectToViewport@sCamera@@QAE_NPAM0@Z'


def _rainbr_off(pair):
    """the function statics s_pos, s_dir, s_view and the guard mapped; Transform3D(bool) as in _cpart_on"""
    import emucheck
    # (ours: unnamed, right after g_RainClass in .bss; found from it, the image layout moves it)
    _map_range(pair, 0x10020188, pair.new.by_name['?g_RainClass@@3VRainClass@@A'] + 0x1c, 0x50)
    emucheck.INTRINSICS[T3D_CTOR] = b'\x8a\x44\x24\x04\x88\x41\x30\x8b\xc1\xc2\x04\x00'
    emucheck.SILENT.add(T3D_CTOR)
    return [_rainbr(3), _rainbr(0), _rainbr(4, 0.5)]
CASES += [
    {'name': 'Rain::BeforeRender', 'image': 'envsim', 'ova': 0x10005510,
     'sym': '?BeforeRender@Rain@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 'ret': 'bool', 'switches': [],
     'fixes': ['COL-30'], 'entry': 'COL-30', 'off': _rainbr_off,
     'own_reads': [(0x1001508c, 0x10015090)],       # (1.4b's IAT slot of Transform3D(bool), inline in ours)
     'trigger': lambda pair, f: _rainbr_off(pair) and trig([_it('DropsNumber 2002 at full intensity: 2000 drops projected (1.4b projects 2002, the last two '
                          'from the bytes after the array)', _rainbr(2002),
                          lambda rn, ro: returned(rn) and sum(1 for c in rn['calls'] if called({'calls': [c]}, 'ProjectToViewport')) == 2000
                          and sum(1 for c in ro['calls'] if called({'calls': [c]}, 'ProjectToViewport')) == 2002)])(pair, f),
     'fix_spec': 'trigger: at most 2000 drops drawn'},
]


# =========================================================================== SH3Collisions: CZonesMesh::Validate (COL-10)
def _zvalid(bad_box=None):
    """CZonesMesh::Validate(report obj(3) (vtable obj(13): Report [0]), remove false): this obj(0), m_pSpheres +0x04
    obj(1) (2 spheres of 0x2C, type 0, centre 0, radius 1), m_pBoxes +0x08 obj(2) (2 boxes of 0x34, type 0, min -1,
    max 1; box bad_box with min 5e6), m_nSpheres +0x0C 2, m_nBoxes +0x10 2."""
    ov = fake_vtable(obj(13))
    ov.update({obj(0) + 4: P(obj(1)) + P(obj(2)) + P(2) + P(2), obj(3): P(obj(13))})
    for k in range(2):
        ov[obj(1) + 0x2c * k + 8] = P(0) + bytes(4)
        ov[obj(1) + 0x2c * k + 0x1c] = fbytes(0, 0, 0, 1.0)
        ov[obj(2) + 0x34 * k + 8] = P(0) + bytes(4)
        ov[obj(2) + 0x34 * k + 0x1c] = fbytes(5e6 if k == bad_box else -1.0, -1, -1, 1, 1, 1)
    return regs(ecx=obj(0)), args(obj(3), 0), ov


REPORT = slot(obj(13), 0)

CASES += [
    {'name': 'CZonesMesh::Validate', 'image': 'sh3collisions', 'ova': 0x1000e260,
     'sym': '?Validate@CZonesMesh@@UAE_NPAUIZoneReport@@_N@Z', 'ret': 'bool', 'switches': [], 'fixes': ['COL-10'],
     'entry': 'COL-10', 'follow': [(0x1000e1d0, '?InRange@@YA_NPAMM@Z')], 'pops': {obj(13) + 0x800: 4},
     'off': a_normal([_zvalid()]),
     'trigger': trig([('box 1 out of range: the report names the box (&m_pBoxes[1]) (1.4b names sphere 1, '
                       '&m_pSpheres[1]: the logged zone is the wrong one)', *_zvalid(1),
                       lambda rn, ro: returned(rn) and [c['args'][:1] for c in rn['calls'] if REPORT in c['callee']] ==
                       [[obj(2) + 0x34]] and [c['args'][:1] for c in ro['calls'] if REPORT in c['callee']] == [[obj(1) + 0x2c]])]),
     'fix_spec': 'trigger: the bad box is reported'},
]


# =========================================================================== Particles: ~ParticleGenerator's report (COL-66)
SPRINTF_P = 'imp:msvcr71.dll!sprintf'


def _pgdtor(nbmp, nobj, report=0, init=1):
    """~ParticleGenerator: this obj(0) (target +0x2C obj(1), name +0x1C obj(5) "Gen"; m_pBitmapParticles +0x98 obj(3)
    / count +0x9C, m_pObjectParticles +0xA0 obj(4) / count +0xA4, m_bInit +0x10C); each description: m_Name +4
    ("BMPk" / "OBJk"), m_nMaxUsed +0x184 7, m_Report +0x18A, m_pParticles +0x18 NULL.  sprintf: a stub (the report
    stays empty, so WriteMessage is not called)."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(1) + 0x1c: P(obj(5)), obj(5): b'Gen\0',
          obj(0) + 0x98: P(obj(3)) + P(nbmp) + P(obj(4)) + P(nobj), obj(0) + 0x10c: bytes([init, 0, 0, 0])}
    for base, size, n, tag in ((obj(3), 0x264, max(nbmp, 1), b'BMP'), (obj(4), 0x190, nobj, b'OBJ')):
        for k in range(n):
            d = base + size * k
            ov[d + 4] = tag + bytes([0x30 + k]) + b'\0'
            ov[d + 0x18] = P(0)
            ov[d + 0x184] = P(7) + bytes([0, 0, report, 0])
    return regs(ecx=obj(0)), NOARGS, ov


def _pgdtor_trig(pair, f):
    sp = lambda r: [c['args'] for c in r['calls'] if SPRINTF_P in c['callee']]
    fmt = lambda pe, a: (pe.read(a, 64) or b'').split(b'\0')[0]
    out = []
    rg, a, ov = _pgdtor(0, 1, 1)
    ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    out.append(('COL-66: an object description with Report: the report names the object description and bounds the '
                'names (1.4b: the bitmap description at the same index, here past an empty list, and unbounded %s)',
                returned(rn) and len(sp(rn)) == 1 and sp(rn)[0][3] == obj(4) + 4 and
                fmt(pair.new.pe, sp(rn)[0][1]) == b'Generator:%.150s, Particle:%.16s, MaxParticles:%d' and
                len(sp(ro)) == 1 and sp(ro)[0][3] == obj(3) + 4))
    rg, a, ov = _pgdtor(1, 0, 1)
    ro, rn = pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)
    out.append(('COL-66: a bitmap description with Report: the same arguments, the bounded format (1.4b: %s)',
                returned(rn) and len(sp(rn)) == 1 and sp(rn)[0][2:5] == sp(ro)[0][2:5] and
                fmt(pair.new.pe, sp(rn)[0][1]) == b'Generator:%.150s, Particle:%.16s, MaxParticles:%d' and
                fmt(pair.orig.pe, sp(ro)[0][1]) == b'Generator:%s, Particle:%s, MaxParticles:%d'))
    return out


CASES += [
    {'name': 'ParticleGenerator::~ParticleGenerator', 'image': 'particles', 'ova': 0x10006680,
     'sym': '??1ParticleGenerator@@UAE@XZ', 'ret': 'void', 'switches': [], 'fixes': ['COL-66'], 'entry': 'COL-66',
     'off': lambda pair: _map_range(pair, 0x1000c390, _nsym(pair, '??_7ParticleGenerator@@6B@'), 4) or [_pgdtor(1, 1), _pgdtor(2, 0), _pgdtor(1, 2, 1, 0)],
     'trigger': _pgdtor_trig,     # (the vtable ParticleGenerator's destructor stores: mapped)
     'fix_spec': 'trigger: the report\'s format and description (sprintf\'s arguments)'},
]


# =========================================================================== Particles: FastParticleGenerator::BeforeRender (COL-98)
LOADVP = 'imp:kernel.dll!?LoadVParameters@sVertexProgram@@SAXW4VParamClass@@W4VParamType@@HHPAX@Z'
VP_COPY = 0x39000000        # (obj(9)): where the LoadVParameters intrinsic copies the 44 uploaded rows


def _fpgbr():
    """FastParticleGenerator::BeforeRender(cam obj(2), tr 0, draw 1): this obj(0) (target +0x2C obj(1), the bitmap
    descriptions +0x98 obj(3), 1 of them, m_pOwner +0xA4 obj(10), Message [3] 0); obj(1): geometry +0x28 obj(6) (materials +0x5C obj(7)
    -> obj(8)); the camera: no light (nLights +0x15C 0); the description: m_nParticles +0xD0 1, everything else 0
    (the ring counters 0, blending 0)."""
    ov = fake_vtable(obj(20))
    ov.update({obj(0) + 0x2c: P(obj(1)), obj(0) + 0x98: P(obj(3)) + P(1), obj(0) + 0xa4: P(obj(10)), obj(10): P(obj(20)),
          obj(1) + 0x28: P(obj(6)), obj(6) + 0x5c: P(obj(7)), obj(7): P(obj(8)), obj(2) + 0x15c: P(0),
          obj(3): bytes(0xd0) + P(1) + bytes(0x200)})
    return regs(ecx=obj(0)), args(obj(2), 0, 1), ov


def _dirty_stack(fn):
    """fn() with the emulator's stack page under the frame mapped as 0xCC bytes, not 0 (a used stack: what the
    uninitialised rows of c hold in the game); unicorn's mem_map patched for the call only"""
    import unicorn
    import emucheck
    mm = unicorn.Uc.mem_map

    def mem_map(self, a, n, *k):
        r = mm(self, a, n, *k)
        if a <= emucheck.STACK_TOP - 0x1000 < a + n:
            self.mem_write(emucheck.STACK_TOP - 0x1000, b'\xcc' * 0x1000)
        return r
    unicorn.Uc.mem_map = mem_map
    try:
        return fn()
    finally:
        unicorn.Uc.mem_map = mm


def _fpgbr_on(pair=None):
    if pair:
        _map_range(pair, 0x1000e07c, 0x1000f0dc, 0x40)     # (ParticlesProgram)
    """the LoadVParameters import: copies its 44 * 16 bytes (5th argument) to VP_COPY (cdecl: ret)"""
    import emucheck
    import struct
    emucheck.RET_OF[slot(obj(20), 3)] = 0
    emucheck.INTRINSICS[T3D_CTOR] = b'\x8a\x44\x24\x04\x88\x41\x30\x8b\xc1\xc2\x04\x00'   # (inline in ours)
    emucheck.SILENT.add(T3D_CTOR)
    emucheck.INTRINSICS[LOADVP] = (b'\x56\x57\x8b\x74\x24\x1c\xbf' + struct.pack('<I', VP_COPY) +
                                   b'\xb9\xb0\x00\x00\x00\x8b\x06\x89\x07\x83\xc6\x04\x83\xc7\x04\x49\x75\xf3\x5f\x5e\xc3')   # (a loop: rep movs writes are recorded as 0)
    return [_fpgbr()]


def _fpgbr_trig(pair, f):
    _fpgbr_on()
    rg, a, ov = _fpgbr()
    ro, rn = _dirty_stack(lambda: (pair.run_orig(f, rg, a, ov), pair.run_new(f, rg, a, ov, (), True)))
    row = lambda r, k: [wint(r, VP_COPY + 16 * k + 4 * i) for i in range(4)]
    return [('COL-98: the rows BeforeRender never writes (25, 31, 40, 41) are uploaded as 0 (1.4b uploads the stack '
             'bytes under the frame, here 0xCCCCCCCC: the stack page is mapped dirty for this check)', returned(rn) and
             all(row(rn, k) == [0, 0, 0, 0] for k in (25, 31, 40, 41)) and row(ro, 25) == [-0x33333334] * 4)]


CASES += [
    {'name': 'FastParticleGenerator::BeforeRender', 'image': 'particles', 'ova': 0x10002120,
     'sym': '?BeforeRender@FastParticleGenerator@@UAE_NPAUsCamera@@PAUTransform3D@@_N@Z', 'ret': 'bool',
     'switches': [], 'fixes': ['COL-98'], 'entry': 'COL-98', 'off': lambda pair: _fpgbr_on(pair),
     'own_reads': [(0x1000a054, 0x1000a058)],      # (1.4b's IAT slot of Transform3D(bool), inline in ours)
     'pops': {obj(20) + 0x800 + 16 * 3: 12}, 'trigger': _fpgbr_trig,
     'fix_spec': 'trigger: the uploaded constants (a LoadVParameters intrinsic copies them)'},
]


# =========================================================================== SH3Controllers: CausticsClass (COL-74)
def _caust(size=0x20000, nread=1, img=True, fmt=1, w=512, h=256, pixels=True):
    """CausticsClass::CausticsClass(): this obj(0); the property constructors and operator new: imports (new: the
    bump allocator); fopen -> obj(5) (a FILE), ftell -> size, fread -> nread, gliReadTGA -> obj(6) (width, height,
    format, pixels +0x14 obj(7)) or NULL."""
    ov = {obj(0): bytes(0x30), ALLOC_CUR: P(obj(1)),
          obj(6): P(w) + P(h) + P(fmt) + bytes(8) + P(obj(7) if pixels else 0)}
    return regs(ecx=obj(0)), NOARGS, ov, {'imp:msvcr71.dll!fopen': obj(5), 'imp:msvcr71.dll!ftell': size,
                                          'imp:msvcr71.dll!fread': nread, GLIREAD: obj(6) if img else 0}


GLIREAD = 'imp:kernel.dll!?gliReadTGA@@YAPAUgliGenericImage@@PAD@Z'
from t7cases_fixa_gcd import ALLOC_CUR  # noqa: E402


def _caust_m(r):
    """the last m_pData (+0x1C) the constructor stored"""
    return wint(r, obj(0) + 0x1c)


def _bump_min(n):
    """EngAlloc as the bump allocator for sizes from n on, NULL below (the property objects are not built)"""
    from t7cases_fixa_gcd import BUMP
    return b'\x8b\x44\x24\x04' + b'\x3d' + P(n) + bytes([0x72, len(BUMP)]) + BUMP + b'\x31\xc0\xc3'


def _caust_off(pair=None):
    """(the five property objects get NULL from new: ours builds CCopyProp inline, 1.4b calls its constructor,
    a codegen difference of the property list outside COL-74; new char[size] of 0x80 bytes or more succeeds)"""
    import emucheck
    from t7cases_fixa_gcd import ENGALLOC
    emucheck.INTRINSICS[ENGALLOC] = _bump_min(0x80)
    if pair:
        _map_range(pair, 0x10015f58, _nsym(pair, '??_7CausticsClass@@6B@'), 4)      # (CausticsClass's vtable)
    x = _caust()
    return [x, x[:3] + ({**x[3], 'imp:msvcr71.dll!fopen': 0},)]


CASES += [
    {'name': 'CausticsClass::CausticsClass', 'image': 'sh3controllers', 'ova': 0x100047e0, 'sym': '??0CausticsClass@@QAE@XZ',
     'ret': 'void', 'switches': [], 'fixes': ['COL-74'], 'entry': 'COL-74', 'off': lambda pair: _caust_off(pair),
     'own_reads': [(obj(6) + 8, obj(6) + 0xc)],    # (the image format: COL-74's test)
     'trigger': lambda pair, f: _caust_off() and trig([
         _it('a caustics file of 10 bytes (shorter than a TGA header): no caustics, gliReadTGA not called (1.4b '
             'decodes the 10 bytes; here new char[10] gets NULL from the test allocator)', _caust(size=10),
             lambda rn, ro: returned(rn) and not called(rn, 'gliReadTGA') and _caust_m(rn) == 0 and called(ro, 'gliReadTGA')),
         _it('fread fails: no caustics (1.4b decodes the unread block)', _caust(nread=0),
             lambda rn, ro: returned(rn) and not called(rn, 'gliReadTGA') and _caust_m(rn) == 0 and called(ro, 'gliReadTGA')),
         _it('gliReadTGA returns NULL (not a TGA): no caustics (1.4b reads through NULL)', _caust(img=False),
             lambda rn, ro: returned(rn) and _caust_m(rn) == 0 and faults(ro)),
         _it('a 32-bit image (format 0): no caustics (1.4b keeps width * height bytes of it as the 8-bit frames)',
             _caust(fmt=0), lambda rn, ro: returned(rn) and _caust_m(rn) == 0 and _caust_m(ro) not in (0, None)),
         _it('a 64x64 image (smaller than the 512x256 Action reads): no caustics (1.4b keeps the 4096 bytes)',
             _caust(w=64, h=64), lambda rn, ro: returned(rn) and _caust_m(rn) == 0 and _caust_m(ro) not in (0, None)),
         _it('an image without a pixel block: no caustics (1.4b copies from NULL)', _caust(pixels=False),
             lambda rn, ro: returned(rn) and _caust_m(rn) == 0 and faults(ro))])(pair, f),
     'fix_spec': 'trigger: short / unread / not decodable / wrong format / too small / no pixels'},
]


# =========================================================================== SH3Controllers: Flag::Action (COL-75)
def _flag(head=0, frame=5):
    """Flag::Action(0): this obj(0) (next +4 NULL, pprev +8 = &obj(1)->controllers, target +0x2C obj(1), m_pSea
    +0x40 NULL); obj(1): controllers +0x24, geometry +0x28 obj(2), renderControllers +0xA0 NULL; obj(2): drawList
    +0xA0 obj(3) (built: the flag was set up before), source +0x98 NULL, vtable obj(12) (Action [9]),
    verticesChanged +0xA4 0; obj(4): another root.  g_pFlagGeom = head, g_nFlagFrame = frame
    (data entries: both images' statics)."""
    ov = {obj(0) + 4: P(0) + P(obj(1) + 0x24), obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: P(0),
          obj(1) + 0xa0: P(0), obj(1) + 0x28: P(obj(2)), obj(2) + 0x98: P(0), obj(2) + 0xa0: P(obj(3)),
          obj(4) + 0xa0: P(obj(3)), obj(2): P(obj(12)), obj(4): P(obj(12)), obj(2) + 0xa4: bytes(4), obj(4) + 0xa4: bytes(4)}
    ov.update(fake_vtable(obj(12)))
    data = [(0x1001f3bc, '?g_pFlagGeom@@3PAUsGeometry@@A', P(head)), (0x1001f120, '?g_nFlagFrame@@3IA', P(frame))]
    return regs(ecx=obj(0)), args(f32_(0.0)), ov, {}, data


CASES += [
    {'name': 'Flag::Action', 'image': 'sh3controllers', 'ova': 0x10007a60, 'sym': '?Action@Flag@@UAEXM@Z', 'ret': 'void',
     'switches': [], 'fixes': ['COL-75'], 'entry': 'COL-75',
     'off': lambda pair: _map_range(pair, 0x1001f120, 0x100211b0, 4) or _map_range(pair, 0x1001f3bc, 0x1002145c, 4) or
     [_flag(obj(4)), _flag(obj(2)), _flag(obj(4), 0)],
     'own_reads': [(0x1002145c, 0x10021460), (0x1001f3bc, 0x1001f3c0)],   # (COL-75's g_pFlagGeom test; 1.4b reloads it, codegen)
     'pops': {obj(12) + 0x800 + 16 * 9: 4},
     'trigger': trig([_it('a flag with its draw list built while g_pFlagGeom is NULL (the first root freed): the root is '
                          'registered and stepped (1.4b steps through NULL)', _flag(0),
                          lambda rn, ro: returned(rn) and called(rn, 'Link') and faults(ro))]),
     'fix_spec': 'trigger: g_pFlagGeom NULL'},
]


# =========================================================================== SH3Controllers: WaterReflection::Action (COL-78)
def _wrefl(kind9=1, frustum=1):
    """WaterReflection::Action(0): this obj(0) (target +0x2C obj(1), m_bInit +0x68 1, m_bFrustumTest +0x6B,
    m_bVisible +0x6C); obj(1) -> parent +0x2C obj(2) -> parent NULL, both with vtable obj(12) (IsKindOf [2] -> kind9),
    inView +0xB0 1 / 0."""
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x68: bytes([1, 0, 0, frustum, 7]), obj(1): P(obj(12)),
          obj(2): P(obj(12)), obj(1) + 0x2c: P(obj(2)), obj(2) + 0x2c: P(0), obj(1) + 0xb0: bytes([1]),
          obj(2) + 0xb0: bytes([0])}
    ov.update(fake_vtable(obj(12)))
    return regs(ecx=obj(0)), args(f32_(0.0)), ov, {slot(obj(12), 2): kind9}


CASES += [
    {'name': 'WaterReflection::Action', 'image': 'sh3controllers', 'ova': 0x100132d0, 'sym': '?Action@WaterReflection@@UAEXM@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-78'], 'entry': 'COL-78', 'pops': {obj(12) + 0x800 + 16 * 2: 4},
     'off': lambda: [_wrefl(), _wrefl(1, 0), _wrefl(0, 0)],
     'trigger': trig([_it('no ancestor of kind 9 (a unit outside a scene root): the walk stops at NULL and the unit is '
                          'visible (1.4b calls IsKindOf through NULL)', _wrefl(0),
                          lambda rn, ro: returned(rn) and written(rn, obj(0) + 0x6c, 1) == b'\x01' and faults(ro))]),
     'fix_spec': 'trigger: no kind-9 ancestor'},
]


# =========================================================================== anim: AnimationControl::Play (COL-55)
def _aplay(kind=6, geom=False):
    """AnimationControl::Play("A", 0, 1.0): this obj(0) (target +0x2C obj(1), m_pAnims +0x40 obj(5): FindByName ->
    NULL, so the animation is built); sRuntimeInstance::globallist (its IAT slot patched to obj(30)) -> obj(3), an
    AnimationObject (vtable obj(13): IsKindOf [2] 1; name +0x1C "A", m_pData +0x28 obj(4), m_nSize +0x2C) with one
    record {ID, "x"}; its controllers +0x24 obj(6): FindBypID -> the template obj(7) (vtable obj(14), +0x59 = kind);
    FindNode (followed; strstr -> found) -> the target obj(1) ("<x>"), geometry +0x28 obj(11) or NULL; the
    template's Clone [5] -> obj(16), Assign [13], Stop [12], IsKindOf [2] 0.  new: the bump allocator."""
    from t7cases_fixa_gcd import ALLOC_CUR
    rec = b'\x01\0\0\0\x02\0\0\0x\0'
    ov = {obj(0) + 0x2c: P(obj(1)), obj(0) + 0x40: P(obj(5)), obj(8): b'A\0', obj(9): b'A\0', obj(30): P(obj(3)),
          obj(3): P(obj(13)), obj(3) + 4: P(0), obj(3) + 0x1c: P(obj(9)), obj(3) + 0x24: P(obj(6)),
          obj(3) + 0x28: P(obj(4)) + P(6 + len(rec)), obj(4): b'\0\0\0\0A\0' + rec,
          obj(7): P(obj(14)), obj(7) + 0x59: bytes([kind]), obj(16): P(obj(14)), obj(16) + 0x59: bytes([kind]),
          obj(1) + 0x1c: P(obj(15)), obj(15): b'<x>\0', obj(1) + 0x28: P(obj(11) if geom else 0),
          ALLOC_CUR: P(obj(2))}
    ov.update(fake_vtable(obj(13)))
    ov.update(fake_vtable(obj(14)))
    rets = {slot(obj(13), 2): 1, 'imp:kernel.dll!?FindByName@sRefTarget@@QAEPAU1@PAD@Z': 0,
            'imp:kernel.dll!?FindBypID@sRuntimeInstance@@QAEPAU1@PAIE@Z': obj(7), 'imp:msvcr71.dll!strstr': 1,
            slot(obj(14), 5): obj(16), slot(obj(14), 2): 0}
    data = [(0x10003088, '__imp_?globallist@sRuntimeInstance@@2PAU1@A', P(obj(30)))]
    return regs(ecx=obj(0)), args(obj(8), 0, f32_(1.0)), ov, rets, data


APLAY_POPS = {obj(13) + 0x800 + 16 * 2: 4, obj(14) + 0x800 + 16 * 2: 4, obj(14) + 0x800 + 16 * 13: 12}
LINK = 'imp:kernel.dll!?Link@sAutoList@@QAEXPAPAU1@@Z'


def _aplay_off():
    _bump_on()
    return [_aplay(6, True), _aplay(5, True), _aplay(4, False), _aplay(7, False), _aplay(9, False)]


CASES += [
    {'name': 'AnimationControl::Play', 'image': 'anim', 'ova': 0x10001760, 'sym': '?Play@AnimationControl@@UAEHPADHM@Z',
     'ret': 'int', 'switches': [], 'fixes': ['COL-55'], 'entry': 'COL-55', 'pops': APLAY_POPS,
     'follow': [(0x100013b0, '?FindNode@AnimationControl@@QAEPAUsObject@@PAU2@PAD@Z')],
     'off': lambda pair: _map_range(pair, 0x10003250, 0x100042a0, 4) or _aplay_off(),     # (Animation's vtable)
     'trigger': lambda pair, f: _aplay_off() and trig([
         _it('a texture-coordinate record (type 6) on a node without geometry: skipped, nothing linked (1.4b links '
             'the template itself into NULL->controllers, address 0x24)', _aplay(6, False),
             lambda rn, ro: returned(rn) and not called(rn, 'Link') and
             any(LINK in c['callee'] and c['args'][:1] == [0x24] for c in ro['calls'])),
         _it('a vertex record (type 5) on a node without geometry: skipped (1.4b links into NULL->controllers)',
             _aplay(5, False), lambda rn, ro: returned(rn) and not called(rn, 'Link') and
             any(LINK in c['callee'] and c['args'][:1] == [0x24] for c in ro['calls']))])(pair, f),
     'fix_spec': 'trigger: type 5 / 6 records on a node without geometry'},
]


# =========================================================================== anim: MngExtAnim (COL-96, A part)
def _mxmsg(names=(b'a', b'b'), ctlname=b'b'):
    """MngExtAnim::Message(EXTANIM_SWEEP, ctl obj(2), 0): this obj(0) (m_ppNames +0x58 obj(3), m_nNames +0x5C,
    m_pLinks +0x60 NULL); the names obj(5 + i) (None: a NULL entry); ctl obj(2): vtable obj(12) (IsKindOf [2] 1),
    m_pszAnimName +0x58 obj(9) or NULL.  new: the bump allocator."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0) + 0x58: P(obj(3)) + P(len(names)) + P(0), obj(2): P(obj(12)), obj(2) + 0x58: P(obj(9) if ctlname else 0),
          obj(3): b''.join(P(obj(5 + i) if n else 0) for i, n in enumerate(names)), ALLOC_CUR: P(obj(1))}
    for i, n in enumerate(names):
        if n:
            ov[obj(5 + i)] = n + b'\0'
    if ctlname:
        ov[obj(9)] = ctlname + b'\0'
    ov.update(fake_vtable(obj(12)))
    return regs(ecx=obj(0)), args(0x768c00f4, obj(2), 0), ov, {slot(obj(12), 2): 1}


def _mxlinks(alive=(1,)):
    """IExtAnim side of MngExtAnim (this obj(0) = the object + 0x40): m_pLinks (+0x20 from it) obj(4 + i), each
    {next +4, m_pCtl +0xC obj(2), ours' m_Ref +0x38 -> obj(10 + i) holding the controller (alive) or 0 (deleted)};
    the controller's IExtAnim (obj(2) + 0x40) vtable obj(12)."""
    ov = {obj(0) + 0x20: P(obj(4)), obj(2) + 0x40: P(obj(12))}
    for i, a in enumerate(alive):
        nxt = obj(5 + i) if i + 1 < len(alive) else 0
        ov[obj(4 + i) + 4] = P(nxt)
        ov[obj(4 + i) + 0xc] = P(obj(2))
        ov[obj(4 + i) + 0x38] = P(obj(10 + i))
        ov[obj(10 + i)] = P(obj(2) if a else 0)
    ov.update(fake_vtable(obj(12)))
    return ov


MX_SLOT_PLAY = slot(obj(12), 7)
MX_SLOT_UPDATE = slot(obj(12), 3)
MX_OWN = [(obj(4) + 0x38, obj(4) + 0x3c), (obj(5) + 0x38, obj(5) + 0x3c), (obj(10), obj(10) + 4), (obj(11), obj(11) + 4)]


def _mxplay(alive):
    return regs(ecx=obj(0)), args(1, f32_(1.0)), _mxlinks(alive)


def _mxupd(alive):
    return regs(ecx=obj(0)), args(f32_(0.5)), _mxlinks(alive)


def _ncalls(r, s):
    return sum(1 for c in r['calls'] if s in c['callee'])


CASES += [
    {'name': 'MngExtAnim::Message', 'image': 'anim', 'ova': 0x10002650, 'sym': '?Message@MngExtAnim@@UAEHHII@Z',
     'ret': 'int', 'switches': [], 'fixes': ['COL-96'], 'entry': 'COL-96', 'pops': {obj(12) + 0x800 + 16 * 2: 4},
     'off': lambda: _bump_on() or [_mxmsg(ctlname=b'c'), _mxmsg((b'x',), b'c')],   # (no match: ExtAnimLink is 0x40 bytes in ours, COL-96's auto pointer)
     'trigger': lambda pair, f: _bump_on() or trig([
         _it('an empty AnimList entry (NULL): skipped, the next name links the controller (1.4b compares NULL)',
             _mxmsg((None, b'b')), lambda rn, ro: returned(rn) and called(rn, 'AutoList') and faults(ro)),
         _it('a controller without AnimName (NULL): not linked (1.4b compares NULL)', _mxmsg(ctlname=None),
             lambda rn, ro: returned(rn) and not called(rn, 'AutoList') and faults(ro))])(pair, f),
     'fix_spec': 'trigger: NULL names'},
    {'name': 'MngExtAnim::Play', 'image': 'anim', 'ova': 0x10002850, 'sym': '?Play@MngExtAnim@@UAEHHM@Z', 'ret': 'int',
     'switches': [], 'fixes': ['COL-96'], 'entry': 'COL-96', 'pops': {obj(12) + 0x800 + 16 * 7: 8}, 'own_reads': MX_OWN,
     'off': lambda: [_mxplay((1,)), _mxplay((1, 1))],
     'trigger': trig([('a linked controller deleted (its auto pointer cleared): skipped, the live one played (1.4b '
                       'calls Play on the deleted one too)', *_mxplay((0, 1)),
                       lambda rn, ro: returned(rn) and _ncalls(rn, MX_SLOT_PLAY) == 1 and _ncalls(ro, MX_SLOT_PLAY) == 2)]),
     'fix_spec': 'trigger: a deleted controller'},
    {'name': 'MngExtAnim::Update', 'image': 'anim', 'ova': 0x10002890, 'sym': '?Update@MngExtAnim@@UAE_NM@Z', 'ret': 'bool',
     'switches': [], 'fixes': ['COL-96'], 'entry': 'COL-96', 'pops': {obj(12) + 0x800 + 16 * 3: 4}, 'own_reads': MX_OWN,
     'off': lambda: [_mxupd((1,)), _mxupd((1, 1))],
     'trigger': trig([('a linked controller deleted: skipped (1.4b updates the deleted one)', *_mxupd((1, 0)),
                       lambda rn, ro: returned(rn) and _ncalls(rn, MX_SLOT_UPDATE) == 1 and _ncalls(ro, MX_SLOT_UPDATE) == 2)]),
     'fix_spec': 'trigger: a deleted controller'},
]


# =========================================================================== property: CProperty::Load / CArrayProp / CAllocListProp (COL-70)
PV = obj(12)        # (the property nodes' vtable: LoadValue [4], GetElemAddr [7] -> obj(20), GetCountAddr [8] -> obj(21))
PROP_POPS = {PV + 0x800 + 16 * 4: 16, PV + 0x800 + 16 * 7: 12, PV + 0x800 + 16 * 8: 8}
PROP_RETS = {slot(PV, 7): obj(20), slot(PV, 8): obj(21)}


def _rec(name, value):
    return P(len(name) + 1 + len(value)) + name + b'\0' + value


def _pload(data):
    """CProperty::Load(inst obj(1), base obj(3), data obj(2), size): this obj(0) (vtable PV, m_pszName +0x0C "b")."""
    ov = {obj(0): P(PV), obj(0) + 0xc: P(obj(5)), obj(5): b'b\0', obj(2): data}
    ov.update(fake_vtable(PV))
    return regs(ecx=obj(0)), args(obj(1), obj(3), obj(2), len(data)), ov, dict(PROP_RETS)


def _arrload(data, count=3):
    """CArrayProp::LoadValue(inst obj(1), base obj(3), data obj(2), size): this obj(0) (vtable PV, m_pChild +4 obj(6)
    (vtable PV), m_nCount +0x1C)."""
    ov = {obj(0): P(PV), obj(0) + 4: P(obj(6)), obj(0) + 0x1c: P(count) + P(4), obj(6): P(PV), obj(2): data}
    ov.update(fake_vtable(PV))
    return regs(ecx=obj(0)), args(obj(1), obj(3), obj(2), len(data)), ov, dict(PROP_RETS)


def _alload(data, count=0):
    """CAllocListProp::LoadValue: as _arrload, m_nCount +0x1C 0, m_nElemSize +0x20 4, m_pOffset +0x14 0x10 (the list
    pointer obj(3) + 0x10 NULL), m_pfnAlloc +0x28 NULL (EngAlloc: the bump allocator); *GetCountAddr (obj(21)) =
    count."""
    from t7cases_fixa_gcd import ALLOC_CUR
    rg, a, ov, rets = _arrload(data, 0)
    ov.update({obj(0) + 0x14: P(0x10), obj(0) + 0x28: P(0), obj(3) + 0x10: P(0), obj(21): P(count), ALLOC_CUR: P(obj(8))})
    return rg, a, ov, rets


def _ncalls_slot(r, k):
    return [c['args'] for c in r['calls'] if slot(PV, k) in c['callee']]


WRAP = P(0xfffffffc)
CASES += [
    {'name': 'CProperty::Load', 'image': 'property', 'ova': 0x10001840, 'sym': '?Load@CProperty@@QAEXPAUsRuntimeInstance@@PAXPADI@Z',
     'ret': 'void', 'switches': [], 'fixes': ['COL-70'], 'entry': 'COL-70', 'pops': PROP_POPS,
     'off': lambda: [_pload(_rec(b'a', b'xy') + _rec(b'b', b'1234')), _pload(_rec(b'a', b'xy')), _pload(P(50) + b'b\0zz')],
     'trigger': trig([_it('a record size 0xFFFFFFFC (n + 4 wraps to 0): the scan ends (1.4b never advances: an endless '
                          'loop)', _pload(_rec(b'a', b'xy') + WRAP + b'zz\0\0'),
                          lambda rn, ro: returned(rn) and ro['outcome'] == 'timeout')]),
     'fix_spec': 'trigger: a wrapping record size'},
    {'name': 'CArrayProp::LoadValue', 'image': 'property', 'ova': 0x10001db0,
     'sym': '?LoadValue@CArrayProp@@UAEXPAUsRuntimeInstance@@PAXPADI@Z', 'ret': 'void', 'switches': [], 'fixes': ['COL-70'],
     'entry': 'COL-70', 'pops': PROP_POPS,
     'off': lambda: [_arrload(P(4) + b'abcd' + P(4) + b'efgh'), _arrload(P(4) + b'abcd' + P(4) + b'efgh' + P(4) + b'ijkl'),
                     _arrload(P(0) + P(2) + b'ab', 5)],
     'trigger': trig([_it('the second element says 10 bytes where 8 are left (COL-70b, particles.dat Oil_spot): its '
                          'size is bounded to 8 and the array ends (1.4b hands the child 10 and steps past the block)',
                          _arrload(P(4) + b'abcd' + P(10) + b'efghijkl'),
                          lambda rn, ro: returned(rn) and [x[3] for x in _ncalls_slot(rn, 4)] == [4, 8] and
                          [x[3] for x in _ncalls_slot(ro, 4)] == [4, 10])]),
     'fix_spec': 'trigger: an element size past the block'},
    {'name': 'CAllocListProp::LoadValue', 'image': 'property', 'ova': 0x10001ec0,
     'sym': '?LoadValue@CAllocListProp@@UAEXPAUsRuntimeInstance@@PAXPADI@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-70'], 'entry': 'COL-70', 'pops': PROP_POPS,
     'follow': [(0x10001db0, '?LoadValue@CArrayProp@@UAEXPAUsRuntimeInstance@@PAXPADI@Z')],
     'off': lambda: _bump_on() or [_alload(P(4) + b'abcd' + P(4) + b'efgh'), _alload(P(4) + b'abcd', 1), _alload(b'')],
     'trigger': lambda pair, f: _bump_on() or trig([
         _it('a record size 0xFFFFFFFC: counted as the last record, the count ends (1.4b never advances: an '
             'endless loop)', _alload(P(4) + b'abcd' + WRAP + b'zz'),
             lambda rn, ro: returned(rn) and wint(rn, obj(21)) == 2 and ro['outcome'] == 'timeout')])(pair, f),
     'fix_spec': 'trigger: a wrapping record size (COL-70c: a size past the end is counted, as in 1.4b)'},
]


# =========================================================================== property: CPropertyProp::LoadValue (COL-72)
def _ppload(block, after=b'XYZ\0'):
    """CPropertyProp::LoadValue(inst obj(1), base obj(3), data obj(2), 0x2C): this obj(0) (vtable PV: GetAddr [3] ->
    obj(9), the string pointer, NULL; m_pfnResolved +0x24 NULL, m_pIdOffset +0x28 0x10); the sBind obj(2): target
    +0x1C -> obj(5) (resolved), user +0x24 obj(6), the reference {cur +0x14 obj(4), size +0x18}; the block obj(4)
    (id, name), `after` the bytes behind it.  new: the bump allocator from obj(1)."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0): P(PV), obj(0) + 0x24: P(0) + P(0x10), obj(2) + 0x1c: P(obj(5)), obj(2) + 0x24: P(obj(6)),
          obj(5): P(obj(7)), obj(6) + 0x14: P(obj(4)) + P(len(block)), obj(4): block + after, obj(9): P(0),
          ALLOC_CUR: P(obj(8))}
    ov.update(fake_vtable(PV))
    return regs(ecx=obj(0)), args(obj(1), obj(3), obj(2), 0x2c), ov, {slot(PV, 3): obj(9)}


CASES += [
    {'name': 'CPropertyProp::LoadValue', 'image': 'property', 'ova': 0x10002760,
     'sym': '?LoadValue@CPropertyProp@@UAEXPAUsRuntimeInstance@@PAXPADI@Z', 'ret': 'void', 'switches': [],
     'fixes': ['COL-72'], 'entry': 'COL-72', 'pops': {PV + 0x800 + 16 * 3: 8},
     'off': lambda: _bump_on() or [_ppload(P(7) + b'abc\0'), _ppload(P(7) + b'ab\0\0'), _ppload(P(7))],
     'trigger': lambda pair, f: _bump_on() or trig([
         _it('a reference block whose name has no NUL ("abcd" up to the end): cut at the last byte, "abc" stored '
             '(1.4b reads on past the block: "abcdXYZ")', _ppload(P(7) + b'abcd'),
             lambda rn, ro: returned(rn) and written(rn, obj(4) + 7, 1) == b'\0' and
             written(rn, obj(8), 4) == b'abc\0' and written(ro, obj(8), 8) == b'abcdXYZ\0')])(pair, f),
     'fix_spec': 'trigger: an unterminated name'},
]


# =========================================================================== SH3Collisions: CZoneState::FindLinkObject (COL-23, B)
APGET = 'imp:kernel.dll!?Get@sAutoPointer@@QAEPAUsRefTarget@@XZ'


def _flink(linked=True, found=True, alive=True):
    """CZoneState::FindLinkObject(obj obj(1)): this obj(0) (m_pZone +0x10 obj(2): m_pLinkTo +0x14 obj(3), ID[0] +0xC
    77; m_pLinkObj +0x50 obj(5) (vtable obj(15): the deleting destructor [0]) or NULL); sAutoPointer::Get -> obj(7)
    (parent +0x2C obj(8), vtable obj(18): RemoveChild [12]) or NULL (ours inline: obj(5) +0x28 -> obj(6) -> it);
    utl::FindSubObjectByInstance -> obj(9) or NULL.
    new: the bump allocator."""
    from t7cases_fixa_gcd import ALLOC_CUR
    ov = {obj(0) + 0x10: P(obj(2)), obj(2) + 0x14: P(obj(3)), obj(3) + 0xc: P(77), obj(0) + 0x50: P(obj(5) if linked else 0),
          obj(5): P(obj(15)), obj(5) + 0x28: P(obj(6)), obj(6): P(obj(7) if alive else 0),
          obj(7) + 0x2c: P(obj(8)), obj(8): P(obj(18)), ALLOC_CUR: P(obj(10))}
    ov.update(fake_vtable(obj(15)))
    ov.update(fake_vtable(obj(18)))
    return regs(ecx=obj(0)), args(obj(1)), ov, {FSOBI: obj(9) if found else 0}


FSOBI = 'imp:utils.dll!?FindSubObjectByInstance@utl@@YAPAUsObject@@PAU2@I@Z'
FLINK_POPS = {obj(15) + 0x800: 4, obj(18) + 0x800 + 16 * 12: 12}


def _flink_on(pair, f):
    sw = ['FixZoneLinkRelink']
    out = []
    for desc, x, check in (
            ('a second set-up, the linked part found again under the new root: the link is re-made to it, the old '
             'part is not removed from its parent (switch off / 1.4b: RemoveChild and the link dropped)',
             _flink(), lambda r: not called(r, slot(obj(18), 12)) and called(r, 'Assign@sAutoPointer') and
             wint(r, obj(0) + 0x50) == obj(10)),
            ('a second set-up, the linked part not found: the old link is kept (nothing removed, m_pLinkObj kept)',
             _flink(found=False), lambda r: not called(r, slot(obj(18), 12)) and written(r, obj(0) + 0x50) is None),
            ('the first set-up (no link yet): linked as with the switch off', _flink(False),
             lambda r: called(r, 'Assign@sAutoPointer') and wint(r, obj(0) + 0x50) == obj(10))):
        import emucheck
        emucheck.RET_OF.update(x[3])
        r = pair.run_new(f, *x[:3], sw, True)
        out.append((desc, returned(r) and check(r)))
    return out


CASES += [
    {'name': 'CZoneState::FindLinkObject', 'image': 'sh3collisions', 'ova': 0x10007430,
     'sym': '?FindLinkObject@CZoneState@@QAEXPAUsObject@@@Z', 'ret': 'void', 'switches': ['FixZoneLinkRelink'],
     'entry': 'COL-23', 'pops': FLINK_POPS,
     'own_reads': [(obj(5) + 0x28, obj(5) + 0x2c), (obj(6), obj(6) + 4), (0x100190c4, 0x100190c8)],   # (sAutoPointer::Get: inline in ours, an import in 1.4b)
     'off': lambda pair: _map_range(pair, 0x1001a530, 0x1001af74, 4) or _bump_on() or _get_on() or [_flink(), _flink(found=False), _flink(alive=False), _flink(False), _flink(False, False)],
     'on': lambda pair, f: _bump_on() or _get_on() or _flink_on(pair, f),
     'fix_spec': 'on: the relink with FixZoneLinkRelink'},
]


def _silent(name):
    """a stub not compared as a call (inline in one image)"""
    import emucheck
    emucheck.SILENT.add(name)


# =========================================================================== SH3Controllers: CSensorData's station count (COL-60, B)
def _sdtor(stype, counted=-1, nsens=(5, 5, 5, 5, 5, 5)):
    """~CSensorData: this obj(0) (m_nSensorType +0x48, m_pBearing +0x9C / m_nElevation +0xA8 0 (nothing freed), ours'
    m_nCounted +0xB0); g_nSensors (6 counters) = nsens (data entries)."""
    ov = {obj(0) + 0x48: P(stype), obj(0) + 0x9c: P(0), obj(0) + 0xa8: P(0), obj(0) + 0xb0: P(counted & 0xffffffff)}
    return regs(ecx=obj(0)), NOARGS, ov, {}, [(0x1001f670, '?g_nSensors@@3PAHA', b''.join(P(n) for n in nsens))]


def _sens(r, i):
    """g_nSensors[i] as written by our run (ours' address), None: not written"""
    return wint(r, 0x100217d0 + 4 * i)


def _sdata_on(pair, f):
    sw = ['FixSensorStationCount']
    out = []
    for desc, x, want in (
            ('a station that counted type 1 (m_nCounted 1) and has run (SensorType the mask 2): counter 1 decremented',
             _sdtor(2, 1), 1),
            ('a template never counted (m_nCounted -1), SensorType 4: no counter touched (switch off / 1.4b: '
             'counter 2, the index whose bit is 4)', _sdtor(4, -1), None),
            ('a clone never run (raw SensorType 2, counted 2): counter 2 (switch off / 1.4b: counter 1, whose bit is 2)',
             _sdtor(2, 2), 2)):
        pair.data = x[4]
        try:
            r = pair.run_new(f, *x[:3], sw, True)
        finally:
            pair.data = ()
        got = [i for i in range(6) if _sens(r, i) is not None]
        out.append((desc, returned(r) and got == ([] if want is None else [want]) and
                    (want is None or _sens(r, want) == 4)))
    # the copy constructor: the raw type is counted and remembered
    fc = pair.func(0x1000ff50, '??0CSensorData@@QAE@AAV0@@Z')
    for desc, flag, stype, want in (('a copy of a fresh station (raw SensorType 3): counter 3, m_nCounted 3', 0, 3, 3),
                                    ('a copy of a run station (SensorType the mask 8, type 3): counter 3, m_nCounted 3 '
                                     '(switch off / 1.4b: counter 8, past the six counters)', 1, 8, 3),
                                    ('a copy with SensorType 9 (no station type): nothing counted, m_nCounted -1', 0, 9, -1)):
        ov = {obj(0) + 0x44: bytes([flag, 0, 0, 0]) + P(stype), obj(0) + 0xa0: P(0), obj(0) + 0xa8: P(0)}
        pair.data = [(0x1001f670, '?g_nSensors@@3PAHA', b''.join(P(5) for _ in range(6)))]
        try:
            r = pair.run_new(fc, regs(ecx=obj(1)), args(obj(0)), ov, sw, True)
        finally:
            pair.data = ()
        got = [i for i in range(6) if _sens(r, i) is not None]
        out.append((desc, returned(r) and wint(r, obj(1) + 0xb0) == want and
                    got == ([] if want < 0 else [want]) and (want < 0 or _sens(r, want) == 6)))
    return out


CASES += [
    {'name': 'CSensorData::~CSensorData', 'image': 'sh3controllers', 'ova': 0x100100d0, 'sym': '??1CSensorData@@UAE@XZ',
     'ret': 'void', 'switches': ['FixSensorStationCount'], 'entry': 'COL-60',
     'follow': [(None, '??0CSensorData@@QAE@AAV0@@Z')],
     'own_reads': [(obj(0) + 0xb0, obj(0) + 0xb4)],      # (m_nCounted: ours only, read with the switch on)
     'off': lambda pair: _map_range(pair, 0x1001a088, _nsym(pair, '??_7CSensorData@@6B@'), 4) or _map_range(pair, 0x1001f670, _nsym(pair, '?g_nSensors@@3PAHA'), 24) or [_sdtor(1), _sdtor(4, 2), _sdtor(32, 5), _sdtor(3)],
     'on': _sdata_on,
     'fix_spec': 'on: the destructor and the copy constructor with FixSensorStationCount'},
]
