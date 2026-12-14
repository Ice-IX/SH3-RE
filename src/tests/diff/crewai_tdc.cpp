// crewai_tdc.cpp - x_crewai: ComputeFiringSolution (Mission/UnitUtils.cpp) and the CTDC members (Mission/MisTDC.cpp)
// on the build's real SH3Sim torpedo system (crewai_tubes.h).  Compiled with CrewAI.cpp's sh3.exe settings.
#include "MisEvTrigObj.h"
#include "crewai_tubes.h"

void SetTdcSpreadAngle(float v);            // UnitUtils.cpp 0x4b7ef0
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to);   // MisTDC.cpp 0x4b6f10
extern "C" void* cai_pSourceContact;        // g_pSourceContact (bound by x_crewai.py)

// a torpedo of the tube: the virtual functions CTDC calls (IsKindOf, SetSpeedSetting); the rest abort
static float s_speeds[3][2] = { { 30.0f, 12500.0f }, { 40.0f, 7500.0f }, { 44.0f, 5000.0f } };
// a torpedo as CTDC reads it: the layout and slots of SH3Sim's amun_Torpedo (Sim/Torpedo.h: SetBC is slot +70,
// m_fDepth +bc, m_nSpeeds +c4, m_nSpeedSel +c8, m_pSpeeds +cc), test-local so that no SH3Sim constructor is needed (the
// former Mission/Torpedo.h view; the slots the test does not override bind to the harness's aborting stubs)
class CaiTorpView : public sRefTarget
{
public:
    virtual void _v2c(); virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual void _v3c(); virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c(); virtual void _v60(); virtual void _v64(); virtual void _v68();
    virtual void _v6c();
    virtual void SetSpeedSetting(float v);          // +70 (amun_Torpedo::SetBC)
    virtual void _v74(); virtual void _v78(); virtual void _v7c(); virtual void _v80(); virtual void _v84();
    virtual void _v88(); virtual void _v8c(); virtual void _v90(); virtual void _v94();
    char _t28[0xbc - 0x28];
    float m_fSpeed;             // +bc
    char _tc0[0xc4 - 0xc0];
    int m_nSpeeds;              // +c4
    int m_nSpeedSetting;        // +c8
    float* m_pSpeeds;           // +cc pairs {speed, range}
    char _td0[0x124 - 0xd0];
};
class CaiTorp : public CaiTorpView {
public:
    virtual bool IsKindOf(unsigned int id) { return id == 0xb383d103u; }
    virtual void SetSpeedSetting(float v) { m_nSpeedSetting = v >= 2.0f ? 2 : (v >= 1.0f ? 1 : 0); }
};

static float SpreadOf(DrRng& r)
{
    switch (r.range(0, 3)) {
    case 0: return 0.0f;                    // SetTdcSpreadAngle(0): the default 2.3561945 (135 deg)
    case 1: return 0.34906584f;             // 20 deg
    case 2: return 0.17453292f;             // 10 deg
    default: return 0.6981317f;             // 40 deg
    }
}

static const float kKn = 0.51499933f;

