"""patch_sh3cmdr.py -- let SH3 Commander 3.2.0.203 find the game's folder in My Documents the way our
FileManager.dll does: from [Misc] UserFolderName in communitypatches.ini.

The unpatched SH3Cmdr.exe reads 3 bytes at file offset 0x9678 of FileManager.dll (where the original DLL
has "SH3", GWX's "KC" and OneAlex's "tst").  Our FileManager.dll has other data there and takes the name
from the ini, so SH3 Commander would look in the wrong folder.  The patch adds a small code section that
picks the name with the game's rules:

    communitypatches.ini missing                               -> SH3
    [General] Enabled = 0 / false / off / no                   -> SH3
    [Misc] UserFolderName, else [GWX] UserFolderName, else     -> KC
    a name that is not one valid folder name (empty, longer
    than 15 characters, \\ / : * ? " < > | ".." ...)           -> SH3

The ini is looked up in the game folder SH3 Commander was pointed at (SH3Cmdr.ini, SH3Location).
Works for the GWX and OneAlex copies (the same program; OneAlex only reworded four messages).

Usage:
    python patch_sh3cmdr.py "<path>\\SH3Cmdr.exe"            patch in place, keep SH3Cmdr.exe.orig
    python patch_sh3cmdr.py "<path>\\SH3Cmdr.exe" --out X    write the patched program to X instead
    python patch_sh3cmdr.py "<path>\\SH3Cmdr.exe" --check    only say whether it is patched / patchable

Undo: delete SH3Cmdr.exe and rename SH3Cmdr.exe.orig back.
Needs Python 3 only (no extra packages).  Source of the added code: src/cmdr_userfolder.c.
"""
import argparse
import base64
import hashlib
import os
import shutil
import struct
import sys

# BLOB-BEGIN
BLOB_ENTRY = 0x1e9
BLOB = base64.b64decode("""
AQAAAG5vAABvZmYAZmFsc2UAAAAwAAAAXC86Kj8iPD58AAAAS0MAAEdXWABNaXNjAAAAAFVzZXJG
b2xkZXJOYW1lAABHZW5lcmFsAEVuYWJsZWQAY29tbXVuaXR5cGF0Y2hlcy5pbmkAAAAAU0gzAIvL
M8CKEYD6IHQPgPoJdAqA+g10BYD6CnUDQevngDkAdDODfCQEAHQGgDwIO3QiQIA8CAB17OsZilQB
/4D6IHQPgPoJdAqA+g10BYD6CnUFSIXAf+OFwH4VVovxV4vTK/OL+IoMFogKQk91919exgQYAMNW
i/DrIjxBfAY8Wn8CBCAPvtCKBjxBfAY8Wn8CBCAPvsA60HUIQUaKAYTAddiKATxBfAY8Wn8CBCAP
vsiKBjxBXnwGPFp/AgQgD77AM9I6yA+UwovCw7gUkE4Ai87onv///4XAdTG4DJBOAIvO6I7///+F
wHUhuAiQTgCLzuh+////hcB1EbgEkE4Ai87obv///4XAdQHDM8BAw1WL7FGKCFNWM9uEyVeITf90
UkOAPAMAdfmF23RHg/sQfUIz9oXbfi+KFAaA+iByNID6f3QvvxiQTgCxXDrRdCRHig+EyXX1gPou
dQY4VAYBdBJGO/N80TPAQDvYdQiAff8udQIzwF9eW8nDVYvsgewABgAAVot1DLlskE4AM8Ar8YoR
iBQOQYTSdfaLTQiFyXQ9OBF0OY21APr//yvxPYQDAAB9DIoRQIgUDkGAOQB17YXAfhqKjAX/+f//
gPlcdA6A+S90CcaEBQD6//9cQLlUkE4AK8GNhAUA+v//ihGIFAhBhNJ19o2FAPr//1D/FVjzSgCD
+P8PhA0BAACoEA+FBQEAAFNXjYUA+v//UL4AAgAAVo2FAP7//1C/AJBOAFdoTJBOAGhEkE4A/xVA
80oAgL0A/v//AXUJgL0B/v//AHQiagGNnQD+///oov3//1mL8+hj/v//hcAPhagAAAC+AAIAAI2F
APr//1BWjYUA/v//UFe7NJBOAFNoLJBOAP8VQPNKAIC9AP7//wF1TYC9Af7//wB1RI2FAPr//1BW
jYUA/v//UFdTaCiQTgD/FUDzSgCAvQD+//8BdR+AvQH+//8AdRaLVQy4JJBOACvQigiIDAJAhMl1
9ussagCNnQD+///oCf3//1mLw+gP/v//hcB0E4tVDIvLi8Mr0YoIiAwCQITJdfZfW17JwggA
""")
# BLOB-END

SECTION_NAME = b".cpufold"
SECTION_RVA = 0xE9000                   # right after .rsrc (0xBF000 + 0x29200, rounded up)
IMAGE_BASE = 0x400000
FILE_SIZE = 873984

# the replaced code: from the TFileStream.Create of FileManager.dll up to the end of its try/finally
SITE_OFF = 0x9CF85                      # file offset; VA 0x49DB85
SITE_END = 0x9CFE7                      # VA 0x49DBE7: the code after the read (converts the buffers)
# SHA-256 of the original bytes there (SH3 Commander's code is not copied into this script)
SITE_SHA256 = "7c9a716d4634c78ab767026295f04dfc5afbefd5afaa964e49b9f35fd876f854"
PUSH0_OFF = 0x9CF6D                     # "push 0": TFileStream.Create's Mode argument, pushed earlier
CODE_RVA_DELTA = 0x400000 + 0x1000 - 0x400   # CODE: VA = file offset + 0x400C00


