// MisTargeting.cpp -- the player's targeting helper (CSubTargeting, g_pSubWeapon) and its picking geometry (PointInBox, RayBoxDistance), the CContactsManager lookups it uses (GetContact, CycleTarget). Reconstructed; function addresses refer to the vanilla 1.4b sh3.exe.  TU: 0x4b3f80-0x4b51ff, rdata 0x529e40-0x529e47, .bss 0x5546c4-0x5546cb.  Name FITTED (no __FILE__ string).  Split from MisContacts.cpp (pb26): sh3.exe has a second plain-.rdata item inside MisContacts' range (-1000.0f at 0x529e40, unreferenced; cl puts every namespace-scope const of an object into one plain .rdata section ahead of its COMDATs, and MisContacts' own one is 0x529c78) after MisContacts' last COMDATs (its __FILE__ 0x529e24, 100000.0 0x529e38), followed by FLT_MAX 0x529e44, read only by RayBoxDistance. The declarations below are MisContacts.cpp's (shared); MisContacts' globals are extern here.
#include "../Stability/Stability.h"
#define MSGNET_CREATOR_GETCREATOR_FIRST  // inherited from MisContacts.cpp (no creator in this TU; no code effect)
#include "MisContacts.h"
#include "PlatformsInfo.h"
#include <float.h>
STAB_SWITCH(FixCameraCycleSensorOnly, 0)    // MIS-63
STAB_SWITCH(FixGunLockKeepsType, 1)         // MIS-62
STAB_SWITCH(FixShallowWaterLookAhead, 1)    // MIS-73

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
    CTDC(class CTubeSystem* tubes); // 0x4b77d0 (MisTDC.cpp's signature)
    void Destroy();                 // 0x4b6f80, the destructor (a plain member: no ??_G emitted here; MisTDC.cpp defines it as ~CTargetPtr, and a real destructor call here moves ~CSubTargeting in the emission order)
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
    CGunTargeting(sRuntimeInstance* boat);      // 0x4bbd20 (MisUnits.cpp's signature)
    void Update(float dt);                      // 0x4bc2b0
};
struct CWeaponStations {            // MisFight.cpp (0x34 bytes)
    char _a[0x34];
    CWeaponStations(struct sObject* unit);      // 0x4c03f0 (the definer's signature, MisFight.h / CrewAI.cpp; was SContactObject*, an alias name of the exact-array link: fableL7)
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
    float m_n1c;                    // +1c depth under the keel reported by SubCmd (0x4b49d0)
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
CSubTargeting* g_pSubWeapon;        // 0x5546c4 (.bss order = hash of names: chosen to match)
bool g_bRealismRecognition;         // 0x5546c8
// (0x5547f0 is g_pAimedContact, declared above)
int GetPlayerContactPlatform(); bool TargetWithDeckGun(sUnitContact* c);
bool TargetWithAAGun(sUnitContact* c);
__declspec(noinline) bool PointInBox(float* box, float* p);

extern sUnitContact* g_pContactList;           // 0x554694 (MisContacts.cpp)
extern sUnitContact* g_pOwnContact;         // 0x554698 (MisContacts.cpp)
extern sUnitContact* g_pSelectedContact;       // 0x55469c (MisContacts.cpp)
extern CContactsManager* g_pContactsMgr;       // 0x5546a0 (MisContacts.cpp)
extern char g_ContactName[32];                 // 0x5546a4 (MisContacts.cpp)

// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:

inline float* GetRenderOrigin()
{
    return g_pSim->m_pRenderer->m_pCamera->m_origin;
}

// Position of a sample relative to the camera origin, in render units (1/10 m).



























































// The player's own unit is a contact too (g_pOwnContact), refreshed every frame.






















// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:



// Axis-aligned box test; box = {min[3], max[3]}.
// FUNCTION: SH3 0x004b3f80
__declspec(noinline) bool PointInBox(float* box, float* p)
{
    return p[0] >= box[0] && p[0] <= box[3] && p[1] >= box[1] && p[1] <= box[4] && p[2] >= box[2] && p[2] <= box[5];
}


// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream (the out-of-line copies live in
// other objects, except ReadBytes, defined here).
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CContactArchive;


// Platform class name of a contact's info, "" when unknown.
inline const char* InfoName(SPlatformInfo* info)
{
    return info && info->m_pPlatform ? info->m_pPlatform->m_szClass : "";
}


// Distance along the ray origin + t*dir to the box {min[3], max[3]}, 0 when missed.
// FUNCTION: SH3 0x004b3fe0
float RayBoxDistance(float* origin, float* dir, float* box)
{
    float best = FLT_MAX;
    for (int i = 0; i < 3; i++) {
        float plane = dir[i] < 0.0f ? -box[i + 3] : -box[i];
        if (dir[i] != 0.0f) {
            float t = (-plane - origin[i]) / dir[i];
            if (!(t < 0.0f)) {
                float p[3];
                float k = t + 0.0001f;
                p[0] = k * dir[0] + origin[0];
                p[1] = k * dir[1] + origin[1];
                p[2] = k * dir[2] + origin[2];
                if (PointInBox(box, p) && t < best)
                    best = t;
            }
        }
    }
    if (best != FLT_MAX && !(best < 0.0f))
        return best;
    return 0.0f;
}

// FUNCTION: SH3 0x004b4100
void* CSubTargeting::GetSelectionA()
{
    return (void*)m_pSelection->m_n0;
}

// FUNCTION: SH3 0x004b4110
void* CSubTargeting::GetSelectionB()
{
    return m_pSelection->m_pView;
}

// Contact list navigation: 0 own unit, 1 last contact, 2 next, 3 previous.
// FUNCTION: SH3 0x004b4120
sUnitContact* CContactsManager::GetContact(int which, sUnitContact* from)
{
    sUnitContact* c = 0;
    switch (which) {
    case 0:
        return g_pOwnContact;
    case 1:
        for (c = g_pContactList; c; c = (sUnitContact*)c->next) {
            if (!c->next)
                return c;
        }
        break;
    case 2:
        if (from == g_pOwnContact && g_pContactList)
            return g_pContactList;
        if (from && from->next)
            return (sUnitContact*)from->next;
        c = GetContact(0, 0);   // sh3.exe 0x4b4194: a sibling-call jmp, not a loop back to the switch
        break;
    case 3:
        if (!from || from == g_pOwnContact)
            c = GetContact(1, 0);
        else if (from == g_pContactList)
            c = g_pOwnContact;
        else
        for (c = g_pContactList; c; c = (sUnitContact*)c->next) {
            if (c->next == from)
                break;
        }
        return c ? c : g_pOwnContact;   // sh3.exe 0x4b41dc: one shared c ? c : own tail
    }
    return c;
}

// ---------------------------------------------------------------------------
// CSubTargeting: the player's targeting (TDC, selection, guns).
// ---------------------------------------------------------------------------

// Set up for a new player boat: the TDC on the boat's tube system, the realism option "manual
// targeting/recognition" (GameplaySettings +0x1c), the selection helper for the current view,
// selection targets for every 3D unit object, and the gun / weapon-station helpers.
// FUNCTION: SH3 0x004b4200 -- logic fix (parC): sh3.exe tests and searches the 2nd argument (`mov ecx,[esp+0x14]` after sub esp,8/push ebp), not the 1st.
void CSubTargeting::Init(SContactObject* player, SContactObject* scene)
{
    if (!scene)
        return;
    SContactObject* sub = (SContactObject*)scene->FindSubObjectByID(0, 0x2e7a6593, 0);
    if (!sub)
        return;
    m_pTDC = new CTDC((CTubeSystem*)sub->m_n494);
    g_bRealismRecognition = *(int*)((char*)GetGameplaySettings() + 0x1c) != 0;   // GameplaySettings +1c (layout not recovered)
    int view = 0;
    for (sAutoList* p = player->subObjects; p; p = p->next) {   // logic fix (hA13): sh3.exe 0x4b4269 `mov eax,[esp+0x1c]` = player (depth 0x18), not scene
        if (p->IsKindOf(0x346f3cd1)) {
            view = ((SViewCtl*)p)->m_nView;
            break;
        }
    }
    m_pSelection = new CMisSelection((char*)sub, view);
    Selection_AddObjectTree(&g_FullSelNodes, (SelObject*)scene, false);
    SContactHolder* h = (SContactHolder*)sub->m_pNode2->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
    if (h) {
        if (!h->m_pTarget)
            h->m_pTarget = new SelTarget;
        h->m_pTarget->m_pObject = sub->m_pNode2;
    }
    for (SSceneEntry* e = m_pSelection->m_pView->GetEntries(); e; e = e->m_pNext) {
        if (e->m_pObject != sub && e->m_pObject->IsKindOf(0x2dd99997)) {   // logic fix (hA13): sh3.exe 0x4b4340 compares with [esp+0x14] = the spilled sub (F+4), not player
            SContactObject* obj = e->m_pObject->m_pNode2;
            if (obj) {
                SContactHolder* oh = STAB_SEL(obj->subObjects ? (SContactHolder*)obj->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0) : 0, (SContactHolder*)obj->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0)); STAB_DO(if (!oh) continue)   // MIS-64: unit object without a selection holder
                if (!oh->m_pTarget)
                    oh->m_pTarget = new SelTarget;
                oh->m_pTarget->m_pObject = obj;
            }
        }
    }
    m_n1c = 0;
    delete m_pGuns;
    m_pGuns = new CGunTargeting((sRuntimeInstance*)scene);
    delete m_pStations;
    m_pStations = new CWeaponStations((sObject*)scene);
}

