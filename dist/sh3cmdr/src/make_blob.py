"""make_blob.py -- move the code of out/cmdr_userfolder.exe to 0x004E9000 (its base relocations applied)
and write it into patch_sh3cmdr.py between the BLOB markers.

Usage: python make_blob.py   (after build_blob.cmd)
"""
import base64
import os
import struct
import sys
import textwrap

import pefile

TARGET_VA = 0x004E9000
HERE = os.path.dirname(os.path.abspath(__file__))
IMAGE = os.path.join(HERE, "out", "cmdr_userfolder.exe")
PATCHER = os.path.join(HERE, "..", "patch_sh3cmdr.py")


def main():
    pe = pefile.PE(IMAGE)
    secs = [s for s in pe.sections if s.Name.rstrip(b"\0") != b".reloc"]
    if len(secs) != 1 or secs[0].Name.rstrip(b"\0") != b".text":
        sys.exit("expected a single .text section: %r" % [s.Name for s in pe.sections])
    text = secs[0]
    if hasattr(pe, "DIRECTORY_ENTRY_IMPORT"):
        sys.exit("the routine must not import anything")
    code = bytearray(text.get_data()[: text.Misc_VirtualSize])
    old_va = pe.OPTIONAL_HEADER.ImageBase + text.VirtualAddress
    delta = (TARGET_VA - old_va) & 0xFFFFFFFF
    n = 0
    for block in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", []):
        for e in block.entries:
            if e.type == 0:
                continue
            if e.type != 3:
                sys.exit("unexpected relocation type %d" % e.type)
            off = e.rva - text.VirtualAddress
            if not 0 <= off <= len(code) - 4:
                sys.exit("relocation outside .text at RVA %#x" % e.rva)
            v = struct.unpack_from("<I", code, off)[0]
            if not old_va <= v < old_va + len(code) and v not in (0x004AF340, 0x004AF358):
                sys.exit("relocated value %#x points outside the code" % v)
            struct.pack_into("<I", code, off, (v + delta) & 0xFFFFFFFF)
            n += 1
    entry = pe.OPTIONAL_HEADER.AddressOfEntryPoint - text.VirtualAddress
    b64 = "\n".join(textwrap.wrap(base64.b64encode(bytes(code)).decode(), 76))
    src = open(PATCHER, encoding="utf-8").read()
    a = src.index("# BLOB-BEGIN\n")
    b = src.index("# BLOB-END\n")
    new = ("# BLOB-BEGIN\nBLOB_ENTRY = %#x\nBLOB = base64.b64decode(\"\"\"\n%s\n\"\"\")\n" % (entry, b64))
    with open(PATCHER, "w", encoding="utf-8", newline="\n") as f:
        f.write(src[:a] + new + src[b:])
    print("%d bytes, entry +%#x, %d relocations; written to %s" % (len(code), entry, n, PATCHER))


if __name__ == "__main__":
    main()
