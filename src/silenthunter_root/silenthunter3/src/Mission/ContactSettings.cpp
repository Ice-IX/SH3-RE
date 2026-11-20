// ContactSettings.cpp -- the contact classification settings (Data/Cfg/Contacts.cfg, g_ContactSettings 0x554aa0).
// Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.  TU: 0x4c0090-0x4c03ef, rdata 0x52a758-0x52a947,
// .bss 0x554aa0; initializer 0x51b3e0.  Name FITTED (no __FILE__ string).
// Split from MisFight.cpp (pb26): sh3.exe's MisFight .rdata range holds three plain-.rdata runs (cl puts every
// namespace-scope const of an object into one plain .rdata section ahead of its COMDATs): none at the air-strike
// head (0x52a700: its COMDATs, __FILE__ "MisFight.cpp" 0x52a724), -1000.0f at 0x52a758 (unreferenced) before the
// Contacts.cfg strings 0x52a75c-0x52a947 read only by CContactSettings::Load 0x4c0090, and -1000, 3, 30, -1000 at
// 0x52a948-0x52a957 (unreferenced) before the crew-task vftables 0x52a958 and CCrewAIConfig's strings 0x52a9c4.
// The declarations below are MisFight.cpp's (shared).
#include "MisFight.h"
#include "MisNet.h"
#include "MisUnitsDestroyed.h"      // g_AirStrike
extern const float g_cs52a758 = -1000.0f;   // FITTED (fableL7): the object's plain .rdata is one -1000.0f at 0x52a758 that no code reads (in MisContacts.obj and three more it is MisContacts.h's kContactUnknown; this TU has its own views of that header's classes and cannot include it yet)
// Dynamic initializers (placed in the .CRT$XCU block) and the atexit destructor:
// FUNCTION: SH3 0x0051b3e0
CContactSettings g_ContactSettings;                 // 0x554aa0


// Data/Cfg/Contacts.cfg.  [ContactSettings]: display ranges of opportunity / important radio
// contacts (100 / 1000 km; CampaignRadioMessages.cpp ReportUnit), decay times in seconds (important radio 172800 = 2 days,
// opportunity radio 32400 = 9 h, imprecise sensor 600, precise sensor 60; MisContacts.cpp) and the
// group sizes from which a contact counts as single/small/medium/large (0/3/7/13 units).
// [ContactRange]: short/medium/long thresholds in metres (1000/3000/20000).  [ContactSpeeds]:
// per category Merchant/Warship/Air/Convoy four speed thresholds "a,b,c,d" in knots (presumably)
// for the speed classes of the contact display.
// FUNCTION: SH3 0x004c0090
void CContactSettings::Load()
{
    CIniFile ini("Data/Cfg/Contacts.cfg", false);
    m_displayRangeOpportunity = ini.GetPrivateProfileFloat("ContactSettings", "Display Range To Opportunity Radio Contacts", 100.0f);
    m_displayRangeImportant = ini.GetPrivateProfileFloat("ContactSettings", "Display Range To Important Radio Contacts", 1000.0f);
    m_decayImportantRadio = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Important Radio Contacts", 172800);
    m_decayOpportunityRadio = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Opportunity Radio Contacts", 32400);
    m_decayImpreciseSensor = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Imprecise Sensor Contacts", 600);
    m_decayPreciseSensor = ini.GetPrivateProfileInt("ContactSettings", "Decay Time For Precise Sensor Contacts", 60);
    m_minSize[0] = ini.GetPrivateProfileInt("ContactSettings", "Single Contact Min Size", 0);
    m_minSize[1] = ini.GetPrivateProfileInt("ContactSettings", "Small Contact Min Size", 3);
    m_minSize[2] = ini.GetPrivateProfileInt("ContactSettings", "Medium Contact Min Size", 7);
    m_minSize[3] = ini.GetPrivateProfileInt("ContactSettings", "Large Contact Min Size", 13);
    m_range[0] = ini.GetPrivateProfileFloat("ContactRange", "Short", 1000.0f);
    m_range[1] = ini.GetPrivateProfileFloat("ContactRange", "Medium", 3000.0f);
    m_range[2] = ini.GetPrivateProfileFloat("ContactRange", "Long", 20000.0f);

    const char* p;
    int i;
    // Each list is "v0,v1,v2,v3": parse a value, then skip past the next comma.
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Merchant", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[0][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Warship", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[1][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Air", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[2][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
    p = ini.GetPrivateProfileStringPtr("ContactSpeeds", "Convoy", "0.1,8,12,35");
    for (i = 0; i < 4; i++) {
        m_speed[3][i] = (float)atof(p);
        char c;
        do {
            c = *p;
            if (c == 0)
                break;
            p++;
        } while (c != ',');
    }
}

static __forceinline void AirStrikeFoldPin(SAirStrikeState* s, bool b) { if (b) s->m_nAirTimer = 0; }
// FITTED (codegen-recipes item 80): a folded inline with a constant bool argument keeps the constant loops of UpdateAirStrikes rolled, as
// sh3.exe's 3-iteration sideShare loop (0x4bf9e7..0x4bf9fa) with its kept zero stores (0x4bf978..); the call emits no code.




// Once every g_AirStrike.m_nStepsBetweenSessions logic steps: collects the air bases
// (airfields and carriers) in range of the player and the possible targets, then for every
// base/target pair rolls an air strike, posts it to the clients and creates it.


// Spawns an air strike: `planes` aircraft of air group `group` of the base's platform fly from
// 41 km out to the target position and back; the second plane of each pair flies offset.

// Size class 0..3 of a contact by its number of units (Contacts.cfg minimum sizes).
// FUNCTION: SH3 0x004c0320
int CContactSettings::GetSizeClass(int count)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (count < m_minSize[i + 1])
            break;
    }
    return i;
}