// Next/previous selectable target object after `current` (a scene object).
// FUNCTION: SH3 0x004b4430
void* CContactsManager::CycleTarget(void* current, bool backwards)
{
    sUnitContact* c = g_pOwnContact;
    if (current) {
        if (!c || !c->m_pSubObj || !c->m_pSubObj->m_pTarget || c->m_pSubObj->m_pTarget->m_pObject != current) {
            for (c = g_pContactList; c; c = (sUnitContact*)c->next) {
                if (c->m_pSubObj && c->m_pSubObj->m_pTarget && c->m_pSubObj->m_pTarget->m_pObject == current)
                    break;
            }
        }
        // (no `dir` local: the direction is written in the call, cl hoists it after `xor edi,edi`)
        // MIS-63 (B, FixCameraCycleSensorOnly): the original's `m_flags | 0xf' is always true; the fix visits only
        // contacts the boat's own sensors report now (flags 0xf), and stays on `current' if none qualifies
        bool fix = STAB_FIX(FixCameraCycleSensorOnly), found = false;
        for (int i = 0; i < 100; i++) {
            c = GetContact(backwards ? 2 : 3, c);
            if (c && !c->m_bRemoved && c->m_pSubObj && (c->m_kind == CONTACT_SENSOR || c->m_kind == CONTACT_REPORTED)
                && (fix ? (c->m_flags & 0xf) != 0 : (c->m_flags | 0xf) != 0)) {
                found = true;
                break;
            }
        }
        if (fix && !found)
            return current;
    }
    STAB_RETV(!c, 0)   // MIS-63 (category A part): no current object and no own-boat contact: the original reads through 0
    if (c->m_pSubObj && c->m_pSubObj->m_pTarget)
        return c->m_pSubObj->m_pTarget->m_pObject;
    return 0;
}

