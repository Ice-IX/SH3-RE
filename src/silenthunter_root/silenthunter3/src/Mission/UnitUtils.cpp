// UnitUtils.cpp -- small unit/sim helpers (callers all over sh3.exe). TU name FITTED.
// TU: 0x4b7ef0-0x4b851f, its own object after Logging (sh3.exe: rdata 0x529fb0-0x529fbb, .data 0x53d0c4, .bss 0x5546d0-0x5547cf;
// split from Logging.cpp: Logging's ??_G pair heads its end phase, so these in-place helpers are a second object).
#include "MissionBase.h"
static const float s_minTorpRange = 1.5f; extern const float g_unitUtils529fb4 = 2.3561945f; extern const float g_unitUtils529fb8 = -1000.0f;   // FITTED names (tc2 pass): plain .rdata 0x529fb0/b4/b8 (only the 1.5f is read, 0x4b82e3/0x4b8315)
//------------------------------------------------------------------------------ Unit/sim helpers (callers all over sh3.exe).
#include "../Stability/Stability.h"
//------------------------------------------------------------------------------
float g_fTdcSpreadAngle = 2.3561945f;  // 0x53d0c4

// FUNCTION: SH3 0x004b7ef0
void SetTdcSpreadAngle(float v)
{
    if (v == 0.0f)
        g_fTdcSpreadAngle = 2.3561945f;
    else
        g_fTdcSpreadAngle = v;
}

struct SUnitSim {
    char _a[0x78];
    float m_f78;                // +78
    char _b[0xb4 - 0x7c];
    float m_fB4;                // +b4
    char _c[0x130 - 0xb8];
    SUnitSim* m_pSub;           // +130
    char _d[0x180 - 0x134];
    float m_f180;               // +180
    char _e[0x2a8 - 0x184];
    float m_fSpeedMs;           // +2a8
    char _f[0x2bc - 0x2ac];
    struct SCompNode* m_pComps; // +2bc
    char _g[0x318 - 0x2c0];
    float m_f318;               // +318
    char _h[0x324 - 0x31c];
    int m_n324;                 // +324
    char _i[0x388 - 0x328];
    float m_f388;               // +388
};

class CComponent {
public:
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual void SetState(unsigned int s);      // +70
    char _a[0x130 - 4];
    unsigned int m_nState;      // +130
    int m_nKind;                // +134
};

struct SCompNode {
    char _a[4];
    SCompNode* m_pNext;         // +04
    char _b[4];
    CComponent* m_pComp;        // +0c
};

// FUNCTION: SH3 0x004b7f20
float GetUnitHeading(SUnitSim* u)
{
    if (u->m_pSub)
        return u->m_pSub->m_f78;
    return 0.0f;
}

// Heading of a unit's 3D object, degrees.
struct SObj2c {
    char _a[0x2c];
    struct SObjXf* m_pObj;      // +2c
};
struct SObjXf {
    char _a[0x6c];
    Transform3D m_xf;           // +6c
};

// FUNCTION: SH3 0x004b7f40
float GetObjectHeading(SObj2c* u)
{
    if (!u)
        return 0.0f;
    float dir[3];
    u->m_pObj->m_xf.GetColumn(dir, 2);
    return (3.1415925f - (float)atan2(dir[1], -dir[2])) * 57.295784f;
}

// FUNCTION: SH3 0x004b7f90
float GetSpeedKnots(SUnitSim* u)
{
    if (!u)
        return 0.0f;
    return u->m_fSpeedMs * 1.94175f;
}

// FUNCTION: SH3 0x004b7fb0
float GetValue318(SUnitSim* u)
{
    if (u && u->m_n324)
        return u->m_n324 * u->m_f318;
    return 0.0f;
}

// FUNCTION: SH3 0x004b7fe0
float GetValue388(SUnitSim* u)
{
    if (u && u->m_n324)
        return u->m_n324 * u->m_f388;
    return 0.0f;
}

// FUNCTION: SH3 0x004b8010
float GetUnitDepth(SUnitSim* u)
{
    if (!u)
        return 0.0f;
    return u->m_fB4 - u->m_f180;
}