// FUNCTION: SH3 0x004c0340
int CContactSettings::GetRangeClass(float range)
{
    for (int i = 0; i < 3; i++) {
        if (range < m_range[i])
            return i;
    }
    return 2;
}

// Speed class 0..4 against one of the four [ContactSpeeds] tables: category 1/2 use the Merchant
// table for types 100-104, Air for 300-306, else Warship; category 0/3 use Convoy.  (The
// table names are Contacts.cfg's; how they pair with unit types is the code's.)
// FUNCTION: SH3 0x004c0370
int CContactSettings::GetSpeedClass(float speed, int category, int unitType)
{
    int table = 1;
    switch (category) {
    case 1:
    case 2:
        if (unitType >= 100 && unitType <= 104)
            table = 0;
        else if (unitType >= 300 && unitType <= 306)
            table = 2;
        break;
    case 0:
    case 3:
        table = 3;
        break;
    }
    int i;
    for (i = 0; i < 4; i++) {
        if (speed < m_speed[table][i])
            break;
    }
    return i;
}





//////////////////////////////////////////////////////////////////////////////
// Crew AI tasks
//////////////////////////////////////////////////////////////////////////////

// The base task's compiler-generated members (shared by identical-code folding with the
// trivial derived ones):


inline void Zero3(float* v) { v[0] = v[1] = v[2] = 0; }




















// The unit's object as seen by the crew AI (CCrewAI::m_pHandler+0x84).
struct SCrewObjNode { char _a[0x20]; sRuntimeInstance* m_pSubObjects; char _b[0xa0 - 0x24]; sRuntimeInstance* m_pParts; };
struct SCrewObj { char _a[0x2c]; SCrewObjNode* m_pNode; };
struct SSideInfo { char _a[0x5c]; int m_nSide; };
struct SSensorRoot { char _a[0x28]; SSideInfo* m_pSide; };
int OppositeSide(int side);         // 0x4bc460 (MissionGenerator.cpp)


// Steering interface of the unit (crew unit +0x84 -> +0x118 handler's +0x84).
struct SHelm {
    virtual void _v00(); virtual void _v04(); virtual void _v08();
    virtual void SetRudder(int mode, float rate, int flags);     // +0c
};
float __cdecl GetSpeedKnots(struct SUnitSim* unit);       // 0x4b7f90 (Logging.cpp)
bool __cdecl IsAngleBetween(float a, float from, float to);           // 0x490890
float __cdecl GetUnitHeading(struct SUnitSim* unit);     // 0x4b7f20 (Logging.cpp: heading of the unit's data, 0 if none)

// Damage model of the player's boat (crew unit object), as read by the attack task.
struct SDamageNode { char _a[0xa4]; float* m_pDamage; };            // +a4
struct SCompartment { char _a[0x10]; SDamageNode* m_pNode; char _b[0x20 - 0x14]; };
struct SDamageUnit {
    char _a[0x2d4];
    SDamageNode* m_pEngines[2];     // +2d4, +2d8
    char _b[0x320 - 0x2dc];
    SCompartment* m_pCompartments;  // +320
    int m_nCompartments;            // +324
    char _c[0x37c - 0x328];
    float** m_ppFlooding;           // +37c
};

// An attack is only ordered while hull, flooding and engines are all below 20% damage.

float __cdecl GetUnitDepth(struct SUnitSim* unit);  // 0x4b8010 (Logging.cpp)
float __cdecl GetMaxSpeedKnots(void* unit);    // 0x4b7fe0 (Logging.cpp)

// Torpedo attack run (orders 0xa8..0xab): dive to periscope depth, build up speed, then
// turn 90/180 degrees to port or starboard and report when the turn is complete.

