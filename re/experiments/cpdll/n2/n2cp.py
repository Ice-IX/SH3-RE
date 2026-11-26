"""n2cp.py: the community-patch interface stand-ins of N2's emulation runs (docs/community-patches/N2.md
"Verification"), applied to re/tools/emucheck.py from outside (emucheck is frozen): `apply(E, cfg)` wraps
emulate / read_entries / compare.  In-process harnesses (n2on.py, p9's h9) call apply(); the subprocess
harnesses (p8sim / p10sim runcases.py -> ec.py) get it through site/sitecustomize.py when N2CP is set.

cfg (dict, or the JSON in env N2CP):
  mode  'absent'  our exe gives no interface: g_cpSim = 0 (its zero read is new-only data, not compared)
        'present' g_cpSim = IFACE, a CPInterface at IFACE whose options are OPTS and live LIVE (0x63e000,
                  the address GWX's plugins use), every field from `opts` / `live` (default all zero = off)
        'on'      as 'present', and the ORIGINAL side is GWX's patched SH3Sim.act: its caves (.patch section
                  0x1004d000.., .text slack 0x10032a70..) run for real, and the exe's fixed addresses GWX reads
                  hold the same values: the H.sie switches 0x63cf08 / 0x63cf09 (0xff = on, from `opts`), the
                  hsie.ini value 0x63c0e4 (InternalReloadMinDepth), the .pconst constants 0x63c400 (-1),
                  0x63c40c (0.25), 0x63c424 (1.0000001), 0x63c458 / 5c / 60 (1000 / 6000 / 10000), 0x63e000 =
                  SH3Sim's base (0x10000000), g_pSim 0x554a88 = `gsim`, g_pGuiDials 0x5543dc = `dials`.
  opts  {CPPluginOptions field: value}      live  {CPLiveState offset (int or hex str): [kind, value]},
        kind i (int32) / b (byte) / f (float32) / u (raw dword)
  gsim, dials   (mode on) the values of g_pSim / g_pGuiDials
  skip_new, skip_orig   [[lo, hi], ...] more read ranges left out of the read comparison on one side (fields
        one side reads only: our unit's keel depth / GWX's dials)
Reads of the stand-ins (IFACE / OPTS, the 0x63c000 block, g_pSim / g_pGuiDials, our g_cpSim) are not
compared: they are the harness's inputs, the same values on both sides by construction; LIVE is compared as
ordinary generated memory (both sides use the same block).  GWX's ship-speed scratch float 0x1004d580 (a write
of the cave with no meaning across calls) is left out of the write comparison.
Our CPSim.cpp helpers are executed for real (followed) in every mode."""
import json
import os
import struct

IFACE, OPTS, LIVE = 0x63d800, 0x63d900, 0x63e000
GCPSIM = '?g_cpSim@@3PBUCPInterface@@B'
OPT_FIELDS = {     # CPInterface.h CPPluginOptions (pack 4)
    'nightVisionFix': (4, 'b'), 'badWeatherFix': (5, 'b'), 'randomFirstWeatherPeriod': (6, 'b'),
    'foggyStormsWeather': (7, 'b'), 'nightVisionFactor': (8, 'f'), 'badWeatherMaxFogPeriods': (0xc, 'f'),
    'badWeatherMaxStormPeriods': (0x10, 'f'), 'collisionDamageFactor': (0x14, 'f'),
    'externalTorpedoReload': (0x18, 'b'), 'internalTorpedoReload': (0x19, 'b'), 'wolfpackSensor': (0x1a, 'b'),
    'batteryFullDrain': (0x1b, 'b'), 'shipSpeedWind': (0x1c, 'b'), 'shallowWaterAsdic': (0x1d, 'b'),
    'internalReloadMinDepth': (0x20, 'f'), 'batteryMinDrainW': (0x24, 'f'), 'smokeOnHorizonSpeech': (0x28, 'b'),
    'fidoSpeech': (0x29, 'b'), 'iniNewSectionFix': (0x2a, 'b'), 'fixSpeechRepeat': (0x3c, 'b'),
    'fixReloadDepthOwnBoat': (0x3d, 'b')}
