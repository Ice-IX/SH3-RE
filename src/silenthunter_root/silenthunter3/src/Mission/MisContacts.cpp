#define KERNEL_DEFER_OPERATORS  // FITTED (emission order, item 105): operators below, ??3 deferred. MisContacts.cpp -- sensor contacts of the player's side.
#define MSGNET_CREATOR_GETCREATOR_FIRST  // FITTED: IMessageNet.h opt-in (emission order only)
#define MISCONTACTS_ORDER(x) x  // FITTED opt-in (MisContacts.h, emission order only). Every sensor report (own sensors, radio reports from other units, the player's own unit)
inline void MC_L1(); inline void MC_L2(); inline void MC_L3(); inline void MC_L4(); inline void MC_L5(); inline void MC_L6(); inline void MC_L7(); inline void MC_L8();  // becomes an sUnitContact, a network-replicated object kept in g_pContactList and owned by
#define MISCONTACTS_OOL(x) ;  // FITTED opt-in (MisContacts.h). the CContactsManager controller.  The player's targeting helper (CSubTargeting, g_pSubWeapon, 0x4b3f80-0x4b51ff) is MisTargeting.cpp (pb26 split; its lines here are `//` pads: __LINE__ users).
#include "../Stability/Stability.h"
STAB_SWITCH(FixContactRangeNoise, 0)   // A3-G2-16
#include "MisContacts.h"
#include "PlatformsInfo.h"
#include <float.h>

struct SGameTime {
    char _a[0x20];
};
struct CRenderCamera {
    char _a[0x5c];
    float m_origin[3];              // +5c
};
struct CRenderer {
    char _a[0x2240];
    CRenderCamera* m_pCamera;       // +2240
};
// The game/simulation singleton (0x554a88, defined in MisUnitsConfig.cpp as a class);
// only the members used here.
class CGameSim {
public:
    char _a[0xc4];
    CRenderer* m_pRenderer;         // +0c4
    char _b[0x82c - 0xc8];
    SGameTime m_time;               // +82c current mission time
    bool IsInRange(struct sObject* obj, bool career);   // 0x4d7670 (game/scene.cpp)
};
struct SOwner {
    char _a[8];
    unsigned short m_id0;           // +08
    unsigned short m_id1;           // +0a
};
struct SUnitDesc {
    char _a[8];
    char* m_szClass;                // +08
};

extern CGameSim* g_pSim;                                 // 0x554a88
extern struct _SYSTEMTIME g_StartDate;                        // 0x554a8c
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0
void __cdecl Selection_OnContactRemoved(sUnitContact* c);   // 0x4b8650 (MisSelection.cpp)
int __cdecl GetUnitCategory(int type);                      // 0x47b6b0
// (distances: sh3.exe's CEarthCoords::FastDistanceTo, 0x4ab260)

// --- Views of objects owned by other TUs (only the members used here) -------------
class CContactSettings {            // MisFight.cpp, g_ContactSettings (0x554aa0)
public:
    float m_displayRangeOpportunity;   // +00
    float m_displayRangeImportant;     // +04
    int m_minSize[4];                  // +08
    int m_decayImportantRadio;         // +18
    int m_decayOpportunityRadio;       // +1c
    int m_decayImpreciseSensor;        // +20
    int m_decayPreciseSensor;          // +24
    int GetSizeClass(int count);       // 0x4c0320
};
extern CContactSettings g_ContactSettings;

class CCrewAIConfig {               // MisFight.cpp
public:
    static float GetCannonSelectionRange();     // 0x4c1440
    static float GetAAGunsSelectionRange();     // 0x4c1450
};

class CRadioReports {                           // Menu/RadioReports.cpp
public: void AddContact(sUnitContact* c);       // 0x491f70
};
extern CRadioReports* g_pRadioReports;          // 0x55408c (Menu/RadioReports.cpp)

struct SSceneEntry {                // entry of a view's object list
    void* _vt;
    SSceneEntry* m_pNext;           // +04
    char _a[0x0c - 0x08];
    struct SContactObject* m_pObject;   // +0c
};
struct SContactView {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16();
    virtual SSceneEntry* GetEntries();          // +44
    virtual void _v18(); virtual void _v19();
    virtual struct SUnitEntry* GetUnitEntries();    // +50
    char _04[0x2c - 0x04];
    struct SPickObject* m_pOwnObject;           // +2c the player's own 3d object
    char _30[0xf4 - 0x30];
    float m_dir[3];                             // +f4
    char _100[0x130 - 0x100];
    CUnit* m_pOwnUnit;                          // +130
};
struct SContactObject : public sRefTarget {     // a Kernel scene object (sObject)
    char _28[0x2c - 0x28];
    SContactObject* m_pNode2;       // +2c
    char _30[0x494 - 0x30];
    int m_n494;                     // +494
};
struct SViewCtl : public sRuntimeInstance {
    char _18[0x1c - 0x18];
    int m_nView;                    // +1c
};
struct SCamera;
struct SUnitEntry;
struct SPickObject;

class CTDC {                        // MisEvTrigObj.cpp: the torpedo data computer
public:
    char _a[0x34];
    bool m_bManualSpeed;            // +34
    char _b[0xa4 - 0x35];
    bool m_bLocked;                 // +a4
    char _c[0xa8 - 0xa5];
    CTDC(class CTubeSystem* tubes); // 0x4b77d0
    void Destroy();                 // 0x4b6f80, the destructor (a plain member: no ??_G emitted here)
    bool IsInFiringEnvelope(bool part);     // 0x4b6df0
    void Observe(struct STdcContact* own, STdcContact* source, bool aimed, bool fire);   // 0x4b7600 (MisTDC.cpp)
    void ApplyObservation(bool realistic, bool b); bool SetObsBearing(float v); void SetObservedBearing(float v);  // 0x4b6c50; 0x4b6690, 0x4b6c30 (MisEvTrigObj.cpp)
};