def u16(d, o): return struct.unpack_from("<H", d, o)[0]
def u32(d, o): return struct.unpack_from("<I", d, o)[0]
def align(v, a): return (v + a - 1) // a * a


def sections(d):
    pe = u32(d, 0x3C)
    if d[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a PE file")
    count = u16(d, pe + 6)
    table = pe + 24 + u16(d, pe + 20)
    return pe, table, [(d[table + 40 * i: table + 40 * i + 8].rstrip(b"\0"),) +
                       struct.unpack_from("<IIII", d, table + 40 * i + 8) for i in range(count)]


def state(d):
    """'patched', 'original', or an explanation why the file is not the expected program."""
    try:
        pe, table, secs = sections(d)
    except (ValueError, struct.error) as e:
        return str(e)
    names = [s[0] for s in secs]
    if SECTION_NAME in names:
        return "patched"
    if len(d) != FILE_SIZE:
        return "unexpected size %d (expected %d: SH3 Commander 3.2.0.203)" % (len(d), FILE_SIZE)
    if names != [b"CODE", b"DATA", b"BSS", b".idata", b".tls", b".rdata", b".reloc", b".rsrc"]:
        return "unexpected sections %r" % names
    if hashlib.sha256(d[SITE_OFF:SITE_END]).hexdigest() != SITE_SHA256 or d[PUSH0_OFF:PUSH0_OFF + 2] != b"\x6a\x00":
        return "the code at 0x%X is not the expected FileManager.dll read" % SITE_OFF
    if u32(d, pe + 0x34) != IMAGE_BASE:
        return "unexpected image base"
    rsrc = secs[-1]
    if align(rsrc[2] + rsrc[1], 0x1000) != SECTION_RVA or rsrc[4] + rsrc[3] != len(d):
        return "unexpected .rsrc placement"
    if table + 40 * (len(secs) + 1) > u32(d, pe + 0x54):
        return "no room for another section header"
    return "original"


def patch(d):
    d = bytearray(d)
    pe, table, secs = sections(d)
    file_align = u32(d, pe + 0x3C)
    # the new section: the code at its start, then nothing else
    raw_off = len(d)
    raw_size = align(len(BLOB), file_align)
    hdr = struct.pack("<8sIIIIIIHHI", SECTION_NAME, len(BLOB), SECTION_RVA, raw_size, raw_off,
                      0, 0, 0, 0, 0x60000020)       # code, execute, read
    hdr_off = table + 40 * len(secs)
    d[hdr_off:hdr_off + 40] = hdr                   # (overwrites stray bytes after the table; unused)
    struct.pack_into("<H", d, pe + 6, len(secs) + 1)
    struct.pack_into("<I", d, pe + 0x50, SECTION_RVA + align(len(BLOB), 0x1000))     # SizeOfImage
    struct.pack_into("<I", d, pe + 0x1C, u32(d, pe + 0x1C) + raw_size)               # SizeOfCode
    struct.pack_into("<I", d, pe + 0x58, 0)                                          # CheckSum (was 0)
    d += BLOB + b"\0" * (raw_size - len(BLOB))

    # the call site: drop the pushed Mode, then CmdrUserFolder(SH3 folder, the name buffer)
    site_va = SITE_OFF + CODE_RVA_DELTA
    entry_va = IMAGE_BASE + SECTION_RVA + BLOB_ENTRY
    code = bytearray()
    code += b"\x58"                                  # pop eax          (the Mode argument)
    code += b"\x8d\x85\xda\xfd\xff\xff"              # lea eax,[ebp-226h]  (the name buffer, 105h bytes)
    code += b"\x50"                                  # push eax
    code += b"\xff\x35\xe0\xe3\x4a\x00"              # push [4AE3E0h]   (the SH3 folder, ends in '\')
    call_va = site_va + len(code)
    code += b"\xe8" + struct.pack("<i", entry_va - (call_va + 5))
    jmp_va = site_va + len(code)
    code += b"\xe9" + struct.pack("<i", (SITE_END + CODE_RVA_DELTA) - (jmp_va + 5))
    code += b"\xcc" * (SITE_END - SITE_OFF - len(code))
    d[SITE_OFF:SITE_END] = code
    return bytes(d)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("exe")
    ap.add_argument("--out")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if not BLOB:
        sys.exit("this copy has no code in it: run src/build_blob.cmd and src/make_blob.py first")
    d = open(a.exe, "rb").read()
    s = state(d)
    if a.check:
        print("%s: %s" % (a.exe, {"patched": "already patched", "original": "can be patched"}.get(s, s)))
        return
    if s == "patched":
        print("%s is already patched; nothing to do" % a.exe)
        return
    if s != "original":
        sys.exit("%s: %s; not patched" % (a.exe, s))
    out = patch(d)
    if state(out) != "patched":
        sys.exit("internal error: the result does not check out; nothing written")
    if a.out:
        target = a.out
    else:
        target = a.exe
        backup = a.exe + ".orig"
        if not os.path.exists(backup):
            shutil.copy2(a.exe, backup)
            print("backup: %s" % backup)
    with open(target, "wb") as f:
        f.write(out)
    print("patched: %s" % target)


if __name__ == "__main__":
    main()
