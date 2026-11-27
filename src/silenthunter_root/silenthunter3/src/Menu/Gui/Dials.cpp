// Dials.cpp -- sh3.exe 0x4a1080-0x4a29bf (TU boundaries: Menu/TU_MAP.md).
// The gui dials manager (g_pGuiDials, data/menu/cfg/Dials.cfg).  The file name comes from
// the __FILE__ string "../Menu\Gui\Dials.h": the header is reached through /I ../Menu.
// Functions defined in Dials.h are annotated here (sh3match reads annotations from the .cpp).
#include "Gui\Dials.h"
#include "MenuStub.h"
#include <stdio.h>
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 9
class CGame;
extern CGame* g_pGame;                                          // 0x5449b0

CGuiDials* g_pGuiDials;                                         // 0x5543dc

// FUNCTION: SH3 0x004a1080
//   = CGuiDials::Toggle (Gui/Dials.h)
// FUNCTION: SH3 0x004a10d0
//   = CGuiDials::Reset (Gui/Dials.h)
// FUNCTION: SH3 0x004a1160
//   = DialLog (Gui/Dials.h)
// FUNCTION: SH3 0x004a11e0
//   = DialExp (Gui/Dials.h)
// FUNCTION: SH3 0x004a1270
//   = CDial::Init (Gui/Dials.h)
// FUNCTION: SH3 0x004a1370
//   = CDial::GetValue (Gui/Dials.h)
// FUNCTION: SH3 0x004a14a0
//   = CDial::SetAngle (Gui/Dials.h)
// FUNCTION: SH3 0x004a15f0
//   = CDial::SetSounds (Gui/Dials.h)
// FUNCTION: SH3 0x004a1680
//   = CDial::AddSound (Gui/Dials.h)

// Reads section "Dial<index>" of Dials.cfg: Type = slot in the value table (0..63, below), Name, Cmd
// (command names joined by ','), DialVal = needle range (degrees for Circular dials, else pixels),
// RealVal = value range, the flag keys, the menu item ids Dial / CrtVal / NewVal (hex), and the
// click sounds SndList ("n,name,value,name,value...": sound used up to that value) with SndStep (value
// change per click).  The sound names are resolved through the menu event sink (message 0xb24b5d19).
// FUNCTION: SH3 0x004a1790
void CDial::Load(float* values, int index, CIniFile* ini)
{
    char sect[16];
    sprintf(sect, "Dial%d", index);
    int slot = ini->GetPrivateProfileInt(sect, "Type", -1);
    if (slot >= 0 && slot < 64) {
        char* name = ini->GetPrivateProfileStringPtr(sect, "Name", "?");
        int cmd = SH3Commands::GetCommandMask(ini->GetPrivateProfileStringPtr(sect, "Cmd", ""), ',');
        float dialMin, dialMax, realMin, realMax; STAB_DO(dialMin = realMin = 0; dialMax = realMax = 1)   // UI-15: missing DialVal / RealVal
        sscanf(ini->GetPrivateProfileStringPtr(sect, "DialVal", ""), "%f,%f", &dialMin, &dialMax);
        sscanf(ini->GetPrivateProfileStringPtr(sect, "RealVal", ""), "%f,%f", &realMin, &realMax);
        unsigned int flags = 0;
        if (ini->GetPrivateProfileYesNo(sect, "Circular", false))
            flags = DIAL_CIRCULAR;
        if (ini->GetPrivateProfileYesNo(sect, "CmdOnDrag", false))
            flags |= DIAL_CMDONDRAG;
        if (ini->GetPrivateProfileYesNo(sect, "RelativeDrag", false))
            flags |= DIAL_RELATIVEDRAG;
        if (ini->GetPrivateProfileYesNo(sect, "Dynamic", false))
            flags |= DIAL_DYNAMIC;
        float logBase = ini->GetPrivateProfileFloat(sect, "Logarithmic", 0);
        if (logBase > 0.0f)
            flags |= DIAL_LOGARITHMIC;
        unsigned int dial, crt, nw; STAB_DO(dial = crt = nw = 0)   // UI-15: a missing id is no item, not the previous dial's
        char* s;
        s = ini->GetPrivateProfileStringPtr(sect, "Dial", "");
        sscanf(s, "0x%X", &dial);
        s = ini->GetPrivateProfileStringPtr(sect, "CrtVal", "");
        sscanf(s, "0x%X", &crt);
        s = ini->GetPrivateProfileStringPtr(sect, "NewVal", "");
        sscanf(s, "0x%X", &nw);
        m_dial = dial ? ((MenuItem*)g_pGame)->FindByID(dial, 0, false) : 0;
        m_crt = crt ? ((MenuItem*)g_pGame)->FindByID(crt, 0, false) : 0;
        m_new = nw ? ((MenuItem*)g_pGame)->FindByID(nw, 0, false) : 0;
        if (m_crt)
            ((MenuControl*)m_crt)->m_focusable = 0;
        if (m_new)
            ((MenuControl*)m_new)->m_focusable = 0;
        Init(name, &values[slot], cmd, dialMin, dialMax, realMin, realMax, flags, logBase);
        char* p = ini->GetPrivateProfileStringPtr(sect, "SndList", "");
        int n = atoi(p);
        float step = ini->GetPrivateProfileFloat(sect, "SndStep", 1.0f);
        SetSounds(n, step);
        for (int i = 0; i < n; i++) {
            while (*p && *p++ != ',')
                ;
            char snd[128];
            memset(snd, 0, sizeof(snd));
            int k = 0;
            while (*p) {
                if (*p++ == ',')
                    break;
                STAB_DO(if (k >= (int)sizeof(snd) - 1) continue) snd[k++] = p[-1];   // UI-15: snd[128] (the rest of the name is skipped)

            }
            float v = (float)atof(p);
            AddSound(v, g_MenuEventSink ? g_MenuEventSink->Message(0xb24b5d19, (unsigned int)snd, 0) : -1);
        }
    }
}