// Name of the map grid square of a position ("AN 1234"); spaces removed unless raw.
class CMapGrid {
public:
    char* GetName(double x, double z);                      // 0x49f980 (Menu/MapGrid.cpp)
};
extern CMapGrid* g_pMapGrid;                                // 0x53cfa8
char g_szGridName[256];                                     // 0x5546d0

// FUNCTION: SH3 0x004b8030
char* GetGridName(CEarthCoords* pos, bool raw)
{
    g_szGridName[0] = 0;
    float x = (int)pos->m_dX * 8.3333334e-06f;
    float z = (int)pos->m_dZ * 8.3333334e-06f;
    if (g_pMapGrid)
        strcpy(g_szGridName, g_pMapGrid->GetName(x, z));
    if (raw)
        return g_szGridName;
    char tmp[256];
    int n = 0;
    tmp[0] = 0;
    for (int i = 0; i < (int)strlen(g_szGridName); i++) {
        if (g_szGridName[i] != ' ')
            tmp[n++] = g_szGridName[i];
    }
    tmp[n] = 0;
    strcpy(g_szGridName, tmp);
    return g_szGridName;
}

// FUNCTION: SH3 0x004b8120
void SetComponentsFlag0(SUnitSim* u)
{
    if (!u)
        return;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 0)
            c->SetState(c->m_nState | 1);
    }
}

// FUNCTION: SH3 0x004b8160
void ClearComponentsFlag0(SUnitSim* u)
{
    if (!u)
        return;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 0)
            c->SetState(c->m_nState & ~1);
    }
}

// FUNCTION: SH3 0x004b81a0
bool HasDeckGun(SUnitSim* u)
{
    if (!u)
        return false;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 0 && (c->m_nState & 1))
            return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b81e0
void SetComponentsFlag1(SUnitSim* u)
{
    if (!u)
        return;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 1)
            c->SetState(c->m_nState | 1);
    }
}

// FUNCTION: SH3 0x004b8220
void ClearComponentsFlag1(SUnitSim* u)
{
    if (!u)
        return;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 1)
            c->SetState(c->m_nState & ~1);
    }
}

// FUNCTION: SH3 0x004b8260
bool HasAAGun(SUnitSim* u)
{
    if (!u)
        return false;
    for (SCompNode* n = u->m_pComps; n; n = n->m_pNext) {
        CComponent* c = n->m_pComp;
        if (c->m_nKind == 1 && (c->m_nState & 1))
            return true;
    }
    return false;
}

struct SObjRef {
    char _a[0x20];
    sRuntimeInstance* m_pObj;   // +20
};

// FUNCTION: SH3 0x004b82a0
sRuntimeInstance* FindDamageController(SObjRef* r)
{
    return r->m_pObj->FindByID(0xa667529f, 0x7c5c6cff, 0);
}

// The player's tube system (MisEvTrigObj.h's CTubeSystem; this view: the firing-solution fields).
class CTubeSystem {
public:
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual void _v70(); virtual void _v74(); virtual void _v78(); virtual void _v7c();
    virtual void _v80();
    virtual void Solve();                       // +84
    char _a[0x10c - 4];
    float m_fBearing;           // +10c
    float m_fRange;             // +110
    float m_fAoB;               // +114
    float m_fSpeed;             // +118
    float m_fTorpSpeed;         // +11c
    float m_fMinRange;          // +120
    float m_fGyro;              // +124
    float m_fGyro2;             // +128
};

// Computes the gyro angles of the bow/stern solutions; bit 0/1 set when the bow/stern gyro
// is within the spread angle.
// FUNCTION: SH3 0x004b82c0
int ComputeFiringSolution(CTubeSystem* s, float bearing, float range, float aob, float speed,
                          float torpSpeed, float minRange, float* gyro, float* gyro2)
{
    s->m_fBearing = bearing;
    s->m_fRange = range;
    s->m_fAoB = aob;
    s->m_fSpeed = speed;
    s->m_fTorpSpeed = torpSpeed;
    s->m_fMinRange = minRange;
    s->m_fMinRange = s_minTorpRange > minRange ? s_minTorpRange : minRange;
    s->Solve();
    int result = 0;
    *gyro2 = 0.0f;
    *gyro = 0.0f;
    *gyro = s->m_fGyro;
    *gyro2 = s->m_fGyro2;
    if (fabs(*gyro) <= 0.001f)
        *gyro = 0.0f;
    if (fabs(*gyro2) <= 0.001f)
        *gyro2 = 0.0f;
    if (fabs(*gyro) <= g_fTdcSpreadAngle)
        result = 1;
    if (fabs(*gyro2) <= g_fTdcSpreadAngle)
        result |= 2;
    return result;
}

