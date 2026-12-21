r"""bink_ref.py: the reference for our Bink decoder.  RAD's binkw32.dll (the Steam copy, read as data, never run
natively) is run in unicorn and driven with the calls movietex.act makes; per decoded frame the SHA-256 of the
32-bit buffer BinkCopyToBuffer fills is written.

Usage: python bink_ref.py BIK [--dll binkw32.dll] [--out HASHES.txt] [--frames N] [--raw DIR] [--goto-loop]

  * the calls: BinkSetSoundTrack(0, 0); BinkOpen(name, BINKSNDTRACK | BINKNOTHREADEDIO); then per frame
    BinkDoFrame, BinkCopyToBuffer(bink, buf, -(W * 4), H, 0, 0, BINKSURFACE32RA | BINKCOPYALL) and BinkNextFrame
    (movietex's NO_PRELOAD_SEQUENTIAL order); --goto-loop instead uses NO_PRELOAD_LOOP's order
    (BinkGoto(bink, n, 0) before every BinkDoFrame), and after the last frame goes on with frame 1 for --frames.
  * `buf` is movietex's buffer (W * H * 4 bytes; the pitch is negative, see API_NOTES below); the hash covers
    exactly those bytes.  Guard bytes around it must stay untouched (checked per frame).
  * the output: one line per frame "<frame number 1..>\t<sha256>", after a header line "# file sha256 W H frames".
  * --raw DIR writes each frame's buffer as DIR\frame_NNNNN.rgba (scratch only: never into the repository).  The bytes
    are R, G, B, A (A = 0), not B, G, R, A as first written here: X3 round 2a's run_ffmpeg.py compares them with
    FFmpeg's RGBA (mean difference 0.5 as they are, 11 with R and B swapped).
Imports of the DLL are Python stand-ins (a bump heap, the file read from memory, a fixed clock); the window,
GDI and wave-out imports are refused (an error ends the run).  Speed: about 0.1-0.3 s a frame.
"""
import argparse
import hashlib
import os
import struct
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 're', 'tools'))
import sh3config  # noqa: E402  (the stock installation: sh3paths.ini game / SH3_GAME)
DEFAULT_DLL = os.path.join(sh3config.get('game') or '<game not configured: sh3paths.ini game / SH3_GAME>', 'binkw32.dll')

BINKSNDTRACK = 0x00004000
BINKNOTHREADEDIO = 0x08000000
BINKSURFACE32RA = 6
BINKCOPYALL = 0x80000000

HEAP, HEAP_SIZE = 0x40000000, 0x10000000
STACK, STACK_SIZE = 0x00100000, 0x00100000
STUBS = 0x00e00000
MAGIC = 0x00f00000                  # the return address of the calls from here
FILE_HANDLE = 0x00000777
GUARD = 4096
GUARD_BYTE = 0xA5

# stdcall argument dwords of every import the DLL may call (None = cdecl, not expected)
ARGS = {
    'GetVersionExA': 1, 'HeapCreate': 3, 'HeapAlloc': 3, 'HeapFree': 3, 'HeapReAlloc': 4, 'HeapSize': 3,
    'HeapDestroy': 1, 'VirtualAlloc': 4, 'VirtualFree': 3, 'GetCommandLineA': 0, 'GetEnvironmentStrings': 0,
    'GetEnvironmentStringsW': 0, 'FreeEnvironmentStringsA': 1, 'FreeEnvironmentStringsW': 1, 'GetStartupInfoA': 1,
    'GetStdHandle': 1, 'GetFileType': 1, 'SetHandleCount': 1, 'GetModuleFileNameA': 3, 'GetACP': 0, 'GetOEMCP': 0,
    'GetCPInfo': 2, 'GetLastError': 0, 'GetCurrentThreadId': 0, 'GetCurrentProcessId': 0, 'GetTickCount': 0,
    'QueryPerformanceCounter': 1, 'QueryPerformanceFrequency': 1, 'GetSystemTimeAsFileTime': 1,
    'GetModuleHandleA': 1, 'GetProcAddress': 2, 'LoadLibraryA': 1, 'FreeLibrary': 1, 'CreateFileA': 7,
    'ReadFile': 5, 'SetFilePointer': 4, 'CloseHandle': 1, 'Sleep': 1, 'CreateEventA': 4, 'SetEvent': 1,
    'WaitForSingleObject': 2, 'WaitForMultipleObjects': 4, 'CreateMutexA': 3, 'ReleaseMutex': 1,
    'CreateThread': 6, 'ResumeThread': 1, 'GetSystemInfo': 1, 'VirtualQuery': 3, 'VirtualProtect': 4,
    'SetErrorMode': 1, 'GetWindowsDirectoryA': 2, 'GetSystemDirectoryA': 2, 'MultiByteToWideChar': 6,
    'WideCharToMultiByte': 8, 'LCMapStringA': 6, 'LCMapStringW': 6, 'GetStringTypeA': 5, 'GetStringTypeW': 4,
    'GetLocaleInfoA': 4, 'WriteFile': 5, 'GetCurrentProcess': 0, 'timeGetTime': 0,
}


