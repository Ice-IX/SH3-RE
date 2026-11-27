r"""check_cp_compat.py CPDIR [--gwx DIR]: the address-compatibility check of the community-patch build
(build_cp.py OUT = CPDIR: CPDIR\sh3.exe + sh3.map, the byte-identical build in CPDIR\ref).

TEMPORARY (GWX-DLL compatibility): the GWX-patched plugins use sh3.exe addresses directly
(docs/community-patches/INVENTORY.md "The exe<->DLL interface").  This checks, for every one of them, that
the community-patch exe has there what GWX's sh3.exe has (remove together with GwxCompat.cpp):
  * the exe globals g_sunDirection 0x541cec (+4 = 0x541cf0), g_pGuiDials 0x5543dc, g_pSim 0x554a88: the same
    symbol at the same address as in the byte-identical build, and every absolute reference to them in the
    byte-identical .text is unchanged in the CP exe (GWX's sh3.exe is compared at the same sites);
  * the code address 0x4d741f (SH3Collisions compares a stack slot with it): the return address of
    CGameSim::Action's call `m_818->Action(dt)`: the function is not moved and the call bytes equal GWX's,
    or the moved function reaches the call kept in its filler (`call [eax+24h]; jmp back`) through
    cp::gwx::SceneActionCall at the original's stack depth: the scene loop's `push; call [reg+24h]` and the
    wrapper call run at one esp with nothing moving esp between, the wrapper pops its return address and
    mgr and jumps to the kept call, the back thunk restores the two argument slots (SH3Collisions also reads
    a stale slot 0x14 below the manager's entry, which must be the loop's; KERNEL_ASSESSMENT.md section 12);
  * the block 0x63c000-0x63ffff: g_gwxBlock at 0x63c000, a writable section covering the whole block;
    the hsie.ini values GWX's hsie.act writes (GWX\hsie.ini Adr/Val) and the switch / slider bytes of GWX's
    sh3.exe equal dist\communitypatches.ini; H.sie's constants the DLLs read equal GwxCompat::Fill's
    (the field offsets themselves are compile-time / unit-test checks, src\tests\CommunityPatches);
  * hsie.act: 0x63cc02 holds no "1.6B1", so a stray hsie.act refuses to patch (and SkipActs skips it);
  * our plugins' interface: the exe exports CP_GetInterface (CPInterface.h; its live state is the block's
    .pdata half at 0x63e000, so our plugins work with this exe too), and InterfaceStartup stores
    &g_pGuiDials (0x5543dc) into its guiDials field (0x63e008).
Also lists the bytes of the original sections that differ from the byte-identical build, by function
(fillers of moved functions and the rel32 calls to them).  Reads GWX's files (default SH3_ROOT\GWX)
read-only; copies nothing.  Exit 0 = compatible.
"""
import configparser
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import toolpaths  # noqa: E402
import build_cp  # noqa: E402

GLOBALS = [(0x541cec, '?g_sunDirection@@3PAMA'), (0x541cf0, '?g_sunDirection@@3PAMA'),
           (0x5543dc, '?g_pGuiDials@@3PAUCGuiDials@@A'), (0x554a88, '?g_pSim@@3PAVCGameSim@@A')]