// Seconds from one date/time to another.
// FUNCTION: SH3 0x004b83b0
unsigned long SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to)
{
    __int64 t;
    SystemTimeToFileTime(from, (FILETIME*)&t);
    __int64 start = t;
    SystemTimeToFileTime(to, (FILETIME*)&t);
    t -= start;
    return (long)(t / 10000000);
}

// Index of the step of a 9-entry table that a value falls into (rounded to the nearest).
struct SStepTable {
    char _a[0x84];
    float m_fBase;              // +84
    float m_fSteps[9];          // +88
};

// FUNCTION: SH3 0x004b8400
int FindStep(float v, SStepTable* t)
{
    if (!t)
        return 4;
    int i;
    for (i = 0; i < 9; i++) {
        if (v <= t->m_fSteps[i])
            goto found;
    }
    return i;
found:
    if (t->m_fSteps[i] > (&t->m_fBase)[i] && (v - (&t->m_fBase)[i]) / (t->m_fSteps[i] - (&t->m_fBase)[i]) < 0.5f)
        i--;
    return i;
}

struct SMessageBox {
    char _a[0x83c];
    class CGameInfo* m_pDisplay;    // +83c
};
class CGameInfo {                   // game/gameinfo.h
public:
    void PostLogMessage(const char* text, int cat, struct CGameSimView* sim, int idx, bool setVals, int* vals);   // 0x4efb40
};
struct SGameUI {
    char _a[0x2c];
    SMessageBox* m_pMessages;   // +2c
};
class SH3Commands { public: static SH3Commands* s_pSH3Commands; };  // 0x6307b8 (sh3commands), read as SGameUI
char* __cdecl GetMenuString(int id);   // 0x403ed0 (SH3 Game.cpp; windows.h makes it GetMenuStringA)

inline SMessageBox* GetMessageBox()
{
    return SH3Commands::s_pSH3Commands ? ((SGameUI*)SH3Commands::s_pSH3Commands)->m_pMessages : 0;
}

// FUNCTION: SH3 0x004b8480
SMessageBox* GetGameMessageBox()
{
    return GetMessageBox();
}

// A2-EXE-08: the menu string copied as text, as sprintf would print a string without conversions: a NULL string
// (an id past the table) gives "", and "%%" gives "%"; cut to d[n]
static void StabCopyMsgText(char *d, const char *s, unsigned int n)
{
    unsigned int i = 0;
    if (s)
        for (; i + 1 < n && *s; i++) {
            if (s[0] == '%' && s[1] == '%')
                s++;
            d[i] = *s++;
        }
    d[i] = 0;
}

// FUNCTION: SH3 0x004b8490
void ShowGameMessage(int kind, int id, int arg)
{
    char text[512];
    STAB_RET(!GetMessageBox()) STAB_DO(StabCopyMsgText(text, GetMenuString(id), sizeof text)) STAB_ORIG(sprintf(text, GetMenuString(id)))   // MIS-27: the menu string is text, not a format; no message box: nothing to show; A2-EXE-08: NULL-safe, "%%" printed as "%" as before
    GetMessageBox()->m_pDisplay->PostLogMessage(text, kind, (CGameSimView*)GetMessageBox(), arg, false, 0);
}

struct SUnitPos {
    char _a[0x130];
    CEarthCoords* m_pPos;       // +130
};

// FUNCTION: SH3 0x004b84f0
void GetUnitPosition(void* /*unused*/, SUnitPos* u, CEarthCoords* out)
{
    *out = *u->m_pPos;
}
