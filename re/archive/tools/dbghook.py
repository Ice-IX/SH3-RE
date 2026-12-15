"""Minimal Win32 debugger (ctypes) for tracing link.exe: int3 breakpoints at given
addresses; a callback gets (proc, ctx, addr) (proc: Proc memory accessor, ctx: the thread's
CONTEXT) and may read memory.

Library module (used by icfcheck.py and kernel_icfdump.py for the ICF qsort dumps), no command line:
    run(cmdline, cwd, breakpoints={addr: callback}, env=None) -> exit code
"""
import ctypes
import ctypes.wintypes as W
import struct

k32 = ctypes.WinDLL('kernel32', use_last_error=True)

DEBUG_ONLY_THIS_PROCESS = 0x2
CREATE_PROCESS_DEBUG_EVENT = 3
EXIT_PROCESS_DEBUG_EVENT = 5
EXCEPTION_DEBUG_EVENT = 1
LOAD_DLL_DEBUG_EVENT = 6
CREATE_THREAD_DEBUG_EVENT = 2
DBG_CONTINUE = 0x00010002
DBG_EXCEPTION_NOT_HANDLED = 0x80010001
EXCEPTION_BREAKPOINT = 0x80000003
EXCEPTION_SINGLE_STEP = 0x80000004
BP_CODES = (0x80000003, 0x4000001F)   # native / WOW64 (x86 process under a 64-bit debugger)
SS_CODES = (0x80000004, 0x4000001E)
import struct as _s
WOW = _s.calcsize('P') == 8
CONTEXT_FULL = 0x10007
THREAD_ALL_ACCESS = 0x1F03FF


class STARTUPINFO(ctypes.Structure):
    _fields_ = [('cb', W.DWORD), ('lpReserved', W.LPWSTR), ('lpDesktop', W.LPWSTR), ('lpTitle', W.LPWSTR),
                ('dwX', W.DWORD), ('dwY', W.DWORD), ('dwXSize', W.DWORD), ('dwYSize', W.DWORD),
                ('dwXCountChars', W.DWORD), ('dwYCountChars', W.DWORD), ('dwFillAttribute', W.DWORD),
                ('dwFlags', W.DWORD), ('wShowWindow', W.WORD), ('cbReserved2', W.WORD),
                ('lpReserved2', ctypes.c_void_p), ('hStdInput', W.HANDLE), ('hStdOutput', W.HANDLE),
                ('hStdError', W.HANDLE)]


class PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [('hProcess', W.HANDLE), ('hThread', W.HANDLE), ('dwProcessId', W.DWORD), ('dwThreadId', W.DWORD)]


class EXCEPTION_RECORD(ctypes.Structure):
    _fields_ = [('ExceptionCode', W.DWORD), ('ExceptionFlags', W.DWORD), ('ExceptionRecord', ctypes.c_void_p),
                ('ExceptionAddress', ctypes.c_void_p), ('NumberParameters', W.DWORD),
                ('ExceptionInformation', ctypes.c_size_t * 15)]


class EXCEPTION_DEBUG_INFO(ctypes.Structure):
    _fields_ = [('ExceptionRecord', EXCEPTION_RECORD), ('dwFirstChance', W.DWORD)]


class DEBUG_EVENT_UNION(ctypes.Union):
    _fields_ = [('Exception', EXCEPTION_DEBUG_INFO), ('raw', ctypes.c_byte * 160)]


class DEBUG_EVENT(ctypes.Structure):
    _fields_ = [('dwDebugEventCode', W.DWORD), ('dwProcessId', W.DWORD), ('dwThreadId', W.DWORD),
                ('u', DEBUG_EVENT_UNION)]


class FLOATING_SAVE_AREA(ctypes.Structure):
    _fields_ = [('ControlWord', W.DWORD), ('StatusWord', W.DWORD), ('TagWord', W.DWORD), ('ErrorOffset', W.DWORD),
                ('ErrorSelector', W.DWORD), ('DataOffset', W.DWORD), ('DataSelector', W.DWORD),
                ('RegisterArea', ctypes.c_byte * 80), ('Cr0NpxState', W.DWORD)]