RET_ADDR = 0x4d741f
BLOCK = (0x63c000, 0x640000)
# hsie.ini Adr -> communitypatches.ini key (what hsie.act wrote, INVENTORY hsie.act_ini_loader)
INI_KEYS = {0x63c000: 'RepairFactor', 0x63c0e8: 'NightVisionFactor', 0x63c084: 'DudImpactPre1940',
            0x63c088: 'DudImpactPre1942', 0x63c08c: 'DudImpactLate', 0x63c090: 'DudMagneticPre1940',
            0x63c094: 'DudMagneticPre1942', 0x63c098: 'DudMagneticLate', 0x63c0a4: 'DieselPdso',
            0x63c0a8: 'DieselPThreshold', 0x63c0ac: 'DieselFactor0', 0x63c0b0: 'DieselFactor1',
            0x63c0b4: 'DieselFactor2', 0x63c0b8: 'DieselExponent0', 0x63c0bc: 'DieselExponent1',
            0x63c0c0: 'DieselExponent2', 0x63c0c4: 'CollisionDamageFactor', 0x63c0c8: 'PeriscopeBlurKnots',
            0x63c0cc: 'PeriscopeLowerKnots', 0x63c0d0: 'SnorkelSlowWind', 0x63c0d4: 'SnorkelStopWind',
            0x63c0d8: 'BadWeatherMaxFogPeriods', 0x63c0dc: 'BadWeatherMaxStormPeriods',
            0x63c0e4: 'InternalReloadMinDepth'}
HSIE_SWITCHES = ['RealisticRepair', 'WORangeInaccuracy', 'WPRangeInaccuracy', 'SnorkellingFix', 'PeriscopesFix',
                 'HydrophoneFix', 'FogWarning', 'CrashDiveBluesFix', 'ExternalTorpedoReload',
                 'InternalTorpedoReload', 'Move1WOToBridge', 'OxygenSupply', 'UTankerResupply', 'BdUMessages',
                 'WarNewsNoTCDrop', 'RadarFix', 'WolfpackMod', 'WolfpackLessReports', 'TorpedoFailure',
                 'DieselDamageFix', 'NightVisionFix', 'BadWeatherFix']
STIEBLER_SWITCHES = ['CAMShip', 'SurrenderOption', 'SmokeOnHorizon', 'SilentRunningSink', 'ShallowWaterAsdic',
                     'ReduceShipSighted', 'ChangePatrolGrid', 'MinimumTC', 'BdUMessageImprovement',
                     'NullGridFix', 'WeatherMeter', 'AirTorpedoFido', 'RadarOnTurms']
# switches whose GWX byte is on although the feature has no effect in GWX (our default = the effect)
NO_EFFECT = {'BadWeatherFix'}
SLIDERS = {0x63c074: ('HSie', 'O2RenewableFactor'), 0x63c078: ('HSie', 'O2BottledFactor'),
           0x63def8: ('Stiebler', 'MinimumTCValue')}
# H.sie constants the DLLs read, and the values GwxCompat::Fill writes
CONSTANTS = {0x63c09c: 0.98, 0x63c0e0: 1.9, 0x63c0ec: 0.0, 0x63c0f0: -0.2588, 0x63c400: -1.0, 0x63c40c: 0.25,
             0x63c458: 1000.0, 0x63c45c: 6000.0, 0x63c460: 10000.0}
HELD_MARKER = (0x63c424, 0x3f800001)


class Image:
    def __init__(self, path):
        self.d = open(path, 'rb').read()
        lfanew = struct.unpack_from('<I', self.d, 0x3c)[0]
        nsec, opt = struct.unpack_from('<H12xH', self.d, lfanew + 6)
        self.base = struct.unpack_from('<I', self.d, lfanew + 24 + 28)[0]
        self.secs = []
        for i in range(nsec):
            name, vs, va, rs, raw = struct.unpack_from('<8sIIII', self.d, lfanew + 24 + opt + 40 * i)
            ch = struct.unpack_from('<I', self.d, lfanew + 24 + opt + 40 * i + 36)[0]
            self.secs.append((name.rstrip(b'\0').decode('latin1'), self.base + va, vs, raw, rs, ch))

    def section_at(self, va):
        for s in self.secs:
            if s[1] <= va < s[1] + max(s[2], s[4]):
                return s
        return None

    def read(self, va, n):
        s = self.section_at(va)
        if s is None:
            return None
        off = va - s[1]
        if off + n > s[4]:
            return bytes(n)                     # virtual part: zero
        return self.d[s[3] + off:s[3] + off + n]


def containing(symmap, va):
    best = None
    for name, (a, obj) in symmap.items():
        if a <= va and (best is None or a > best[1]):
            best = (name, a)
    return best