// Turn the boat to the ordered heading (order 0x9d).



int __cdecl RandomInt(int n);       // 0x417f30
struct SRouteWaypoint : public CEarthCoords {
    char _a[0x28 - 0x20];
    int m_nBranch;                  // +28 alternative next waypoint, -1 = none
    int m_nBranchChance;            // +2c percent
};
struct SRouteUnit : public CEarthCoords {   // the player's CUnit (CWaypointList at +0x20)
    char _a[0x28 - 0x20];
    SRouteWaypoint** m_ppWaypoints; // +28
    int m_nWaypoints;               // +2c
    char _b[0x34 - 0x30];
    int m_nNextWaypoint;            // +34
    char _c[0x78 - 0x38];
    float m_fHeading;               // +78
};
struct SRouteOwner { char _a[0x28]; SRouteUnit* m_pUnit; };

// Navigation along the plotted course while the alert task is in mode 1: advances the
// waypoint and orders the turn towards it.

//////////////////////////////////////////////////////////////////////////////
// Air strikes against the player (state lives in CMisUnitsConfig, MisUnitsConfig.cpp)
//////////////////////////////////////////////////////////////////////////////

class CGameSim;
extern CGameSim* g_pSim;         // 0x554a88 (MisUnitsConfig.cpp)
struct SSimView {                   // the members of CGameSim used here
    char _a[0x7f8];
    sRuntimeInstance* m_pPlayerRoot;    // +7f8
    char _b[0x800 - 0x7fc];
    sObject* m_pPlayerObj;          // +800
    char _c[0x808 - 0x804];
    sObject* m_pCamera;             // +808
};
inline SSimView* SimView() { return (SSimView*)g_pSim; }

struct SAircraftView {              // an aircraft controller (class 0x3880b761)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60();
    virtual float GetVisibility();  // +64
};
struct SAirWatch {
    char _a[0x10];
    SAircraftView* m_pCtl;          // +10
};


struct SAirBaseInfo {
    char _a[0x5c];
    int m_nSide;                    // +5c
};
struct SAirBaseList {
    char _a[0x88];
    SAirBaseInfo* m_pDefault;       // +88
    char _b[0x1b8 - 0x8c];
    SAirBaseInfo* m_pBases[32];     // +1b8
};


// Probability bookkeeping of the air-strike logic (fields of CMisUnitsConfig).
struct SAirStrikeOdds {
    char _a[0x5c];
    float m_fEnemyOdds;             // +5c
    float m_fFriendlyOdds;          // +60
    char _b[0x2c2c - 0x64];
    bool m_bServer;                 // +2c2c

    void OnRadioMessageSent();
    void OnContactReported();
    // 0x4bee10 is CMisUnitsConfig::UpdateAirStrikeOdds (MisFight.h)
};



struct SDetectorView {
    char _a[0x1a4];
    unsigned int m_nDetectFlags;    // +1a4
};


//////////////////////////////////////////////////////////////////////////////
// Weapon stations: per-frame update
//////////////////////////////////////////////////////////////////////////////
struct SUnitDataView { char _a[0x78]; int m_nSpeed; };
struct SRefNode : public sAutoList { sController* m_pCtl; };     // +0c
struct SCtlList : public sController {                           // the unit's sensor controller
    virtual void _v38(); virtual void _v3c(); virtual void _v40();
    virtual sAutoList* GetTargets();                             // +44
};
float GetObjectHeading(struct SObj2c* unit);                // 0x4b7f40 (Logging.cpp)

bool __cdecl IsOrdnanceType(int cls);      // 0x467360
bool IsStaticClass(int cls);            // 0x4b5800 (MisEvTrigObj.cpp)