class CMisSelection {               // MisSelection.cpp
public:
    int m_n0;
    SContactView* m_pView;          // +04
    CMisSelection(char* view, int a);   // 0x4b8770 (MisSelection.h's signature: one decorated name per address)
    void Destroy();                 // 0x4b87a0, the destructor (see CTDC::Destroy)
    void Update(float a, float b);  // 0x4b8920
    void SelectPart(int part, float a, float b);    // 0x4b8d40
};
extern sAutoList* g_FullSelNodes;   // 0x5547d4
struct SelNode; extern SelNode* g_pAimPoint;   // 0x5547d8 (MisSelection.cpp's type: one decorated name)
extern sUnitContact* g_pHighlighted;    // 0x5547e8
extern sUnitContact* g_pSourceContact;  // 0x5547ec
extern sUnitContact* g_pAimedContact;   // 0x5547f0
extern int g_nSelPart;              // 0x53d0c8
struct SelObject; void Selection_AddObjectTree(sAutoList** list, SelObject* obj, bool onlySelectable);  // 0x4b88d0 (MisSelection.cpp's signature)
void Selection_Set(sUnitContact* c, int kind, int param);                               // 0x4b8bf0

struct CGunTargeting {              // MisUnitsConfig.cpp (0x30 bytes)
    char _a[0x30];
    CGunTargeting(sRuntimeInstance* boat);      // 0x4bbd20
    void Update(float dt);                      // 0x4bc2b0
};
struct CWeaponStations {            // MisFight.cpp (0x34 bytes)
    char _a[0x34];
    CWeaponStations(SContactObject* unit);      // 0x4c03f0
    void Update(float dt);                      // 0x4c11f0
};

float __cdecl RandomFloat(float lo, float hi);                          // 0x417ee0
void __cdecl ShowGameMessage(int channel, int id, int arg);                 // 0x4b8490
bool SendCommand(int cmd, int a, int b, int c);                         // 0x50fa20
bool __cdecl IsInRange(sController* ctl, SContactView* c, float range);         // 0x4c23e0 (CrewAI.cpp)
bool __cdecl CheckGunTarget(sController* unit, sUnitContact* c, int gun, int* result);  // 0x4c2310 (MisFight.cpp; returns bool in al)

// Engine object id table of SimData (CSimData+4).
struct SSimIDTable {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20();
    virtual void* FindUnit(MsgNet::SIDNet id);  // +54
};
struct SSimDataView {
    void* _vt;
    SSimIDTable* m_pIDs;            // +04
};

// Player targeting (one instance, g_pSubWeapon).
struct CSubTargeting {
    CTDC* m_pTDC;                   // +00
    CMisSelection* m_pSelection;    // +04
    void* m_pMission;               // +08
    struct SMissionScene* m_pScene;        // +0c
    float m_fNoiseTimer;            // +10
    float m_fTDCTimer;              // +14
    int m_n18;                      // +18
    float m_n1c;                    // +1c
    CGunTargeting* m_pGuns;         // +20
    CWeaponStations* m_pStations;   // +24

    CSubTargeting(SContactObject* player, SContactObject* scene, void* mission, void* p);
    ~CSubTargeting();
    void Init(SContactObject* player, SContactObject* scene);
    bool LockTDC();
    void UpdateTDC(bool fire);
    CUnit* PickContact(SCamera* cam, bool track, bool normalize);
    sUnitContact* FindContactInView(SCamera* cam, bool normalize);
    bool IsAreaVisible(sUnitContact* c, float range);
    void Update(float dt);
    void* GetSelectionA();
    void* GetSelectionB();
    void SetDepthOffset(float d); void SetObservedBearing(float v); bool SetObsBearing(float v);
};
extern CSubTargeting* g_pSubWeapon;  // 0x5546c4 (MisTargeting.cpp)
extern bool g_bRealismRecognition;   // 0x5546c8 (MisTargeting.cpp)
// (0x5547f0 is g_pAimedContact, declared above)
int GetPlayerContactPlatform(); bool TargetWithDeckGun(sUnitContact* c);
bool TargetWithAAGun(sUnitContact* c);
__declspec(noinline) bool PointInBox(float* box, float* p);
inline void MC_L1(); inline void MC_L2(); inline void MC_L3(); inline void MC_L4(); inline void MC_L5(); inline void MC_L6(); KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); } inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); } inline void __cdecl operator delete(void *p) { EngFree(p); MC_L2(); }   // FITTED (emission order): the late chain (no code), defined on the last line; codegen-recipes items 104/105/108
sUnitContact* g_pContactList;           // 0x554694
sUnitContact* g_pOwnContact;         // 0x554698
sUnitContact* g_pSelectedContact;       // 0x55469c
CContactsManager* g_pContactsMgr;       // 0x5546a0
char g_ContactName[32];                 /* 0x5546a4 */ struct SContactFlagName { int flag; char* name; }; SContactFlagName g_ContactFlagNames[] = { { 1, "V" }, { 2, "R" }, { 4, "S" }, { 8, "H" }, { 0x10, "W" }, { 0x20, "D" }, { 0x40, "M" } }; const float kContactTimerStep = 7.13f;   /* 0x529c7c: seconds between two sweeps of the contact list (CContactsManager::Action) */   // 0x53d088: {flag, letter} table no code reads; its "D".."R" literals 0x529c80-0x529c93 head this object's .rdata (initializer literals come first, newest first); "V" 0x520a88 and "M" 0x51e51c are earlier objects' copies
namespace MsgNet { template <> IObjectCreator *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::GetCreator/**/(); template <> char const *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::GetName/**/(); template <> inline void TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::operator delete(void *p) { EngFree(p); } }  // FITTED (emission order, codegen-recipes item 107): specialisations declared here, defined at 0x4b2710/0x4b2720
// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:
// FUNCTION: SH3 0x0051b3c0
// FUNCTION: SH3 0x0051ca30
MsgNet::TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE> sUnitContact::s_creator;

inline float* GetRenderOrigin()
{
    return g_pSim->m_pRenderer->m_pCamera->m_origin;
}