def _ctype1(c):
    if c >= 256:
        return 0
    ch = chr(c)
    t = 0
    if ch.isupper():
        t |= 0x1 | 0x100
    if ch.islower():
        t |= 0x2 | 0x100
    if '0' <= ch <= '9':
        t |= 0x4
    if c in (9, 10, 11, 12, 13, 32):
        t |= 0x8
    if c in (9, 32):
        t |= 0x40
    if c < 32 or c == 127:
        t |= 0x20
    if 33 <= c <= 126 and not ch.isalnum():
        t |= 0x10
    if ch in '0123456789abcdefABCDEF':
        t |= 0x80
    return t


class BinkEmu:
    def __init__(self, dll, data, name='Back1.bik'):
        import pefile
        import unicorn as U
        import unicorn.x86_const as X
        self.U, self.X = U, X
        pe = pefile.PE(dll)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        mem = pe.get_memory_mapped_image()
        size = (max(len(mem), pe.OPTIONAL_HEADER.SizeOfImage) + 0xfff) & ~0xfff
        uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_32)
        uc.mem_map(self.base, size)
        uc.mem_write(self.base, mem)
        uc.mem_map(HEAP, HEAP_SIZE)
        uc.mem_map(STACK, STACK_SIZE)
        uc.mem_map(STUBS, 0x00100000)
        uc.mem_map(MAGIC, 0x1000)
        uc.mem_write(MAGIC, b'\xf4')
        self.imports = {}
        i = 0
        for e in pe.DIRECTORY_ENTRY_IMPORT:
            dll_name = e.dll.decode().lower()
            for imp in e.imports:
                nm = imp.name.decode() if imp.name else '#%d' % imp.ordinal
                at = STUBS + 0x10 * i
                i += 1
                uc.mem_write(imp.address, struct.pack('<I', at))
                n = ARGS.get(nm)
                uc.mem_write(at, b'\xc2' + struct.pack('<H', 4 * n) if n else b'\xc3')
                self.imports[at] = (dll_name, nm)
        self.exports = {}
        for s in pe.DIRECTORY_ENTRY_EXPORT.symbols:
            if s.name:
                self.exports[s.name.decode()] = self.base + s.address
        self.entry = self.base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
        self.uc = uc
        self.heap = HEAP + 0x10000
        self.sizes = {}
        self.data = data
        self.name = name
        self.pos = 0
        self.error = None
        self.clock = 1000           # milliseconds, advanced by every clock read
        self.calls = {}
        uc.hook_add(U.UC_HOOK_CODE, self._stub, begin=STUBS, end=STUBS + 0x00100000 - 1)
        uc.reg_write(X.UC_X86_REG_FPCW, 0x027f)
        # a minimal TEB for fs:[0] (SEH chain) and fs:[0x18]
        self.teb = self.alloc(0x1000)
        uc.mem_write(self.teb, struct.pack('<I', 0xffffffff))
        uc.mem_write(self.teb + 0x18, struct.pack('<I', self.teb))
        self._set_fs(self.teb)
        self.strings = {}
        if self.call(self.entry, [self.base, 1, 0]) == 0:
            raise RuntimeError('DllMain(PROCESS_ATTACH) failed')

    def _set_fs(self, base):
        # unicorn: fs base through the MSR (IA32_FS_BASE)
        self.uc.msr_write(0xC0000100, base)

    # -- memory helpers
    def rd(self, va, n):
        return bytes(self.uc.mem_read(va, n))

    def rd32(self, va):
        return struct.unpack('<I', self.rd(va, 4))[0]

    def wr32(self, va, v):
        self.uc.mem_write(va, struct.pack('<I', v & 0xffffffff))

    def cstr(self, va):
        out = b''
        while True:
            b = self.rd(va, 64)
            k = b.find(b'\0')
            if k >= 0:
                return out + b[:k]
            out += b
            va += 64

    def _wstr(self, va, n):
        """UTF-16 code units at va: n of them, or up to and including the terminator for n = -1."""
        if n != 0xffffffff:
            return list(struct.unpack('<%dH' % n, self.rd(va, 2 * n)))
        out = []
        while True:
            c = struct.unpack('<H', self.rd(va + 2 * len(out), 2))[0]
            out.append(c)
            if c == 0:
                return out

    def arg(self, k):
        esp = self.uc.reg_read(self.X.UC_X86_REG_ESP)
        return self.rd32(esp + 4 + 4 * k)

    def alloc(self, n, fill=0):
        n = max(n, 1)
        p = self.heap
        self.heap = (self.heap + n + 0x3f) & ~0x1f
        if self.heap >= HEAP + HEAP_SIZE:
            raise MemoryError('emulated heap exhausted')
        self.uc.mem_write(p, bytes([fill]) * n)
        self.sizes[p] = n
        return p

    def cstring(self, s):
        if s not in self.strings:
            p = self.alloc(len(s) + 2)
            self.uc.mem_write(p, s + b'\0\0')
            self.strings[s] = p
        return self.strings[s]

    def tick(self):
        self.clock += 1
        return self.clock

    def _stub(self, uc, addr, size, user):
        imp = self.imports.get(addr)
        if imp is None:
            return
        dll, name = imp
        self.calls[name] = self.calls.get(name, 0) + 1
        a = self.arg
        ret = 0
        try:
            if name not in ARGS:
                raise RuntimeError('no stand-in')
            if name == 'GetVersionExA':
                p = a(0)          # OSVERSIONINFOA: Windows XP SP2, NT platform
                uc.mem_write(p + 4, struct.pack('<IIII', 5, 1, 2600, 2))
                ret = 1
            elif name == 'HeapCreate':
                ret = 0x00500000
            elif name == 'HeapAlloc':
                ret = self.alloc(a(2))
            elif name == 'HeapReAlloc':
                old, n = a(2), a(3)
                ret = self.alloc(n)
                if old:
                    uc.mem_write(ret, self.rd(old, min(n, self.sizes.get(old, 0))))
            elif name == 'HeapSize':
                ret = self.sizes.get(a(2), 0xffffffff)
            elif name in ('HeapFree', 'VirtualFree', 'HeapDestroy', 'FreeLibrary', 'CloseHandle', 'SetEvent',
                          'ReleaseMutex', 'FreeEnvironmentStringsA', 'FreeEnvironmentStringsW', 'VirtualProtect'):
                ret = 1
            elif name == 'VirtualAlloc':
                ret = self.alloc((a(1) + 0xfff) & ~0xfff) if a(0) == 0 else a(0)
            elif name == 'GetCommandLineA':
                ret = self.cstring(b'sh3.exe')
            elif name == 'GetEnvironmentStrings':
                ret = self.cstring(b'A=B\0')
            elif name == 'GetEnvironmentStringsW':
                ret = self.cstring('A=B\0\0'.encode('utf-16-le'))
            elif name == 'GetStartupInfoA':
                uc.mem_write(a(0), struct.pack('<I', 68) + b'\0' * 64)
            elif name == 'GetStdHandle':
                ret = 0xffffffff
            elif name == 'GetFileType':
                ret = 0
            elif name == 'SetHandleCount':
                ret = a(0)
            elif name == 'GetModuleFileNameA':
                s = b'C:\\SH3\\binkw32.dll'
                uc.mem_write(a(1), s + b'\0')
                ret = len(s)
            elif name in ('GetACP', 'GetOEMCP'):
                ret = 1252 if name == 'GetACP' else 437
            elif name == 'GetCPInfo':
                uc.mem_write(a(1), struct.pack('<I', 1) + b'?\0' + b'\0' * 12)
                ret = 1
            elif name == 'GetLastError':
                ret = 0
            elif name in ('GetCurrentThreadId', 'GetCurrentProcessId'):
                ret = 0x100
            elif name in ('GetTickCount', 'timeGetTime'):
                ret = self.tick()
            elif name == 'QueryPerformanceCounter':
                uc.mem_write(a(0), struct.pack('<Q', self.tick() * 1000))
                ret = 1
            elif name == 'QueryPerformanceFrequency':
                uc.mem_write(a(0), struct.pack('<Q', 1000000))
                ret = 1
            elif name == 'GetSystemTimeAsFileTime':
                uc.mem_write(a(0), struct.pack('<Q', 0x01c0000000000000))
            elif name == 'GetModuleHandleA':
                ret = self.base if a(0) == 0 else 0
            elif name in ('GetProcAddress', 'LoadLibraryA'):
                ret = 0
            elif name == 'CreateFileA':
                self.opened = self.cstr(a(0))
                self.pos = 0
                ret = FILE_HANDLE if self.data is not None else 0xffffffff
            elif name == 'ReadFile':
                buf, n, got = a(1), a(2), a(3)
                chunk = self.data[self.pos:self.pos + n]
                uc.mem_write(buf, chunk)
                self.pos += len(chunk)
                if got:
                    self.wr32(got, len(chunk))
                ret = 1
            elif name == 'SetFilePointer':
                off = struct.unpack('<i', struct.pack('<I', a(1)))[0]
                if a(2):
                    raise RuntimeError('64-bit seek')
                self.pos = max(0, [0, self.pos, len(self.data)][a(3)] + off)
                ret = self.pos
            elif name == 'Sleep':
                self.clock += a(0)
            elif name in ('CreateEventA', 'CreateMutexA'):
                ret = 0x900 + self.calls[name]
            elif name == 'WaitForSingleObject':
                ret = 0
            elif name == 'GetSystemInfo':
                uc.mem_write(a(0), struct.pack('<HHIIIIIIHH', 0, 0, 0x1000, 0x10000, 0x7ffeffff, 1, 1, 586,
                                               0x10000, 0) + b'\0' * 4)
            elif name == 'SetErrorMode':
                ret = 0
            elif name in ('GetWindowsDirectoryA', 'GetSystemDirectoryA'):
                s = b'C:\\WINDOWS'
                uc.mem_write(a(0), s + b'\0')
                ret = len(s)
            elif name == 'WideCharToMultiByte':     # ASCII only (the CRT's environment / locale start-up)
                src, n, dst, cap = a(2), a(3), a(4), a(5)
                w = self._wstr(src, n)
                s = bytes(c if c < 128 else 63 for c in w)
                if cap:
                    uc.mem_write(dst, s[:cap])
                ret = len(s) if not cap else min(cap, len(s))
            elif name == 'MultiByteToWideChar':
                src, n, dst, cap = a(2), a(3), a(4), a(5)
                s = self.cstr(src) + b'\0' if n == 0xffffffff else self.rd(src, n)
                if cap:
                    uc.mem_write(dst, s[:cap].decode('latin-1').encode('utf-16-le'))
                ret = len(s) if not cap else min(cap, len(s))
            elif name in ('GetStringTypeW', 'GetStringTypeA'):     # CT_CTYPE1 of Latin-1 characters
                if name == 'GetStringTypeW':
                    src, n, out = a(1), a(2), a(3)
                    cs = self._wstr(src, n)
                else:
                    src, n, out = a(2), a(3), a(4)
                    cs = list(self.cstr(src) + b'\0' if n == 0xffffffff else self.rd(src, n))
                uc.mem_write(out, b''.join(struct.pack('<H', _ctype1(c)) for c in cs))
                ret = 1
            elif name in ('LCMapStringW', 'LCMapStringA'):
                flags, src, n, dst, cap = a(1), a(2), a(3), a(4), a(5)
                if name == 'LCMapStringW':
                    cs = self._wstr(src, n)
                else:
                    cs = list(self.cstr(src) + b'\0' if n == 0xffffffff else self.rd(src, n))
                if flags & 0x100:
                    cs = [ord(chr(c).lower()) if c < 256 and len(chr(c).lower()) == 1 and ord(chr(c).lower()) < 256
                          else c for c in cs]
                elif flags & 0x200:
                    cs = [ord(chr(c).upper()) if c < 256 and len(chr(c).upper()) == 1 and ord(chr(c).upper()) < 256
                          else c for c in cs]
                if cap:
                    if name == 'LCMapStringW':
                        uc.mem_write(dst, b''.join(struct.pack('<H', c) for c in cs[:cap]))
                    else:
                        uc.mem_write(dst, bytes(cs[:cap]))
                ret = len(cs) if not cap else min(cap, len(cs))
            elif name == 'GetLocaleInfoA':
                s = b'1252'
                if a(3):
                    uc.mem_write(a(2), s + b'\0')
                ret = len(s) + 1
            else:
                raise RuntimeError('no stand-in')
        except Exception as e:      # noqa: BLE001  reported by call()
            self.error = '%s!%s: %s' % (dll, name, e)
            uc.emu_stop()
            return
        uc.reg_write(self.X.UC_X86_REG_EAX, ret & 0xffffffff)

    def call(self, fn, args):
        X = self.X
        if isinstance(fn, str):
            fn = self.exports[fn]
        sp = STACK + STACK_SIZE - 0x100
        frame = struct.pack('<I', MAGIC) + b''.join(struct.pack('<I', v & 0xffffffff) for v in args)
        sp -= len(frame)
        self.uc.mem_write(sp, frame)
        self.uc.reg_write(X.UC_X86_REG_ESP, sp)
        self.error = None
        try:
            self.uc.emu_start(fn, MAGIC, timeout=0, count=0)
        except self.U.UcError as e:
            eip = self.uc.reg_read(X.UC_X86_REG_EIP)
            raise RuntimeError('binkw32 faulted at 0x%08x: %s%s' % (eip, e, ' (%s)' % self.error if self.error else ''))
        if self.error:
            raise RuntimeError(self.error)
        if self.uc.reg_read(X.UC_X86_REG_EIP) != MAGIC:
            raise RuntimeError('binkw32 stopped at 0x%08x' % self.uc.reg_read(X.UC_X86_REG_EIP))
        return self.uc.reg_read(X.UC_X86_REG_EAX)