// Views used by EvaluateTarget (weapon controller and the controllers of the units around).
struct SWeaponArc { float m_fFrom, m_fTo; };
struct SWeaponMount {               // CWeaponCtl as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40();
    virtual void GetTraverse(float* from, float* to, bool* full);   // +44
    virtual void _v48(); virtual void _v4c();
    virtual bool CanFireAt(float bearing);                          // +50
    char _a[0x48 - 0x04];
    unsigned char m_nTargetMask;    // +48 target classes the weapon may engage
    char _b[0x54 - 0x49];
    float m_fMaxRange;              // +54
    float m_fMinElevation;          // +58
    float m_fMaxElevation;          // +5c
    char _c[0x68 - 0x60];
    float m_fBallistic;             // +68
    char _d[0x74 - 0x6c];
    float m_fMuzzleSpeed;           // +74 0 = not ready
    char _e[0x80 - 0x78];
    float m_fElevation;             // +80
    char _f[0x9c - 0x84];
    SWeaponArc* m_pElevArcs;        // +9c
    int m_nElevArcs;                // +a0
    SWeaponArc* m_pBearingArcs;     // +a4
    int m_nBearingArcs;             // +a8
};
struct SShipShape {                 // +2c->+28 of a ship controller: hull extents
    char _a[0x74];
    float m_fTop;                   // +74
    char _b[0x80 - 0x78];
    float m_fBottom;                // +80
};
struct SShipData {                  // +2c of a ship controller
    char _a[0x28];
    SShipShape* m_pShape;           // +28
    char _b[0x60 - 0x2c];
    float m_fDraught;               // +60
    char _c[0x90 - 0x64];
    float m_vPos[3];                // +90
};
struct SDeckObject {                // one of the 6 superstructure parts (+0x4a0)
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64(); virtual void _v68(); virtual void _v6c();
    virtual float GetHeight(int part);                              // +70
};
struct SShipCtl {                   // sController of a ship as seen by EvaluateTarget
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);                         // +08
    char _a[0x2c - 0x04];
    SShipData* m_pData;             // +2c
    char _b[0x94 - 0x30];
    float m_fBeam;                  // +94
    char _c[0xac - 0x98];
    float m_fLength;                // +ac
    float m_vPos[3];                // +b0
    char _d[0x124 - 0xbc];
    float m_fMinCover;              // +124  (lower bound of the cover width: 0x4c08f8)
    char _e[0x12c - 0x128];
    float m_fCoverScale;            // +12c
    struct SContactPos* m_pUnit;    // +130
    char _f[0x188 - 0x134];
    float m_fCoverScale2;           // +188
    float m_fMinCover2;             // +18c  (lower bound, 0x4c0d38)
    char _g[0x4a0 - 0x190];
    SDeckObject* m_pDeck[6];        // +4a0
};
struct SRefNodeEx { char _a[0x04]; SRefNodeEx* m_pNext; char _b[0x0c - 0x08]; SShipCtl* m_pCtl; };
struct STerrainProbe {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual int Intersect(float* from, float len, struct STerrainRay* ray);   // +3c
};
struct STerrainRay {                // Kernel sRayTracingParams (0x28 bytes)
    void* m_pFilter;                // +00
    float m_org[3];                 // +04
    float m_dir[3];                 // +10
    float m_tmin;                   // +1c
    float m_tmax;                   // +20
    void* m_pHit;                   // +24
};
struct SSimTerrain { char _a[0x818]; STerrainProbe* m_pTerrain; };
int __cdecl GetTargetClassGroup(int type);                          // 0x4a5080
bool __cdecl IsAngleOutside(float a, float from, float to);         // 0x490860
bool __cdecl IsLandType(int cls);                          // 0x467340 (types 300-306)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
void __cdecl VecSub(float* out, float* a, float* b);                // 0x449be0
float AddAngles(float a, float b);                                  // 0x4bc400
__forceinline float ClampET(float v, float lo, float hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }   // FITTED stand-in for the inlined Clamp 0x4c0700 (defined after this function here)
// Can weapon `w` engage `unit` (controller `ctl`)?  Checks the target class, range,
// traverse and elevation arcs, the shell's arc against the target's superstructure and
// against any ship in between, and the terrain on the line of fire.  Returns the bearing
// to aim at and the elevation.




//////////////////////////////////////////////////////////////////////////////
// Crew task helpers
//////////////////////////////////////////////////////////////////////////////
struct SUnitPos {                   // unit data (sController+0x130)
    char _a[8];
    double m_dX;                    // +08
    double m_dZ;                    // +10
    float m_fY;                     // +18
};
struct SContactView {               // sUnitContact (MisContacts.h)
    char _a[0x34];
    unsigned long m_time;           // +34
    char _b[0x40 - 0x38];
    double m_dX;                    // +40
    double m_dZ;                    // +48
    float m_fY;                     // +50
};



struct SAimTargetInfo { char _a[8]; int m_nType; };
struct SAimTarget {
    virtual void Refresh();
    char _a[0x10 - 4];
    SAimTargetInfo* m_pInfo;        // +10
    float m_fIntegrity;             // +14
};

// Sweep callbacks used by the gun crews to find a target (return 0 to stop the sweep).


struct SSimSettings { char _a[0x98]; float m_fAAAccuracy; float m_fGunAccuracy; };   // +98, +9c
struct SSimRoot { char _a[0x20]; sRuntimeInstance* m_pRoot; char _b[0x83c - 0x24]; SSimSettings* m_pSettings; };


bool __cdecl HasDeckGun(struct SUnitSim* unit);    // 0x4b81a0
bool __cdecl HasAAGun(struct SUnitSim* unit);      // 0x4b8260