// Position of a sample relative to the camera origin, in render units (1/10 m).
// FUNCTION: SH3 0x004b26b0
void ContactSample::GetRenderPos(float* out)
{
    float* origin = GetRenderOrigin();
    out[0] = (float)(m_pos.m_dX * 0.1f - origin[0]);
    out[1] = m_pos.m_fY * 0.1f - origin[1];
    out[2] = (float)(m_pos.m_dZ * 0.1f - origin[2]);
}

// FUNCTION: SH3 0x004b2700
char* GetEmptyContactName()
{
    g_ContactName[0] = 0;
    return g_ContactName;
}

// FUNCTION: SH3 0x004b2710
namespace MsgNet { template <> inline IObjectCreator *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::GetCreator() { return &sUnitContact::s_creator; } }  // FITTED specialisation (body as IMessageNet.h)
// FUNCTION: SH3 0x004b2720
namespace MsgNet { template <> inline char const *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::GetName() { return "sUnitContact"; } }  // FITTED specialisation (IMessageNet.h returns GetStaticName())

// Contact tracking the given unit, or 0.
inline sUnitContact* LookupContact(SContactUnit* unit)   // not static (FITTED, item 95): cl emits an unreferenced static copy, which fullcheck counts
{
    if (!unit)
        return 0;
    sUnitContact* c = g_pContactList;
    while (c && unit != c->m_pUnit)
        c = (sUnitContact*)c->next;
    return c;
}
// How contacts work (sh3.exe).  Every sensor report of the player's side (own sensors, radio
// reports of other units, the gun sight) goes through CContactsManager::UpdateContact and makes
// or refreshes an sUnitContact in g_pContactList; the own boat is g_pOwnContact
// (UpdatePlayerContact).  A contact keeps its last three samples (position, heading vector,
// speed, range; -1000 = not measured) and the sensor flags of the last report.  Flag letters
// (g_ContactFlagNames): 0x01 V, 0x02 R, 0x04 S, 0x08 H, 0x10 W, 0x20 D, 0x40 M; presumably
// visual, radar, sonar, hydrophone, radar warning, direction finding, radio message (the
// letters are attested, the meanings are not).
// - Lifetime (seconds of mission time, Data/Cfg/Contacts.cfg): V/R = precise-sensor decay,
//   0x04-0x20 = imprecise-sensor decay, M = "opportunity" radio decay for a unit outside types
//   0-13, else "important" radio decay.  Action() deletes expired contacts every 7.13 s.
// - A V report is ignored while a 0x0f report of the contact is younger than 90 s.
// - Imprecise-only reports get a random noise factor in [-0.1, 0.1] (halved for 0x04).
// - Type and side come only from V or M reports; otherwise the type is 0 ("ship") for types
//   0-13 / 200-203 and 100 ("submarine") for the rest.
// - A new V contact within 100 km of the own boat drops time compression (SetTimeCompr
//   event 10); a new sensor/reported contact also does (event 12 for land units, else 11).
// - Contacts are MessageNet objects (type 0xc317): the manager's InstantSave posts them all,
//   HandleMessage links received ones into the list (the own one replaces g_pOwnContact).
// (The blank lines below are padding for the __LINE__ users on lines 312 and 415.)

























// Warship / merchant type ranges; the out-of-line copies fold with PageMuseum.cpp's (0x467300, 0x467320).
inline bool IsWarshipType(int type) { if (type >= 0 && type <= 13) return true; return false; }
inline bool IsMerchantType(int type) { if (type >= 200 && type <= 203) return true; return false; }

