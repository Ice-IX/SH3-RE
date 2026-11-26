r"""initcheck.py ENV_DLL: our EnvSim.act's gate initialiser CPEnvSimInit (CPEnvSim.cpp, run by the CRT at DLL load)
executed in unicorn for every combination of the four EnvSim switches of CPPluginOptions (and for "no
interface"), checking the gate it writes: g_cpEnvSim = {nightVision, badWeather, randomFirstPeriod, foggyStorms,
options}.  The rule (user decision 2026-11-26, N3.md): badWeather = BadWeatherFix && !FoggyStormsWeather (Stiebler's
weather wins, as in GWX); the others are copied.  CPFindInterface (its own function: GetProcAddress) is not run:
its call returns the fake interface (or NULL).  Only our own DLL is run.  Exit 0 when every combination holds."""
import itertools
import re
import struct
import sys

import capstone
import pefile
import unicorn as U
from unicorn import x86_const as X


def mapsyms(mp):
    out = {}
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


def main(dll):
    syms = mapsyms(dll[:dll.rfind('.')] + '.map')
    pe = pefile.PE(dll)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    init, find = syms['?CPEnvSimInit@@YAHXZ'], syms['?CPFindInterface@@YAPBUCPInterface@@XZ']
    gate = syms['?g_cpEnvSim@@3UCPEnvSimGate@@A']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    calls = [i.address for i in md.disasm(img[init - base:init - base + 0x80], init)
             if i.mnemonic == 'call' and i.op_str == hex(find)]
    assert len(calls) == 1, calls
    IFACE, OPTS, STACK, RET = 0x00700000, 0x00700100, 0x00800000, 0x00900000
    bad = 0
    cases = [None] + list(itertools.product((0, 1), repeat=4))
    for c in cases:
        uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(base, (len(img) + 0xfff) & ~0xfff)
        uc.mem_write(base, bytes(img))
        for a in (IFACE, STACK, RET):
            uc.mem_map(a, 0x10000)
        uc.mem_write(RET, b'\xf4')
        ret_val = 0 if c is None else IFACE
        # the call to CPFindInterface -> mov eax, ret_val (5 bytes, as the call)
        uc.mem_write(calls[0], b'\xb8' + struct.pack('<I', ret_val))
        if c is not None:
            uc.mem_write(IFACE, struct.pack('<IIII', 1, 16, OPTS, OPTS + 0x100))
            nv, bw, rf, fs = c
            uc.mem_write(OPTS, struct.pack('<IBBBB', 0x48, nv, bw, rf, fs))
        uc.reg_write(X.UC_X86_REG_ESP, STACK + 0x8000)
        uc.mem_write(STACK + 0x8000, struct.pack('<I', RET))
        uc.emu_start(init, RET, count=1000)
        g = bytes(uc.mem_read(gate, 8))
        got = (g[0], g[1], g[2], g[3], struct.unpack('<I', g[4:])[0])
        if c is None:
            want = (0, 0, 0, 0, 0)
        else:
            nv, bw, rf, fs = c
            want = (nv, 1 if bw and not fs else 0, rf, fs, OPTS)
        ok = got == want
        bad += not ok
        print('%-28s gate %s %s' % ('no interface' if c is None else
                                    'night %d bad %d random %d foggy %d' % c, got[:4], 'ok' if ok else
                                    'WRONG (want %s)' % (want,)))
    print('%d of %d combinations %s' % (len(cases) - bad, len(cases), 'PASS' if not bad else 'FAIL'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