class BinkRef:
    """movietex's use of the Bink API on the emulated binkw32.dll."""

    def __init__(self, dll, data, name=b'Back1.bik'):
        self.e = BinkEmu(dll, data)
        e = self.e
        e.call('_BinkSetSoundTrack@8', [0, 0])
        self.h = e.call('_BinkOpen@8', [e.cstring(name), BINKSNDTRACK | BINKNOTHREADEDIO])
        if not self.h:
            self.width = self.height = self.frames = 0
            return
        self.width, self.height, self.frames, _ = struct.unpack('<IIII', e.rd(self.h, 16))
        self.size = self.width * self.height * 4
        self.buf = e.alloc(self.size + 2 * GUARD, GUARD_BYTE) + GUARD

    def frame_num(self):
        return self.e.rd32(self.h + 12)

    def do_frame(self):
        return self.e.call('_BinkDoFrame@4', [self.h])

    def next_frame(self):
        self.e.call('_BinkNextFrame@4', [self.h])

    def goto(self, n):
        self.e.call('_BinkGoto@12', [self.h, n, 0])

    def copy(self):
        e = self.e
        e.call('_BinkCopyToBuffer@28', [self.h, self.buf, -(self.width * 4), self.height, 0, 0,
                                         BINKSURFACE32RA | BINKCOPYALL])
        pix = e.rd(self.buf, self.size)
        if e.rd(self.buf - GUARD, GUARD) != bytes([GUARD_BYTE]) * GUARD or \
                e.rd(self.buf + self.size, GUARD) != bytes([GUARD_BYTE]) * GUARD:
            raise RuntimeError('BinkCopyToBuffer wrote outside the W*H*4 buffer')
        return pix

    def close(self):
        if self.h:
            self.e.call('_BinkClose@4', [self.h])
            self.h = 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bik')
    ap.add_argument('--dll', default=DEFAULT_DLL)
    ap.add_argument('--out')
    ap.add_argument('--frames', type=int)
    ap.add_argument('--raw')
    ap.add_argument('--goto-loop', action='store_true')
    o = ap.parse_args()
    with open(o.bik, 'rb') as f:
        data = f.read()
    t0 = time.time()
    r = BinkRef(o.dll, data)
    if not r.h:
        print('BinkOpen failed')
        return 1
    n = o.frames or r.frames
    lines = ['# %s %d %d %d' % (hashlib.sha256(data).hexdigest(), r.width, r.height, r.frames)]
    fnum = 1
    for i in range(n):
        if o.goto_loop:
            r.goto(fnum)
        r.do_frame()
        got = r.frame_num()
        pix = r.copy()
        if o.goto_loop:
            fnum = fnum + 1 if fnum < r.frames else 1
        else:
            r.next_frame()
        lines.append('%d\t%s' % (got, hashlib.sha256(pix).hexdigest()))
        if o.raw:
            os.makedirs(o.raw, exist_ok=True)
            with open(os.path.join(o.raw, 'frame_%05d.rgba' % (i + 1)), 'wb') as f:
                f.write(pix)
        if (i + 1) % 200 == 0:
            print('%d frames, %.1f s' % (i + 1, time.time() - t0))
            sys.stdout.flush()
    r.close()
    text = '\n'.join(lines) + '\n'
    if o.out:
        with open(o.out, 'w', newline='\n') as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    print('%d frames in %.1f s' % (n, time.time() - t0), file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