// FUNCTION: SH3 0x004b3710
sUnitContact* CContactsManager::UpdateContact(SContactUnit* unit, unsigned long time, CEarthCoords* pos, float* dir,
                                              float speed, float range, unsigned int flags, int type, int side,
                                              int count)
{ MC_L6();
    sUnitContact* c = LookupContact(unit);
    bool created = false;
    if (!c) {
        c = new(__FILE__, __LINE__) sUnitContact(&g_pContactList);
        created = true;
    }
    if (c->m_bRemoved)
        return 0;
    if (!c->m_pSubObj && unit && unit->GetClassID() == 0x20001000 && unit->m_pNode)
        c->m_pSubObj = (SContactHolder*)unit->m_pNode->m_pNode2->m_pRoot->FindByID(0xa667529f, 0x7c5c6cff, 0);
    unsigned int visual = flags & 0x40;     // (misnamed, MIS-74: 0x40 is the radio-message flag)
    if (visual && (c->m_flags & 0xf) && time - c->m_samples[0].m_time < 90)
        return 0;
    if ((flags & 0x3c) && !(flags & 0xffffffc3)) {
        // A3-G2-16 (B, FixContactRangeNoise): the halving for a sonar (0x04) report ran on every report, so the
        // noise of a pinged contact went to 0 within a few reports (the map's bearing line then ends on the true
        // position) until the float underflowed and a new value was drawn.  Fixed: halved once, when drawn.
        if (STAB_FIX(FixContactRangeNoise)) {
            if (c->m_fNoise == 0.0f) {
                c->m_fNoise = RandomFloat(-0.1f, 0.1f);
                if (flags & 4)
                    c->m_fNoise *= 0.5f;
            }
        } else {
        if (c->m_fNoise == 0.0f)
            c->m_fNoise = RandomFloat(-0.1f, 0.1f);
        if (flags & 4)
            c->m_fNoise *= 0.5f;
        }
    } else {
        c->m_fNoise = 0.0f;
    }
    if (c->m_nSamples < 3)
        c->m_nSamples++;
    for (int i = c->m_nSamples - 1; i > 0; i--)
        c->m_samples[i] = c->m_samples[i - 1];
    c->m_samples[0].m_pos = *pos;
    c->m_samples[0].m_dir[0] = dir[0];
    c->m_samples[0].m_dir[1] = dir[1];
    c->m_samples[0].m_dir[2] = dir[2];
    c->m_samples[0].m_time = time;
    c->m_samples[0].m_reporterId = m_pOwner->m_id0;
    c->m_samples[0].m_reporterId2 = m_pOwner->m_id1;
    c->m_samples[0].m_fSpeed = speed;
    c->m_samples[0].m_fRange = range;

    c->m_prevFlags = c->m_flags;
    c->m_flags = flags;
    if (c->m_prevFlags != c->m_flags)
        m_newFlags |= (c->m_prevFlags ^ c->m_flags) & c->m_flags;
    unsigned int identified = flags & 0x41;
    c->m_pUnit = unit;
    if (identified) {
        c->m_type = type;
        c->m_side = side;
    } else {
        c->m_type = (IsWarshipType(type) || IsMerchantType(type)) ? 0 : 100;
    }
    c->m_nSizeClass = g_ContactSettings.GetSizeClass(count);
    if (unit->IsKindOf(0x20001102))
        c->m_kind = CONTACT_FRIENDLY;
    else if (unit->IsKindOf(0x20001001))
        c->m_kind = CONTACT_OWN;
    else if (unit->m_pReporter)
        c->m_kind = CONTACT_SENSOR;
    else
        c->m_kind = CONTACT_REPORTED;
    if (c->m_nSamples == 1 || !c->m_pInfo)
        c->m_pInfo = unit->IsKindOf(0x20001000) ? m_pPlatforms->Find(unit->m_pszClass) : 0;
    unsigned int f = c->m_flags;
    c->m_lifetime = (f & 3) ? g_ContactSettings.m_decayPreciseSensor
                  : (f & 0x3c) ? g_ContactSettings.m_decayImpreciseSensor
                  : ((f & 0x40) && c->m_pUnit && (c->m_type < 0 || c->m_type > 13))
                      ? g_ContactSettings.m_decayOpportunityRadio
                      : g_ContactSettings.m_decayImportantRadio;
    if (!c->m_pDisplayInfo && identified && !g_bRealismRecognition)
        c->m_pDisplayInfo = c->m_pInfo;
    if (created) {
        if (visual && g_pOwnContact) {
            double dx = pos->m_dX - g_pOwnContact->m_samples[0].m_pos.m_dX;
            double dz = pos->m_dZ - g_pOwnContact->m_samples[0].m_pos.m_dZ;
            float dy = pos->m_fY - g_pOwnContact->m_samples[0].m_pos.m_fY;
            if (sqrt(dy * dy + dz * dz + dx * dx) < 100000.0)
                GetTimeComprManager()->SetTimeCompr(10, 1.0f);
        }
        if ((flags & 0x3f) && (c->m_kind == CONTACT_SENSOR || c->m_kind == CONTACT_REPORTED)) {
            if (type >= 300 && type <= 306)
                GetTimeComprManager()->SetTimeCompr(12, 1.0f);
            else
                GetTimeComprManager()->SetTimeCompr(11, 1.0f);
        }
    }
    if (c->m_kind == CONTACT_SENSOR) {
        if (STAB_SEL(!LookupContact(unit->m_pReporter) && unit->m_pReporter->m_pData, !LookupContact(unit->m_pReporter))) {   // MIS-57: no group contact for a leaderless group
            SContactUnitData* d = unit->m_pReporter->m_pData;
            UpdateContact(unit->m_pReporter, time, &d->m_pos, dir, d->m_fSpeed, range, flags, d->m_nType, d->m_nSide,
                          unit->m_pReporter->m_nCount);
        }
    }
    if (created)
        g_pRadioReports->AddContact(c);
    return c;
}








// The player's own unit is a contact too (g_pOwnContact), refreshed every frame.
// FUNCTION: SH3 0x004b3490
sUnitContact* CContactsManager::UpdatePlayerContact(SContactUnit* unit, unsigned long time, CEarthCoords* pos,
                                                    float* dir, float speed, float range, int side)
{ MC_L5();
    if (!g_pOwnContact) {
        sUnitContact* own = new(__FILE__, __LINE__) sUnitContact(&g_pOwnContact);
        g_pOwnContact = own;
        if (unit->GetClassID() == 0x20001000 && unit->m_pNode)
            g_pOwnContact->m_pSubObj = (SContactHolder*)unit->m_pNode->m_pNode2->m_pRoot->FindByID(0xa667529f, 0x7c5c6cff, 0);
    }
    if (g_pOwnContact->m_nSamples < 3)
        g_pOwnContact->m_nSamples++;
    for (int i = g_pOwnContact->m_nSamples - 1; i > 0; i--)
        g_pOwnContact->m_samples[i] = g_pOwnContact->m_samples[i - 1];
    g_pOwnContact->m_samples[0].m_pos = *pos;
    float* d = g_pOwnContact->m_samples[0].m_dir;   // one pointer: sh3.exe 0x4b35bd..0x4b35dd (its dead add eax,0x58 is d)
    d[0] = dir[0];
    d[1] = dir[1]; d[2] = dir[2];
    g_pOwnContact->m_samples[0].m_time = time;
    g_pOwnContact->m_samples[0].m_reporterId = m_pOwner->m_id0;
    g_pOwnContact->m_samples[0].m_reporterId2 = m_pOwner->m_id1;
    g_pOwnContact->m_samples[0].m_fSpeed = speed;
    g_pOwnContact->m_samples[0].m_fRange = range;
    g_pOwnContact->m_side = side;
    g_pOwnContact->m_pUnit = unit;
    g_pOwnContact->m_lifetime = 0;
    if (g_pOwnContact->m_nSamples == 1) {
        g_pOwnContact->m_pInfo = unit->IsKindOf(0x20001000) ? m_pPlatforms->Find(unit->m_pszClass) : 0;
        g_pOwnContact->m_pDisplayInfo = g_pOwnContact->m_pInfo;
    }
    return g_pOwnContact;
}