// The periscope/UZO bearing forwarded to the TDC (PeriscopeView.cpp's callers).
// FUNCTION: SH3 0x004b4510
void CSubTargeting::SetObservedBearing(float v)
{
    STAB_DO(if (!m_pTDC) return) m_pTDC->SetObservedBearing(v);   // MIS-65
}

// FUNCTION: SH3 0x004b4520
bool CSubTargeting::SetObsBearing(float v)
{
    STAB_DO(if (!m_pTDC) return false) return m_pTDC->SetObsBearing(v);   // MIS-65
}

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
// FUNCTION: SH3 0x004b4530
sUnitContact* CSubTargeting::FindContactInView(SCamera* cam, bool normalize)
{
    float best = FLT_MAX;
    float pos[3];
    float dir[3];
    float lpos[3];
    float ldir[3];
    g_pHighlighted = 0;
    pos[0] = cam->m_xf.t[0];
    pos[1] = cam->m_xf.t[1];
    pos[2] = cam->m_xf.t[2];
    cam->m_xf.GetColumn(dir, 2);
    if (normalize) {
        pos[1] = 0.0f;
        dir[1] = 0.0f;
        Normalize(dir, dir);
    }
    unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)&g_pSim->m_time);
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        if (c->m_bRemoved || c->m_kind == CONTACT_OWN || c->m_kind == CONTACT_FRIENDLY || !(c->m_flags & 1))
            continue;
        if (now - c->m_samples[0].m_time > 3)
            continue;
        if (!c->m_pSubObj || (c->m_type >= 400 && c->m_type <= 408))
            continue;
        if (!c->m_pSubObj->m_pTarget && c->m_pUnit) {
            c->m_pSubObj->m_pTarget = new SelTarget;
            SContactNode* node = c->m_pUnit->m_pNode;
            c->m_pSubObj->m_pTarget->m_pObject = node ? node->m_pNode2 : 0;
        }
        if (!c->m_pSubObj)
            continue;
        SPickObject* obj = (SPickObject*)c->m_pSubObj->m_pTarget->m_pObject;
        if (!obj || obj == m_pSelection->m_pView->m_pOwnObject)
            continue;
        VectorInverseTransform(lpos, obj->m_xf, pos);
        VectorInverseRotate(ldir, obj->m_xf.m, dir);
        float d = RayBoxDistance(lpos, ldir, obj->m_pGeom->m_box);
        if (d != 0.0f && d < best) {
            best = d;
            g_pHighlighted = c;
        }
    }
    return g_pHighlighted;
}