// Mouse dragging on the dial's hit area: converts the pointer angle/position into a value, moves the
// NewVal needle there and posts the dial's command with the value (float bits as the first parameter);
// while dragging without CmdOnDrag the command is held back until the button is released.
// FUNCTION: SH3 0x004a1b30
void CDial::HandleMouse()
{
    if (!g_MenuFocus_p3 || !m_dial)
        return;
    if (m_dial->ID[0] != g_MenuFocus_p3->ID[0]) {
        if (!g_MenuInput.m_lButton)
            return;
    } else {
        if (!g_MenuInput.HasEvent(3) && !g_MenuInput.m_lButton)
            return;
        int y = g_MenuInput.m_mouseY;
        int x = g_MenuInput.m_mouseX;
        float angle = 0;
        if (m_dial->HitTest(&angle, (float)x, (float)y, 5.0f, true)) {
            int cmd = 0;
            float v = SetAngle(&angle, &cmd, g_MenuInput.m_lButton);
            if (m_new) {
                ((MenuStatBmpArray*)m_new)->m_angle = angle;
                m_new->m_state = 1;
            }
            if (cmd)
                SH3Commands::PostCommand(cmd, *(int*)&v, 0, 0);
            return;
        }
    }
    if (m_new)
        m_new->m_state = 0;
}

