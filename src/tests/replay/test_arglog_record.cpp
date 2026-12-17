// test_arglog_record.cpp - TEST_PLAN.md T2 (record and replay) without the game: loads the INSTRUMENTED images
// (Kernel.dll, EnvSim.act, SH3Sim.act built with SH3_ARGLOG: build_vs.cmd -ArgLog / build_all_dlls.py --arglog) from
// the folder of this program and calls some of the recorded functions with realistic values (the periscope's camera
// planes, world positions of thousands of metres, astronomical angles), so that the recorder writes ArgLog.bin next
// to this program when communitypatches.ini (also next to it) has [Debug] ArgLog=N.  run_replay.py then checks the
// file, imports it and replays it through the differential harnesses.
//
// usage: test_arglog_record <syms.txt>
//   syms.txt: "<image file> <decorated name> <rva>" per line (from the images' .map files: run_replay.py).  Every
//   function is called by address (module base + rva) through Call() below, which serves both calling conventions
//   the builds use: the standard ones (cdecl / thiscall, arguments on the stack, this in ecx) and the register
//   convention VS2022's /LTCG gives SH3Sim's all-float helpers (the first float arguments in xmm0..xmm3); only
//   functions whose arguments fit both are called that way (SimClampAngle, SimRound).
// Output: one "EXPECT <function> <item>..." line per call: what the record of that call must hold (items Vslot=hex for
// a value, Pslot=hex for the bytes behind a pointer, Toffset=hex for the object's), "calls N", "ArgLogOn N".
// Exit status 0 = every image loaded and every function resolved.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Sym { char module[64]; char name[256]; unsigned int rva; };
static Sym s_syms[256];
static int s_nsyms, s_calls, s_fail;

static void *Fn(const char *module, const char *name)
{
    for (int i = 0; i < s_nsyms; i++)
        if (!_stricmp(s_syms[i].module, module) && !strcmp(s_syms[i].name, name)) {
            HMODULE m = GetModuleHandleA(module);
            if (m)
                return (char *)m + s_syms[i].rva;
        }
    printf("FAIL unresolved %s!%s\n", module, name);
    s_fail++;
    return 0;
}

// One call: ecx = thisp, xmm0..xmm3 = xf[0..3], the dwords args[0..n-1] pushed (args[0] at [esp+4]); the stack pointer
// and the callee-saved registers restored afterwards (whoever pops), a value left on the x87 stack popped.
static void Call(void *fn, void *thisp, const unsigned int *args, int n, const float *xf)
{
    static const float zero[4] = { 0, 0, 0, 0 };
    if (!fn)
        return;
    if (!xf)
        xf = zero;
    unsigned short sw0, sw1;
    unsigned int saved;
    __asm {
        fnstsw  sw0
        push    ebx
        push    esi
        push    edi
        mov     saved, esp
        mov     eax, xf
        movss   xmm0, dword ptr [eax]
        movss   xmm1, dword ptr [eax + 4]
        movss   xmm2, dword ptr [eax + 8]
        movss   xmm3, dword ptr [eax + 12]
        mov     ecx, n
        mov     edx, args
    pushloop:
        test    ecx, ecx
        jz      pushed
        dec     ecx
        push    dword ptr [edx + ecx * 4]
        jmp     pushloop
    pushed:
        mov     ecx, thisp
        mov     eax, fn
        call    eax
        mov     esp, saved
        pop     edi
        pop     esi
        pop     ebx
        fnstsw  sw1
    }
    if (((sw0 >> 11) & 7) != ((sw1 >> 11) & 7))
        __asm fstp st(0)
    s_calls++;
}

static unsigned int U(float f) { unsigned int u; memcpy(&u, &f, 4); return u; }

// the EXPECT line of one call
struct Expect {
    explicit Expect(const char *fn) { printf("EXPECT %s", fn); }
    ~Expect() { printf("\n"); }
    static void Hex(const void *p, int n)
    {
        for (int i = 0; i < n; i++)
            printf("%02x", ((const unsigned char *)p)[i]);
    }
    Expect &V(int slot, float f) { printf(" V%d=", slot); Hex(&f, 4); return *this; }
    Expect &Vu(int slot, unsigned int u) { printf(" V%d=", slot); Hex(&u, 4); return *this; }
    Expect &Vd(int slot, double d) { printf(" V%d=", slot); Hex(&d, 8); return *this; }
    Expect &P(int slot, const void *p, int n) { printf(" P%d=", slot); Hex(p, n); return *this; }
    Expect &T(int off, const void *p, int n) { printf(" T%d=", off); Hex((const char *)p + off, n); return *this; }
};

