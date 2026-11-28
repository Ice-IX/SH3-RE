r"""wx_init.py OUR_ENVSIM.act: CPEnvSimInit (CPEnvSim.cpp) run in unicorn with a fake CPInterface / CPPluginOptions
(CPFindInterface's and StabOn's calls replaced by `mov eax, value`), checking the gate it writes for the
[Stiebler] FoggyStorms... parameter sets: GWX's defaults, OneAlex's, the switch off, a few others."""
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


def options(foggy, bad, variant, hours, minw, polar, rfh=72, reset=3.0, rfc=2, calm=3, reroll=15):
    b = bytearray(0x64)
    struct.pack_into('<IBBBB', b, 0, 0x64, 0, bad, 1, foggy)
    struct.pack_into('<BB', b, 0x3f, 1, 0)                      # month wrap fix on, rain time off
    struct.pack_into('<B', b, 0x41, variant)
    struct.pack_into('<iffifiii', b, 0x44, hours, minw, polar, rfh, reset, rfc, calm, reroll)
    return bytes(b)


def main(dll):
    syms = mapsyms(dll[:dll.rfind('.')] + '.map')
    pe = pefile.PE(dll)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    init, find, stab = syms['?CPEnvSimInit@@YAHXZ'], syms['?CPFindInterface@@YAPBUCPInterface@@XZ'], syms['?StabOn@@YAHXZ']
    gate = syms['?g_cpEnvSim@@3UCPEnvSimGate@@A']
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    calls = {}
    for i in md.disasm(img[init - base:init - base + 0x140], init):
        if i.mnemonic == 'call':
            calls.setdefault(i.op_str, []).append(i.address)
        if i.mnemonic == 'ret':
            break
    assert len(calls.get(hex(find), [])) == 1, calls
    IFACE, OPTS, STACK, RET = 0x00700000, 0x00700100, 0x00800000, 0x00900000
    cases = [
        ('GWX defaults', options(1, 0, 0, 0, 3.0, 7.5), (0, 1, 1, 0, 0, 3.0, 7.5)),
        ('OneAlex', options(1, 0, 1, 18, 0.0, 5.0), (0, 1, 1, 1, 1, 0.0, 5.0)),
        ('foggy off, OneAlex numbers', options(0, 1, 1, 18, 0.0, 5.0), (1, 0, 1, 0, 0, 0.0, 0.0)),
        ('Stiebler rules + cycle', options(1, 1, 0, 24, 2.0, 6.0), (0, 1, 1, 0, 1, 2.0, 6.0)),
        ('OneAlex rules, timer', options(1, 0, 1, 0, 0.0, 7.5), (0, 1, 1, 1, 0, 0.0, 7.5)),
    ]
    bad = 0
    for name, opts, want in cases:
        uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(base, (len(img) + 0xfff) & ~0xfff)
        uc.mem_write(base, bytes(img))
        for a in (IFACE, STACK, RET):
            uc.mem_map(a, 0x10000)
        uc.mem_write(RET, b'\xf4')
        uc.mem_write(calls[hex(find)][0], b'\xb8' + struct.pack('<I', IFACE))
        for target, addrs in calls.items():             # StabOn (a static copy per TU): on
            if target != hex(find):
                for a in addrs:
                    uc.mem_write(a, b'\xb8' + struct.pack('<I', 1))
        uc.mem_write(IFACE, struct.pack('<IIII', 1, 16, OPTS, OPTS + 0x100))
        uc.mem_write(OPTS, opts)
        uc.reg_write(X.UC_X86_REG_ESP, STACK + 0x8000)
        uc.mem_write(STACK + 0x8000, struct.pack('<I', RET))
        uc.emu_start(init, RET, count=2000)
        assert uc.reg_read(X.UC_X86_REG_EIP) == RET
        g = struct.unpack('<BBBBIBBBBff', bytes(uc.mem_read(gate, 0x14)))
        # (badWeather, foggyStorms, monthWrap, variant, cycle, minWind, polarMinWind), options pointer
        got = (g[1], g[3], g[5], g[7], g[8], g[9], g[10])
        ok = got == want and g[4] == OPTS
        bad += not ok
        print('%-28s gate %s %s' % (name, got, 'ok' if ok else 'WRONG (want %s)' % (want,)))
    print('%d of %d %s' % (len(cases) - bad, len(cases), 'PASS' if not bad else 'FAIL'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