// FUNCTION: SH3 0x004b2730
void sUnitContact::Init()
{ sUnitContact::s_creator.GetCreator/**/(); sUnitContact::s_creator.GetName/**/();  // FITTED: dead direct references (item 107), no code
    m_nSamples = 0;
    m_pUnit = 0;
    m_pSubObj = 0;
    m_type = -1;
    m_flags = 0;
    m_prevFlags = 0;
    m_side = -1;
    m_nSizeClass = -1;
    m_pInfo = 0;
    m_pDisplayInfo = 0;
    m_bRemoved = false;
    m_kind = CONTACT_REPORTED;
    m_fNoise = 0.0f;
    m_lifetime = 0;
    m_bLocal = false;
    SetFlags(0x100);
}

// FUNCTION: SH3 0x004b27b0
void* sUnitContact::GetInterface(unsigned int iid, unsigned short cls)
{
    if (iid == 0xef92d140)
        return static_cast<MsgNet::IMessage*>(this);
    if (iid == OBJECT_TYPE)
        return this;
    return 0;
}

// FUNCTION: SH3 0x004b27e0
__declspec(noinline) int GetPlayerContactPlatform()
{
    if (g_pOwnContact && g_pOwnContact->m_pInfo)
        return *(int*)g_pOwnContact->m_pInfo;
    return 0;
}

// FUNCTION: SH3 0x004b2800
CContactsManager::~CContactsManager()
{
    while (g_pContactList)
        delete g_pContactList;
    if (g_pOwnContact)
        delete g_pOwnContact;
    g_pOwnContact = 0;
    g_pSelectedContact = 0;
    g_pContactsMgr = 0;
    if (!m_id.IsNil())
        MsgNet::GetDefaultIDManager()->ReleaseID(m_id);
    m_id.SetNil();
}

// FUNCTION: SH3 0x004b28b0
// CContactsManager::GetClassID (MisContacts.h)
// FUNCTION: SH3 0x004b28c0
// CContactsManager::IsKindOf (MisContacts.h)
// FUNCTION: SH3 0x004b28f0
// CContactsManager::GetObjectType (MisContacts.h)
// FUNCTION: SH3 0x004b2900
// CContactsManager::GetID (MisContacts.h)

// FUNCTION: SH3 0x004b2910
void CContactsManager::ClearNewContacts()
{
    m_newFlags = 0;
}

// Per-frame controller tick: every 7.13 s of game time, delete the contacts whose last sample
// is older than their lifetime.
// FUNCTION: SH3 0x004b2920
void CContactsManager::Action(float dt)
{
    m_fTimer -= dt;
    if (m_fTimer <= 0.0f) {
        unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)&g_pSim->m_time);
        m_fTimer += kContactTimerStep;
        for (sUnitContact* c = g_pContactList; c; ) {
            if (c->m_bRemoved) {
                c = (sUnitContact*)c->next;
                continue;
            }
            sUnitContact* expired = 0;
            if (now - c->m_samples[0].m_time > c->m_lifetime)
                expired = c;
            c = (sUnitContact*)c->next;
            if (expired) {
                STAB_DO(if (g_pHighlighted == expired) g_pHighlighted = 0) if (expired == g_pSelectedContact)   // MIS-58: the highlighted contact is deleted
                    g_pSelectedContact = 0;
                Selection_OnContactRemoved(expired);
                STAB_DO(for (int k = 0; k < 5; k++) if (m_pClosest[k] == expired) m_pClosest[k] = 0)   /* MIS-59 */ STAB_DO(if (g_pSubWeapon && g_pSubWeapon->m_pGuns && ((void**)g_pSubWeapon->m_pGuns)[7] == (void*)expired) ((void**)g_pSubWeapon->m_pGuns)[7] = 0) delete expired;   // MIS-60: the sonar-tracking slot (+1c)
            }
        }
    }
    sRefTarget::Action(dt);
}

// FUNCTION: SH3 0x004b29f0
// The original keeps the search loop unrotated (test at the top, jmp back): goto to a label
// before the while (codegen-recipes item 6).
bool CContactsManager::SelectContact(SContactUnit* unit)
{
    sUnitContact* c = g_pContactList;
    g_pSelectedContact = 0;
    if (!unit)
        return false;
next:
    while (c) {
        if (c->m_pUnit == unit && !c->m_bRemoved) {
            g_pSelectedContact = c;
            return true;
        }
        c = (sUnitContact*)c->next;
        goto next;
    }
    return false;
}

// FUNCTION: SH3 0x004b2a40
sUnitContact* CContactsManager::FindContact(SContactUnit* unit)
{
    return LookupContact(unit);
}

// FUNCTION: SH3 0x004b2a70
void CContactsManager::SetDisplayInfo(sUnitContact* c, SUnitDesc* desc)
{
    if (c) {
        c->m_pDisplayInfo = desc ? m_pPlatforms->Find(desc->m_szClass) : 0;
    }
}

// FUNCTION: SH3 0x004b2ab0
void ResetContactDisplayInfo(sUnitContact* c)
{
    if (c)
        c->m_pDisplayInfo = c->m_pInfo;
}

// The unit is gone from the simulation (despawned/removed): the contact stays as a plain
// position report but no longer points at the unit or its 3D object.
// FUNCTION: SH3 0x004b2ad0
void CContactsManager::ForgetUnit(SContactUnit* unit)
{
    sUnitContact* c = LookupContact(unit);
    if (c) {
        if (g_pSelectedContact == c)
            g_pSelectedContact = 0;
        Selection_OnContactRemoved(c);
        c->m_pUnit = 0;
        c->m_pSubObj = 0;
    }
}

// m_pClosest[cls]: the closest newly detected enemy contact of a unit category (GetUnitCategory),
// set by UpdateClosest when a category had no visual contact before; the crew uses it for its
// "new contact" reports (presumably).
// FUNCTION: SH3 0x004b2b30
sUnitContact* CContactsManager::GetClosest(int cls)
{
    return m_pClosest[cls];
}

// FUNCTION: SH3 0x004b2b40
void CContactsManager::ClearClosest(int cls)
{
    m_pClosest[cls] = 0;
}