// Auto-lock for the TDC: only without the realism option, without manual speed input and with
// the target inside the firing envelope; otherwise the selected aim point is cleared.
// FUNCTION: SH3 0x004b4750 (result local set in each branch, one return: the false is kept in bl across SelectPart)
bool CSubTargeting::LockTDC()
{
    bool locked;
    if (!g_bRealismRecognition && !m_pTDC->m_bManualSpeed && m_pTDC->IsInFiringEnvelope(g_nSelPart != -1))
        locked = true;
    else { locked = false; m_pSelection->SelectPart(-1, 0.0f, 0.0f); }
    return locked;
}

// FUNCTION: SH3 0x004b47a0
bool IsTargetLocked()
{
    return g_pAimedContact != 0;
}

// Order the deck gun crew onto a contact.  Refused (with a crew message) when
// g_pSim->IsInRange(own platform) is true (its meaning is not established here), when the contact is beyond CrewAI.cfg's
// cannon selection range, or when CheckGunTarget says no (3, 4); on success the contact becomes
// the gun target (selection kind 3) and the deck-gun commands 0xff / 0xf6 are sent.
// TargetWithAAGun is the same for the AA guns (kind 4, commands 0x10a / 0x100).
// The numbers passed to ShowGameMessage are message ids of the game's text tables.
// FUNCTION: SH3 0x004b47b0
bool TargetWithDeckGun(sUnitContact* c)
{
    if (!c)
        return false;
    if (g_pSim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        ShowGameMessage(2, 0x2c8, -1);
        return false;
    }
    STAB_DO(if (!g_pSubWeapon || !g_pSubWeapon->m_pSelection) return false) SContactView* view = g_pSubWeapon->m_pSelection->m_pView; if (!IsInRange((sController*)view, (SContactView*)c, CCrewAIConfig::GetCannonSelectionRange())) {   // view before the range call; MIS-65
        ShowGameMessage(2, 0x11ad, -1);
        return false;
    }
    int result = -1;
    CheckGunTarget((sController*)g_pSubWeapon->m_pSelection->m_pView, c, 0, &result);
    switch (result) {
    case 0:
        Selection_Set(c, 3, 0);
        SendCommand(0xff, 0, 0, 0);
        SendCommand(0xf6, 0, 0, 0);
        ShowGameMessage(2, 0x11a8, -1);
        return true;
    case 3:
        ShowGameMessage(2, 0x11aa, -1);
        break;
    case 4:
        ShowGameMessage(2, 0x11ac, -1);
        return false;
    }
    return false;
}