void RunTdc(int n, void* vft)
{
    CaiTubes t;
    CaiTubesInit(t, vft);
    DrRng r(0x7dc1);
    {   // ComputeFiringSolution: SH3Sim's solution of both ends, the gyro clamp and the result bits
        DrTable tb = dr_table("tdc.ComputeFiringSolution",
            "F:spread F:bearing F:range F:aob F:speed F:torp F:minr F:vx F:vz F:bow F:stern "
            "i:ret f:gyro f:gyro2 f:runbow f:runstern");
        for (int k = 0; k < n * 5; k++) {
            float sp = SpreadOf(r);
            float bearing = dr_gridf(r, -3.0, 3.0), range = dr_gridf(r, 200.0, 8000.0);
            float aob = dr_gridf(r, -3.0, 3.0), speed = dr_gridf(r, 0.0, 10.0);
            int ts = r.range(0, 3);
            float torp = ts == 0 ? 15.44998f : (ts == 1 ? 20.599974f : (ts == 2 ? 22.6f : dr_gridf(r, 7.0, 24.0)));
            float minr = r.range(0, 1) ? 3.0f : dr_gridf(r, 0.0, 400.0);
            float vx = dr_gridf(r, -1.0, 1.0), vz = dr_gridf(r, -8.0, 8.0);
            float bow = dr_gridf(r, 20.0, 35.0), stern = dr_gridf(r, -35.0, -20.0);
            CaiTubesSet(t, vx, vz, bow, stern);
            float g = 0, g2 = 0;
            dr_fpu_game();
            SetTdcSpreadAngle(sp);
            int ret = ComputeFiringSolution((wpn_SubTorpedoSys*)t.ts, bearing, range, aob, speed, torp, minr, &g, &g2);
            dr_f(tb, sp); dr_f(tb, bearing); dr_f(tb, range); dr_f(tb, aob); dr_f(tb, speed); dr_f(tb, torp);
            dr_f(tb, minr); dr_f(tb, vx); dr_f(tb, vz); dr_f(tb, bow); dr_f(tb, stern);
            dr_i(tb, ret); dr_f(tb, g); dr_f(tb, g2); dr_f(tb, cai_getf(t.ts, 0x12c)); dr_f(tb, cai_getf(t.ts, 0x130));
        }
        dr_close(tb);
    }
    {   // the CTDC: setters, the solution in degrees, the observation, the lock, the envelope
        CaiTorp* torp = new CaiTorp;
        memset((char*)torp + 4, 0, sizeof(CaiTorp) - 4);
        torp->m_nSpeeds = 3;
        torp->m_pSpeeds = &s_speeds[0][0];
        cai_pSourceContact = torp;          // any non-null contact
        DrTable tb = dr_table("tdc.CTDC members",
            "I:tube F:spread F:tsset F:findspd F:range F:speed F:aob F:bearing F:obsb F:obsr F:obsa F:obss "
            "I:partial I:relative I:lockmode I:wide F:vx F:vz "
            "b:torpset i:spdidx b:setr b:sets b:seta b:setb f:aob1 f:gyro1 f:gyro21 f:fire1 i:sol1 f:run1 f:run21 "
            "b:obsset f:bearing2 f:aob2 f:range2 f:gyro2 f:gyro22 f:fire2 i:sol2 "
            "b:locked f:aob3 f:fire3 i:sol3 b:env f:tspd f:trun");
        for (int k = 0; k < n * 2; k++) {
            CTDC* c = (CTDC*)calloc(1, sizeof(CTDC));
            int tube = r.range(0, CAI_NTUBES - 1);
            float sp = SpreadOf(r);
            float tsset = (float)r.range(0, 2), findspd = dr_gridf(r, 20.0, 50.0);
            float range = dr_gridf(r, 200.0, 8000.0), speed = dr_gridf(r, 0.0, 20.0);
            float aob = dr_gridf(r, -180.0, 180.0), bearing = dr_gridf(r, 0.0, 360.0);
            float obsb = dr_gridf(r, -30.0, 390.0), obsr = dr_gridf(r, 200.0, 1200.0);
            float obsa = dr_gridf(r, -180.0, 180.0), obss = dr_gridf(r, 0.0, 20.0);
            int partial = r.range(0, 1), relative = r.range(0, 1), lockmode = r.range(0, 2), wide = r.range(0, 1);
            float vx = dr_gridf(r, -1.0, 1.0), vz = dr_gridf(r, -8.0, 8.0);
            if ((r.u32() & 7) == 0)
                *(unsigned*)&obsr = TDC_UNSET;
            if ((r.u32() & 7) == 0)
                *(unsigned*)&obsa = TDC_UNSET;
            CaiTubesSet(t, vx, vz, 25.0f, -25.0f);
            for (int i = 0; i < CAI_NTUBES; i++)
                memcpy(t.tubes + i * CAI_TUBE_SIZE, &torp, 4);
            torp->m_fSpeed = 3.0f;
            torp->m_nSpeedSetting = 0;
            c->m_pTubes = (wpn_SubTorpedoSys*)t.ts;
            c->m_nSelected = 1u << tube;
            c->m_bAuto = true;
            c->m_fRange = 500.0f;
            dr_fpu_game();
            SetTdcSpreadAngle(sp);
            bool torpset = c->SetTorpDepth(tsset, false);
            c->UpdateTorpedoSpeed();
            int spdidx = c->FindSpeedIndex(findspd);
            bool setr = c->SetRange(range, false, false);
            bool sets = c->SetSpeed(speed, false, false);
            bool seta = c->SetAoB(aob, false, false);
            bool setb = c->SetBearing(bearing, true, false);
            dr_i(tb, tube); dr_f(tb, sp); dr_f(tb, tsset); dr_f(tb, findspd); dr_f(tb, range); dr_f(tb, speed);
            dr_f(tb, aob); dr_f(tb, bearing); dr_f(tb, obsb); dr_f(tb, obsr); dr_f(tb, obsa); dr_f(tb, obss);
            dr_i(tb, partial); dr_i(tb, relative); dr_i(tb, lockmode); dr_i(tb, wide); dr_f(tb, vx); dr_f(tb, vz);
            dr_b(tb, torpset); dr_i(tb, spdidx); dr_b(tb, setr); dr_b(tb, sets); dr_b(tb, seta); dr_b(tb, setb);
            dr_f(tb, c->m_fAoB); dr_f(tb, c->m_fGyro); dr_f(tb, c->m_fGyro2); dr_f(tb, c->m_fFireAngle);
            dr_i(tb, c->m_nSolution); dr_f(tb, c->m_fRunTime[0]); dr_f(tb, c->m_fRunTime[1]);
            dr_fpu_game();
            bool obsset = c->SetObsBearing(obsb);
            c->m_fObsRange = obsr;
            c->m_fObsAoB = obsa;
            c->m_fObsSpeed = obss;
            c->ApplyObservation(partial != 0, relative != 0);
            dr_b(tb, obsset); dr_f(tb, c->m_fBearing); dr_f(tb, c->m_fAoB); dr_f(tb, c->m_fRange);
            dr_f(tb, c->m_fGyro); dr_f(tb, c->m_fGyro2); dr_f(tb, c->m_fFireAngle); dr_i(tb, c->m_nSolution);
            dr_fpu_game();
            bool locked = c->SetLock(lockmode);
            dr_b(tb, locked); dr_f(tb, c->m_fAoB); dr_f(tb, c->m_fFireAngle); dr_i(tb, c->m_nSolution);
            dr_fpu_game();
            bool env = c->IsInFiringEnvelope(wide != 0);
            dr_b(tb, env); dr_f(tb, c->m_fTorpDepth); dr_f(tb, c->m_fTorpRunSpeed);
            free(c);
        }
        dr_close(tb);
    }
    {   // RelativeBearing (MisTDC.cpp): atan2 of the map offsets, AddAngles, the wrap
        DrTable tb = dr_table("tdc.RelativeBearing", "D:fx D:fz D:tx D:tz F:heading f:ret");
        CEarthCoords* a = (CEarthCoords*)calloc(1, sizeof(CEarthCoords));
        CEarthCoords* b = (CEarthCoords*)calloc(1, sizeof(CEarthCoords));
        for (int k = 0; k < n * 5; k++) {
            a->m_dX = dr_grid(r, -2000000.0, 2000000.0, 4);
            a->m_dZ = dr_grid(r, -2000000.0, 2000000.0, 4);
            b->m_dX = a->m_dX + dr_grid(r, -20000.0, 20000.0, 8);
            b->m_dZ = a->m_dZ + dr_grid(r, -20000.0, 20000.0, 8);
            float h = dr_gridf(r, 0.0, 360.0);
            dr_fpu_game();
            float v = RelativeBearing(a, h, b);
            dr_d(tb, a->m_dX); dr_d(tb, a->m_dZ); dr_d(tb, b->m_dX); dr_d(tb, b->m_dZ); dr_f(tb, h); dr_f(tb, v);
        }
        dr_close(tb);
    }
}
