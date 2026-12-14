// sensors_aifight.cpp - the AI's detection model in SH3Sim.act (cmdr_AIFight::Detect, AIFight.cpp): a typed image
// driver of the differential harness (drvcore.h; STAGE3A_WORKPLAN "6.3b results", item 3).  Built once by VS2022 and
// run on both builds' images (x_sensors.py).
//
// usage: sensors_aifight <image dir> <syms.txt> <out dir> <samples> <ltcg|thiscall>
//
// Detect(p, u, t) is called by address.  The VC7.1 build's LTCG gives it a custom convention (p in eax; this, u, t on
// the stack; `ret 0Ch`: the call in cmdr_AIFight::Scan, SH3Sim 0x1001bd0c), the VS2022 build the standard thiscall
// (this in ecx; p, u, t on the stack; `ret 0Ch`): the fifth argument names it (ltcg / thiscall).  Since /arch:SSE2
// (STAGE3_PLAN 3b) the VS2022 build's LTCG passes t in xmm3 instead (p, u on the stack, `ret 8`): the call loads
// xmm3 with t as well (and still pushes it: esp is restored after the call either way).
// The objects are byte buffers at the offsets of Sim/AICmdr.h, Sim/SimUnit.h, Sim/Sensor.h,
// Kernel.h (cmdr_AIFight: m_pGame +48, m_Link.m_pTarget +84, m_pArmament +d8, m_bTargetInRange +dc; cmdr_AIUnit: +84 its unit,
// +a8 kind, +c8 hostile, +1e4 the human sub's warning point link; CSimUnit: target +2c, m_Frame +8c (r, t +b0),
// m_vV +f4, box +10c / +118 / +124, the occluder widths +188 / +18c; obj_Sensor +ac..+d8; CAIPoint +0c..+a4;
// sObject geometry +28 (top +80), local.t[1] +60), with the sim units' virtual GetWetArea (37), GetLight (38) and
// GetNoise (39, the noise) answered by this driver from stored values.  Globals poked: g_SimDetection (Sim.cfg's model,
// GWX's values converted as SSimCfgLoader does, half the samples varied), s_pSimMan (m_fFogRange fog range, m_fWaves),
// s_p44980 (the units that may hide the target from the lookouts).  The generator is re-seeded (Kernel's RandomSeed)
// before each call; the first draws after the seed are recorded so run_diff can give each flip its margin.
// Outputs: the rate per sensor type (p->m_afRate, the detection chance per second), the flags (the decision: which
// sensor types saw it), m_bTargetInRange, the range, and for a sighting the contact's position, direction, speed and angle.
#include <math.h>
#include "drvcore.h"

struct Buf {
    unsigned char b[0x600];
    void Zero() { memset(b, 0, sizeof b); }
    float &F(int o) { return *(float *)(b + o); }
    int &I(int o) { return *(int *)(b + o); }
    void *&P(int o) { return *(void **)(b + o); }
    double &D(int o) { return *(double *)(b + o); }
};

// the sim unit's virtual functions (thiscall, spelled __fastcall with the unused edx)
static int g_unexpected;
static float __fastcall UnitWetArea(Buf *self, void *, float *dir, float lo, float hi)
{
    (void)dir; (void)lo; (void)hi;
    return self->F(0x500);
}
static float __fastcall UnitLight(Buf *self, void *, float *dir) { (void)dir; return self->F(0x504); }
static float __fastcall UnitNoise(Buf *self, void *) { return self->F(0x508); }
static void __fastcall Unexpected(Buf *, void *) { g_unexpected++; }
static void *g_unitVtbl[48];

static void (*g_RandomSeed)(unsigned);
static unsigned (*g_Random32)();