// FUNCTION: SH3 0x004b48c0
bool TargetWithAAGun(sUnitContact* c)
{
    if (!c)
        return false;
    if (g_pSim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        ShowGameMessage(2, 0x2ca, -1);
        return false;
    }
    STAB_DO(if (!g_pSubWeapon || !g_pSubWeapon->m_pSelection) return false) SContactView* view = g_pSubWeapon->m_pSelection->m_pView; if (!IsInRange((sController*)view, (SContactView*)c, CCrewAIConfig::GetAAGunsSelectionRange())) {   // view before the range call; MIS-65
        ShowGameMessage(2, 0x11ad, -1);
        return false;
    }
    int result = -1;
    CheckGunTarget((sController*)g_pSubWeapon->m_pSelection->m_pView, c, 1, &result);
    switch (result) {
    case 0:
        Selection_Set(c, 4, 0);
        SendCommand(0x10a, 0, 0, 0);
        SendCommand(0x100, 0, 0, 0);
        ShowGameMessage(2, 0x11a9, -1);
        return true;
    case 3:
        ShowGameMessage(2, 0x11ab, -1);
        break;
    case 4:
        ShowGameMessage(2, 0x11ac, -1);
        return false;
    }
    return false;
}

// FUNCTION: SH3 0x004b49d0
void CSubTargeting::SetDepthOffset(float d)
{
    m_n1c = d;
}

// True when terrain rises above the contact's depth within `range` metres ahead of it.
// FUNCTION: SH3 0x004b49e0
bool CSubTargeting::IsAreaVisible(sUnitContact* c, float range)
{
    float pitch = c->m_samples[0].m_dir[2];
    float floor = c->m_samples[0].m_pos.m_fY - 5.0f;
    float angle = (pitch > 0.0f ? 1.0f : -1.0f) * c->m_samples[0].m_fSpeed * 0.017453292f;
    float limit = (float)fabs(pitch) * range + 200.0f;
    if (STAB_FIX(FixShallowWaterLookAhead)) {
        // MIS-73 (B, FixShallowWaterLookAhead): m_dir is the world velocity (m/s) and the speed slot holds the
        // heading (degrees).  The original took the north component as "pitch": it looked ahead only by the
        // northward speed and mirrored the course on southerly headings.  Look along the heading, as far as
        // the horizontal speed reaches in `range' seconds (+ 200 m).
        float vx = c->m_samples[0].m_dir[0], vz = c->m_samples[0].m_dir[2];
        angle = c->m_samples[0].m_fSpeed * 0.017453292f;
        limit = (float)sqrt(vx * vx + vz * vz) * range + 200.0f;
    }
    float s = fastsin(angle);
    float co = fastcos(angle);
    for (float step = 0.0f; step <= limit; step += 200.0f) {
        double x = step * s + c->m_samples[0].m_pos.m_dX;
        double z = step * co + c->m_samples[0].m_pos.m_dZ;
        if (z > 10800000.0)
            z -= 21600000.0;
        else if (z <= -10800000.0)
            z += 21600000.0;
        if (x >= 21600000.0)
            x -= 43200000.0;
        else if (x < -21600000.0)
            x += 43200000.0;
        float h0, h1, h2, h3;
        m_pScene->m_pTerrain->GetHeights(x, z, &h0, &h1, &h2, &h3);
#define CONTACT_MAX(a, b) ((a) > (b) ? (a) : (b))
        if (CONTACT_MAX(CONTACT_MAX(h0, h1), CONTACT_MAX(h2, h3)) >= floor)
            return true;
#undef CONTACT_MAX
    }
    return false;
}

// FUNCTION: SH3 0x004b4bd0
CSubTargeting::CSubTargeting(SContactObject* player, SContactObject* scene, void* mission, void* p)
{
    m_pTDC = 0;
    m_pSelection = 0;
    g_pSubWeapon = this;
    m_pMission = mission;           // FITTED: stored here (sh3.exe loads p and mission first, 0x4b4bd0)
    m_pScene = (SMissionScene*)p;
    m_pGuns = 0;
    m_pStations = 0;
    m_fTDCTimer = 0;
    m_fNoiseTimer = 0;
    m_n18 = 0;
    m_n1c = 0;
    Init(player, scene);
}

