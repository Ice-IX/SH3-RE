r"""t7emu.py: the emulator side of the T7 tests (docs/modernization/TEST_PLAN.md section 8), a library.

One function of the original 1.4b image and the same function of OUR VC7.1 build are run in re/tools/emucheck.py's
emulator on the same inputs (registers, stack arguments, generated memory plus fixed bytes: `overlays`):

 * off = 1.4b (Pair.off_check): our function with every [Stability] static at 0 (Enabled=0: the switch variables and
   the master switch, as emucheck --stab-off) against the original; emucheck.compare decides (writes, return value,
   the call trace with its arguments, the memory read).  A case "reaches" a switch when our side read one of that
   switch's variables, i.e. the run came to the switch's test; a switch counts as checked only when some case
   reached it.
 * on = the spec (Pair.run_new): our function with chosen switches at 1 (and Enabled=1); the caller checks the
   result (writes, return value, calls) against GAMEPLAY_FIXES.md.

The switch variables are found as emucheck does it (the stores of the ?StabInitSw_<Name> initializers of
Stability.h's STAB_SWITCH, ?StabInitEnabled and sh3.exe's g_stabEnabled), so they are per switch name.

The original's names come from re/progress/<image> (this checkout's, else the main checkout's re\progress,
read only) or the committed re/tools/data/dll_check data; they are needed to translate addresses of globals.
"""
import os
import random
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import thistree  # noqa: E402,F401
import toolpaths  # noqa: E402
import check_dll  # noqa: E402
import emucheck  # noqa: E402

for _p in (toolpaths.PROGRESS, os.environ.get('SH3_PROGRESS') or '', os.path.join(toolpaths.MAIN, 're', 'progress')):
    if _p and os.path.isdir(_p):
        check_dll.PROGRESS = _p
        break

OBJ = 0x31000000            # where the cases put their objects (generated memory, one page each)


def obj(i):
    return OBJ + i * 0x10000


