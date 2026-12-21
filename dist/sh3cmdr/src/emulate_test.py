"""emulate_test.py -- run the patched SH3Cmdr.exe code (call site + added section) in Unicorn against test
communitypatches.ini files; the two Windows calls go to the real kernel32 through ctypes.

Usage: python emulate_test.py PATCHED_SH3Cmdr.exe WORK_DIR
"""
import ctypes
import os
import shutil
import struct
import sys

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EIP, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_EAX

BASE = 0x400000
SITE = 0x49DB85
BACK = 0x49DBE7
DIR_PTR = 0x4AE3E0
IAT_GPPS, IAT_GFA = 0x4AF340, 0x4AF358
STUB_GPPS, STUB_GFA = 0x10000000, 0x10000010
STACK = 0x00200000
k32 = ctypes.WinDLL("kernel32")


def load(path):
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    n = struct.unpack_from("<H", d, pe + 6)[0]
    table = pe + 24 + struct.unpack_from("<H", d, pe + 20)[0]
    size = struct.unpack_from("<I", d, pe + 0x50)[0]
    uc = Uc(UC_ARCH_X86, UC_MODE_32)
    uc.mem_map(BASE, size)
    uc.mem_write(BASE, d[:0x400])
    for i in range(n):
        vsize, rva, rsize, roff = struct.unpack_from("<IIII", d, table + 40 * i + 8)
        if rsize:
            uc.mem_write(BASE + rva, d[roff:roff + min(rsize, max(vsize, rsize))])
    uc.mem_map(STUB_GPPS & ~0xFFF, 0x1000)
    uc.mem_write(STUB_GPPS, b"\xc3" * 0x20)
    uc.mem_map(STACK, 0x100000)
    uc.mem_map(0x300000, 0x10000)               # strings
    return uc


def cstr(uc, a, maxlen=2048):
    b = bytes(uc.mem_read(a, maxlen))
    return b[: b.index(b"\0")]


def run(path, game_dir):
    uc = load(path)
    uc.mem_write(IAT_GPPS, struct.pack("<I", STUB_GPPS))
    uc.mem_write(IAT_GFA, struct.pack("<I", STUB_GFA))
    s = game_dir.encode("mbcs") + b"\0"
    uc.mem_write(0x300010, s)
    uc.mem_write(DIR_PTR, struct.pack("<I", 0x300010 if game_dir else 0))
    ebp = STACK + 0x80000
    buf = ebp - 0x226
    uc.mem_write(buf, b"\xAA" * 0x105)          # garbage, as an uninitialised buffer
    esp0 = ebp - 0x400
    uc.mem_write(esp0 - 4, struct.pack("<I", 0))   # the pushed Mode argument
    uc.reg_write(UC_X86_REG_EBP, ebp)
    uc.reg_write(UC_X86_REG_ESP, esp0 - 4)
    calls = []

    def hook(uc, addr, size, _):
        esp = uc.reg_read(UC_X86_REG_ESP)
        if addr == STUB_GPPS:
            a = struct.unpack("<7I", uc.mem_read(esp, 28))
            sec, key, dflt, out, n, ini = cstr(uc, a[1]), cstr(uc, a[2]), cstr(uc, a[3]), a[4], a[5], cstr(uc, a[6])
            b = ctypes.create_string_buffer(n)
            r = k32.GetPrivateProfileStringA(sec, key, dflt, b, n, ini)
            uc.mem_write(out, b.raw[: r + 1])
            calls.append(("GPPS", sec, key, ini))
            uc.reg_write(UC_X86_REG_EAX, r)
            uc.reg_write(UC_X86_REG_ESP, esp + 4 + 24)
            uc.reg_write(UC_X86_REG_EIP, a[0])
        elif addr == STUB_GFA:
            ret, p = struct.unpack("<2I", uc.mem_read(esp, 8))
            r = k32.GetFileAttributesA(cstr(uc, p)) & 0xFFFFFFFF
            calls.append(("GFA", cstr(uc, p)))
            uc.reg_write(UC_X86_REG_EAX, r)
            uc.reg_write(UC_X86_REG_ESP, esp + 8)
            uc.reg_write(UC_X86_REG_EIP, ret)
        elif addr == BACK:
            uc.emu_stop()

    uc.hook_add(UC_HOOK_CODE, hook)
    uc.emu_start(SITE, 0, count=200000)
    eip, esp = uc.reg_read(UC_X86_REG_EIP), uc.reg_read(UC_X86_REG_ESP)
    assert eip == BACK, "stopped at %#x" % eip
    assert esp == esp0, "stack off by %d" % (esp - esp0)
    assert uc.reg_read(UC_X86_REG_EBP) == ebp
    return cstr(uc, buf, 0x105).decode("mbcs"), calls


