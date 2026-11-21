// test_cp_gwx_sceneaction.cpp -- TEMPORARY (GWX-DLL compatibility) test of cp::gwx::SceneActionCall
// (CommunityPatches/CPGwxSceneAction.cpp), the call of m_818->Action(dt) through the instruction build_cp.py
// keeps at 0x4d741c.  Remove with it (docs/community-patches/PLAN.md, KERNEL_ASSESSMENT.md section 12).
//
// The kept filler (`call [eax+24h]; jmp cp_gwx_SceneActionBack`) is reproduced here by a naked stub.  Fake
// objects record what their Action (vftable slot 9, thiscall, ret 4) sees.  Checked:
//   * the "collision manager" is entered at exactly the esp at which the "scene object" of the loop before
//     it was entered (the original's `push dt; call [reg+24h]` at the same esp L for both);
//   * [entry] = the return address after the kept call, [entry+4] = dt, ecx = the object, eax = its vftable;
//   * the stale slot [entry-0x14] still holds what the loop's Action stored at ITS entry-0x14 (the value
//     GWX's SH3Collisions tests: sObject::Action's child-call return address);
//   * after the call: esp balanced, ebx / esi / edi / ebp preserved;
// from a hand-written caller with the exact sequence of our CGameSim::Action (`push dt; call [edx+24h]` for
// the loop object, then `push dt; push mgr; call SceneActionCall; add esp, 8` at the same esp); and a C++
// caller (balance, return address and dt only: its call depths are this file's code generation, the real
// CGameSim::Action's are checked in the built exe by check_cp_compat.py).
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace cp { namespace gwx { void SceneActionCall(void* mgr, float dt); } }
extern "C" void cp_gwx_SceneActionBack();