ESP_REGS = ('esp', 'sp')
SCENE_WRAPPER = '?SceneActionCall@gwx@cp@@YAXPAXM@Z'


def _insns(img, va, n):
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return list(md.disasm(img.read(va, n), va))


def _moves_esp(i):
    """the instruction changes esp (or is a call / return)"""
    if i.mnemonic in ('push', 'pop', 'call', 'ret', 'leave', 'pushal', 'popal', 'pushfd', 'popfd', 'enter'):
        return True
    ops = i.op_str.split(',')
    return bool(ops) and ops[0].strip() in ESP_REGS and i.mnemonic not in ('cmp', 'test')


def _loop_then_call(insns, call_idx):
    """For the call at insns[call_idx] with two pushed arguments: the index of the scene loop's
    `push dt; call [reg+0x24]` before it, when nothing between them moves esp (else None)."""
    first = call_idx - 2
    if first < 1 or any(insns[x].mnemonic != 'push' for x in (first, first + 1)):
        return None
    for k in range(first - 1, 0, -1):
        i = insns[k]
        if i.mnemonic == 'call' and i.op_str.endswith('+ 0x24]') and insns[k - 1].mnemonic == 'push':
            return k
        if _moves_esp(i):
            return None
    return None


def scene_action_depth(cp, cmap, g, ks, fname):
    """TEMPORARY (GWX-DLL compatibility): SH3ColManager::Action must be entered at the esp at which the scene
    loop's o->Action(step) is entered, as in GWX's exe (KERNEL_ASSESSMENT.md section 12): GWX's
    SH3Collisions reads a stale slot 0x14 below its entry.  [(ok, message)]"""
    out = []
    site, back = RET_ADDR - 3, cmap.get(ks['back'], (None,))[0]
    # the original: `push ebp; call [edx+24h]` (loop) and `push ebp; call [eax+24h]` (m_818) at one esp
    if g is not None:
        gi = _insns(g, 0x4d7405, site + 3 - 0x4d7405)
        ok = (g.read(0x4d7405, 4) == b'\x55\xff\x52\x24' and g.read(site - 1, 4) == b'\x55\xff\x50\x24' and
              not any(_moves_esp(i) for i in gi if 0x4d7409 <= i.address < site - 1))
        out.append((ok, 'GWX\'s exe: the loop call 0x4d7406 and the m_818 call %#x both `push ebp; call` at the '
                        'same esp L: both Actions entered at L-8' % site))
    # ours: CGameSim::Action calls the wrapper at the loop's esp ...
    fva = cmap.get(fname, (None,))[0]
    wva = cmap.get(SCENE_WRAPPER, (None,))[0]
    if fva is None or wva is None or back is None:
        out.append((False, 'scene action depth: %s / %s / %s not in the map' % (fname, SCENE_WRAPPER, ks['back'])))
        return out
    insns = _insns(cp, fva, 0x1000)
    calls = [x for x, i in enumerate(insns) if i.mnemonic == 'call' and i.op_str == hex(wva)]
    k = _loop_then_call(insns, calls[0]) if len(calls) == 1 else None
    out.append((k is not None, '%s at %#x: the loop call at %s (`push; call [reg+0x24]`) and `push; push; call '
                'SceneActionCall` at %s run at the same esp L (nothing between moves esp)' %
                (fname, fva, hex(insns[k].address) if k else None, hex(insns[calls[0]].address) if calls else None)))
    # ... the wrapper pops its return address and mgr and jumps to the kept call; back restores the slots
    w = _insns(cp, wva, 0x20)[:5]
    shape = [(i.mnemonic, i.op_str) for i in w]
    slot = w[2].op_str.split(',')[0] if len(w) > 2 else None
    ok = (shape[:2] == [('pop', 'edx'), ('pop', 'ecx')] and shape[2][0] == 'mov' and shape[2][1].endswith(', edx')
          and shape[3] == ('mov', 'eax, dword ptr [ecx]') and shape[4] == ('jmp', hex(site)))
    out.append((ok, 'SceneActionCall at %#x: pop edx (return); pop ecx (mgr); mov %s, edx; mov eax, [ecx]; '
                    'jmp %#x: the manager is entered at L-8 with [L-8] = %#x, [L-4] = dt, ecx = mgr, eax = its '
                    'vftable' % (wva, slot, site, RET_ADDR)))
    b = [(i.mnemonic, i.op_str) for i in _insns(cp, back, 0x10)[:2]]
    out.append((b == [('sub', 'esp, 8'), ('jmp', slot)], '%s at %#x: sub esp, 8; jmp %s (after the thiscall '
                                                           'ret 4: esp L -> L-8, the caller removes the two '
                                                           'argument slots)' % (ks['back'], back, slot)))
    return out