def f32(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def fbytes(*vs):
    return b''.join(struct.pack('<f', v) for v in vs)


def ibytes(*vs):
    return b''.join(struct.pack('<i', v) for v in vs)


class Pair:
    """The original image and our build of one image, ready for emulate()."""

    def __init__(self, image, orig_path, new_path, dll_dirs=None):
        self.image = image
        # the callee pops of imports from the other game DLLs: our builds of them (emucheck --dlls)
        emucheck.DLL_DIRS[:] = list(dll_dirs or [os.path.dirname(os.path.dirname(os.path.abspath(new_path)))])
        self.tmp = tempfile.mkdtemp(prefix='t7emu_')
        copy = os.path.join(self.tmp, os.path.basename(orig_path))
        shutil.copyfile(orig_path, copy)            # the original is used only through this copy
        self.orig = emucheck.Side('original', copy, image=image)
        self.new = emucheck.Side('new', new_path, map_path=os.path.splitext(new_path)[0] + '.map')
        emucheck.place_fixed((self.orig, self.new))
        for s in (self.orig, self.new):
            s.imp_at = {emucheck.imp_target(n): 'imp:' + n for n in s.pe.iat.values()}   # (Side() used the old place)
            buf = bytearray(s.hi - s.lo)
            hdr = s.pe.raw[:emucheck.PAGE]
            buf[s.pe.base - s.lo:s.pe.base - s.lo + len(hdr)] = hdr
            for name, va, vsize, ch, rawp, rawn in s.pe.sections:
                data = s.pe.raw[rawp:rawp + min(rawn, vsize)]
                buf[va - s.lo:va - s.lo + len(data)] = data
            for slot, name in s.pe.iat.items():
                struct.pack_into('<I', buf, slot - s.lo, emucheck.imp_target(name))
            s.image_bytes = bytes(buf)
        self.orig.sig_names = emucheck.signature_names(self.new)
        self.orig.lib_peer = (self.new, self.new.lib_names)
        self.switch_vars = self._switch_vars()
        self.enabled_vars = self._enabled_vars()
        emucheck.STAB_OFF = True
        self.new_only = emucheck.stab_off_setup(self.new)
        buf = bytearray(self.new.image_bytes)
        for va in emucheck.stab_statics(self.new):
            buf[va - self.new.lo:va - self.new.lo + 4] = b'\0\0\0\0'
        self.base_new = bytes(buf)
        self.new.image_bytes = self.base_new
        self.t = emucheck.Translator(self.orig, self.new)
        self.opts = {'fill': 'mixed', 'max_insns': 400000, 'pops': {}, 'fpcw': 0x027f}

    def close(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    # -- the switch variables
    def _stores(self, va):
        import capstone
        from capstone import x86 as CX
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        out = set()
        for ins in md.disasm(self.new.pe.read(va, 0x80) or b'', va):
            if ins.mnemonic == 'mov' and len(ins.operands) == 2 and ins.operands[0].type == CX.X86_OP_MEM:
                m = ins.operands[0].mem
                if m.base == 0 and m.index == 0 and self.new.in_image(m.disp & 0xffffffff):
                    out.add(m.disp & 0xffffffff)
            if ins.mnemonic in ('ret', 'int3'):
                break
        return out

    def _switch_vars(self):
        out = {}
        for va, names in self.new.pe.names.items():
            for n in names:
                m = re.match(r'\?StabInitSw_(\w+?)@@', n) or re.match(r'_?StabInitSw_(\w+)$', n)
                if m:
                    out.setdefault(m.group(1), set()).update(self._stores(va))
        return out

    def _enabled_vars(self):
        out = set()
        for va, names in self.new.pe.names.items():
            for n in names:
                if re.search(r'g_stabEnabled', n) and not self.new.pe.is_code(va):
                    out.add(va)
                if re.match(r'\?StabInitEnabled@@|_?StabInitEnabled$', n):
                    out |= self._stores(va)
        return out

    def set_switches(self, names, enabled=True):
        """Our image with the switches `names` at 1 (and Enabled), every other switch variable at 0."""
        buf = bytearray(self.base_new)
        vas = set(self.enabled_vars) if enabled else set()
        for n in names:
            if n not in self.switch_vars:
                raise SystemExit('t7emu: no switch variable %s in %s' % (n, self.image))
            vas |= self.switch_vars[n]
        for va in vas:
            buf[va - self.new.lo:va - self.new.lo + 4] = struct.pack('<I', 1)
        self.new.image_bytes = bytes(buf)

    # -- functions
    def func(self, ova, sym):
        if sym not in self.new.by_name:
            raise SystemExit('t7emu: %s not in our %s map' % (sym, self.image))
        nva = self.new.by_name[sym]
        return ova, self.orig.extent(ova), nva, self.new.extent(nva)

    def follow(self, funcs):
        """Callees run for real on both sides (emucheck --follow): [(original address, our symbol)]."""
        emucheck.FOLLOW_RANGES.clear()
        for ova, sym in funcs:
            nva = self.new.by_name[sym]
            if ova is not None:     # (None: a function of ours only, e.g. a fix's new helper)
                emucheck.FOLLOW_RANGES.setdefault(self.orig.label, []).append((ova, self.orig.extent(ova)))
            emucheck.FOLLOW_RANGES.setdefault(self.new.label, []).append((nva, self.new.extent(nva)))

    def follow_code(self, ranges):
        """Code a case writes into its objects (e.g. a fake IsKindOf) runs for real on both sides: [(lo, hi)].
        (After follow(), which clears the list.)"""
        for lo, hi in ranges:
            for side in (self.orig, self.new):
                emucheck.FOLLOW_RANGES.setdefault(side.label, []).append((lo, hi))

    def mem_operands(self, sym, n=0x400):
        """The absolute memory operands ([imm32]) of our function sym, in order (a static's address)."""
        import capstone
        va = self.new.by_name[sym]
        b = self.new.image_bytes[va - self.new.lo:va - self.new.lo + min(n, self.new.extent(va) - va)]
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        out = []
        for i in md.disasm(b, va):
            for op in i.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                    out.append(op.mem.disp & 0xffffffff)
        return out

    def direct_calls(self, sym, n=0x400):
        """The targets of our function sym's direct calls (call rel32), in order."""
        import capstone
        va = self.new.by_name[sym]
        b = self.new.image_bytes[va - self.new.lo:va - self.new.lo + min(n, self.new.extent(va) - va)]
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        return [int(i.op_str, 16) for i in md.disasm(b, va) if i.mnemonic == 'call' and i.op_str.startswith('0x')]

    def replace_callee(self, ova, nsym, code):
        """A callee of both sides replaced by code (e.g. a std::map find that writes the node the case wants) and
        run for real: returns the data entries for the case (set them with the case's data / self.data)."""
        nva = nsym if isinstance(nsym, int) else self.new.by_name[nsym]
        emucheck.FOLLOW_RANGES.setdefault(self.orig.label, []).append((ova, ova + len(code)))
        emucheck.FOLLOW_RANGES.setdefault(self.new.label, []).append((nva, nva + len(code)))
        return [(ova, nva, code)]

    data = ()       # [(original address, our symbol or address, bytes)]: image data both sides start with (set per run)

    def _patch(self, side, buf):
        for ova, sym, b in self.data:
            if side is self.orig and ova is None:      # (None: a variable of ours only)
                continue
            va = ova if side is self.orig else sym if isinstance(sym, int) else self.new.by_name[sym]
            buf[va - side.lo:va - side.lo + len(b)] = b
        return bytes(buf)

    def _emulate(self, side, va, end, regs, args, seed, case, overlays):
        emucheck.place_fixed((self.orig, self.new))     # (global: another image's Pair may have moved it back)
        emucheck.OVERLAYS.clear()
        emucheck.OVERLAYS.update(overlays or {})
        keep = side.image_bytes
        if self.data:
            side.image_bytes = self._patch(side, bytearray(keep))
        try:
            return emucheck.emulate(side, va, end, dict(regs), list(args), seed, case, self.opts)
        finally:
            emucheck.OVERLAYS.clear()
            side.image_bytes = keep

    def run_orig(self, f, regs, args, overlays=None, seed=1, case=0):
        return self._emulate(self.orig, f[0], f[1], regs, args, seed, case, overlays)

    def run_new(self, f, regs, args, overlays=None, switches=(), enabled=False, seed=1, case=0):
        self.set_switches(switches, enabled)
        try:
            return self._emulate(self.new, f[2], f[3], regs, args, seed, case, overlays)
        finally:
            self.new.image_bytes = self.base_new

    @staticmethod
    def _drop_noop_writes(res, side):
        """Writes into the image that leave a byte as it was are invisible (e.g. our own bookkeeping static set to
        the 0 it holds with the fixes off, input.cpp's s_stabUp): not compared, on both sides alike."""
        img = side.image_bytes
        for a in [a for a, v in res['writes'].items() if side.lo <= a < side.hi and img[a - side.lo] == v]:
            del res['writes'][a]

    def reached(self, res, switch):
        vas = self.switch_vars.get(switch, set())
        return any(a in vas for a, _ in res['reads'])

    def data_ranges(self):
        """Our image's writable data sections (zero reads there by our side only: see off_check's own_zero_reads)."""
        return [(va, va + vsize) for name, va, vsize, ch, rawp, rawn in self.new.pe.sections if ch & 0x80000000]

    def off_check(self, f, ret_kind, cases, switches, ftol=0.0, own_zero_reads=False, teeth=False, enabled=False,
                  own_reads=(), own_writes=()):
        """cases: [(regs, args, overlays)]; own_reads: [(lo, hi)] address ranges whose reads by our side only are
        not compared (members only our class has, and the operands of a switch's test that short-circuits before
        the switch); returns {'equal', 'different', 'reached': {switch: n}, 'examples'}."""
        out = {'equal': 0, 'different': 0, 'fault': 0, 'timeout': 0, 'reached': {s: 0 for s in switches},
               'examples': []}
        emucheck.STAB_OFF = True
        emucheck.NEW_ONLY_RANGES[:] = self.new_only + (self.data_ranges() if own_zero_reads else [])
        for i, c in enumerate(cases):
            regs, args, ov = c[:3]
            rets = c[3] if len(c) > 3 else {}       # stubbed callees' return values (emucheck RET_OF)
            self.data = c[4] if len(c) > 4 else ()  # image data (globals) of both sides
            emucheck.RET_OF.update(rets)
            try:
                ra = self.run_orig(f, regs, args, ov, case=i)
                rb = self.run_new(f, regs, args, ov, switches if teeth else (), teeth or enabled, case=i)   # teeth: the fix on; enabled: Enabled=1 (category A fixes on), the switches off
            finally:
                for n in rets:
                    emucheck.RET_OF.pop(n, None)
            self.data = ()
            for res, side in ((ra, self.orig), (rb, self.new)):
                self._drop_noop_writes(res, side)
            for s in switches:
                if self.reached(rb, s):
                    out['reached'][s] += 1
            sv = set(self.enabled_vars).union(*self.switch_vars.values()) if self.switch_vars else set(self.enabled_vars)
            for k in [k for k in rb['reads'] if k[0] in sv]:    # the switch tests themselves (teeth: nonzero)
                del rb['reads'][k]
            for x, y in ((rb, ra), (ra, rb)):   # (a test operand read by one side only: either way)
                for k in [k for k in x['reads'] if k not in y['reads'] and any(lo <= k[0] < hi for lo, hi in own_reads)]:
                    del x['reads'][k]
            # (and writes there by one side only that leave the input byte as it was: a member set to its value,
            # e.g. a member that sits at another offset in our class (SH3B-35))
            for x, y in ((rb, ra), (ra, rb)):
                for a in [a for a in x['writes'] if a not in y['writes'] and any(lo <= a < hi for lo, hi in own_reads)
                          and x['writes'][a] == _overlay_byte(ov, a)]:
                    del x['writes'][a]
            # (our own statics, own_writes: bookkeeping that only the fixes read)
            for a in [a for a in rb['writes'] if a not in ra['writes'] and any(lo <= a < hi for lo, hi in own_writes)]:
                del rb['writes'][a]
            # (a fix parameter, opts['fix_args'] [(callee name part, index, value)]: our callee takes one argument
            # more than 1.4b's; where it holds the given value (the fix-off one) it is left out of the comparison)
            for pat, idx, val in self.opts.get('fix_args', ()):
                for cl in rb['calls']:
                    if any(pat in n for n in cl['callee']) and len(cl['args']) > idx and cl['args'][idx] == val:
                        cl['args'] = cl['args'][:idx] + cl['args'][idx + 1:]
            diffs, _ = emucheck.compare(self.t, ra, rb, ret_kind, ftol)
            if diffs:
                out['different'] += 1
                if len(out['examples']) < 3:
                    out['examples'].append('case %d: %s' % (i, ' | '.join(diffs)[:600]))
            elif ra['outcome'] == 'timeout':
                out['timeout'] += 1
            elif ra['outcome'] != 'return':
                out['fault'] += 1
            else:
                out['equal'] += 1
        return out


def _overlay_byte(ov, a):
    for at, b in ov.items():
        if at <= a < at + len(b):
            return b[a - at]
    return None


def random_cases(n, seed=1, args_spec='', ecx_spec='', overlays=None, fixed_regs=None):
    """emucheck's generated inputs (its make_inputs), optionally with fixed bytes / registers."""
    out = []
    for c in range(n):
        regs, args = emucheck.make_inputs(seed, c, args_spec, ecx_spec)
        if fixed_regs:
            regs.update(fixed_regs)
        ov = overlays(c, random.Random(seed * 7777 + c)) if callable(overlays) else (overlays or {})
        out.append((regs, args, ov))
    return out


def written(res, addr, size=4):
    """The bytes our run wrote at addr (None where a byte was not written)."""
    w = res['writes']
    if not all(addr + i in w for i in range(size)):
        return None
    return bytes(w[addr + i] for i in range(size))


def wint(res, addr):
    b = written(res, addr)
    return None if b is None else struct.unpack('<i', b)[0]


def wfloat(res, addr):
    b = written(res, addr)
    return None if b is None else struct.unpack('<f', b)[0]


def callees(res):
    return [sorted(c['callee'])[0] if isinstance(c['callee'], (list, set, tuple)) else c['callee']
            for c in res['calls']]