// Mission views (MisEvTrigObj.h, MisFight.h, MisUnitsConfig.h, MisContacts.cpp, Logging.cpp)
class CTorpedo {
public:
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);         // +08
    virtual void _v0c(); virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual void _v1c(); virtual void _v20(); virtual void _v24(); virtual void _v28();
    virtual void _v2c(); virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual void _v3c(); virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c(); virtual void _v60(); virtual void _v64(); virtual void _v68();
    virtual void _v6c(); virtual void _v70(); virtual void _v74();
    virtual float GetRunLength();                   // +78
    virtual void _v7c();
    virtual float GetPatternCourse();               // +80
    virtual void _v84();
    virtual float GetLegLength();                   // +88
    virtual void _v8c();
    virtual float GetTurnAngle();                   // +90
    struct SSetting { float m_value; int m_4; };
    struct SPattern { char _00[0x24]; bool m_active; };
    char _04[0xc8 - 4];
    int m_nSetting;                                 // +c8
    SSetting* m_settings;                           // +cc
    char _d0[0xe8 - 0xd0];
    SPattern* m_pattern;                            // +e8
};
class CTDC {
public:
    char _00[0x34];
    bool m_bManualSpeed;        // +34
    char _35[0x70 - 0x35];
    float m_f70;                // +70
    float m_fBearing;           // +74
    float m_fRange;             // +78
    float m_fAoB;               // +7c
    float m_fSpeed;             // +80
    float m_fTorpSpeed;         // +84
    char _88[0x9c - 0x88];
    float m_fFireAngle;         // +9c
    int m_nSolution;            // +a0
    bool m_bLocked;             // +a4
    bool IsTubeSelected(int t);                                 // 0x4b60a0
    int GetFirstTubeNumber();                                   // 0x4b6140
    int GetTubeData0();                                         // 0x4b6180
    float GetF5c();                                             // 0x4b61d0
    bool IsTubeReady(int t);                                    // 0x4b61e0
    bool IsTubeBusy(int t);                                     // 0x4b6230
    bool IsTubeOpen(int t);                                     // 0x4b6280
    int IsSternTube(int t);                                     // 0x4b62a0
    CTorpedo* GetTorpedo(int t);                                // 0x4b6310
    int GetTubeCount();                                         // 0x4b6350
    int CountTorpedoes(int* counts);                            // 0x4b6370
    bool IsWireGuided(int t);                                   // 0x4b6940
};
class CGunTargeting {
public:
    char _00[0x2c];
    float m_2c;                                                 // +2c
    float GetElevation(bool* busy);                             // 0x4bbdf0
};
class CWeaponStations {
public:
    bool IsSelectedWeaponManned();                              // 0x4c04a0
    bool IsAuto();                                              // 0x4c04f0
    int GetTurretAmmo();                                        // 0x4c0570
    float GetSelectedWeaponElevation();                         // 0x4c0580
    float GetTurretBearing();                                   // 0x4c05c0
};
struct CSubTargeting {
    CTDC* m_pTDC;                   // +00
    char _04[0x1c - 4];
    float m_gunRange;               // +1c
    CGunTargeting* m_pGuns;         // +20
    CWeaponStations* m_pStations;   // +24
};
extern CSubTargeting* g_pSubWeapon;                             // 0x5546c4
struct SStepTable;
int FindStep(float v, SStepTable* t);                           // 0x4b8400 (Logging.cpp)
struct sUnitContact;
extern sUnitContact* g_pOwnContact;                             // 0x554698 (MisContacts.cpp)
struct SOwnContactV { char _00[0x114]; SStepTable** m_steps; };
class CGameInfoTorpedo {
public:
    char _00[0x70];
    float m_time;                                               // +70
    float GetTargetRange();                                     // 0x500db0
    float GetTime();                                            // 0x500de0
    static CGameInfoTorpedo* s_current;                         // 0x5fefc8
};

// The game sim object (CGuiDials::m_root) and the player submarine (m_4): this TU's views.
struct SDialsHull { char _00[0x74]; float m_draft; };
struct SDialsOwnV {
    char _00[0x28];
    SDialsHull* m_hull;             // +28
    char _2c[0x38 - 0x2c];
    Transform3D m_world;            // +38 (translation +5c)
};
struct SDialsOriginV { char _00[0x5c]; float m_pos[3]; };
struct SDialsSceneV { char _00[0x2240]; SDialsOriginV* m_origin; };
struct SDialsCareerV { char _00[0x1fea60]; float m_1fea60; };
struct SDialsTerrain {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual float GetHeight(float x, float z);                  // +44
};
struct SDialsSimV {
    char _00[0xc4];
    SDialsSceneV* m_scene;          // +c4
    char _c8[0x2a8 - 0xc8];
    SDialsTerrain m_terrain;        // +2a8
    char _2ac[0x7f8 - 0x2ac];
    SDialsOwnV* m_own;              // +7f8
    char _7fc[0x834 - 0x7fc];
    unsigned short m_hour;          // +834
    unsigned short m_minute;        // +836
    unsigned short m_second;        // +838
    char _83a[0x83c - 0x83a];
    SDialsCareerV* m_career;        // +83c
};
struct SDialsPropV { float m_rpm0; char _04[0x0c - 4]; float m_0c; char _10[0x20 - 0x10]; float m_rpm1; char _24[0x2c - 0x24]; float m_2c; };
struct SDialsSubV {
    char _00[0xa0];
    float m_pitch;                  // +a0
    char _a4[0x2a8 - 0xa4];
    float m_speed;                  // +2a8
    char _2ac[0x2f4 - 0x2ac];
    float m_2f4;                    // +2f4
    char _2f8[0x320 - 0x2f8];
    SDialsPropV* m_props;           // +320
    char _324[0x358 - 0x324];
    double m_358;                   // +358
    double m_360;                   // +360
    char _368[0x390 - 0x368];
    int m_390;                      // +390
    int m_394;                      // +394
    double m_398;                   // +398
    double m_3a0;                   // +3a0
    char _3a8[0x3ac - 0x3a8];
    float* m_3ac;                   // +3ac
    float* m_3b0;                   // +3b0
    char _3b4[0x3dc - 0x3b4];
    float m_3dc;                    // +3dc
    char _3e0[0x408 - 0x3e0];
    float m_408;                    // +408
    char _40c[0x480 - 0x40c];
    float m_480;                    // +480
};
#define DIALS_SIM ((SDialsSimV*)m_root)
#define DIALS_SUB ((SDialsSubV*)m_4)
#define DIALS_EXTRA ((int*)m_extra)