CASES = [
    # (name, ini text or None, expected folder)
    ("no ini", None, "SH3"),
    ("GWX dist ini", "@gwx", "KC"),
    ("OneAlex dist ini", "@onealex", "tst"),
    ("Enabled=0", "[General]\nEnabled=0\n[Misc]\nUserFolderName=KC\n", "SH3"),
    ("Enabled = Off ; comment", "[General]\nEnabled = Off ; x\n[Misc]\nUserFolderName=KC\n", "SH3"),
    ("Enabled=NO", "[General]\nEnabled=NO\n[Misc]\nUserFolderName=KC\n", "SH3"),
    ("Enabled=maybe (malformed: on)", "[General]\nEnabled=maybe\n[Misc]\nUserFolderName=KC\n", "KC"),
    ("Enabled=1", "[General]\nEnabled=1\n[Misc]\nUserFolderName=Abc\n", "Abc"),
    ("no keys at all", "[General]\n", "KC"),
    ("empty file", "", "KC"),
    ("old [GWX] section", "[GWX]\nUserFolderName=OldName\n", "OldName"),
    ("[Misc] wins over [GWX]", "[Misc]\nUserFolderName=New\n[GWX]\nUserFolderName=Old\n", "New"),
    ("spaces kept inside", "[Misc]\nUserFolderName=   My SH3   \n", "My SH3"),
    ("quotes stripped", "[Misc]\nUserFolderName=\"Quoted\"\n", "Quoted"),
    ("15 characters", "[Misc]\nUserFolderName=ABCDEFGHIJKLMNO\n", "ABCDEFGHIJKLMNO"),
    ("16 characters", "[Misc]\nUserFolderName=ABCDEFGHIJKLMNOP\n", "SH3"),
    ("empty value", "[Misc]\nUserFolderName=\n", "SH3"),
    ("slash", "[Misc]\nUserFolderName=a/b\n", "SH3"),
    ("backslash", "[Misc]\nUserFolderName=a\\b\n", "SH3"),
    ("colon", "[Misc]\nUserFolderName=C:\n", "SH3"),     # fixed-path-ok (test data)
    ("dot", "[Misc]\nUserFolderName=.\n", "SH3"),
    ("dot dot", "[Misc]\nUserFolderName=..\n", "SH3"),
    ("a..b", "[Misc]\nUserFolderName=a..b\n", "SH3"),
    ("a.b", "[Misc]\nUserFolderName=a.b\n", "a.b"),
    ("SH3", "[Misc]\nUserFolderName=SH3\n", "SH3"),
    ("semicolon kept (strings: no comment cut)", "[Misc]\nUserFolderName=KC ;x\n", "KC ;x"),
]


def main():
    exe, work = sys.argv[1], os.path.abspath(sys.argv[2])
    repo = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
    fails = 0
    for i, (name, text, want) in enumerate(CASES):
        for slash in (True, False):
            d = os.path.join(work, "case%02d" % i)
            shutil.rmtree(d, ignore_errors=True)
            os.makedirs(d)
            if text is not None:
                if text.startswith("@"):
                    src = os.path.join(work, "dist_%s.ini" % text[1:])
                    shutil.copy(src, os.path.join(d, "communitypatches.ini"))
                else:
                    open(os.path.join(d, "communitypatches.ini"), "w", newline="\r\n").write(text)
            got, calls = run(exe, d + "\\" if slash else d)
            ok = got == want
            fails += not ok
            print("%s %-42s %-6s -> %r%s" % ("PASS" if ok else "FAIL", name, "dir\\" if slash else "dir",
                                             got, "" if ok else "  (expected %r)" % want))
    # no game folder at all (empty Delphi string)
    got, _ = run(exe, "")
    print("%s %-42s        -> %r" % ("PASS" if got == "SH3" else "FAIL", "empty game folder", got))
    fails += got != "SH3"
    print("%d failures" % fails)
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