def main(argv):
    if not argv or argv[0].startswith('-'):
        print(__doc__)
        return 1
    cpdir = os.path.abspath(argv[0])
    gwx = argv[argv.index('--gwx') + 1] if '--gwx' in argv else toolpaths.GWX
    cp, ref = Image(os.path.join(cpdir, 'sh3.exe')), Image(os.path.join(cpdir, 'ref', 'sh3.exe'))
    cmap = build_cp.read_map(os.path.join(cpdir, 'sh3.map'))
    rmap = build_cp.read_map(os.path.join(cpdir, 'ref', 'sh3.map'))
    gpath = os.path.join(gwx, 'sh3.exe')
    g = Image(gpath) if os.path.exists(gpath) else None
    fails = []

    def check(ok, msg):
        print('%s %s' % ('ok  ' if ok else 'FAIL', msg))
        if not ok:
            fails.append(msg)

    # globals
    text = [s for s in ref.secs if s[0] == '.text'][0]
    tdata = ref.d[text[3]:text[3] + text[4]]
    for va, name in GLOBALS:
        rs, cs = containing(rmap, va), containing(cmap, va)
        check(rs == cs and rs[0] == name, '%#x: %s (byte-identical build %s)' % (va, cs, rs))
        sites = [m.start() for m in re.finditer(re.escape(struct.pack('<I', va)), tdata)]
        # a reference inside a function the patches changed is now in the moved copy (its filler holds
        # int3s there); the moved copy references the same symbol, whose address is checked above
        moved = [o for o in sites if (containing(rmap, text[1] + o) or ('',))[0] + build_cp.FILLER_TAG in cmap]
        kept = [o for o in sites if o not in moved]
        same = sum(1 for o in kept if cp.read(text[1] + o, 4) == struct.pack('<I', va))
        gsame = sum(1 for o in sites if g and g.read(text[1] + o, 4) == struct.pack('<I', va))
        check(same == len(kept), '%#x: %d absolute references in .text (%d in moved functions), %d of the other %d '
              'unchanged in the CP exe; %d equal in GWX\'s' % (va, len(sites), len(moved), same, len(kept), gsame))
    # the return address
    fn = containing(cmap, RET_ADDR)
    rfn = containing(rmap, RET_ADDR)
    if fn[0] == rfn[0] + build_cp.FILLER_TAG or fn[0] == build_cp.KEPT_SITES[rfn[0]][0]['symbol']:
        # CGameSim::Action changed: the filler keeps the call (build_cp.KEPT_SITES), then `jmp back`
        ks = build_cp.KEPT_SITES[rfn[0]][0]
        site = cmap.get(ks['symbol'], (None,))[0]
        back = cmap.get(ks['back'], (None,))[0] if ks.get('back') else None
        tail = cp.read(RET_ADDR, 5)
        ok = site == RET_ADDR - 3 and (
            tail[0] == 0xe9 and back is not None and RET_ADDR + 5 + struct.unpack('<i', tail[1:])[0] == back
            if ks.get('back') else tail[:1] == b'\xc3')
        check(ok, '%#x: %s moved; its filler keeps the call at %s, then %s' %
              (RET_ADDR, rfn[0], site and hex(site), 'jmp %s (%s)' % (ks['back'], back and hex(back))
               if ks.get('back') else 'ret'))
        if ks.get('back'):
            for ok, msg in scene_action_depth(cp, cmap, g, ks, rfn[0]):
                check(ok, msg)
    else:
        check(fn == rfn and 'Action@CGameSim' in fn[0], '%#x in %s at %#x (not moved)' % (RET_ADDR, fn[0], fn[1]))
    call = cp.read(RET_ADDR - 3, 3)
    check(call == ref.read(RET_ADDR - 3, 3) and call[0] == 0xff and (g is None or g.read(RET_ADDR - 3, 3) == call),
          '%#x: the call in front of it (%s) equals the byte-identical build%s' %
          (RET_ADDR, call.hex(), "'s and GWX's" if g else "'s"))
    # the block
    blk = cmap.get(build_cp.GWX_SYMBOL, (None,))[0]
    check(blk == BLOCK[0], 'g_gwxBlock at %s' % (hex(blk) if blk else None))
    s = cp.section_at(BLOCK[0])
    check(s is not None and s[1] <= BLOCK[0] and s[1] + s[2] >= BLOCK[1] and s[5] & 0x80000000 and s[5] & 0x40000000,
          'section %s covers %#x-%#x, readable and writable' % (s[0] if s else None, BLOCK[0], BLOCK[1]))
    # our plugins' interface (CPInterface.h): the export CP_GetInterface (next to the stage-2 SH3_StabilityEnabled), whose live state is this block's
    # .pdata half (CPInterface.cpp: live = &CP_SHARED = &g_gwxBlock.d; unit test test_cp_interface), so GWX's
    # patched plugins and ours exchange the same state
    _, _, exports = build_cp.pe_exports(os.path.join(cpdir, 'sh3.exe'))
    fva = cmap.get('_CP_GetInterface', (None,))[0]
    check(set(exports) == {'CP_GetInterface', 'SH3_StabilityEnabled'} and exports['CP_GetInterface'] == fva,
          'export CP_GetInterface at %s (%s)' % (fva and hex(fva), {k: hex(v) for k, v in exports.items()}))
    # ... and InterfaceStartup writes &g_pGuiDials (0x5543dc) into CPLiveState::guiDials (block + 0x2008)
    isva = cmap.get('?InterfaceStartup@CommunityPatches@@YAXXZ', (None,))[0]
    stores = [i for i in (_insns(cp, isva, 0x80) if isva else [])
              if i.mnemonic == 'mov' and i.op_str == 'dword ptr [%#x], %#x' % (BLOCK[0] + 0x2008, 0x5543dc)]
    check(len(stores) == 1, 'InterfaceStartup at %s: live->guiDials (%#x) = &g_pGuiDials (%#x)'
          % (isva and hex(isva), BLOCK[0] + 0x2008, 0x5543dc))
    vs = cp.read(0x63cc02, 6)
    check(vs != b'1.6B1\0', '0x63cc02 is not "1.6B1": a stray hsie.act refuses to run')
    if g is None:
        print('(no GWX sh3.exe at %s: GWX comparisons skipped)' % gpath)
    dist = configparser.ConfigParser(inline_comment_prefixes=(';',), interpolation=None)
    dist.optionxform = str
    dist.read(build_cp.DIST_INI)

    def dist_value(section, key):
        return dist.get(section, key)

    ini = os.path.join(gwx, 'hsie.ini')
    if os.path.exists(ini):
        h = configparser.ConfigParser(inline_comment_prefixes=(';',), interpolation=None)
        h.read(ini)
        sec = h['sh3_exe_patches']
        n = int(sec.get('nParam', '0'))
        for i in range(1, n + 1):
            adr = int(sec.get('Adr%d' % i), 0)
            val = float(sec.get('Val%d' % i))
            key = INI_KEYS.get(adr)
            ours = float(dist_value('HSie', key)) if key else None
            check(key is not None and abs(ours - val) <= 1e-9 + 1e-6 * abs(val),
                  'hsie.ini Val%d (%#x) = %g; communitypatches.ini [HSie] %s = %s' % (i, adr, val, key, ours))
    if g is not None:
        for i, key in enumerate(HSIE_SWITCHES):
            b = g.read(0x63cf00 + i, 1)[0]
            ours = dist_value('HSie', key) == '1'
            check((b == 0xff) == ours or key in NO_EFFECT, 'H.sie switch %d %s: GWX %#04x, ours %d%s'
                  % (i, key, b, ours, ' (no effect in GWX)' if key in NO_EFFECT else ''))
        for i, key in enumerate(STIEBLER_SWITCHES):
            b = g.read(0x63df00 + i, 1)[0]
            ours = dist_value('Stiebler', key) == '1'
            check((b == 0xff) == ours, 'Stiebler switch %d %s: GWX %#04x, ours %d' % (i, key, b, ours))
        for va, (section, key) in SLIDERS.items():
            v = struct.unpack('<f', g.read(va, 4))[0]
            check(abs(v - float(dist_value(section, key))) < 1e-6, 'slider %#x %s: GWX %g, ours %s'
                  % (va, key, v, dist_value(section, key)))
        for va, want in CONSTANTS.items():
            v = struct.unpack('<f', g.read(va, 4))[0]
            check(abs(v - want) < 1e-4, 'constant %#x: GWX %g, GwxCompat::Fill %g' % (va, v, want))
        v = struct.unpack('<I', g.read(HELD_MARKER[0], 4))[0]
        check(v == HELD_MARKER[1], 'constant %#x: GWX %#x, GwxCompat::Fill %#x' % (HELD_MARKER[0], v, HELD_MARKER[1]))
    # every code filler jumps to the start of a function in .cptext, and sits where its function was
    cpt = [s for s in cp.secs if s[0] == '.cptext']
    nfill = bad = 0
    for name, (va, obj) in cmap.items():
        if not name.endswith(build_cp.FILLER_TAG):
            continue
        orig = rmap.get(name[:-len(build_cp.FILLER_TAG)])
        if orig is None or orig[0] != va:
            bad += 1
            print('     filler %s at %#x, its function was at %s' % (name, va, orig and hex(orig[0])))
            continue
        b5 = cp.read(va, 5)
        if b5[0] != 0xe9:
            continue                                   # data filler, or a function under 5 bytes
        nfill += 1
        target = (va + 5 + struct.unpack('<i', b5[1:])[0]) & 0xffffffff
        t = containing(cmap, target)
        if not (cpt and cpt[0][1] <= target < cpt[0][1] + cpt[0][2] and t and t[1] == target):
            bad += 1
            print('     filler %s jumps to %#x (%s)' % (name, target, t))
    check(bad == 0, '%d code fillers jump to the start of their moved function in .cptext; all fillers at their '
          'function\'s reference address' % nfill)
    # bytes of the original sections that differ from the byte-identical build
    diff_funcs = {}
    for s in ref.secs:
        if s[0] == '.rsrc':
            continue
        cs = [x for x in cp.secs if x[0] == s[0]]
        if not cs:
            continue
        a = ref.d[s[3]:s[3] + s[4]]
        b = cp.d[cs[0][3]:cs[0][3] + cs[0][4]]
        for o in range(min(len(a), len(b))):
            if a[o] != b[o]:
                f = containing(rmap, s[1] + o)
                diff_funcs[(s[0], f[0] if f else '?')] = diff_funcs.get((s[0], f[0] if f else '?'), 0) + 1
    print('original sections, bytes that differ from the byte-identical build:')
    for (sec, name), n in sorted(diff_funcs.items()):
        print('   %-6s %-60s %d' % (sec, name, n))
    print('%s: %d check(s) failed' % ('INCOMPATIBLE' if fails else 'compatible', len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