static int CallDetect(void *fn, void *self, void *p, void *u, float t, int ltcg)
{
    __try {
        unsigned saved;
        void *a0 = ltcg ? self : p;
        unsigned cw = dr_game_cw(0x037f);     // the build's float state (diffrec.h)
        __asm {
            mov     saved, esp
            push    t
            push    u
            push    a0
            fninit
            push    cw
            fldcw   word ptr [esp]
            add     esp, 4
            mov     eax, p
            mov     ecx, self
            movss   xmm3, t
            call    dword ptr fn
            mov     esp, saved
            fninit
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return (int)GetExceptionCode();
    }
}

struct SDet { float time, lose, sens, height, fog, light, waves, surface, espeed, speed, noise; };

static float Inv(float x) { return x != 0.0f ? 1.0f / x : 0.0f; }

// GWX's Sim.cfg [Visual] [Radar] [Hydrophone] [Sonar], stored as SSimCfgLoader stores them
static void GwxDetection(SDet *d)
{
    memset(d, 0, 4 * sizeof(SDet));
    const float t[4] = { 0.5f, 1.0f, 1.0f, 10.0f }, s[4] = { 0.01f, 0.01f, 0.04f, 0.01f };
    for (int i = 0; i < 4; i++) {
        d[i].time = 1.0f / t[i];
        d[i].sens = s[i];
    }
    d[0].fog = Inv(1.25f); d[0].light = Inv(2.0f); d[0].waves = Inv(1.0f); d[0].surface = Inv(350.0f);
    d[0].espeed = 1.94175f / 15.0f;
    d[1].waves = Inv(0.9f); d[1].surface = Inv(5.0f);
    d[2].waves = Inv(0.75f); d[2].speed = 1.94175f / 20.0f; d[2].noise = Inv(0.5f);
    d[3].waves = Inv(0.6f); d[3].speed = 1.94175f / 15.0f; d[3].surface = Inv(100.0f); d[3].lose = Inv(30.0f);
}

static float Uni(DrRng &r, float lo, float hi) { return lo + (hi - lo) * (float)(r.u32() >> 8) * (1.0f / 16777216.0f); }

// a rotation about y by heading h, then a pitch about x: rows of r (row 1 = up)
static void Frame(Buf &u, float h, float pitch)
{
    float ch = cosf(h), sh = sinf(h), cp = cosf(pitch), sp = sinf(pitch);
    float m[3][3] = { { ch, sh * sp, sh * cp }, { 0, cp, -sp }, { -sh, ch * sp, ch * cp } };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            u.F(0x8c + (i * 3 + j) * 4) = m[i][j];
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: sensors_aifight <image dir> <syms.txt> <out dir> <samples>\n");
        return 2;
    }
    if (DrvLoad(argv[1], argv[2]))
        return 4;
    dr_init(argv[3], 0);
    int n = atoi(argv[4]);
    int ltcg = !strcmp(argv[5], "ltcg");
    void *detect = DrvSym("SH3Sim!?Detect@cmdr_AIFight@@QAEXPAVCAIPoint@@PAVcmdr_AIUnit@@M@Z");
    SDet *det = (SDet *)DrvGlobal("SH3Sim!?g_SimDetection@@3PAUSSimDetection@@A", 4 * sizeof(SDet));
    void **simMan = (void **)DrvGlobal("SH3Sim!?s_pSimMan@CSimController@@2PAV_SimMan@@A", 4);
    void **units = (void **)DrvGlobal("SH3Sim!?s_p44980@CSimController@@2PAXA", 4);
    g_RandomSeed = (void (*)(unsigned))DrvSym("Kernel!?RandomSeed@@YAXI@Z");
    g_Random32 = (unsigned (*)())DrvSym("Kernel!?Random32@@YAIXZ");
    for (int i = 0; i < 48; i++)
        g_unitVtbl[i] = (void *)Unexpected;
    g_unitVtbl[37] = (void *)UnitWetArea;
    g_unitVtbl[38] = (void *)UnitLight;
    g_unitVtbl[39] = (void *)UnitNoise;
    {   // the Sim.cfg model as the image loaded it (no Data\Cfg\Sim.cfg in the image folder: the built-in defaults)
        DrTable t = dr_table("sens.AI g_SimDetection (built-in)", "I:row f:time f:lose f:sens f:height f:fog f:light "
                             "f:waves f:surface f:espeed f:speed f:noise");
        for (int i = 0; i < 4; i++) {
            dr_i(t, i);
            float *f = &det[i].time;
            for (int k = 0; k < 11; k++)
                dr_f(t, f[k]);
        }
        dr_close(t);
    }
    SDet gwx[4];
    GwxDetection(gwx);
    static Buf self, game, arm, me, o, u, p, sens[4], man, tgtObj, meObj, occ[3], occObj[3], occGeom[3], ent[3];
    char cols[2048];
    strcpy(cols, "I:sample F:t i:fault i:unexpected f:rate0 f:rate1 f:rate2 f:rate3 i:flags b:inRange f:range "
                 "i:kind b:linked f:pos0 f:pos1 f:pos2 f:dir0 f:dir1 f:dir2 f:fwd0 f:fwd1 f:fwd2 f:dist f:speed "
                 "f:angle d:hostile");
    for (int k = 0; k < 6; k++) {
        char b[32];
        sprintf(b, " U:draw%d", k);
        strcat(cols, b);
    }
    DrTable t = dr_table("sens.AI Detect (SH3Sim cmdr_AIFight)", cols);
    DrRng r(0xA1F1);
    int faults = 0, seen = 0;
    for (int smp = 0; smp < n; smp++) {
        // ---- the model and the scene
        memcpy(det, gwx, sizeof gwx);
        if (r.u32() & 1)
            for (int i = 0; i < 4; i++) {
                det[i].time = Uni(r, 0.05f, 2.0f);
                det[i].sens = Uni(r, 0.001f, 0.6f);
                float *f = &det[i].height;
                for (int k = 0; k < 8; k++)
                    if (r.u32() % 3 == 0)
                        f[k] = k == 0 ? Uni(r, 0.01f, 0.5f) : (k == 4 ? Uni(r, 0.0005f, 0.05f) : Uni(r, 0.05f, 2.0f));
                det[i].lose = (r.u32() & 3) ? 0.0f : Uni(r, 0.01f, 0.2f);
            }
        man.Zero();
        man.F(0xdb4) = Uni(r, 500.0f, 20000.0f);
        man.F(0xdb8) = Uni(r, 0.0f, 3.0f);
        *simMan = &man;
        game.Zero();
        game.P(0x7f8) = &game;                    // the player's object: none of ours
        // ---- the own unit (the observer) at the origin, and its target unit
        me.Zero(); o.Zero(); meObj.Zero(); tgtObj.Zero();
        me.P(0) = g_unitVtbl; o.P(0) = g_unitVtbl;
        me.P(0x2c) = &meObj; o.P(0x2c) = &tgtObj;
        Frame(me, Uni(r, -3.2f, 3.2f), Uni(r, -0.05f, 0.05f));
        Frame(o, Uni(r, -3.2f, 3.2f), Uni(r, -0.05f, 0.05f));
        int kind = r.range(0, 2);                 // 0 ship, 1 submarine, 2 aircraft
        float range = (r.u32() & 1) ? Uni(r, 50.0f, 4000.0f) : Uni(r, 50.0f, 20000.0f);
        float brg = Uni(r, -3.2f, 3.2f);
        me.F(0xb0) = Uni(r, -200.0f, 200.0f);
        me.F(0xb4) = (r.u32() & 1) ? 0.0f : -Uni(r, 0.0f, 150.0f);
        me.F(0xb8) = Uni(r, -200.0f, 200.0f);
        o.F(0xb0) = me.F(0xb0) + range * sinf(brg);
        o.F(0xb4) = kind == 2 ? Uni(r, 30.0f, 3000.0f) : (kind == 1 && (r.u32() & 1) ? -Uni(r, 0.0f, 200.0f) : 0.0f);
        o.F(0xb8) = me.F(0xb8) + range * cosf(brg);
        for (int k = 0; k < 3; k++) {
            me.F(0xf4 + 4 * k) = Uni(r, -8.0f, 8.0f);
            o.F(0xf4 + 4 * k) = k == 1 ? Uni(r, -1.0f, 1.0f) : Uni(r, kind == 2 ? -90.0f : -9.0f, kind == 2 ? 90.0f : 9.0f);
        }
        Buf *bx[2] = { &me, &o };
        for (int k = 0; k < 2; k++) {
            float len = Uni(r, 30.0f, 200.0f), beam = Uni(r, 4.0f, 25.0f), lo = -Uni(r, 2.0f, 12.0f),
                  hi = Uni(r, 3.0f, 40.0f);
            Buf &b = *bx[k];
            b.F(0x10c) = -beam * 0.5f; b.F(0x110) = lo; b.F(0x114) = -len * 0.5f;
            b.F(0x118) = beam * 0.5f;  b.F(0x11c) = hi; b.F(0x120) = len * 0.5f;
            b.F(0x124) = beam;         b.F(0x128) = hi - lo; b.F(0x12c) = len;
            b.F(0x188) = Uni(r, 0.0f, 8.0f);
            b.F(0x18c) = Uni(r, 0.0f, 20.0f);
            b.F(0x500) = (r.u32() & 7) ? Uni(r, 0.0f, 3000.0f) : 0.0f;     // GetWetArea
            b.F(0x504) = Uni(r, 0.0f, 1.5f);                             // GetLight
            b.F(0x508) = Uni(r, 0.0f, 2.0f);                             // GetNoise
        }
        // ---- the units that may stand between (s_p44980)
        int nOcc = r.range(0, 3);
        for (int k = 0; k < nOcc; k++) {
            Buf &h = occ[k];
            h.Zero(); occObj[k].Zero(); occGeom[k].Zero(); ent[k].Zero();
            h.P(0) = g_unitVtbl;
            h.P(0x2c) = &occObj[k];
            occObj[k].P(0x28) = &occGeom[k];
            occGeom[k].F(0x80) = Uni(r, 0.0f, 5.0f);
            occObj[k].F(0x60) = Uni(r, -0.5f, 0.5f);
            Frame(h, Uni(r, -3.2f, 3.2f), 0.0f);
            float f = Uni(r, 0.05f, 0.95f);
            h.F(0xb0) = me.F(0xb0) + (o.F(0xb0) - me.F(0xb0)) * f + Uni(r, -40.0f, 40.0f);
            h.F(0xb8) = me.F(0xb8) + (o.F(0xb8) - me.F(0xb8)) * f + Uni(r, -40.0f, 40.0f);
            h.F(0x188) = Uni(r, 0.0f, 8.0f);
            h.F(0x18c) = Uni(r, 0.0f, 40.0f);
            ent[k].P(4) = k + 1 < nOcc ? &ent[k + 1] : 0;
            ent[k].P(0xc) = &h;
        }
        ent[nOcc].Zero();                         // me and o are in the list too (skipped by Detect)
        ent[nOcc].P(0xc) = &me;
        ent[nOcc].P(4) = nOcc ? &ent[0] : 0;
        *units = &ent[nOcc];
        // ---- the sensors (obj_Sensor, as Init leaves them: arcs as cosines)
        arm.Zero();
        for (int i = 0; i < 4; i++) {
            Buf &s = sens[i];
            s.Zero();
            if (r.u32() % 5 == 0)
                continue;
            s.I(0xac) = i;
            s.F(0xb0) = (r.u32() & 1) ? 0.0f : Uni(r, 0.0f, 500.0f);
            s.F(0xb4) = Uni(r, 1000.0f, 20000.0f);
            bool under = i >= 2;
            s.F(0xb8) = under ? -Uni(r, 50.0f, 300.0f) : Uni(r, -5.0f, 2.0f);
            s.F(0xbc) = under ? -Uni(r, 0.0f, 5.0f) : Uni(r, 10.0f, 5000.0f);
            float b0 = (r.u32() & 1) ? 0.0f : Uni(r, 0.0f, 90.0f), b1 = (r.u32() & 1) ? 180.0f : Uni(r, 90.0f, 180.0f);
            s.F(0xc0) = cosf(b1 * 0.017453292f);
            s.F(0xc4) = cosf(b0 * 0.017453292f);
            float e0 = (r.u32() & 1) ? 0.0f : Uni(r, 0.0f, 80.0f), e1 = (r.u32() & 1) ? 180.0f : Uni(r, 100.0f, 180.0f);
            s.F(0xc8) = cosf(e1 * 0.017453292f);
            s.F(0xcc) = cosf(e0 * 0.017453292f);
            s.F(0xd0) = (r.u32() & 1) ? 0.0f : Uni(r, 0.0f, 300.0f);
            s.F(0xd4) = (r.u32() & 1) ? 0.0f : Uni(r, 0.001f, 0.6f);
            s.b[0xd8] = (r.u32() % 8) != 0;
            arm.P(0x0c + 4 * i) = &s;
        }
        // ---- the commander, the contact's unit and the contact point
        self.Zero();
        self.P(0x48) = &game;
        self.P(0x84) = &me;
        self.P(0xd8) = &arm;
        u.Zero();
        u.P(0x84) = &o;
        u.I(0xa8) = r.range(0, 6);
        u.D(0xc8) = (r.u32() & 3) ? 0.0 : 100.0;
        p.Zero();
        int held = r.range(0, 2);                 // 0 new, 1 this unit's contact, 2 another unit's point
        if (held) {
            p.P(0x4c) = held == 1 ? (void *)&u : (void *)&game;
            static const int kFl[5] = { 0, 1, 2, 4, 8 };
            p.I(0x18) = (r.u32() & 1) ? kFl[r.u32() % 5] : (int)(r.u32() & 0xf);
            p.F(0x10) = Uni(r, 0.0f, 2000.0f);
            p.F(0x74) = o.F(0xb0) + Uni(r, -300.0f, 300.0f);
            p.F(0x78) = o.F(0xb4);
            p.F(0x7c) = o.F(0xb8) + Uni(r, -300.0f, 300.0f);
        }
        float tt = Uni(r, 0.7f, 1.3f);
        unsigned seed = r.u32();
        g_RandomSeed(seed);
        unsigned draws[6];
        for (int k = 0; k < 6; k++)
            draws[k] = g_Random32();
        g_RandomSeed(seed);
        g_unexpected = 0;
        int fault = CallDetect(detect, self.b, p.b, u.b, tt, ltcg);
        faults += fault != 0;
        seen += (p.I(0x14) & 0xf) != 0;
        dr_i(t, smp);
        dr_f(t, tt);
        dr_i(t, fault);
        dr_i(t, g_unexpected);
        for (int k = 0; k < 4; k++)
            dr_f(t, p.F(0x64 + 4 * k));
        dr_i(t, p.I(0x14));
        dr_b(t, self.b[0xdc] != 0);
        dr_f(t, p.F(0xa0));
        dr_i(t, p.I(0x1c));
        dr_b(t, p.P(0x4c) == &u);
        for (int k = 0; k < 9; k++)
            dr_f(t, p.F(0x74 + 4 * k));
        dr_f(t, p.F(0x98));
        dr_f(t, p.F(0x9c));
        dr_f(t, p.F(0xa4));
        dr_d(t, u.D(0xc8));
        for (int k = 0; k < 6; k++)
            dr_u(t, draws[k]);
        *units = 0;
    }
    dr_close(t);
    printf("%d samples, %d sightings, %d faults\n", n, seen, faults);
    return 0;
}