#define K "Kernel.dll"
#define E "EnvSim.act"
#define S "SH3Sim.act"

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: test_arglog_record <syms.txt>\n");
        return 2;
    }
    char dir[MAX_PATH];
    GetModuleFileNameA(NULL, dir, MAX_PATH);
    *strrchr(dir, '\\') = 0;
    const char *images[] = { K, E, S };
    for (int i = 0; i < 3; i++) {
        char p[MAX_PATH + 32];
        sprintf(p, "%s\\%s", dir, images[i]);
        if (!LoadLibraryExA(p, 0, LOAD_WITH_ALTERED_SEARCH_PATH)) {
            printf("FAIL LoadLibrary %s (%lu)\n", p, GetLastError());
            return 3;
        }
    }
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        printf("FAIL %s\n", argv[1]);
        return 2;
    }
    while (s_nsyms < 256 && fscanf(f, "%63s %255s %x", s_syms[s_nsyms].module, s_syms[s_nsyms].name, &s_syms[s_nsyms].rva) == 3)
        s_nsyms++;
    fclose(f);
    int *on = (int *)GetProcAddress(GetModuleHandleA(K), "SH3ArgLogOn");
    printf("ArgLogOn %d\n", on ? *on : -1);

    // ------------------------------------------------------------------ Kernel: the camera (the periscope's planes)
    static float cam[0x100];                // an sCamera's bytes (0x1DC); only the projection members are called
    static float out[16], pt[4];
    {
        float zf[2] = { 2200.0f, 15.0f }, zn[2] = { 0.03f, 0.0225f };
        for (int k = 0; k < 2; k++) {
            float a[10] = { 0.0f, 0.0f, 1.0f, 1.0f, zf[k], zn[k], 1.0f, 0.75f, 0.0f, 0.0f };
            unsigned int u[10];
            for (int i = 0; i < 10; i++)
                u[i] = U(a[i]);
            Call(Fn(K, "?SetParameters@sCamera@@QAEXMMMMMMMMMM@Z"), cam, u, 10, 0);
            Expect("Kernel!sCamera::SetParameters").V(4, zf[k]).V(5, zn[k]).V(7, 0.75f);
        }
        float p[3] = { 120.5f, -40.25f, 1500.0f };
        unsigned int u[2] = { (unsigned int)out, (unsigned int)p };
        Call(Fn(K, "?ProjectToViewport@sCamera@@QAE_NPAMAAY02M@Z"), cam, u, 2, 0);
        Expect("Kernel!sCamera::ProjectToViewport").P(1, p, 12).T(0xb4, cam, 0x54);
        float px[3] = { 512.0f, 384.0f, 800.0f };
        unsigned int v[2] = { (unsigned int)out, (unsigned int)px };
        Call(Fn(K, "?ViewportTo3D@sCamera@@QAEXAAY02M0@Z"), cam, v, 2, 0);
        Expect("Kernel!sCamera::ViewportTo3D").P(1, px, 12).T(0xb4, cam, 0x54);
        float in[3] = { 3000.0f, 20.0f, 1800.0f };
        unsigned int w[3] = { (unsigned int)in, (unsigned int)out, (unsigned int)pt };
        Call(Fn(K, "?Projection@sCamera@@QAEXPAM0AAM@Z"), cam, w, 3, 0);
        Expect("Kernel!sCamera::Projection").P(0, in, 12);
    }
    // ------------------------------------------------------------------ Kernel: transforms at world positions
    {
        float tr[12] = { 0.6f, 0.8f, 0.0f, -0.8f, 0.6f, 0.0f, 0.0f, 0.0f, 1.0f, 15234.5f, -3.75f, -48211.25f };
        float inv[12];
        unsigned int u[1] = { (unsigned int)inv };
        Call(Fn(K, "?Inverse@Transform3D@@QAEXAAU1@@Z"), tr, u, 1, 0);
        Expect("Kernel!Transform3D::Inverse").T(0, tr, 48);
        float tr2[12] = { 0 };
        unsigned int r[4] = { U(1.25f), U(-0.4f), U(2.75f), 0 };
        Call(Fn(K, "?SetRotation@Transform3D@@QAEXMMMW4AxisMode@@@Z"), tr2, r, 4, 0);
        Expect("Kernel!Transform3D::SetRotation").V(0, 1.25f).V(1, -0.4f).V(2, 2.75f).Vu(3, 0);
        float a[9] = { 0.6f, 0.8f, 0.0f, -0.8f, 0.6f, 0.0f, 0.0f, 0.0f, 1.0f };
        float m[9];
        unsigned int mp[3] = { (unsigned int)m, (unsigned int)a, (unsigned int)tr2 };
        Call(Fn(K, "?MatrixProduct@@YAXAAY122M00@Z"), 0, mp, 3, 0);
        Expect("Kernel!MatrixProduct").P(1, a, 36).P(2, tr2, 36);
        float vv[3] = { 3000.0f, -40.0f, 12000.0f }, nv[3];
        unsigned int nn[2] = { (unsigned int)nv, (unsigned int)vv };
        Call(Fn(K, "?Normalize@@YAMAAY02M0@Z"), 0, nn, 2, 0);
        Expect("Kernel!Normalize").P(1, vv, 12);
        float q[4] = { 0.18257419f, 0.36514837f, 0.54772256f, 0.73029674f };
        unsigned int qm[2] = { (unsigned int)q, (unsigned int)m };
        Call(Fn(K, "?QuatToMatrix@@YAXAAUQuat@@AAY122M@Z"), 0, qm, 2, 0);
        Expect("Kernel!QuatToMatrix").P(0, q, 16);
    }
    // ------------------------------------------------------------------ EnvSim
    {
        unsigned int lc[3] = { 0xff8040c0u, 0x20a0e010u, U(0.37f) };
        Call(Fn(E, "?LerpColor@@YAIIIM@Z"), 0, lc, 3, 0);
        Call(Fn(E, "?LerpColor@@YAIIIM@Z"), 0, lc, 3, 0);     // the same input again: one record (the hash)
        Expect("EnvSim!LerpColor").Vu(0, 0xff8040c0u).Vu(1, 0x20a0e010u).V(2, 0.37f);
        float va[3] = { 1000.0f, 2.0f, 3.0f }, vb[3] = { -500.0f, 40.0f, 9000.0f }, vo[3];
        unsigned int vl[4] = { (unsigned int)vo, (unsigned int)va, (unsigned int)vb, U(0.25f) };
        Call(Fn(E, "?VectorLerp@@YAXAAY02M00M@Z"), 0, vl, 4, 0);
        Expect("EnvSim!VectorLerp").P(1, va, 12).P(2, vb, 12).V(3, 0.25f);
        // the moon's terms for a date of 1942 (Meeus ch. 47: D, M, M', F in radians, E and E^2)
        double mt[6] = { 4.1235843, 5.9123011, 2.7419931, 1.3361846, 1.0013876, 1.0027771 };
        Call(Fn(E, "?MoonLongitudeTerms@@YANNNNNNN@Z"), 0, (unsigned int *)mt, 12, 0);
        Expect("EnvSim!MoonLongitudeTerms").Vd(0, mt[0]).Vd(2, mt[1]).Vd(4, mt[2]).Vd(6, mt[3]).Vd(8, mt[4]).Vd(10, mt[5]);
        // a fog table blending weather 1 into 2 (FogTable: current, target, speed, blend, scale, 4 x 0x2c params)
        static unsigned char fog[0xc4];
        int cur = 1, tgt = 2;
        float sp = 0.1f, bl = 0.4f, sc = 1.0f;
        memcpy(fog, &cur, 4); memcpy(fog + 4, &tgt, 4); memcpy(fog + 8, &sp, 4); memcpy(fog + 12, &bl, 4);
        memcpy(fog + 16, &sc, 4);
        for (int i = 0; i < 44; i++) {
            float v = 0.5f + 37.5f * (float)i + 1000.0f * (float)(i / 11);
            memcpy(fog + 0x14 + 4 * i, &v, 4);
        }
        Call(Fn(E, "?GetG@FogTable@@QAEMXZ"), fog, 0, 0, 0);
        Expect("EnvSim!FogTable::GetG").T(0, fog, 0xc4);
    }
    // ------------------------------------------------------------------ SH3Sim (both conventions: stack and xmm)
    {
        float c1[4] = { 3.5f, -1.0f, 2.5f, 0 }, c2[4] = { 0.2f, 5.5f, 1.0f, 0 };
        unsigned int u1[3] = { U(c1[0]), U(c1[1]), U(c1[2]) }, u2[3] = { U(c2[0]), U(c2[1]), U(c2[2]) };
        Call(Fn(S, "?SimClampAngle@@YAMMMM@Z"), 0, u1, 3, c1);
        Expect("SH3Sim!SimClampAngle").V(0, c1[0]).V(1, c1[1]).V(2, c1[2]);
        Call(Fn(S, "?SimClampAngle@@YAMMMM@Z"), 0, u2, 3, c2);
        Expect("SH3Sim!SimClampAngle").V(0, c2[0]).V(1, c2[1]).V(2, c2[2]);
        float r[4] = { 1234.56f, 0, 0, 0 };
        unsigned int ur[1] = { U(r[0]) };
        Call(Fn(S, "?SimRound@@YAMM@Z"), 0, ur, 1, r);
        Expect("SH3Sim!SimRound").V(0, r[0]);
    }
    printf("calls %d\n", s_calls);
    return s_fail ? 1 : 0;
}
