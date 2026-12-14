// crewai_crew.cpp - x_crewai: the crew AI's aiming (Mission/CrewAI.cpp): the torpedo officer's target choice
// (CTargetTask::SelectAttackTarget), the deck gun's aim and spread (CGunCrewTask::ComputeDeckGunAim), the AA guns'
// aim error (CGunCrewTask::RandomizeAimError).  The objects are zeroed buffers of the MisFight.h classes with the
// members the functions read; the views CrewAI.cpp defines for itself are written here at the same offsets.
// Compiled with CrewAI.cpp's sh3.exe settings.
#include "MisFight.h"
#include "crewai_tubes.h"

class wpn_SubTorpedoSys;   // Sim/SubTorpedoSys.h
void SetTdcSpreadAngle(float v);                                    // UnitUtils.cpp
int ComputeFiringSolution(wpn_SubTorpedoSys* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float depth, float* gyro, float* gyro2);
float AddAngles(float a, float b);                                  // crewai_extra.cpp (MissionGenerator.cpp's)

// the globals and engine calls the tested functions reach (bound by x_crewai.py with /ALTERNATENAME)
extern "C" {
void* cai_pSH3Commands = 0;         // SH3Commands::s_pSH3Commands (read as SGameUIView)
void* cai_pSubWeapon = 0;           // g_pSubWeapon (SSubTargetingView: the CTDC at +0)
void* cai_pContactList = 0;         // g_pContactList
void* cai_pRadioReports = 0;        // g_pRadioReports
void* cai_pSourceContact = 0;       // g_pSourceContact (MisTDC.cpp)
void* cai_selected = 0;             // the last Selection_Set contact
int cai_sound = -1;                 // the last PlayCrewSound id
void cai_Selection_Set(void* c, int kind, int param) { cai_selected = c; (void)kind; (void)param; }
void __fastcall cai_PlayCrewSound(void* self, void* edx, int id) { (void)self; (void)edx; cai_sound = id; }
}

// sh3.exe's CTDC (MisEvTrigObj.h), only the members CrewAI's view reads: tubes at +2c, the selection at +30
struct CaiTdc { char _a[0x2c]; void* m_pTubes; unsigned m_nSelected; char _b[0xb0 - 0x34]; };
class CTDC;     // (the methods: MisTDC.cpp, called through CrewAI.cpp's own view)

enum { CONTACT_SIZE = 0x120 };
static void cai_d(unsigned char* p, unsigned off, double v) { memcpy(p + off, &v, 8); }
static void cai_i(unsigned char* p, unsigned off, int v) { memcpy(p + off, &v, 4); }

// the aim sweeper of the deck gun's air / surface target cases: finds nothing (the default aim follows)
struct CaiSweeper { virtual void V00() {} virtual void Sweep(void*, void*, void*) {} };

// the same geometry the torpedo officer computes, for the margins of a flip (gyro of each contact)
static float GyroOf(CaiTubes& t, CEarthCoords* own, float heading, unsigned char* c, int side)
{
    double dx = *(double*)(c + 0x40) - own->m_dX, dz = *(double*)(c + 0x48) - own->m_dZ;
    float range = (float)sqrt(dz * dz + dx * dx);
    float a = (float)atan2(dx, dz) * 57.295776f;
    if (a < 0.0f) a += 360.0f;
    float bearing = AddAngles(a, -heading) * 0.017453292f;
    float b = (float)atan2(-dx, -dz) * 57.295776f;
    if (b < 0.0f) b += 360.0f;
    float aob = AddAngles(b, -*(float*)(c + 0x64));
    if (aob > 180.0f) aob -= 360.0f;
    float g0 = 0, g1 = 0;
    int ok = ComputeFiringSolution((wpn_SubTorpedoSys*)t.ts, bearing, range, aob * 0.017453292f,
                                   *(float*)(c + 0x68) * 0.51499933f, 15.44998f, 3.0f, &g0, &g1);
    float g = side == 0 ? g0 : g1;
    if (!(ok & (side == 0 ? 1 : 2)) || range >= CCrewAIConfig::ms_torpedoRange)
        return -1.0f;
    return (float)fabs(g);
}