class CONTEXT(ctypes.Structure):
    _fields_ = [('ContextFlags', W.DWORD), ('Dr0', W.DWORD), ('Dr1', W.DWORD), ('Dr2', W.DWORD), ('Dr3', W.DWORD),
                ('Dr6', W.DWORD), ('Dr7', W.DWORD), ('FloatSave', FLOATING_SAVE_AREA), ('SegGs', W.DWORD),
                ('SegFs', W.DWORD), ('SegEs', W.DWORD), ('SegDs', W.DWORD), ('Edi', W.DWORD), ('Esi', W.DWORD),
                ('Ebx', W.DWORD), ('Edx', W.DWORD), ('Ecx', W.DWORD), ('Eax', W.DWORD), ('Ebp', W.DWORD),
                ('Eip', W.DWORD), ('SegCs', W.DWORD), ('EFlags', W.DWORD), ('Esp', W.DWORD), ('SegSs', W.DWORD),
                ('ExtendedRegisters', ctypes.c_byte * 512)]


class Proc:
    def __init__(self, h):
        self.h = h

    def read(self, addr, n):
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t()
        if not k32.ReadProcessMemory(self.h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)):
            raise OSError('read %#x' % addr)
        return buf.raw

    def u32(self, addr):
        return struct.unpack('<I', self.read(addr, 4))[0]

    def cstr(self, addr, n=256):
        b = self.read(addr, n)
        return b.split(b'\0')[0].decode('latin1')

    def write(self, addr, data):
        got = ctypes.c_size_t()
        if not k32.WriteProcessMemory(self.h, ctypes.c_void_p(addr), data, len(data), ctypes.byref(got)):
            raise OSError('write %#x' % addr)
        k32.FlushInstructionCache(self.h, ctypes.c_void_p(addr), len(data))


def run(cmdline, cwd, breakpoints, env=None):
    """Start cmdline under the debugger, plant int3 at every breakpoint address, call its
    callback on each hit (then single-step and re-arm) until the process exits; returns the exit
    code.  env is accepted but not used (the child inherits this process's environment)."""
    si = STARTUPINFO()
    si.cb = ctypes.sizeof(si)
    pi = PROCESS_INFORMATION()
    if not k32.CreateProcessW(None, ctypes.create_unicode_buffer(cmdline), None, None, False,
                              DEBUG_ONLY_THIS_PROCESS, None, cwd, ctypes.byref(si), ctypes.byref(pi)):
        raise OSError(ctypes.get_last_error())
    proc = Proc(pi.hProcess)
    orig = {}
    rearm = {}       # thread id -> address to re-arm after single step
    ev = DEBUG_EVENT()
    exitcode = None
    first_bp = True
    while True:
        k32.WaitForDebugEvent(ctypes.byref(ev), 0xFFFFFFFF)
        cont = DBG_CONTINUE
        code = ev.dwDebugEventCode
        if code == CREATE_PROCESS_DEBUG_EVENT:
            for a in breakpoints:
                orig[a] = proc.read(a, 1)
                proc.write(a, b'\xcc')
        elif code == EXIT_PROCESS_DEBUG_EVENT:
            exitcode = ctypes.cast(ctypes.byref(ev.u), ctypes.POINTER(W.DWORD))[0]
            k32.ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, cont)
            break
        elif code == EXCEPTION_DEBUG_EVENT:
            rec = ev.u.Exception.ExceptionRecord
            addr = rec.ExceptionAddress or 0
            th = k32.OpenThread(THREAD_ALL_ACCESS, False, ev.dwThreadId)
            ctx = CONTEXT()
            ctx.ContextFlags = CONTEXT_FULL
            if rec.ExceptionCode in BP_CODES and addr in orig:
                (k32.Wow64GetThreadContext if WOW else k32.GetThreadContext)(th, ctypes.byref(ctx))
                ctx.Eip = addr
                breakpoints[addr](proc, ctx, addr)
                proc.write(addr, orig[addr])
                ctx.EFlags |= 0x100
                (k32.Wow64SetThreadContext if WOW else k32.SetThreadContext)(th, ctypes.byref(ctx))
                rearm[ev.dwThreadId] = addr
            elif rec.ExceptionCode in BP_CODES and first_bp:
                first_bp = False          # the loader's initial breakpoint
            elif rec.ExceptionCode in SS_CODES and ev.dwThreadId in rearm:
                proc.write(rearm.pop(ev.dwThreadId), b'\xcc')
            else:
                cont = DBG_EXCEPTION_NOT_HANDLED
            k32.CloseHandle(th)
        k32.ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, cont)
    k32.CloseHandle(pi.hProcess)
    k32.CloseHandle(pi.hThread)
    return exitcode