// STUB: SH3 0x004b2b50
// Matches except that cl caches __imp_SIDNet::operator= in a register; sh3.exe calls
// [__imp_] each time (see report: SIDNet imports are never CSE'd in sh3.exe).
int CContactsManager::InstantSave(MsgNet::IMessenger* m, const char* const a, const char* const b)
{
    if (g_pOwnContact) {
        g_pOwnContact->m_To = m_id;
        g_pOwnContact->m_bLocal = true;
        m->Post(g_pOwnContact, 0, 0);
    }
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        c->m_To = m_id;
        c->m_bLocal = false;
        m->Post(c, 0, 0);
    }
    return 1;
}

// FUNCTION: SH3 0x004b2be0
bool CContactsManager::HandleMessage(MsgNet::IBaseObject* from)
{
    if (from->GetObjectType() != sUnitContact::OBJECT_TYPE)
        return false;
    sUnitContact* c = (sUnitContact*)from->GetInterface(sUnitContact::OBJECT_TYPE, 0);
    if (c->m_bLocal) {
        // MIS-71: an own contact that already exists (only when a stream reaches a manager that has run
        // UpdatePlayerContact) leaked; it is freed, after the pointers to it are dropped as on expiry.  No own contact
        // yet (a normal save load): unchanged.
        if (StabOn() && g_pOwnContact && g_pOwnContact != c) {
            sUnitContact* old = g_pOwnContact;
            if (g_pHighlighted == old)
                g_pHighlighted = 0;
            if (g_pSelectedContact == old)
                g_pSelectedContact = 0;
            Selection_OnContactRemoved(old);
            for (int k = 0; k < 5; k++)
                if (m_pClosest[k] == old)
                    m_pClosest[k] = 0;
            delete old;   // unlinks it from &g_pOwnContact
        }
        g_pOwnContact = c;
        return true;
    }
    c->Link((sAutoList**)&g_pContactList);
    return true;
}

// FUNCTION: SH3 0x004b2c30
void* CContactsManager::GetInterface(unsigned int iid, unsigned short cls)
{
    if (iid == 0xdc4d7b64)
        return static_cast<MsgNet::ISaveLoad*>(this);
    if (iid == 0xef92d140)
        return static_cast<MsgNet::IMessage*>(this);
    if (iid == OBJECT_TYPE)
        return this;
    return 0;
}

// FUNCTION: SH3 0x004b2c70
inline unsigned short sUnitContact::GetObjectType() { return OBJECT_TYPE; }  // FITTED out of class (MISCONTACTS_OOL, emission order); folded with TObjectCreator<sUnitContact>::GetType
// FUNCTION: SH3 0x004b2c80
// MsgNet::TObjectCreator<sUnitContact>::`scalar deleting destructor'
// FUNCTION: SH3 0x004b2cc0
// CContactsManager `vector deleting destructor' adjustor (IBaseObject, this-0x40)
// FUNCTION: SH3 0x004b2cd0
// CContactsManager `vector deleting destructor' adjustor (IMessage, this-0x44)
// FUNCTION: SH3 0x004b2ce0
// CContactsManager `vector deleting destructor' adjustor (ISaveLoad, this-0x64)

// STUB: SH3 0x004b2cf0
// Bytes identical (CTypeID/CEarthCoords ctors now zero the coords); remaining reloc errors
// come from vtable inference shared with mis-bound stubs.
sUnitContact::sUnitContact(bool remote)
    : sAutoList(0), MsgNet::CMessage(true)
{ sUnitContact::GetObjectType();  // FITTED: dead direct reference (item 107), no code
    Init();
}

// FUNCTION: SH3 0x004b2de0
// sUnitContact `vector deleting destructor' adjustor (IBaseObject, this-0xc)
// FUNCTION: SH3 0x004b2df0
// sUnitContact `vector deleting destructor' adjustor (IMessage, this-0x10)

// FUNCTION: SH3 0x004b2e00
sUnitContact* g_stabCrewPromptContact;   // GA-09: the contact the layout's crew order prompt is open for (SH3/Pages/PageLayout.cpp); cleared here when it is freed
sUnitContact::~sUnitContact()
{ MC_L1();
    STAB_DO(if (g_stabCrewPromptContact == this) g_stabCrewPromptContact = 0)   // GA-09
}

// FUNCTION: SH3 0x004b2e40
float sUnitContact::DistanceTo(CEarthCoords* pos)
{ MC_L1();
    double dx = m_samples[0].m_pos.m_dX - pos->m_dX;
    double dz = m_samples[0].m_pos.m_dZ - pos->m_dZ;
    float dy = m_samples[0].m_pos.m_fY - pos->m_fY;
    return (float)sqrt(dy * dy + dz * dz + dx * dx);
}

// FUNCTION: SH3 0x004b2e80
CContactsManager::CContactsManager(sRuntimeInstance** list, SOwner* owner, CPlatformsInfo* platforms)
    : sController(list), MsgNet::CMessage(true)
{ MC_L1();
    g_pContactsMgr = this;
    m_pOwner = owner;
    m_pPlatforms = platforms;
    m_fTimer = 0.0f;
    g_pSelectedContact = 0;
    Reset();
    unsigned char world = MsgNet::GetDefaultIDManager()->SetCrtWorld(0);
    MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
    m_id = id;
    MsgNet::GetDefaultIDManager()->SetCrtWorld(world);
    m_pClosest[0] = 0;
    m_pClosest[1] = 0;
    m_pClosest[2] = 0;
    m_pClosest[3] = 0;
    m_pClosest[4] = 0;
}

// FUNCTION: SH3 0x004b2f60
// CContactsManager `scalar deleting destructor'

// FUNCTION: SH3 0x004b3350
namespace MsgNet { template <> inline IBaseObject *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::CreateObject() { MC_L3(); return new("../MessageNet/IMessageNet.h", 285) sUnitContact(false); } }  // FITTED (emission order, item 108): specialised, body and literal file/line as IMessageNet.h

