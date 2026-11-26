r"""initcheck.py [NEW_ROOT]: the interface lookups of N4's plugins, executed (unicorn, our builds only: no original
image is run).  Each case maps our DLL at its base, binds its IAT to stubs (GetModuleHandleA -> a fake exe
module; GetProcAddress -> a fake CP_GetInterface returning the case's CPInterface, or no export), runs the CP TU's
initializer (_$E1 of CPCamera.obj / CPCollisions.obj / CPSound.obj) or FileManager's helpers, and checks the
statics / results against the rules of CPInterface.h and docs/community-patches/N4.md:
  * no export, a NULL interface, a wrong version, a short CPInterface or CPPluginOptions: every feature off;
  * CameraBehavior: &live->periscopeVibration;  SH3Collisions: &options->collisionDamageFactor unless it is 1.0;
    SH3Sound: the live block when SmokeOnHorizon or AirTorpedoFido is on;
  * FileManager: the export asked again while it returns NULL (FileManager loads before the exe's start-up);
    UserFolderName "" -> "SH3", else the name (terminated at 15 characters); IniNewSectionFix as the option.
Exit 1 on a failed check."""
import os
import struct
import sys

import pefile
import unicorn as U
from unicorn import x86_const as X

NEW_ROOT = sys.argv[1] if len(sys.argv) > 1 else r'E:\SH3\build\n4\new'
STUBS, FAKE_FN, IFACE, OPTS, LIVE, STACK = 0x00300000, 0x00310000, 0x00320000, 0x00321000, 0x00330000, 0x00400000
EXE = 0x00500000
OPT_SIZE = 0x40     # sizeof(CPPluginOptions) with fixSpeechRepeat (+0x3c)