void RunCrew(int n, void* vft)
{
    CaiTubes t;
    CaiTubesInit(t, vft);
    DrRng r(0xc4e3);
    enum { NC = 6 };
    {   // the torpedo officer's choice: the contact with the smallest gyro angle from the next tube
        unsigned char* tdc = (unsigned char*)calloc(1, 0x100);
        ((CaiTdc*)tdc)->m_pTubes = t.ts;
        void* weapon[4] = { tdc, 0, 0, 0 };
        cai_pSubWeapon = weapon;
        unsigned char* player = (unsigned char*)calloc(1, 0x40);
        unsigned char* view = (unsigned char*)calloc(1, 0x800);
        cai_p(view, 0x7f8, player);
        unsigned char* ui = (unsigned char*)calloc(1, 0x40);
        cai_p(ui, 0x2c, view);
        cai_pSH3Commands = ui;
        unsigned char* sub = (unsigned char*)calloc(1, 0x100);
        unsigned char* unit = (unsigned char*)calloc(1, 0x400);
        cai_p(unit, 0x2c, player);
        cai_p(unit, 0x130, sub);
        void* handler[0x40] = { 0 };
        handler[0x84 / 4] = unit;
        CCrewAI* ai = (CCrewAI*)calloc(1, sizeof(CCrewAI));
        ai->m_target.m_pOwner = ai;
        ai->m_pHandler = (SubCmd*)handler;
        ai->m_nEnemySide = 1;
        unsigned char* cs[NC];
        for (int i = 0; i < NC; i++)
            cs[i] = (unsigned char*)calloc(1, CONTACT_SIZE);
        int rr = 0;
        cai_pRadioReports = &rr;
        DrTable tb = dr_table("crew.SelectAttackTarget",
            "I:tube F:spread D:ox D:oz F:heading F:vx F:vz "
            "D:c0x D:c0z F:c0h F:c0s I:c0m D:c1x D:c1z F:c1h F:c1s I:c1m D:c2x D:c2z F:c2h F:c2s I:c2m "
            "D:c3x D:c3z F:c3h F:c3s I:c3m D:c4x D:c4z F:c4h F:c4s I:c4m D:c5x D:c5z F:c5h F:c5s I:c5m "
            "i:chosen i:sound f:g0 f:g1 f:g2 f:g3 f:g4 f:g5");
        for (int k = 0; k < n * 5; k++) {
            int tube = r.range(0, CAI_NTUBES - 1);
            ((CaiTdc*)tdc)->m_nSelected = 1u << tube;
            float sp = (r.u32() & 1) ? 0.0f : 0.34906584f;
            double ox = dr_grid(r, -1000000.0, 1000000.0, 4), oz = dr_grid(r, -1000000.0, 1000000.0, 4);
            ai->m_pos.m_dX = ox;
            ai->m_pos.m_dZ = oz;
            ai->m_pos.m_fY = 0.0f;
            float heading = dr_gridf(r, 0.0, 360.0);
            cai_f(sub, 0x78, heading);
            float vx = dr_gridf(r, -0.5, 0.5), vz = dr_gridf(r, -6.0, 6.0);
            CaiTubesSet(t, vx, vz, 25.0f, -25.0f);
            int nc = r.range(1, NC);
            dr_i(tb, tube); dr_f(tb, sp); dr_d(tb, ox); dr_d(tb, oz); dr_f(tb, heading); dr_f(tb, vx); dr_f(tb, vz);
            for (int i = 0; i < NC; i++) {
                unsigned char* c = cs[i];
                memset(c, 0, CONTACT_SIZE);
                cai_p(c, 4, i + 1 < nc ? cs[i + 1] : 0);
                double cx = ox + dr_grid(r, -2500.0, 2500.0, 6), cz = oz + dr_grid(r, -2500.0, 2500.0, 6);
                float ch = dr_gridf(r, 0.0, 360.0), cspd = dr_gridf(r, 0.0, 15.0);
                int mode = r.range(0, 7);       // 0: removed, 1: own side, 2: not visual, 3: an aircraft, else a ship
                cai_d(c, 0x40, cx);
                cai_d(c, 0x48, cz);
                cai_f(c, 0x64, ch);
                cai_f(c, 0x68, cspd);
                cai_i(c, 0xf0, 1);
                cai_i(c, 0xfc, mode == 3 ? 300 : (mode & 1 ? 2 : 200));
                cai_i(c, 0x100, mode == 2 ? 0 : 1);
                cai_i(c, 0x108, mode == 1 ? 0 : 1);
                c[0x110] = mode == 0;
                cai_i(c, 0x11c, mode == 4 ? 2 : 1);
                dr_d(tb, cx); dr_d(tb, cz); dr_f(tb, ch); dr_f(tb, cspd); dr_i(tb, i < nc ? mode : -1);
            }
            cai_pContactList = cs[0];
            cai_selected = 0;
            cai_sound = -1;
            dr_fpu_game();
            SetTdcSpreadAngle(sp);
            ai->m_target.SelectAttackTarget();
            int chosen = -1;
            for (int i = 0; i < NC; i++)
                if (cai_selected == cs[i])
                    chosen = i;
            dr_i(tb, chosen); dr_i(tb, cai_sound);
            int side = tube < 4 ? 0 : 1;
            for (int i = 0; i < NC; i++) {
                float g = -2.0f;
                unsigned char* c = cs[i];
                if (i < nc && !c[0x110] && *(int*)(c + 0x108) == 1 && (*(int*)(c + 0x100) & 1) &&
                    *(int*)(c + 0xfc) != 300) {
                    dr_fpu_game();
                    g = GyroOf(t, &ai->m_pos, heading, c, side);
                }
                dr_f(tb, g);
            }
        }
        dr_close(tb);
    }
    {   // the deck gun's aim (ComputeDeckGunAim): the spread along the gun's axis and the elevation
        CGunCrewTask* g = (CGunCrewTask*)calloc(1, sizeof(CGunCrewTask));
        unsigned char* gun = (unsigned char*)calloc(1, 0x200);
        void* gunslot = gun;
        g->m_target2.ref = (sRefTarget**)&gunslot;
        void* noslot = 0;
        g->m_target.ref = (sRefTarget**)&noslot;      // the sweep finds no target
        CaiSweeper* sw = new CaiSweeper;
        int dummy = 0;
        DrTable tb = dr_table("crew.ComputeDeckGunAim",
            "I:seed I:target F:range F:skill F:m00 F:m01 F:m02 F:m10 F:m11 F:m12 F:m20 F:m21 F:m22 F:base F:spread "
            "F:near F:far f:aim0 f:aim1 f:aim2");
        for (int k = 0; k < n * 5; k++) {
            unsigned seed = r.u32();
            int target = r.range(0, 3);
            float range = dr_gridf(r, 100.0, 6000.0), skill = dr_gridf(r, 0.0, 1.0);
            float m[9];
            for (int i = 0; i < 9; i++)
                m[i] = dr_gridf(r, -1.0, 1.0);
            float base = dr_gridf(r, -0.1, 0.1), spread = dr_gridf(r, 0.0, 0.05);
            float nearv = dr_gridf(r, 0.0, 0.5), farv = dr_gridf(r, 0.0, 1.0);
            memcpy(gun + 0x8c, m, 36);
            cai_p(gun, 0x2c, (target & 1) ? &dummy : 0);
            cai_f(gun, 0x180, base);
            cai_f(gun, 0x188, spread);
            cai_f(gun, 0x198, nearv);
            cai_f(gun, 0x1ac, farv);
            g->m_nDeckTarget = 1;
            g->m_deck.m_nTarget = target;
            g->m_fDeckAccuracy = skill;
            g->m_nRangefinder = (int)sw;
            RandomSeed(seed);
            dr_fpu_game();
            g->ComputeDeckGunAim(range);
            dr_i(tb, (int)seed); dr_i(tb, target); dr_f(tb, range); dr_f(tb, skill);
            for (int i = 0; i < 9; i++)
                dr_f(tb, m[i]);
            dr_f(tb, base); dr_f(tb, spread); dr_f(tb, nearv); dr_f(tb, farv);
            dr_f(tb, g->m_fDeckAimX); dr_f(tb, g->m_fDeckAimY); dr_f(tb, g->m_fDeckAimZ);
        }
        dr_close(tb);
        DrTable ta = dr_table("crew.RandomizeAimError", "I:seed F:range F:skill f:e0 f:e1 f:e2");
        for (int k = 0; k < n * 5; k++) {
            unsigned seed = r.u32();
            float range = dr_gridf(r, 100.0, 5000.0), skill = dr_gridf(r, 0.0, 1.0);
            g->m_fAAAccuracy = skill;
            RandomSeed(seed);
            dr_fpu_game();
            g->RandomizeAimError(range);
            dr_i(ta, (int)seed); dr_f(ta, range); dr_f(ta, skill);
            dr_f(ta, g->m_fAAAimX); dr_f(ta, g->m_fAAAimY); dr_f(ta, g->m_fAAAimZ);
        }
        dr_close(ta);
    }
}