// STUB: SH3 0x004b3380
// Bytes identical (CTypeID/CEarthCoords ctors now zero the coords); remaining reloc errors
// come from vtable inference shared with mis-bound stubs.
sUnitContact::sUnitContact(sUnitContact** list)
    : sAutoList((sAutoList**)list), MsgNet::CMessage(true)
{ MC_L3();
    Init();
}

// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:
// FUNCTION: SH3 0x004b3470
// sUnitContact `scalar deleting destructor'

// FUNCTION: SH3 0x004b2f80
// own: one g_pOwnContact read per contact (sh3.exe keeps it in ebp for the side test and both distances).
void CContactsManager::UpdateClosest()
{ MC_L2();
    if (!m_newFlags)
        return;
    sUnitContact* closest[5];
    int nKnown[5];
    int nNew[5];
    for (int i = 0; i < 5; i++) {
        nNew[i] = 0;
        nKnown[i] = 0;
        closest[i] = 0;
    }
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        if (c->m_bRemoved || c->m_kind == CONTACT_OWN || c->m_kind == CONTACT_FRIENDLY || !(c->m_flags & 1))
            continue;
        sUnitContact* own = g_pOwnContact; STAB_RET(!own) int ownSide = own->m_side, side = c->m_side;   // sh3.exe 0x4b3022: own in ebp for the distances   // MIS-67: no own contact yet (nothing counted so far: the same as skipping every contact)
        if (!((ownSide == 2 && side == 1) || (ownSide == 1 && side == 2)))   // sh3.exe 0x4b303c: je past the skip
            continue;
        int cls = GetUnitCategory(c->m_type);
        if (c->m_prevFlags & 1) {
            nKnown[cls]++;
        } else {
            sUnitContact* best = closest[cls];
            if (!best || c->m_samples[0].m_pos.FastDistanceTo(own->m_samples[0].m_pos)
                             < best->m_samples[0].m_pos.FastDistanceTo(own->m_samples[0].m_pos))
                closest[cls] = c;
            nNew[cls]++;
        }
    }
    for (int k = 0; k < 5; k++) {
        if (!nKnown[k] && nNew[k] > 0)
            m_pClosest[k] = closest[k];
    }
}

// FUNCTION: SH3 0x004b3120
// The contact of a unit or group the units config removes (MisUnits.cpp RemoveGroup / RemoveUnitFromGroup / Init).
void CContactsManager::RemoveContact(void* unit)
{ MC_L2();
    sUnitContact* c = LookupContact((SContactUnit*)unit);
    if (c) {
        c->m_bRemoved = true;
        c->m_pUnit = 0;
        if (g_pSelectedContact == c)
            g_pSelectedContact = 0;
        Selection_OnContactRemoved(c);
        c->m_pSubObj = 0;
    }
}

// Nearest sensor/reported contact of a side with any of `flags`, accepted by the type filter,
// closer than maxDist (m); FindNearestEx adds a second filter and ignores the side.
// FUNCTION: SH3 0x004b3190
// bestDist is a local copy of maxDist; cl homes it in an argument slot (the original's [esp+0x18]).
sUnitContact* CContactsManager::FindNearest(CEarthCoords* pos, int side, unsigned int flags, float maxDist,
                                            bool (*filter)(int))
{ MC_L2();
    sUnitContact* best = 0; float bestDist = maxDist;
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        if (c->m_bRemoved)
            continue;
        if (c->m_kind != CONTACT_SENSOR && c->m_kind != CONTACT_REPORTED)
            continue;
        if (!(c->m_flags & flags) || c->m_side != side || !c->m_nSamples || !filter(c->m_type))
            continue;
        double dx = pos->m_dX - c->m_samples[0].m_pos.m_dX;
        double dz = pos->m_dZ - c->m_samples[0].m_pos.m_dZ;
        float dy = pos->m_fY - c->m_samples[0].m_pos.m_fY;
        float d = (float)sqrt(dy * dy + dz * dz + dx * dx);
        if (d < bestDist) {
            bestDist = d;
            best = c;
        }
    }
    return best;
}

// FUNCTION: SH3 0x004b3270
// Same local bestDist as 0x4b3190.  side (2nd arg) is unused (0x4b3271-0x4b3299 never read it).
sUnitContact* CContactsManager::FindNearestEx(CEarthCoords* pos, int side, unsigned int flags, float maxDist,
                                              void* ctx, bool (*filter)(int), bool (*accept)(sUnitContact*, void*))
{ MC_L2();
    sUnitContact* best = 0; float bestDist = maxDist;
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        if (c->m_bRemoved)
            continue;
        if (c->m_kind != CONTACT_SENSOR && c->m_kind != CONTACT_REPORTED)
            continue;
        if (!(c->m_flags & flags) || !c->m_nSamples || !filter(c->m_type) || !accept(c, ctx))
            continue;
        double dx = pos->m_dX - c->m_samples[0].m_pos.m_dX;
        double dz = pos->m_dZ - c->m_samples[0].m_pos.m_dZ;
        float dy = pos->m_fY - c->m_samples[0].m_pos.m_fY;
        float d = (float)sqrt(dy * dy + dz * dz + dx * dx);
        if (d < bestDist) {
            bestDist = d;
            best = c;
        }
    }
    return best;
}

// Axis-aligned box test; box = {min[3], max[3]}.
//
//
//
//
//


//
//
//
//
//

//
//
//
//
//

//
//
//
//
//

//
//
//
//
//

// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream (the out-of-line copies live in
// other objects, except ReadBytes, defined here).
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CContactArchive;

// FUNCTION: SH3 0x004b36b0
bool CNetStream::ReadBytes(void* data, unsigned int n)
{ MC_L5();
    for (unsigned int i = 0; i < n; i++) {
        if (error)
            return false;
        if (pos + 1 > size) {
            error = true;
            return false;
        }
        ((unsigned char*)data)[i] = buffer[pos];
        pos++;
    }
    return true;
}