struct SGameView { char _a[0x7f8]; void* m_pPlayer; };
struct SGameUIView { char _a[0x2c]; SGameView* m_pView; };
class SH3Commands { public: static SH3Commands* s_pSH3Commands; };  // 0x6307b8 (sh3commands), read as SGameUIView
void Selection_Set(sUnitContact* c, int kind, int param);   // 0x4b8bf0 (MisSelection.cpp)
struct SContactKind { char _a[0x11c]; int m_kind; };



bool __cdecl IsSubmarineType(int cls);    // 0x4672e0
bool __cdecl IsSurfaceType(int cls);   // 0x467300
bool __cdecl IsWarshipOrSubClass(int cls);   // 0x490900 (types 0-13, 100-104)



struct SDiveAlarm { char _a[0x2c]; int m_bSurfaced; char _b[0x34 - 0x30]; int m_nState; };
struct SAlarmSource { char _a[0x28]; SDiveAlarm* m_pAlarm; };
class CRadioReports { public: void PlayCrewSound(int id); };   // 0x492800 (MisEvTrigObj.h)
extern CRadioReports* g_pRadioReports;                          // 0x55408c
bool SendCommand(int cmd, int a, int b, int c);             // 0x50fa20


//////////////////////////////////////////////////////////////////////////////
// Gun crews: the gun controllers of the unit (sObject+0x2bc list)
//////////////////////////////////////////////////////////////////////////////
struct SGunCtl {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48(); virtual void _v4c();
    virtual void _v50(); virtual void _v54(); virtual void _v58(); virtual void _v5c();
    virtual void _v60(); virtual void _v64();
    virtual bool CanAim(float bearing, float tolerance);   // +68
    virtual void _v6c(); virtual void _v70();
    virtual void SetTarget(float* pos, float* velocity);    // +74
    virtual void SetAimParams(float* params);               // +78
    virtual void SetElevation(float e);                     // +7c
    virtual void SetBearing(float b);                       // +80
    virtual void _v84(); virtual void _v88();
    virtual void SelectAmmo(int type);                      // +8c 0 armour piercing, 1 high explosive
    virtual void SetFuze(float t);                          // +90 AA shell fuze distance
    virtual void Fire(int n, int a, int b, int c);          // +94
    char _a[0xcc - 4];
    float m_fRestElevation;         // +cc
    char _a2[0xd4 - 0xd0];
    float m_fBearingError;          // +d4 radians
    char _b[0xe8 - 0xd8];
    float m_fRestBearing;           // +e8
    char _b2[0xf0 - 0xec];
    float m_fElevationError;        // +f0 radians
    char _c[0x130 - 0xf4];
    unsigned int m_nFlags;          // +130 bit 1: manual
    int m_nType;                    // +134 0 deck gun, 1 AA gun
    char _c2[0x13c - 0x138];
    int m_nAmmoAP;                  // +13c
    char _c3[0x144 - 0x140];
    int m_nAmmoHE;                  // +144
    char _c4[0x16c - 0x148];
    float m_fReload;                // +16c
    char _c5[0x17c - 0x170];
    int m_bReady;                   // +17c
    char _c6[0x184 - 0x180];
    float m_fTraverse;              // +184
    char _d[0x19c - 0x188];
    int m_n19c;                     // +19c
    char _e[0x1cc - 0x1a0];
    float m_aim[6];                 // +1cc
    float m_lead[3];                // +1e4
};
struct SGunNode { char _a[4]; SGunNode* m_pNext; char _b[4]; SGunCtl* m_pGun; };
struct SCrewUnitView {
    char _a[0x130];
    CEarthCoords* m_pPos;           // +130
    char _b[0x2bc - 0x134];
    SGunNode* m_pGuns;              // +2bc
};
inline SCrewUnitView* CrewUnit(CCrewAI* ai) { return (SCrewUnitView*)((void**)ai->m_pHandler)[0x84 / 4]; }


__forceinline void StopGun(SGunCtl* g)
{
    float* aim = g->m_aim;
    aim[5] = 0;
    aim[4] = 0;
    aim[3] = 0;
    aim[2] = 0;
    aim[1] = 0;
    aim[0] = 0;
    float* lead = g->m_lead;
    lead[2] = 0;
    lead[1] = 0;
    lead[0] = 0;
    if (!(g->m_nFlags & 2)) {
        g->SetBearing(g->m_fRestBearing);
        g->SetElevation(g->m_fRestElevation);
        g->m_n19c = 0;
    }
}

// Uniform random value in [lo, hi] (hi if the range is empty).
__forceinline float RandomBetween(float lo, float hi)
{
    if (lo >= hi)                   // operand order as RandomFloat 0x417ee0 (same test)
        return hi;
    double r = Random32() * 2.3283064365386963e-10;
    return (float)(r * (hi - lo) + lo);
}