def symbols(dll):
    out = {}
    for line in open(os.path.splitext(dll)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and ':' in p[0] and len(p[2]) == 8 and all(c in '0123456789abcdefABCDEF' for c in p[2]):
            out.setdefault((p[1], p[-1]), int(p[2], 16))
            out.setdefault(p[1], int(p[2], 16))
    return out


class Run:
    def __init__(self, dll, iface):
        """iface: None (no export) or a list of CP_GetInterface results per call (None = NULL, else a dict)"""
        pe = pefile.PE(dll)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        img = pe.get_memory_mapped_image()
        self.uc = uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        size = (len(img) + 0xfff) & ~0xfff
        uc.mem_map(self.base, size)
        uc.mem_write(self.base, bytes(img))
        for a in (STUBS, FAKE_FN, IFACE, LIVE, STACK - 0x10000, EXE):
            uc.mem_map(a, 0x10000)
        self.iface, self.calls, self.fn_calls = iface, [], 0
        stubs = {}
        for i, d in enumerate(pe.DIRECTORY_ENTRY_IMPORT):
            for j, imp in enumerate(d.imports):
                n = imp.name.decode() if imp.name else '#%d' % imp.ordinal
                a = STUBS + 0x10 * len(stubs)
                stubs[a] = n
                uc.mem_write(imp.address, struct.pack('<I', a))
        self.stubs = stubs
        uc.mem_write(FAKE_FN, b'\xc3')
        uc.hook_add(U.UC_HOOK_CODE, self.on_code, None, STUBS, FAKE_FN + 0x10)

    def on_code(self, uc, addr, size, data):
        esp = uc.reg_read(X.UC_X86_REG_ESP)
        ret = struct.unpack('<I', uc.mem_read(esp, 4))[0]
        if addr == FAKE_FN:
            self.fn_calls += 1
            r = self.iface[min(self.fn_calls - 1, len(self.iface) - 1)]
            uc.reg_write(X.UC_X86_REG_EAX, self.put_iface(r) if r else 0)
            return      # (its own `ret`)
        n = self.stubs.get(addr)
        self.calls.append(n)
        if n == 'GetModuleHandleA':
            arg = struct.unpack('<I', uc.mem_read(esp + 4, 4))[0]
            v, pop = (EXE if arg == 0 else 0), 4
        elif n == 'GetProcAddress':
            mod, name = struct.unpack('<II', uc.mem_read(esp + 4, 8))
            s = bytes(uc.mem_read(name, 32)).split(b'\0')[0]
            v, pop = (FAKE_FN if mod == EXE and s == b'CP_GetInterface' and self.iface is not None else 0), 8
        else:
            raise RuntimeError('unexpected import call %s' % n)
        uc.reg_write(X.UC_X86_REG_EAX, v)
        uc.reg_write(X.UC_X86_REG_ESP, esp + 4 + pop)
        uc.reg_write(X.UC_X86_REG_EIP, ret)

    def put_iface(self, r):
        opts = bytearray(OPT_SIZE)
        struct.pack_into('<I', opts, 0, r.get('opt_size', OPT_SIZE))
        struct.pack_into('<f', opts, 0x14, r.get('factor', 1.0))
        opts[0x28] = r.get('smoke', 0)
        opts[0x29] = r.get('fido', 0)
        opts[0x2a] = r.get("fix", 0)
        opts[0x3c] = r.get("fixrep", 0)
        name = r.get('name', b'')
        opts[0x2c:0x2c + len(name)] = name
        self.uc.mem_write(OPTS, bytes(opts))
        self.uc.mem_write(IFACE, struct.pack('<IIII', r.get('version', 1), r.get('size', 16), OPTS, LIVE))
        return IFACE

    def call(self, va):
        uc = self.uc
        esp = STACK - 0x100
        uc.mem_write(esp, struct.pack('<I', 0x00318000))        # the return: emu_start stops there
        uc.mem_write(0x00318000, b'\xf4')
        uc.reg_write(X.UC_X86_REG_ESP, esp)
        uc.emu_start(va, 0x00318000, count=100000)
        return uc.reg_read(X.UC_X86_REG_EAX)

    def u32(self, va):
        return struct.unpack('<I', self.uc.mem_read(va, 4))[0]

    def cstr(self, va):
        return bytes(self.uc.mem_read(va, 64)).split(b'\0')[0]


OK = {'version': 1}
FAILS = []


def check(label, got, want):
    print('%-70s %s' % (label, 'ok' if got == want else 'FAIL: got %r, want %r' % (got, want)))
    if got != want:
        FAILS.append(label)


def init_case(image, dll, obj, glob, iface, want):
    p = os.path.join(NEW_ROOT, image, dll)
    s = symbols(p)
    r = Run(p, iface)
    r.call(s[('_$E1', obj)])
    check('%s %s' % (image, iface), r.u32(s[glob]), want)


def main():
    bad_ifaces = [None, [None], [dict(version=2)], [dict(size=12)], [dict(opt_size=0x3c)]]
    for iface in bad_ifaces:
        init_case('camerabehavior', 'CameraBehavior.act', 'CPCamera.obj', '?g_cpCamVibration@@3PBHB', iface, 0)
        init_case('sh3collisions', 'SH3Collisions.act', 'CPCollisions.obj', '?g_cpColFactor@@3PBMB',
                  [dict(iface[0], factor=8.0)] if iface and iface[0] else iface, 0)
        init_case('sh3sound', 'SH3Sound.act', 'CPSound.obj', '?g_cpSndLive@@3PAXA',
                  [dict(iface[0], smoke=1, fido=1)] if iface and iface[0] else iface, 0)
    init_case('camerabehavior', 'CameraBehavior.act', 'CPCamera.obj', '?g_cpCamVibration@@3PBHB', [OK], LIVE + 0x138)
    for f, want in ((1.0, 0), (8.0, OPTS + 0x14), (0.5, OPTS + 0x14), (0.0, OPTS + 0x14)):
        init_case('sh3collisions', 'SH3Collisions.act', 'CPCollisions.obj', '?g_cpColFactor@@3PBMB',
                  [dict(OK, factor=f)], want)
    for sm, fi, want in ((0, 0, 0), (1, 0, LIVE), (0, 1, LIVE), (1, 1, LIVE)):
        init_case('sh3sound', 'SH3Sound.act', 'CPSound.obj', '?g_cpSndLive@@3PAXA', [dict(OK, smoke=sm, fido=fi)], want)
    # FixSpeechRepeat: copied only with a speech feature on (the gate), as 0 / 1
    for sm, fr, want in ((1, 0, 0), (1, 1, 1), (0, 1, 0), (1, 7, 1)):
        p = os.path.join(NEW_ROOT, 'sh3sound', 'SH3Sound.act')
        s = symbols(p)
        r = Run(p, [dict(OK, smoke=sm, fixrep=fr)])
        r.call(s[('_$E1', 'CPSound.obj')])
        check('sh3sound FixSpeechRepeat smoke %d fix %d' % (sm, fr), r.uc.mem_read(s['?g_cpSndFixRepeat@@3EA'], 1)[0], want)
    # FileManager: lazy, the export asked again while it returns NULL
    p = os.path.join(NEW_ROOT, 'filemanager', 'FileManager.dll')
    s = symbols(p)
    fix, folder = s['?CPFm_NewSectionFix@@YAHXZ'], s['?CPFm_UserFolder@@YAPBDXZ']
    r = Run(p, [None, None, dict(OK, fix=1, name=b'KC')])
    check('filemanager NewSectionFix before the exe start-up (NULL)', r.call(fix), 0)
    check('filemanager UserFolder before the exe start-up (NULL)', r.cstr(r.call(folder)), b'SH3')
    check('filemanager NewSectionFix after start-up', r.call(fix), 1)
    check('filemanager UserFolder after start-up', r.cstr(r.call(folder)), b'KC')
    check('filemanager export calls (3: NULL, NULL, valid; then cached)', (r.call(fix), r.fn_calls), (1, 3))
    check('filemanager GetProcAddress looked up once', r.calls.count('GetProcAddress'), 1)
    for name, want in ((b'', b'SH3'), (b'MyMod', b'MyMod'), (b'ABCDEFGHIJKLMNOP', b'ABCDEFGHIJKLMNO')):
        r = Run(p, [dict(OK, name=name)])
        check('filemanager UserFolder %r' % name, r.cstr(r.call(folder)), want)
    r = Run(p, [dict(OK, fix=0, name=b'KC')])
    check('filemanager NewSectionFix option off', r.call(fix), 0)
    r = Run(p, None)
    check('filemanager without the export: fix / folder', (r.call(fix), r.cstr(r.call(folder))), (0, b'SH3'))
    print('%d checks failed' % len(FAILS))
    return 1 if FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