// FUNCTION: SH3 0x004b4c20
CSubTargeting::~CSubTargeting()
{
    g_pSubWeapon = 0;
    CTDC* tdc = m_pTDC;
    if (tdc) {
        tdc->Destroy();
        EngFree(tdc);
    }
    CMisSelection* sel = m_pSelection;
    if (sel) {
        sel->Destroy();
        EngFree(sel);
    }
    delete m_pGuns;
    delete m_pStations;
}

// Feed the TDC with the own boat and the selected target (and fire if asked).
// FUNCTION: SH3 0x004b4c70
void CSubTargeting::UpdateTDC(bool fire)
{
    STAB_DO(if (!m_pTDC || !m_pSelection) return) if (g_bRealismRecognition || m_pTDC->m_bManualSpeed || !m_pTDC->IsInFiringEnvelope(g_nSelPart != -1)) {   // MIS-65
        m_pSelection->SelectPart(-1, 0.0f, 0.0f);
        g_pAimPoint = 0;
    }
    m_pTDC->Observe((STdcContact*)g_pOwnContact, (STdcContact*)g_pSourceContact, g_pAimedContact != 0, fire);
}

// Unit under the view ray (all scene units, not only contacts); with `track` it is also
// reported as a fresh visual contact (g_pHighlighted).
// FUNCTION: SH3 0x004b4ce0
CUnit* CSubTargeting::PickContact(SCamera* cam, bool track, bool normalize)
{
    float best = FLT_MAX;
    CUnit* picked = 0;
    SUnitMotion* motion = 0;
    float pos[3];
    float dir[3];
    float lpos[3];
    float ldir[3];
    pos[0] = cam->m_xf.t[0];
    pos[1] = cam->m_xf.t[1];
    pos[2] = cam->m_xf.t[2];
    cam->m_xf.GetColumn(dir, 2);
    if (pos[1] < 0.0f)
        return 0;
    if (normalize) {
        pos[1] = 0.0f;
        dir[1] = 0.0f;
        Normalize(dir, dir);
    }
    for (SUnitEntry* e = m_pSelection->m_pView->GetUnitEntries(); e; e = e->m_pNext) {
        SUnitEntryObj* eo = e->m_pObject;
        if (!eo)
            continue;
        CUnit* unit = eo->m_pUnit;
        if (!unit || !unit->m_pszClass || !unit->m_pszName || !unit->m_pszCountry)
            continue;
        if (*(int*)unit->m_pszClass == 'LLUN' || *(int*)unit->m_pszName == 'LLUN' || *(int*)unit->m_pszCountry == 'LLUN')
            continue;
        SPickObject* obj = (SPickObject*)unit->m_pObject;
        if (obj == m_pSelection->m_pView->m_pOwnObject || IsOrdnanceType(unit->m_eType))
            continue;
        VectorInverseTransform(lpos, obj->m_xf, pos);
        VectorInverseRotate(ldir, obj->m_xf.m, dir);
        float d = RayBoxDistance(lpos, ldir, obj->m_pGeom->m_box);
        if (d != 0.0f && d < best) {
            best = d;
            picked = unit;
            motion = eo->m_pMotion;
        }
    }
    if (picked && track && picked->m_eType != 0x69 && picked->m_eType != 0xcb && picked->m_eType != 0x132 &&
        picked->m_eType != 0x198) {
        unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)&g_pSim->m_time);
        // MIS-62 (B, FixGunLockKeepsType): flag 1 counts as identified, so the original's type -1 / side -1
        // wiped the contact's type and side (an aircraft then went to the deck gun).  Report the unit's type
        // and side as the visual sensor does (Sensors.cpp: target->m_eType, target->m_nSide, flag 1).
        g_pHighlighted = g_pContactsMgr->UpdateContact((SContactUnit*)picked, now, picked, motion->m_dir,
                                                       picked->m_fHeading, picked->m_fSpeed, 1,
                                                       STAB_FIX_SEL(FixGunLockKeepsType, (int)picked->m_eType, -1),
                                                       STAB_FIX_SEL(FixGunLockKeepsType, (int)picked->m_nSide, -1), 1);
    }
    return picked;
}