// Per frame: fills the value table the dials (and the game's dials controllers, see Load) read.
// Slots as computed here (names of the game quantities are inferred where the source member is unnamed):
//   0 depth (keel: -(world y + draft) * 10)      1 |speed|          2, 3 shaft speeds (rad/s * 9.549 = rpm)
//   4, 43, 44 engine telegraph step of shaft 0, smoothed (rate 2 * min(dt, 0.5))
//   5, 6, 7 three sub angles in degrees (members +0x2f4 / +0x3dc / +0x408, meaning unattested)
//   8 clock hours, 9 clock minutes (fractional)   10 depth under keel  11 pitch [deg]   12 heading [deg]
//   13 stopwatch seconds within the minute, 14 stopwatch time / 12 (stopwatch time m_140 in seconds)
//   15 TDC manual speed flag   16 torpedo speed   17, 18 selected torpedo setting value / index
//   19 torpedo pattern active  20..23 pattern torpedo run length, course (-90 if none), leg length, turn angle
//   24 TDC bearing, 25 its units digit   26 range   27 angle on bow   28 target speed
//   29 TDC fire angle, 30 its units digit   31 first tube number   32 tube data   33 TDC +0x5c in degrees
//   34..38, 35, 39, 42 sub/career/TDC quantities without attested names (36 = mean of 37 and 38)
//   40, 41 copies of 13 / 14, replaced by the tracked torpedo's run time when one is followed
//   45 gun range, counting up at 300 per second to the set range (a negative range restarts it), 46 its
//      last two digits   47 gun elevation, following the guns at up to 90 deg/s   63 guns +0x2c
//   48..53 torpedo tube doors open   54 selected weapon elevation   55 weapon not manned   56 not on auto
//   57 turret ammo   58..61 turret bearing digits (units .. thousands)   62 always 0
// m_extra (as ints): 0..5 tube state (2 ready, 1 loading or reloads left, 0 empty), 6 wire-guided tube
// with automatic speed, 7 / 8 sub states +0x390 / +0x394 == 2, 9 / 10 slot 37 / 38 below 0.2,
// 11 TDC lock (1 locked, 2 not).  The tube selection test never fires (`sel` starts at -1), so slot 6
// tests tube -1 -- the original code behaves the same way.
// FUNCTION: SH3 0x004a1c40
void CGuiDials::Action(float dt)
{
    SDialsOwnV* own = DIALS_SIM->m_own;
    float* origin = DIALS_SIM->m_scene->m_origin->m_pos;
    float pos[3];
    pos[0] = own->m_world.t[0] + origin[0];
    pos[1] = own->m_world.t[1] + origin[1];
    pos[2] = own->m_world.t[2] + origin[2];
    float dir[3];
    own->m_world.GetColumn(dir, 2);
    dir[1] = 0;
    FastNormalize(dir, dir);
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    CTorpedo* torp = tdc->GetTorpedo(-1);
    CTorpedo* wire = torp && torp->IsKindOf(0xb383d103) ? torp : 0;
    m_140 += m_144 ? dt : 0.0f;
    float step = FindStep(DIALS_SUB->m_props->m_rpm0, g_pOwnContact && ((SOwnContactV*)g_pOwnContact)->m_steps ? *((SOwnContactV*)g_pOwnContact)->m_steps : 0) + 0.5f;
    FindStep(DIALS_SUB->m_props->m_rpm1, g_pOwnContact && ((SOwnContactV*)g_pOwnContact)->m_steps ? *((SOwnContactV*)g_pOwnContact)->m_steps : 0);
    float k = dt > 0.5f ? 0.5f : dt;
    k += k;
    m_values[62] = 0;
    m_values[0] = (pos[1] + own->m_hull->m_draft) * -10.0f;
    m_values[1] = fabsf(DIALS_SUB->m_speed);
    m_values[2] = DIALS_SUB->m_props->m_0c * 9.549297f;
    m_values[3] = DIALS_SUB->m_props->m_2c * 9.549297f;
    m_values[4] = (step - m_values[4]) * k + m_values[4];
    m_values[43] = (step - m_values[43]) * k + m_values[43];
    m_values[44] = (step - m_values[44]) * k + m_values[44];
    m_values[5] = DIALS_SUB->m_2f4 * 57.295784f;
    m_values[6] = DIALS_SUB->m_3dc * 57.295784f;
    m_values[7] = DIALS_SUB->m_408 * 57.295784f;
    m_values[9] = DIALS_SIM->m_second / 60.0f + DIALS_SIM->m_minute;
    m_values[8] = m_values[9] / 60.0f + DIALS_SIM->m_hour;
    m_values[10] = (DIALS_SIM->m_terrain.GetHeight(pos[0], pos[2]) + own->m_hull->m_draft + pos[1]) * -10.0f;
    m_values[11] = !m_4 ? 0.0f : (float)(asin(DIALS_SUB->m_pitch) * 57.295784f);
    m_values[12] = (float)(atan2(dir[0], dir[2]) * -57.295784f);
    m_values[13] = m_140 - (int)(m_140 / 60.0f) * 60;
    m_values[14] = m_140 / 12.0f;
    m_values[15] = tdc->m_bManualSpeed ? 1.0f : 0.0f;
    float spread = tdc->GetF5c();
    m_values[33] = spread * 57.295784f;
    m_values[16] = tdc->m_fTorpSpeed;
    m_values[17] = torp ? torp->m_settings[torp->m_nSetting].m_value : 0.0f;
    m_values[18] = torp ? (float)torp->m_nSetting : 0.0f;
    m_values[19] = torp && torp->m_pattern && torp->m_pattern->m_active ? 1.0f : 0.0f;
    m_values[20] = wire ? wire->GetRunLength() : 0.0f;
    m_values[21] = wire ? wire->GetPatternCourse() : -90.0f;
    m_values[22] = wire ? wire->GetLegLength() : 0.0f;
    m_values[23] = wire ? wire->GetTurnAngle() : 0.0f;
    m_values[24] = tdc->m_fBearing;
    m_values[25] = fabsf(tdc->m_fBearing) - (int)fabsf(tdc->m_fBearing * 0.1f) * 10.0f;
    m_values[26] = tdc->m_fRange;
    m_values[27] = tdc->m_fAoB;
    m_values[28] = tdc->m_fSpeed;
    m_values[29] = tdc->m_fFireAngle;
    m_values[30] = tdc->m_fFireAngle - (int)(tdc->m_fFireAngle * 0.1f) * 10.0f;
    m_values[31] = (float)tdc->GetFirstTubeNumber();
    m_values[32] = (float)tdc->GetTubeData0();
    m_values[35] = DIALS_SUB->m_480 * 1.033227f;
    m_values[34] = (float)(DIALS_SUB->m_360 / DIALS_SUB->m_358);
    m_values[37] = (float)((1.0f - *DIALS_SUB->m_3ac) * (DIALS_SUB->m_3a0 / DIALS_SUB->m_398));
    m_values[38] = (float)((1.0f - *DIALS_SUB->m_3b0) * (DIALS_SUB->m_3a0 / DIALS_SUB->m_398));
    m_values[36] = (m_values[38] + m_values[37]) * 0.5f;
    m_values[39] = DIALS_SIM->m_career->m_1fea60;
    m_values[42] = tdc->m_f70;
    m_values[40] = m_values[13];
    m_values[41] = m_values[14];
    if (CGameInfoTorpedo::s_current) {
        m_144 = false;
        m_140 = CGameInfoTorpedo::s_current->m_time;
        if (CGameInfoTorpedo::s_current->GetTargetRange() > 0.0f) {
            float r = CGameInfoTorpedo::s_current->GetTargetRange();
            float t = CGameInfoTorpedo::s_current->GetTime() + r;
            if (CGameInfoTorpedo::s_current->GetTargetRange() < 60.0f)
                m_values[40] = t - (int)(t / 60.0f) * 60;
            else
                m_values[41] = t / 12.0f;
        }
    }
    if (g_pSubWeapon->m_gunRange <= 0.0f) {
        g_pSubWeapon->m_gunRange = -g_pSubWeapon->m_gunRange;
        m_values[45] = 0;
    }
    m_values[45] = dt * 300.0f + m_values[45];
    if (m_values[45] > g_pSubWeapon->m_gunRange)
        m_values[45] = g_pSubWeapon->m_gunRange;
    m_values[46] = m_values[45] - (int)(m_values[45] * 0.01f) * 100;
    bool busy = false;
    dt *= 90.0f;
    float d = g_pSubWeapon->m_pGuns->GetElevation(&busy) - m_values[47];
    if (fabsf(d) > 180.0f)
        d -= (d < 0.0f ? -1 : 1) * 360;
    d = __max(-dt, __min(dt, d));
    d += m_values[47];
    if (d >= 360.0f)
        d -= 360.0f;
    else if (d < 0.0f)
        d += 360.0f;
    m_values[47] = d;
    m_values[63] = g_pSubWeapon->m_pGuns->m_2c;
    int i;
    for (i = 0; i < tdc->GetTubeCount(); i++)
        m_values[48 + i] = tdc->IsTubeOpen(i) ? 1.0f : 0.0f;
    m_values[54] = g_pSubWeapon->m_pStations->GetSelectedWeaponElevation();
    m_values[55] = g_pSubWeapon->m_pStations->IsSelectedWeaponManned() ? 0.0f : 1.0f;
    m_values[56] = g_pSubWeapon->m_pStations->IsAuto() ? 0.0f : 1.0f;
    m_values[57] = (float)g_pSubWeapon->m_pStations->GetTurretAmmo();
    int bearing = (int)g_pSubWeapon->m_pStations->GetTurretBearing();
    int n = bearing / 10;
    m_values[58] = (float)(bearing - n * 10);
    m_values[59] = (float)(n - n / 10 * 10);
    n = bearing / 100;
    m_values[60] = (float)(n - n / 10 * 10);
    n = __min(9, bearing / 1000);
    m_values[61] = (float)(n - n / 10 * 10);
    int counts[2];
    counts[0] = 0;
    counts[1] = 0;
    tdc->CountTorpedoes(counts);
    int sel = -1;
    for (i = 0; i < tdc->GetTubeCount(); i++) {
        int stern = tdc->IsSternTube(i);
        int st;
        if (tdc->IsTubeReady(i))
            st = 2;
        else if (counts[stern] || tdc->IsTubeBusy(i))
            st = 1;
        else
            st = 0;
        DIALS_EXTRA[i] = st;
        if (sel != -1 && tdc->IsTubeSelected(i))
            sel = i;
    }
    DIALS_EXTRA[6] = !tdc->m_bManualSpeed && tdc->IsWireGuided(sel) ? 1 : 0;
    DIALS_EXTRA[7] = DIALS_SUB->m_390 == 2;
    DIALS_EXTRA[8] = DIALS_SUB->m_394 == 2;
    DIALS_EXTRA[9] = m_values[37] < 0.2f ? 1 : 0;
    DIALS_EXTRA[10] = m_values[38] < 0.2f ? 1 : 0;
    DIALS_EXTRA[11] = !tdc->m_bLocked + 1;
}

