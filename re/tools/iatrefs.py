"""Find every instruction operand in a code section that addresses an IAT slot.

A hit is accepted only when the bytes before the 4-byte field decode as an
instruction whose absolute memory operand is that field:
  ff 15 / ff 25         call/jmp dword ptr [abs]
  ff 35                 push dword ptr [abs]
  8b/89/8d/3b/39/.. modrm with mod=00 rm=101   op reg, [abs]
  a1 / a3               mov eax, [abs] / mov [abs], eax
Anything else raises, so a new pattern is never silently mis-relocated.
"""
import struct

MODRM_OPS = {0x8b, 0x89, 0x8d, 0x3b, 0x39, 0x33, 0x03, 0x2b, 0x23, 0x0b, 0x85, 0xff, 0x83, 0xc7}


def iat_sites(image, iat_lo, iat_hi, text_name='.text'):
    """{field_va: slot_va}"""
    name, va, vs, raw, rs = image.section(text_name)
    t = image.raw[raw:raw + vs]
    out = {}
    unknown = []
    for i in range(2, len(t) - 3):
        v = struct.unpack_from('<I', t, i)[0]
        if not (iat_lo <= v < iat_hi and (v - iat_lo) % 4 == 0):
            continue
        op1, op2 = t[i - 2], t[i - 1]
        ok = False
        if op1 in MODRM_OPS and (op2 & 0xC7) == 0x05:
            ok = True
        elif op2 in (0xA1, 0xA3):
            ok = True
        if ok:
            out[va + i] = v
        else:
            unknown.append(va + i)
    if unknown:
        raise ValueError('IAT-valued fields in unrecognized contexts: %s' % ', '.join('%#x' % a for a in unknown[:20]))
    return out