OPT_SIZE = 0x40     # (+ fixSpeechRepeat and its padding, SH3Sound's, at 0x3c)
CAVES = [(0x1004d000, 0x1004d600), (0x10032a70, 0x10032a92)]
GWX_SCRATCH = (0x1004d580, 0x1004d584)


def pack(kind, v):
    return {'i': lambda: struct.pack('<i', int(v)), 'b': lambda: struct.pack('<B', int(v) & 0xff),
            'f': lambda: struct.pack('<f', float(v)), 'u': lambda: struct.pack('<I', int(v) & 0xffffffff)}[kind]()


def is_gwx(cfg):
    """the original side is GWX's SH3Sim (its caves run, its fixed exe addresses hold the stand-ins)"""
    return cfg.get('gwx', cfg['mode'] == 'on')


def overlays(cfg):
    """{address: bytes} of the stand-ins."""
    out = {}
    gwx = is_gwx(cfg)
    if cfg['mode'] == 'absent' and not gwx:
        return out
    if cfg['mode'] != 'absent':
        out[IFACE] = struct.pack('<IIII', 1, 16, OPTS, LIVE)
    o = bytearray(OPT_SIZE)
    struct.pack_into('<I', o, 0, OPT_SIZE)
    for k, v in (cfg.get('opts') or {}).items():
        off, kind = OPT_FIELDS[k]
        b = pack(kind, v)
        o[off:off + len(b)] = b
    if cfg['mode'] != 'absent':
        out[OPTS] = bytes(o)
    blk = bytearray(0x2000)
    for k, (kind, v) in (cfg.get('live') or {}).items():
        off = int(k, 0) if isinstance(k, str) else k
        b = pack(kind, v)
        blk[off:off + len(b)] = b
    if gwx:
        struct.pack_into('<I', blk, 0, 0x10000000)          # sh3simBase (GWX's entry hook)
        c = bytearray(0x1000)                               # 0x63c000..0x63cfff
        struct.pack_into('<f', c, 0x0e4, float((cfg.get('opts') or {}).get('internalReloadMinDepth', 0.0)))
        struct.pack_into('<f', c, 0x400, -1.0)
        struct.pack_into('<f', c, 0x40c, 0.25)
        struct.pack_into('<I', c, 0x424, 0x3f800001)
        struct.pack_into('<fff', c, 0x458, 1000.0, 6000.0, 10000.0)
        op = cfg.get('gwx_opts', cfg.get('opts')) or {}
        c[0xf08] = 0xff if op.get('externalTorpedoReload') else 0
        c[0xf09] = 0xff if op.get('internalTorpedoReload') else 0
        for lo, hi in ((0x0e0, 0x0f0), (0x400, 0x470), (0xf00, 0xf10)):
            out[0x63c000 + lo] = bytes(c[lo:hi])
        out[0x554a88] = struct.pack('<I', cfg.get('gsim', 0) & 0xffffffff)
        out[0x5543dc] = struct.pack('<I', cfg.get('dials', 0) & 0xffffffff)
    for lo, hi in ((0, 0x200), (0x1000, 0x1100)):         # the used parts of the block (zero elsewhere unused)
        out[LIVE + lo] = bytes(blk[lo:hi])
    return out


def _in(a, ranges):
    return any(lo <= a < hi for lo, hi in ranges)


CUR = {'imp': {}}


def _install_imp_overlays(E):
    """The stand-ins at 0x63c000..0x63ffff lie inside emucheck's pre-mapped fake-import range (IMP_BASE
    0x00600000..0x006fffff), where overlays (generated memory only) never land: they are written at the start of
    each emulation instead (N3's finding, cpdll/envsim/cpenv.py).  Import stubs are identified by address, not
    by their bytes, so the writes change no call."""
    import unicorn as U
    if getattr(U.Uc, '_n2cp_imp', False):
        return
    real = U.Uc.emu_start

    def emu_start(self, begin, until, timeout=0, count=0):
        if not getattr(self, '_n2cp_done', False):
            self._n2cp_done = True
            for addr, data in CUR['imp'].items():
                self.mem_write(addr, data)
            if CUR.get('cov') is not None:      # n2cov: the executed instructions of the caves / our helpers
                seen = CUR['cov'].setdefault(CUR['label'], set())
                for lo, hi in CUR['covranges']:
                    self.hook_add(U.UC_HOOK_CODE, lambda uc_, a, n, d: seen.add(a), None, lo, hi - 1)
        return real(self, begin, until, timeout, count)
    U.Uc.emu_start = emu_start
    U.Uc._n2cp_imp = True