// FUNCTION: SH3 0x004a2670
CDial::CDial()
{
    m_name = 0;
    m_value = 0;
    m_cmd = 0;
    m_valMin = 0;
    m_valMax = 1.0f;
    m_flags = DIAL_CIRCULAR;
    m_logBase = 0;
    m_min = 0;
    m_max = DIAL_2PI;
    m_wrap = 0;
    m_dragging = false;
    m_sndStep = 0;
    m_sndMax = 0;
    m_sndCount = 0;
    m_snds = 0;
    m_sndAccum = 0;
    m_lastVal = 0;
    m_lastAngle = 0;
    m_new = 0;
    m_crt = 0;
    m_dial = 0;
}

// Hands the value table to the game's dials controller (class id 0x6479faf4, with the command-name
// lookup), then creates the dials listed in data/menu/cfg/Dials.cfg ([DIALS] DialsNo).
// FUNCTION: SH3 0x004a2780
void CGuiDials::Load()
{
    m_values[4] = 4.0f;
    m_140 = 0;
    m_144 = false;
    IDialsCtl* ctl = (IDialsCtl*)utl::FindCtl(m_root, 0x6479faf4, true);
    if (ctl)
        ctl->SetValues(m_values, SH3Commands::GetCommandID);
    CIniFile ini("data/menu/cfg/Dials.cfg", false);
    m_count = ini.GetPrivateProfileInt("DIALS", "DialsNo", 0);
    if (m_count <= 0)
        m_count = 0;
    else
        m_dials = new CDial[m_count];
    for (int i = 0; i < m_count; i++)
        m_dials[i].Load(m_values, i, &ini);
}