// FUNCTION: SH3 0x004b4f20
void LockTargetInView(SCamera* cam, bool lock)
{
    if (lock) {
        if (!g_pHighlighted && g_pSubWeapon)
            g_pSubWeapon->PickContact(cam, true, true);
        Selection_Set(g_pHighlighted, 2, 0);
    } else {
        Selection_Set(0, 2, 0);
    }
}

// Target the contact under the view ray: types 300-306 go to the AA guns, the rest to the deck gun.
// FUNCTION: SH3 0x004b4f70
void FireGunsInView(SCamera* cam)
{
    if (g_pSubWeapon)
        g_pSubWeapon->PickContact(cam, true, true);
    sUnitContact* c = g_pHighlighted;
    if (c) {
        if (c->m_type >= 300 && c->m_type <= 306)
            TargetWithAAGun(c);
        else
            TargetWithDeckGun(c);
    }
}

// Per-frame update of the player's targeting: refresh the own-boat contact, the selection
// (every 0.23 s), the shallow-water/terrain check ahead of the boat (every 0.78 s: within
// 200 m it drops time compression, event 5), drop an aimed contact that is not visual or older
// than 3 s, then the TDC and the gun helpers.
// FUNCTION: SH3 0x004b4fc0
void CSubTargeting::Update(float dt)
{
    STAB_DO(if (!m_pTDC || !m_pSelection || !m_pGuns || !m_pStations) return) unsigned long now = SecondsBetween((_SYSTEMTIME*)&g_StartDate, (_SYSTEMTIME*)&g_pSim->m_time);   // MIS-65: Init found no tube system
    CUnit* own = m_pSelection->m_pView->m_pOwnUnit;
    float range = GetSpeedKnots((SUnitSim*)m_pSelection->m_pView);
    g_pContactsMgr->UpdatePlayerContact((SContactUnit*)own, now, own, m_pSelection->m_pView->m_dir,
                                        own->m_fHeading, range, own->m_nSide);
    m_n18 = *(int*)((char*)m_pMission + 0x27fc);
    for (SSceneEntry* e = m_pSelection->m_pView->GetEntries(); e; e = e->m_pNext) {
        if (e->m_pObject->IsKindOf(0x2dd99997)) {
            SContactObject* node = e->m_pObject->m_pNode2;
            if (node) {
                SContactHolder* h = STAB_SEL(node->subObjects ? (SContactHolder*)node->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0) : 0, (SContactHolder*)node->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0)); STAB_DO(if (!h) continue)   // MIS-64
                if (!h->m_pTarget) {
                    h->m_pTarget = new SelTarget;
                    h->m_pTarget->m_pObject = node;
                }
            }
        }
    }
    m_fNoiseTimer -= dt;
    if (m_fNoiseTimer < 0.0f) {
        m_fNoiseTimer = 0.23f;
        m_pSelection->Update(0.0f, 0.0f);
    }
    m_fTDCTimer -= dt;
    if (m_fTDCTimer < 0.0f) {
        m_fTDCTimer = 0.78f;
        if (g_pOwnContact && IsAreaVisible(g_pOwnContact, 200.0f))
            GetTimeComprManager()->SetTimeCompr(5, 1.0f);
    }
    sUnitContact* aimed = g_pAimedContact;
    if (aimed && (!(aimed->m_flags & 1) || (float)(now - aimed->m_samples[0].m_time) > 3.0f))
        Selection_Set(0, 2, 0);
    UpdateTDC(false);
    if (m_pTDC->m_bLocked)
        m_pTDC->ApplyObservation(g_bRealismRecognition, true);
    m_pGuns->Update(dt);
    m_pStations->Update(dt);
}
#if _MSC_VER >= 1900   // VS2022: CTDC::Destroy gets its own definition. The VC7.1 build has none: its alias filler (recipe.json "aliases") binds the name to ~CTargetPtr, the same code (sh3.exe 0x4b6f80)
class CTargetPtr { public: ~CTargetPtr(); };   // Mission/MisEvTrigObj.h; defined in MisTDC.cpp
void CTDC::Destroy() { reinterpret_cast<CTargetPtr*>(this)->~CTargetPtr(); }   // the TDC's only member with a destructor is m_target (CTargetPtr) at +0
#endif