// Aim error of the AA guns: grows with the range and with the crew's inaccuracy.



struct SWeaponState {               // SWeaponSystem tail
    char _a[0x204];
    float m_fCrew[10];              // +204
    float m_fReady[10];             // +22c
};
struct SWeaponCtlView { char _a[0x48]; int m_nKind; char _b[0x70 - 0x4c]; float m_fManTime; };



float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
struct SContactPos { char _a[0x38]; CEarthCoords m_pos; char _b[0x64 - 0x58]; float m_fHeading; };

__forceinline bool AnyGunCanAim(SGunNode* n, int type, float bearing)
{
    for (; n; n = n->m_pNext) {
        SGunCtl* g = n->m_pGun;
        if (g->m_nType == type && g->CanAim(bearing, 0.17453292f))
            return true;
    }
    return false;
}

// sUnitContact members used by the gun-sight target selection (MisContacts.h).
struct SSightContact {
    char _a[4];
    SSightContact* m_pNext;         // +04
    char _b[0x38 - 0x08];
    CEarthCoords m_pos;             // +38 newest sample
    char _c[0x64 - 0x58];
    float m_fHeading;               // +64
    char _d[0xf0 - 0x68];
    int m_nSamples;                 // +f0
    char _e[0xfc - 0xf4];
    int m_type;                     // +fc
    unsigned int m_flags;           // +100
    char _f[0x108 - 0x104];
    int m_side;                     // +108
    char _g[0x110 - 0x10c];
    bool m_bRemoved;                // +110
    char _h[0x11c - 0x111];
    int m_kind;                     // +11c
};
extern SSightContact* g_pContactList;                       // 0x554694
bool __cdecl IsSeaUnitClass(int cls);                       // 0x490920: warship, submarine or merchant
float RelativeBearing(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x4b6f10 (MisEvTrigObj.cpp)

// The deck gun crew picks the enemy ship that the gun can bear on, closest to beam-on.
// FITTED helper (tenth sweep): SelectTargetInSights' body after the player test, with the owner as a parameter (see 0x4c2ab0 below)
static __forceinline void SelectInSights(CGunCrewTask* t, CCrewAI* own, SCrewUnitView* unit)
{
    SSightContact* best = 0;
    float bestAngle = 3.4028235e38f;
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: cl knows it cannot alias pos, so one vptr store after the loads (sh3.exe 0x4c2aea..0x4c2b27)
    GetUnitHeading((SUnitSim*)unit);
    SSightContact* c = g_pContactList;
    if (c) {
        for (; c; c = c->m_pNext) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            CCrewAI* ai = t->m_pOwner; if (c->m_side != ai->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            if ((float)pos.DistanceTo(c->m_pos) >= CCrewAIConfig::ms_deckGunsRange)   // FITTED cast: sh3.exe 0x4c2bc6 fcomp [range] on the call result
                continue;
            SCrewUnitView* u = CrewUnit(ai);
            if (!u)
                continue;
            float b = BearingTo(u->m_pPos, GetUnitHeading((SUnitSim*)u), &c->m_pos);
            b *= 0.017453292f;
            if (AnyGunCanAim(u->m_pGuns, 0, b)) {
                float off = (float)fabs(90.0f - (float)fabs(RelativeBearing(&c->m_pos, c->m_fHeading, &pos)));
                if (off < bestAngle) {
                    bestAngle = off;
                    best = c;
                }
            }
        }
        if (best) {
            Selection_Set((sUnitContact*)best, 3, 0);
            g_pRadioReports->PlayCrewSound(1);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(3);
}


// Unit object of a contact's tracked unit (sUnitContact::m_pUnit -> +04 -> +f8), for the
// gun crews' sAutoPointer.
struct SContactUnitRef { char _a[4]; struct SContactUnitObj* m_pObj; };
struct SContactUnitObj { char _a[0xf8]; sRefTarget* m_pTarget; };
struct SGunContact {
    char _a[0x34];
    unsigned long m_time;           // +34
    char _b[0xf4 - 0x38];
    SContactUnitRef* m_pUnit;       // +f4
    char _c[0x110 - 0xf8];
    bool m_bRemoved;                // +110
};
#include "GunTargets.h"   // g_pDeckTarget 0x5547f4 / g_pAAGunTarget 0x5547f8 (MisSelection.cpp: the contacts selected for the guns)
inline sRefTarget* ContactTarget(SGunContact* c)
{
    sRefTarget* t = 0;
    SContactUnitRef* r = c->m_pUnit;
    if (r && r->m_pObj)
        t = r->m_pObj->m_pTarget;
    return t;
}


// g_pAAGunTarget 0x5547f8: GunTargets.h (MisSelection.cpp: contact selected for the AA guns)
extern int g_nAAGunFireAtWill;          // 0x554800 (MisSelection.cpp)
bool __cdecl IsLandType(int cls);                  // 0x467340 (types 300-306)
bool __cdecl IsBowAspect(CEarthCoords* pos, float* heading, CEarthCoords* viewer, float limit);   // 0x490a70
bool CanAAGunsAim(SContactView* c, CGunCrewTask* t);
bool IsAircraftApproaching(SContactPos* c, CGunCrewTask* t);




extern int g_nDeckGunFireAtWill;         // 0x5547fc (MisSelection.cpp)
float __cdecl RandomFloat(float lo, float hi);                          // 0x417ee0
// Newest report of a contact (MisContacts.h ContactSample; GetRenderPos at 0x4b26b0).
struct ContactSample {
    char _a[0x10];
    double m_dX;                    // +10 (contact +40)
    double m_dZ;                    // +18
    float m_fY;                     // +20
    char _b[0x28 - 0x24];
    float m_dir[3];                 // +28 (contact +58)
    char _c[0x40 - 0x34];
    void GetRenderPos(float* out);
};
struct SGunTargetContact {
    char _a[0x30];
    ContactSample m_sample;         // +30
    char _b[0xfc - 0x70];
    int m_type;                     // +fc
};


// Aim point of the target sub-object and its speed (vtable of SAimTarget::m_pInfo).
struct SAimInfoV {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual float* GetAimPoint();               // +1c
    virtual float GetSpeed(int mode);           // +20
};
struct SAimSweeper { virtual void _v00(); virtual void Sweep(void* list, void* cb, void* ctx); };
struct SDeckGunObj {
    char _a[0x2c];
    void* m_pTargets;               // +2c
    char _b[0x8c - 0x30];
    Transform3D m_xform;            // +8c
    char _c[0x180 - 0x8c - sizeof(Transform3D)];
    float m_fElevBase;              // +180
    char _d[0x188 - 0x184];
    float m_fSpread;                // +188
    char _e[0x198 - 0x18c];
    float m_fElevNear;              // +198
    char _f[0x1ac - 0x19c];
    float m_fElevFar;               // +1ac
};
void __cdecl VecTransform(float* out, void* xform, float* in);    // 0x44c080
void __cdecl VecSub(float* out, float* a, float* b);               // 0x449be0
void __cdecl VecScale(float* out, float* in, float s);             // 0x449c40
static __forceinline bool AimDeckGunAtTarget(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((SGunTargetContact*)task->m_n08)->m_sample.GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = task->m_f3c - info->GetSpeed(1) * range * 10.0f; return true; } static __forceinline bool AimDeckGunAtTarget1(CGunCrewTask* task, void* list, void* cb, float* aim, float& range, float& v) { if (!list || !task->m_nac) return false; ((SAimSweeper*)task->m_nac)->Sweep(list, cb, task); if (!task->m_target.Get()) return false; float p[3]; float rp[3]; sRefTarget* t = task->m_target.Get(); float* ap = ((SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo)->GetAimPoint(); p[0] = ap[0]; p[1] = ap[1]; p[2] = ap[2]; VecTransform(p, (char*)t + 0x6c, p); ((SGunTargetContact*)task->m_n08)->m_sample.GetRenderPos(rp); VecSub(aim, p, rp); VecScale(aim, aim, 10.0f); SAimInfoV* info = (SAimInfoV*)((SAimTarget*)task->m_pTargetObj)->m_pInfo; range = (float)(RandomFloat(range * 0.2f, range * 0.4f) + 0.7f); v = (float)(task->m_f3c - info->GetSpeed(1) * range * 10.0f); return true; }

// Lead point of a moving target for a projectile flight time t (sh3.exe 0x4a5010).
void __cdecl ComputeLead(float* out, float* pos, float* velocity, float t);
float MaxOf(float a, float b);
inline float FastSqrt(float x)
{
    int i = (*(unsigned int*)&x >> 1) + 0x1fbc4b00;   // unsigned shift: sh3.exe 0x4c3ad4 shr eax,1
    return *(float*)&i;
}


// The torpedo-room/gun target the crew is working on (CSubTargeting+0x20 -> +0x1c).
struct SCrewTargetSlot { char _a[0x1c]; SGunContact* m_pTarget; };
struct SCrewTargetContact { char _a[0x38]; CEarthCoords m_pos; };
bool IsRecentContact(SContactView* c, CCrewTask* t);
struct SStationCtl {             // weapon controller seen by the torpedo-room orders
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38(); virtual void _v3c();
    virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void SetAngle(float a);   // +4c
    char _a[0x48 - 4];
    int m_nKind;                      // +48 8: torpedo tube
    char _b[0x74 - 0x4c];
    float m_fOffset;                  // +74
};


// Torpedo targeting view of g_pSubTargeting (MisContacts.cpp CSubTargeting / MisEvTrigObj.h CTDC).
class CTubeSystem;   // MisEvTrigObj.h (0x4b82c0 takes the TDC's tube system)
class CTDC {
public:
    int GetNextTube(int t);             // 0x4b60c0
    int IsSternTube(int t);             // 0x4b62a0
    char _a[0x2c];
    CTubeSystem* m_pTubes;              // +2c
};
struct SSubTargetingView { CTDC* m_pTDC; };
int ComputeFiringSolution(CTubeSystem* tubes, float bearing, float range, float aob, float speed,
                          float torpSpeed, float minRange, float* gyro, float* gyro2);   // 0x4b82c0
struct SAttackContact {
    char _a[4];
    SAttackContact* m_pNext;        // +04
    char _b[0x38 - 0x08];
    CEarthCoords m_pos;             // +38
    char _c[0x64 - 0x58];
    float m_fHeading;               // +64
    float m_fSpeed;                 // +68
    char _d[0xf0 - 0x6c];
    int m_nSamples;                 // +f0
    char _e[0xfc - 0xf4];
    int m_type;                     // +fc
    unsigned int m_flags;           // +100
    char _f[0x108 - 0x104];
    int m_side;                     // +108
    char _g[0x110 - 0x10c];
    bool m_bRemoved;                // +110
    char _h[0x11c - 0x111];
    int m_kind;                     // +11c
};

// The torpedo officer picks the contact needing the smallest gyro angle from the next tube.
static __forceinline void SelectAttack(CTargetTask* t, CCrewAI* own, int side, SAttackContact*& best, float& bestGyro)   // FITTED helper (tenth sweep): the loop with the owner as a parameter
{
    CEarthCoords pos(own->m_pos);   // copied from a parameter's member: one vptr store after the loads (sh3.exe 0x4c4570..0x4c453d)
    float heading = GetUnitHeading((SUnitSim*)((void**)own->m_pHandler)[0x84 / 4]);
    SAttackContact* c = (SAttackContact*)g_pContactList;
    if (c) {
        for (; c; c = c->m_pNext) {
            if (c->m_bRemoved || (c->m_kind != 1 && c->m_kind != 2) || !(c->m_flags & 1))
                continue;
            if (c->m_side != t->m_pOwner->m_n124 || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            float range = (float)pos.DistanceTo(c->m_pos);
            if (range >= CCrewAIConfig::ms_torpedoRange)
                continue;
            float bearing = BearingTo(&pos, heading, &c->m_pos); bearing = (float)(bearing * 0.017453292f);   // FITTED: the split (float) puts the fmul after the m_fHeading load (sh3.exe 0x4c460e)
            float aob = RelativeBearing(&c->m_pos, c->m_fHeading, &pos);
            float gyro0, gyro1;   // scalars, not an array: an array of two made cl 8-align the frame (sh3.exe has no and esp,-8)
            int ok = ComputeFiringSolution(((SSubTargetingView*)g_pSubWeapon)->m_pTDC->m_pTubes, bearing, range,
                                           aob * 0.017453292f, c->m_fSpeed * 0.51499933f, 15.44998f, 3.0f,
                                           &gyro0, &gyro1);
            float g;
            if (side == 0) {
                if (!(ok & 1))
                    continue;
                g = gyro0;
            } else if (side == 1) {
                if (!(ok & 2))
                    continue;
                g = gyro1;
            } else {
                continue;
            }
            g = (float)fabs(g);
            if (g < bestGyro) {
                bestGyro = g;
                best = c;
            }
        }
        if (best) {
            Selection_Set((sUnitContact*)best, 2, 0);
            g_pRadioReports->PlayCrewSound(0);
            return;
        }
    }
    g_pRadioReports->PlayCrewSound(2);
}

// (Weapon-station helpers; moved here from the top of the file to make room for the
//  air-strike functions, whose __LINE__s are fixed.)


















// All functions of the range are written.
// Written as first drafts (STUB): 0x4bf4d0 UpdateAirStrikes (EngAlloc line 244 exact;
// frame 0x10 larger), 0x4c07a0 EvaluateTarget (flow and calls only), 0x4bee70 CreateAirStrike (EngAlloc line 299 exact; the
// offset/heading math still differs in register use), 0x4c1990 ComputeDeckGunAim (sh3.exe keeps
// the two identical target-sweep blocks; cl tail-merges them; logic verified, eleventh sweep).
// (0x4c3880 AAGunFire matches since the eleventh sweep.)