// FUNCTION: SH3 0x004a2870
void CGuiDials::Update(float dt, unsigned int pageID, bool running)
{
    for (int i = 0; i < m_count; i++)
        m_dials[i].Update(pageID, running);
}

// Only for dials on the shown page (the top byte of a menu id is its page): plays the click sound, turns
// (Circular) or slides the CrtVal needle to the value (a Dynamic NewVal needle keeps its offset to it)
// and handles the mouse.
// FUNCTION: SH3 0x004a26c0
void CDial::Update(unsigned int pageID, bool mouse)
{
    if (m_crt && (m_crt->ID[0] & 0xff000000) == pageID) {
        int snd = -1;
        float v = GetValue(&snd);
        if (snd != -1 && g_MenuEventSink)
            g_MenuEventSink->Message(1000, snd, 1);
        if (m_flags & DIAL_CIRCULAR) {
            if ((m_flags & DIAL_DYNAMIC) && m_new)
                ((MenuStatBmpArray*)m_new)->m_angle = v - ((MenuStatBmpArray*)m_crt)->m_angle + ((MenuStatBmpArray*)m_new)->m_angle;
            ((MenuStatBmpArray*)m_crt)->m_angle = v;
        } else
            m_crt->m_y = m_crt->m_h - v;
        if (mouse)
            HandleMouse();
    }
}