static int g_fail = 0;
static int g_checks = 0;
static void CHECK(bool c, const char* fmt, ...)    // (VC7.1 has no variadic macros)
{
    ++g_checks;
    if (c)
        return;
    ++g_fail;
    va_list ap;
    va_start(ap, fmt);
    printf("FAIL ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

// ---- the kept filler: `call [eax+24h]` then `jmp cp_gwx_SceneActionBack` (build_cp.py KEPT_SITES) ----
extern "C" __declspec(naked) void cp_gwx_SceneActionCall()
{
    __asm {
        call dword ptr [eax + 24h]
        jmp cp_gwx_SceneActionBack
    }
}

// ---- what the fake Actions record ----
static unsigned g_loopEsp, g_loopRet, g_loopDt, g_loopEcx;
static unsigned g_mgrEsp, g_mgrRet, g_mgrDt, g_mgrEcx, g_mgrEax, g_mgrStale;
static const unsigned MARK = 0x1001e8a0;            // "sObject::Action's child-call return address"

// loop object: like sObject::Action, leaves MARK at its entry-0x14
static __declspec(naked) void LoopAction()
{
    __asm {
        mov g_loopEsp, esp
        mov eax, [esp]
        mov g_loopRet, eax
        mov eax, [esp + 4]
        mov g_loopDt, eax
        mov g_loopEcx, ecx
        mov eax, MARK
        mov [esp - 14h], eax
        ret 4
    }
}

// collision manager: reads its stale slot; clobbers the caller-saved registers and the stack below it
static __declspec(naked) void MgrAction()
{
    __asm {
        mov g_mgrEsp, esp
        mov g_mgrEcx, ecx
        mov g_mgrEax, eax
        mov eax, [esp]
        mov g_mgrRet, eax
        mov eax, [esp + 4]
        mov g_mgrDt, eax
        mov eax, [esp - 14h]
        mov g_mgrStale, eax
        mov eax, 0xdeadbeef
        mov ecx, eax
        mov edx, eax
        mov [esp - 4], eax
        mov [esp - 8], eax
        ret 4
    }
}

static void* g_loopVft[10];
static void* g_mgrVft[10];
struct FakeObj { void** vft; };
static FakeObj g_loopObj = { g_loopVft };
static FakeObj g_mgrObj = { g_mgrVft };

// ---- caller 1: the original's sequence by hand (esp L for both calls), registers checked ----
static unsigned g_regsAfter[4], g_espBefore, g_espAfter;
static __declspec(naked) void DriveAsm(float /*dt*/)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov ebp, [esp + 14h]                    // dt (as CGameSim::Action keeps it in ebp)
        mov ebx, 0x11111111
        mov esi, 0x22222222
        mov edi, 0x33333333
        mov g_espBefore, esp
        mov ecx, offset g_loopObj               // the loop: o->Action(dt)
        mov edx, [ecx]
        push ebp
        call dword ptr [edx + 24h]
        mov eax, offset g_mgrObj                // m_818 through the wrapper, as our CGameSim::Action
        push ebp
        push eax
        call cp::gwx::SceneActionCall
        add esp, 8
        mov g_espAfter, esp
        mov g_regsAfter[0], ebx
        mov g_regsAfter[4], esi
        mov g_regsAfter[8], edi
        mov g_regsAfter[12], ebp
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}

// ---- caller 2: compiled C++ like scene.cpp (the compiler chooses the esp) ----
struct VObj
{
    virtual void v0() {} virtual void v1() {} virtual void v2() {} virtual void v3() {} virtual void v4() {}
    virtual void v5() {} virtual void v6() {} virtual void v7() {} virtual void v8() {}
    virtual void Action(float dt) = 0;
    VObj* sibling;
};
__declspec(noinline) void DriveCpp(VObj* first, void* mgr, float dt)
{
    VObj* next;
    for (VObj* o = first; o; o = next) {
        next = o->sibling;
        o->Action(dt);
    }
    if (mgr)
        cp::gwx::SceneActionCall(mgr, dt);
}

static bool InStub(unsigned ret)
{
    unsigned char* s = (unsigned char*)&cp_gwx_SceneActionCall;
    if (*s == 0xe9)                                 // an incremental-link thunk
        s = s + 5 + *(int*)(s + 1);
    return ret == (unsigned)(s + 3) && s[3] == 0xe9; // just after `call [eax+24h]`, at the `jmp`
}

static void Reset()
{
    g_loopEsp = g_mgrEsp = g_mgrStale = g_mgrRet = 0;
}

int main()
{
    for (int i = 0; i < 10; i++)
        g_loopVft[i] = g_mgrVft[i] = 0;
    g_loopVft[9] = (void*)&LoopAction;
    g_mgrVft[9] = (void*)&MgrAction;
    float dt = 0.75f;
    unsigned dtBits;
    memcpy(&dtBits, &dt, 4);

    // 1. the original's sequence
    Reset();
    DriveAsm(dt);
    CHECK(g_loopEsp != 0 && g_mgrEsp == g_loopEsp, "asm: manager entered at esp %08x, loop object at %08x",
          g_mgrEsp, g_loopEsp);
    CHECK(g_mgrStale == MARK, "asm: stale slot [entry-0x14] = %08x, expected %08x", g_mgrStale, MARK);
    CHECK(InStub(g_mgrRet), "asm: return address %08x is not after the kept call", g_mgrRet);
    CHECK(g_mgrDt == dtBits && g_loopDt == dtBits, "asm: dt %08x / %08x", g_mgrDt, g_loopDt);
    CHECK(g_mgrEcx == (unsigned)&g_mgrObj && g_mgrEax == (unsigned)g_mgrVft, "asm: ecx %08x eax %08x",
          g_mgrEcx, g_mgrEax);
    CHECK(g_espAfter == g_espBefore, "asm: esp after %08x, before %08x", g_espAfter, g_espBefore);
    CHECK(g_regsAfter[0] == 0x11111111 && g_regsAfter[1] == 0x22222222 && g_regsAfter[2] == 0x33333333 &&
          g_regsAfter[3] == dtBits, "asm: callee-saved %08x %08x %08x %08x", g_regsAfter[0], g_regsAfter[1],
          g_regsAfter[2], g_regsAfter[3]);

    // 2. compiled C++: two fake loop objects with LoopAction in slot 9 (laid out like VObj: vftable,
    // sibling); run it twice
    struct Raw { void* vft; VObj* sibling; } raw[2] = { { g_loopVft, 0 }, { g_loopVft, 0 } };
    raw[0].sibling = (VObj*)&raw[1];
    for (int k = 0; k < 2; k++) {
        Reset();
        volatile unsigned espMark;
        __asm mov espMark, esp
        DriveCpp((VObj*)&raw[0], &g_mgrObj, dt);
        unsigned espNow;
        __asm mov espNow, esp
        // (the esp of the two calls is this test function's code generation; the real CGameSim::Action's
        // is checked in the built exe by check_cp_compat.py: the depth tests are in part 1)
        CHECK(g_loopEsp != 0 && g_mgrEsp != 0, "C++ %d: not called", k);
        CHECK(InStub(g_mgrRet), "C++ %d: return address %08x", k, g_mgrRet);
        CHECK(g_mgrDt == dtBits, "C++ %d: dt %08x", k, g_mgrDt);
        CHECK(espNow == espMark, "C++ %d: esp %08x after, %08x before", k, espNow, espMark);
    }
    printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