// Platform class name of a contact's info, "" when unknown.
inline const char* InfoName(SPlatformInfo* info)   // not static (FITTED, item 95): cl emits an unreferenced static copy, which fullcheck counts
{
    return info && info->m_pPlatform ? info->m_pPlatform->m_szClass : "";
}

// Network/save form of a contact: samples, the unit's net ID (unit, report or friendly unit),
// type/flags/side, the platform names of the real and the displayed class, kind, noise,
// lifetime and whether it is the own-boat contact.
// FUNCTION: SH3 0x004b3c10
void sUnitContact::Serialize(MsgNet::CMsgStream* s)
{ MC_L6();
    CContactArchive* ar = (CContactArchive*)s;
    ar->Serialize(&m_To);
    ar->SerializeBlock(m_samples, sizeof(m_samples));
    ar->SerializeInt(&m_nSamples);
    if (ar->writing) {
        MsgNet::SIDNet id;
        id.SetNil();
        id.machine = 0;
        if (m_pUnit) {
            switch (m_pUnit->GetClassID()) {
            case 0x20001000:
                id.id = m_pUnit->m_wNetID;
                break;
            case 0x20001001:
                id.id = m_pUnit->m_wReportID;
                break;
            case 0x20001102:
                id.id = m_pUnit->m_wNetID;
                break;
            }
        }
        ar->Serialize(&id);
    } else {
        MsgNet::SIDNet id;
        id.SetNil();
        id.machine = 0;
        ar->Serialize(&id);
        m_pUnit = 0;
        if (!id.IsNil())
            m_pUnit = (SContactUnit*)((SSimDataView*)CSimData::ms_pstSimData)->m_pIDs->FindUnit(id);
        m_pSubObj = 0;
        if (m_pUnit && m_pUnit->GetClassID() == 0x20001000 && m_pUnit->m_pNode)
            m_pSubObj = (SContactHolder*)m_pUnit->m_pNode->m_pNode2->m_pRoot->FindByID(0xa667529f, 0x7c5c6cff, 0);
    }
    ar->SerializeBlock(&m_type, 4);
    ar->SerializeInt(&m_flags);
    ar->SerializeInt(&m_prevFlags);
    ar->SerializeBlock(&m_side, 4);
    ar->SerializeBlock(&m_nSizeClass, 4);
    ar->SerializeUChar((unsigned char*)&m_bRemoved);
    if (ar->writing) {
        ar->SerializeName(InfoName(m_pInfo));
        ar->SerializeName(InfoName(m_pDisplayInfo));
    } else {
        char name[256];
        STAB_DO(if (!ar->ReadStr(name)) name[0] = 0) STAB_ORIG(ar->ReadStr(name))   // MIS-69: no stale/unterminated name after a short read
        m_pInfo = name[0] ? g_pContactsMgr->m_pPlatforms->Find(name) : 0;
        STAB_DO(if (!ar->ReadStr(name)) name[0] = 0) STAB_ORIG(ar->SerializeName(name))   // MIS-69 (the read branch: SerializeName is ReadStr)
        m_pDisplayInfo = name[0] ? g_pContactsMgr->m_pPlatforms->Find(name) : 0;
    }
    ar->SerializeBlock(&m_kind, 4);
    ar->SerializeInt(&m_fNoise);
    ar->SerializeInt(&m_lifetime);
    ar->SerializeUChar((unsigned char*)&m_bLocal);
}

// Distance along the ray origin + t*dir to the box {min[3], max[3]}, 0 when missed.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Contact list navigation: 0 own unit, 1 last contact, 2 next, 3 previous.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Next/previous selectable target object after `current` (a scene object).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// The periscope/UZO bearing forwarded to the TDC (PeriscopeView.cpp's callers).
//
//
//
//
//

//
//
//
//
//

// ---------------------------------------------------------------------------
// CSubTargeting: the player's targeting (TDC, selection, guns).
// ---------------------------------------------------------------------------

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//

//
//
//
//
//
//
//
//
//
//
//
//
//

// The bits of a camera / 3d object / unit list used by the picking code.
struct SCamera {
    char _a[0x6c];
    Transform3D m_xf;               // +6c (translation at +90)
};
struct SPickGeom {
    char _a[0x70];
    float m_box[6];                 // +70 local bounding box {min, max}
};
struct SPickObject {
    char _a[0x28];
    SPickGeom* m_pGeom;             // +28
    char _b[0x6c - 0x2c];
    Transform3D m_xf;               // +6c
};
struct SUnitMotion {
    char _a[0xf4];
    float m_dir[3];                 // +f4
};
struct SUnitEntryObj {
    char _a[0x84];
    SUnitMotion* m_pMotion;         // +84
    char _b[0xa4 - 0x88];
    CUnit* m_pUnit;                 // +a4
};
struct SUnitEntry {
    void* _vt;
    SUnitEntry* m_pNext;            // +04
    char _a[0x0c - 0x08];
    SUnitEntryObj* m_pObject;       // +0c
};
struct STerrain {
    virtual void _v00(); virtual void _v01();
    virtual void GetHeights(double x, double z, float* h0, float* h1, float* h2, float* h3);    // +08
};
struct SMissionScene {
    char _a[0x08];
    STerrain* m_pTerrain;           // +08
};
bool __cdecl IsOrdnanceType(int type);                       // 0x467360
float __cdecl GetSpeedKnots(struct SUnitSim* unit);             // 0x4b7f90 (Logging.cpp)

// Contact under the view ray of the periscope/UZO camera (fresh, enemy-visible contacts only).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// True when terrain rises above the contact's depth within `range` metres ahead of it.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Unit under the view ray (all scene units, not only contacts); with `track` it is also
// reported as a fresh visual contact (g_pHighlighted).
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

// Per-frame update of the player's targeting.
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
inline void MC_L6() { MC_L5(); } inline void MC_L5() { MC_L4(); } inline void MC_L4() { MC_L3(); } inline void MC_L3() { MC_L2(); } inline void MC_L2() { MC_L1(); } inline void MC_L1() {}   // FITTED (emission order): the late chain