// root = the game sim; m_4 = the player sub's sub-object 0x2e7a6593 (found under the sim's +0x7f8).
// The tube-state table m_extra goes to the controller with class id 0xe1eb5228.
// FUNCTION: SH3 0x004a28b0
CGuiDials::CGuiDials(sObject* root)
{
    g_pGuiDials = this;
    int i;
    for (i = 0; i < 64; i++)
        m_values[i] = 0;
    for (i = 0; i < 12; i++)
        m_extra[i] = 0;
    m_root = root;
    sRuntimeInstance* o = *(sRuntimeInstance**)((char*)root + 0x7f8);
    m_4 = !o ? 0 : o->FindSubObjectByID(0, 0x2e7a6593, 0);
    m_dials = 0;
    m_count = 0;
    Load();
    IDialsCtl* ctl = (IDialsCtl*)utl::FindCtl(m_root, 0xe1eb5228, true);
    if (ctl)
        ctl->SetExtra(m_extra);
    m_140 = 0;
    m_144 = false;
}

// FUNCTION: SH3 0x004a2960
CGuiDials::~CGuiDials()
{
    g_pGuiDials = 0;
    delete[] m_dials;
    m_dials = 0;
    m_count = 0;
}

// FITTED (ordering only): CDial::Update is defined after its caller CGuiDials::Update.  Under /Ob2 the
// caller is then compiled after it and behind CGuiDials::Load (which waits one function for the ??_H it
// generates), giving the original order 0x4a26c0, 0x4a2780, 0x4a2870.