def apply(E, cfg):
    _install_imp_overlays(E)
    if getattr(E, '_n2cp', None) is not None:
        E._n2cp.clear()
        E._n2cp.update(cfg)
        return
    E._n2cp = dict(cfg)
    st = E._n2cp
    real_emulate, real_entries, real_compare = E.emulate, E.read_entries, E.compare

    def emulate(side, fn_va, fn_end, regs, args, seed, case, opts):
        cfg = st
        saved_img = side.image_bytes
        saved_ov = dict(E.OVERLAYS)
        fr = E.FOLLOW_RANGES.setdefault(side.label, [])
        saved_fr = list(fr)
        try:
            if side.label == 'new':
                gva = side.by_name.get(GCPSIM)
                if gva is None:
                    raise SystemExit('n2cp: %s not in our map' % GCPSIM)
                if cfg['mode'] != 'absent':
                    b = bytearray(saved_img)
                    struct.pack_into('<I', b, gva - side.lo, IFACE)
                    side.image_bytes = bytes(b)
                for n, va in side.by_name.items():
                    if n.startswith('?CPSim') and side.pe.is_code(va):
                        fr.append((va, side.extent(va)))
            elif is_gwx(cfg):
                fr.extend(CAVES)
            CUR['label'] = side.label
            CUR['covranges'] = [r for r in fr if r not in saved_fr]
            ov = overlays(cfg)
            CUR['imp'] ={a: b for a, b in ov.items() if E.IMP_BASE <= a < E.IMP_BASE + E.IMP_SIZE}
            E.OVERLAYS.update({a: b for a, b in ov.items() if a not in CUR['imp']})
            return real_emulate(side, fn_va, fn_end, regs, args, seed, case, opts)
        finally:
            CUR['imp'] = {}
            side.image_bytes = saved_img
            E.OVERLAYS.clear()
            E.OVERLAYS.update(saved_ov)
            fr[:] = saved_fr

    def read_entries(t, side, rec):
        cfg = st
        skip = [(IFACE, IFACE + 16), (OPTS, OPTS + OPT_SIZE), (0x63c000, 0x63d000), (0x554a88, 0x554a8c),
                (0x5543dc, 0x5543e0)]
        skip.append((LIVE + 8, LIVE + 12))                  # guiDials (= &g_pGuiDials, the exe's 0x5543dc)
        if is_gwx(cfg):
            skip.append((LIVE, LIVE + 4))                   # sh3simBase: GWX's caves only
        if side is t.new:
            gva = side.by_name.get(GCPSIM)
            skip.append((gva, gva + 4))
            skip += [tuple(r) for r in cfg.get('skip_new') or ()]
        else:
            skip += [tuple(r) for r in cfg.get('skip_orig') or ()]
        r2 = dict(rec)
        r2['reads'] = {k: v for k, v in rec.get('reads', {}).items() if not _in(k[0], skip)}
        return real_entries(t, side, r2)

    def compare(t, ra, rb, ret_kind, ftol):
        if is_gwx(st):
            ra = dict(ra)
            ra['writes'] = {a: v for a, v in ra['writes'].items() if not _in(a, [GWX_SCRATCH])}
        return real_compare(t, ra, rb, ret_kind, ftol)

    E.emulate, E.read_entries, E.compare = emulate, read_entries, compare
    if cfg['mode'] == 'absent':
        E.NEW_ONLY_DATA.add(GCPSIM)


def from_env():
    v = os.environ.get('N2CP')
    if not v:
        return None
    if os.path.exists(v):
        return json.load(open(v))
    return json.loads(v)
