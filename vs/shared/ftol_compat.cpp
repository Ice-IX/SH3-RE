// ftol_compat.cpp - VC7.1's float -> integer conversion semantics for the VS2022 x86 build (stage 3a).
// Compiled into every image of sh3.sln (vs/props/sh3.common.props); docs/modernization/STAGE3A_WORKPLAN.md 3.3.
//
// VC7.1 /O2 calls _ftol2 for every cast of a floating-point value to an integer type, (int), (unsigned),
// (short), (__int64) and (unsigned __int64) alike: an x87 conversion of ST0 to a 64-bit integer, truncated
// toward zero, returned in edx:eax (the caller keeps the low dword for the narrower types). Out of range
// (|x| >= 2^63), NaN and infinity give the x87 "integer indefinite" 0x8000000000000000, so (int)1e20 == 0
// and (int)3e9 == -1294967296 (the low dword), which code such as Kernel.cpp:52 relies on.
//
// VS2022 /arch:IA32 calls _ftol2_sse for (int) and (short): on an SSE2 CPU that is cvttsd2si, which gives
// 0x80000000 for every out-of-range value. _ftol2 / _ftoul2_legacy (unsigned, __int64, unsigned __int64)
// stay on the x87 path. All six helper names below live in ONE member of msvcrt.lib / libcmt.lib
// (ftol2.obj), so defining only _ftol2_sse would pull that member in for _ftol2 and collide (LNK2005).
// This object therefore defines the whole set, each with VC7.1's _ftol2 result. Linked as an object, it
// is taken before the CRT library is searched, so ftol2.obj is never pulled.
//
// The conversion: set the x87 rounding control to "chop" for one fistp, then restore the caller's control
// word. That is exact for every input (truncation does not depend on the precision control) and gives the
// same 64-bit result as VC7.1's round-and-correct _ftol2, including the indefinite value. ST0 is popped;
// eax:edx hold the result; every other register (ecx included) and the control word are preserved.
// One exception to "same as chop": VC7.1's _ftol2 first stores with the caller's rounding (round to nearest)
// and only then corrects toward zero, so an ST0 value that rounds out of range there gives the indefinite
// value although its truncation fits: +-(2^63 - 0.5), which only exists at 64-bit precision (WP8's
// differential, STAGE3A_WORKPLAN.md 6.3 results). So the caller's rounding is tried first (fist, no pop):
// if it gives the indefinite value, that is the result (for -2^63 itself chop gives the same bits).
// (It needs one x87 register more than before; VC7.1's _ftol2 also used a second one.)
// The checks against MSVCR71's results (3e9, -3e9, 4294967301, 1e20, NaN, Inf, ...) are WP8's
// differential tests (src/tests/diff).

extern "C" {

__declspec(naked) static void sh3_ftol_trunc64(void)
{
    __asm {
        sub     esp, 12                     // [esp] caller's CW, [esp+2] chop CW, [esp+4] the 64-bit result
        fld     st(0)                       // the caller's rounding first, on a copy (fist has no m64 form):
        fistp   qword ptr [esp+4]           // out of range -> the indefinite value
        cmp     dword ptr [esp+4], 0
        jne     chop
        cmp     dword ptr [esp+8], 0x80000000
        jne     chop
        fstp    st(0)                       // indefinite (or -2^63, the same bits): VC7.1's result
        mov     eax, 0
        mov     edx, 0x80000000
        add     esp, 12
        ret
chop:
        fnstcw  word ptr [esp]
        mov     ax, word ptr [esp]
        or      ax, 0x0C00                  // RC = 11b: round toward zero
        mov     word ptr [esp+2], ax
        fldcw   word ptr [esp+2]
        fistp   qword ptr [esp+4]
        fldcw   word ptr [esp]
        mov     eax, dword ptr [esp+4]
        mov     edx, dword ptr [esp+8]
        add     esp, 12
        ret
    }
}

__declspec(naked) void __cdecl _ftol2(void)            { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftol2_sse(void)        { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftol2_sse_excpt(void)  { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftoui2(void)           { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftoul2(void)           { __asm jmp sh3_ftol_trunc64 }
__declspec(naked) void __cdecl _ftoul2_legacy(void)    { __asm jmp sh3_ftol_trunc64 }

}
