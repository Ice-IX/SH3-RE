// MisContacts.cpp -- sensor contacts of the player's side.
// Every sensor report (own sensors, radio reports from other units, the player's own unit)
// becomes an sUnitContact, a network-replicated object kept in g_pContactList and owned by
#define MISCONTACTS_OOL(x) ;  // the CContactsManager controller (MISCONTACTS_OOL: GetObjectType out of class, MisContacts.h).  The player's targeting helper (CSubTargeting, g_pSubWeapon, 0x4b3f80-0x4b51ff) is MisTargeting.cpp.
#include "../Stability/Stability.h"
STAB_SWITCH(FixContactRangeNoise, 0)   // A3-G2-16
STAB_SWITCH(FixContactSampleFields, 1) // TD-13
#include "MisContacts.h"
#include "PlatformsInfo.h"
#include <float.h>

#include "../game/GameSim.h"          // CGameSim, g_pSim
#include "MisFight.h"


extern struct _SYSTEMTIME g_StartDate;                        // 0x554a8c
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0
void __cdecl Selection_OnContactRemoved(sUnitContact* c);   // 0x4b8650 (MisSelection.cpp)
int __cdecl GetUnitCategory(int type);                      // 0x47b6b0
// (distances: sh3.exe's CEarthCoords::FastDistanceTo, 0x4ab260)

// --- Views of objects owned by other TUs (only the members used here) -------------
#include "ContactSettings.h"
#include "../ModApi/ModHooks.h"             // SH3MOD_TC_CAUSE (5H H2): the game's call without the mod API


#include "../Menu/RadioReports.h"
extern CRadioReports* g_pRadioReports;          // 0x55408c (Menu/RadioReports.cpp)

#include "TDC.h"

#include "MisSelection.h"             // CMisSelection (its view: PlayerBoatCtl.h), the selection's globals

#include "SonarStation.h"
#include "RadarStation.h"

float __cdecl RandomFloat(float lo, float hi);                          // 0x417ee0
void __cdecl ShowGameMessage(int channel, int id, int arg);                 // 0x4b8490
bool SendCommand(int cmd, intptr_t a, intptr_t b, intptr_t c);                         // 0x50fa20
bool __cdecl IsInRange(sController* ctl, sUnitContact* c, float range);         // 0x4c23e0 (CrewAI.cpp)
bool __cdecl CheckGunTarget(sController* unit, sUnitContact* c, int gun, int* result);  // 0x4c2310 (MisFight.cpp; returns bool in al)


// Player targeting (one instance, g_pSubWeapon).
#include "SubTargeting.h"
extern bool g_bRealismRecognition;   // 0x5546c8 (MisTargeting.cpp)
// (0x5547f0 is g_pAimedContact, declared above)
intptr_t GetPlayerContactPlatform(); bool TargetWithDeckGun(sUnitContact* c);
bool TargetWithAAGun(sUnitContact* c);
bool PointInBox(float* box, float* p);
sUnitContact* g_pContactList;           // 0x554694
sUnitContact* g_pOwnContact;         // 0x554698
sUnitContact* g_pSelectedContact;       // 0x55469c
CContactsManager* g_pContactsMgr;       // 0x5546a0
char g_ContactName[32];                 /* 0x5546a4 */ struct SContactFlagName { int flag; char* name; }; SContactFlagName g_ContactFlagNames[] = { { 1, "V" }, { 2, "R" }, { 4, "S" }, { 8, "H" }, { 0x10, "W" }, { 0x20, "D" }, { 0x40, "M" } }; const float kContactTimerStep = 7.13f;   /* 0x529c7c: seconds between two sweeps of the contact list (CContactsManager::Action) */   // 0x53d088: {flag, letter} table no code reads
namespace MsgNet { template <> inline void TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::operator delete(void *p) { EngFree(p); } }  // specialised here
// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:
// FUNCTION: SH3 0x0051b3c0
// FUNCTION: SH3 0x0051ca30
MsgNet::TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE> sUnitContact::s_creator;

inline float* GetRenderOrigin()
{
    return g_pSim->m_loader->root->local.t;   // the root sector's origin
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

// FUNCTION: SH3 0x004b2710 TObjectCreator<sUnitContact>::GetCreator
// FUNCTION: SH3 0x004b2720 TObjectCreator<sUnitContact>::GetName

// Contact tracking the given unit, or 0.
inline sUnitContact* LookupContact(CTypeID* unit)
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

// Warship / merchant type ranges; the out-of-line copies fold with PageMuseum.cpp's (0x467300, 0x467320).
inline bool IsWarshipType(int type) { if (type >= 0 && type <= 13) return true; return false; }
inline bool IsMerchantType(int type) { if (type >= 200 && type <= 203) return true; return false; }

// FUNCTION: SH3 0x004b3710
sUnitContact* CContactsManager::UpdateContact(CTypeID* unit, unsigned long time, CEarthCoords* pos, float* dir,
                                              float heading, float speed, unsigned int flags, int type, int side,
                                              int count)
{
    sUnitContact* c = LookupContact(unit);
    bool created = false;
    if (!c) {
        c = new(__FILE__, __LINE__) sUnitContact(&g_pContactList);
        created = true;
    }
    if (c->m_bRemoved)
        return 0;
    if (!c->m_pSubObj && unit && unit->GetTypeID() == 0x20001000 && unit->m_lTypeID)
        c->m_pSubObj = (CUnitInstance*)((sObject*)((sController*)unit->m_lTypeID)->target)->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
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
    c->m_samples[0].m_hour = m_pTime->wHour;
    c->m_samples[0].m_minute = m_pTime->wMinute;
    c->m_samples[0].m_fHeading = heading;
    c->m_samples[0].m_fSpeed = speed;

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
    if (unit->IsType(0x20001102))
        c->m_kind = CONTACT_FRIENDLY;
    else if (unit->IsType(0x20001001))
        c->m_kind = CONTACT_OWN;
    else if (((CUnit*)unit)->m_pGroup)
        c->m_kind = CONTACT_SENSOR;
    else
        c->m_kind = CONTACT_REPORTED;
    if (c->m_nSamples == 1 || !c->m_pInfo)
        c->m_pInfo = unit->IsType(0x20001000) ? m_pPlatforms->Find(((CUnit*)unit)->m_pszClass) : 0;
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
                SH3MOD_TC_CAUSE(10, SH3TC_NEW_CONTACT, sh3mod::TcContactUnit(c));
        }
        if ((flags & 0x3f) && (c->m_kind == CONTACT_SENSOR || c->m_kind == CONTACT_REPORTED)) {
            if (type >= 300 && type <= 306)
                SH3MOD_TC_CAUSE(12, SH3TC_NEW_CONTACT, sh3mod::TcContactUnit(c));
            else
                SH3MOD_TC_CAUSE(11, SH3TC_NEW_CONTACT, sh3mod::TcContactUnit(c));
        }
    }
    if (c->m_kind == CONTACT_SENSOR) {
        // MIS-57: no group contact for a leaderless group
        if (STAB_SEL(!LookupContact(((CUnit*)unit)->m_pGroup) && ((CUnit*)unit)->m_pGroup->m_pLeader,
                     !LookupContact(((CUnit*)unit)->m_pGroup))) {
            CUnit* leader = ((CUnit*)unit)->m_pGroup->m_pLeader;
            UpdateContact(((CUnit*)unit)->m_pGroup, time, leader, dir, leader->m_fHeading, speed, flags, leader->m_eType,
                          leader->m_nSide, ((CUnit*)unit)->m_pGroup->m_units.m_size);
        }
    }
    if (created)
        g_pRadioReports->AddContact(c);
    return c;
}

// The player's own unit is a contact too (g_pOwnContact), refreshed every frame.
// FUNCTION: SH3 0x004b3490
sUnitContact* CContactsManager::UpdatePlayerContact(CTypeID* unit, unsigned long time, CEarthCoords* pos,
                                                    float* dir, float heading, float speed, int side)
{
    if (!g_pOwnContact) {
        sUnitContact* own = new(__FILE__, __LINE__) sUnitContact(&g_pOwnContact);
        g_pOwnContact = own;
        if (unit->GetTypeID() == 0x20001000 && unit->m_lTypeID)
            g_pOwnContact->m_pSubObj = (CUnitInstance*)((sObject*)((sController*)unit->m_lTypeID)->target)->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
    }
    if (g_pOwnContact->m_nSamples < 3)
        g_pOwnContact->m_nSamples++;
    for (int i = g_pOwnContact->m_nSamples - 1; i > 0; i--)
        g_pOwnContact->m_samples[i] = g_pOwnContact->m_samples[i - 1];
    g_pOwnContact->m_samples[0].m_pos = *pos;
    float* d = g_pOwnContact->m_samples[0].m_dir;
    d[0] = dir[0];
    d[1] = dir[1]; d[2] = dir[2];
    g_pOwnContact->m_samples[0].m_time = time;
    g_pOwnContact->m_samples[0].m_hour = m_pTime->wHour;
    g_pOwnContact->m_samples[0].m_minute = m_pTime->wMinute;
    g_pOwnContact->m_samples[0].m_fHeading = heading;
    g_pOwnContact->m_samples[0].m_fSpeed = speed;
    g_pOwnContact->m_side = side;
    g_pOwnContact->m_pUnit = unit;
    g_pOwnContact->m_lifetime = 0;
    if (g_pOwnContact->m_nSamples == 1) {
        g_pOwnContact->m_pInfo = unit->IsType(0x20001000) ? m_pPlatforms->Find(((CUnit*)unit)->m_pszClass) : 0;
        g_pOwnContact->m_pDisplayInfo = g_pOwnContact->m_pInfo;
    }
    return g_pOwnContact;
}

// FUNCTION: SH3 0x004b2730
void sUnitContact::Init()
{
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
    m_bShowSensors = false;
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
intptr_t GetPlayerContactPlatform()
{
    if (g_pOwnContact && g_pOwnContact->m_pInfo)
        return ENG_X64_OR_X86((intptr_t)g_pOwnContact->m_pInfo->m_pPlatform, *(int*)g_pOwnContact->m_pInfo);   // SPlatformInfo::m_pPlatform (x86: the first dword, as 1.4b)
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
                STAB_DO(for (int k = 0; k < 5; k++) if (m_pClosest[k] == expired) m_pClosest[k] = 0)   /* MIS-59 */ STAB_DO(if (g_pSubWeapon && g_pSubWeapon->m_pSonarStation && g_pSubWeapon->m_pSonarStation->m_pReportContact == expired) g_pSubWeapon->m_pSonarStation->m_pReportContact = 0) delete expired;   // MIS-60: the sonar-tracking slot (+1c)
            }
        }
    }
    sRefTarget::Action(dt);
}

// FUNCTION: SH3 0x004b29f0
bool CContactsManager::SelectContact(CTypeID* unit)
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
sUnitContact* CContactsManager::FindContact(CTypeID* unit)
{
    return LookupContact(unit);
}

// FUNCTION: SH3 0x004b2a70
void CContactsManager::SetDisplayInfo(sUnitContact* c, CPlatform* desc)
{
    if (c) {
        c->m_pDisplayInfo = desc ? m_pPlatforms->Find(desc->m_szClassName) : 0;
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
void CContactsManager::ForgetUnit(CTypeID* unit)
{
    STAB_DO(if (g_pSubWeapon && g_pSubWeapon->m_pSonarStation && g_pSubWeapon->m_pSonarStation->m_pTarget == (CUnit*)unit) g_pSubWeapon->m_pSonarStation->m_pTarget = 0)   // MIS-78: the hydrophone kept the deleted unit (both deletion routes come here)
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

// FUNCTION: SH3 0x004b2b50
int CContactsManager::InstantSave(MsgNet::IMessenger* m, const char* const a, const char* const b)
{
    if (g_pOwnContact) {
        g_pOwnContact->m_To = m_id;
        g_pOwnContact->m_bShowSensors = true;
        m->Post(g_pOwnContact, 0, 0);
    }
    for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
        c->m_To = m_id;
        c->m_bShowSensors = false;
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
    if (c->m_bShowSensors) {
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
inline unsigned short sUnitContact::GetObjectType() { return OBJECT_TYPE; }  // out of class (MISCONTACTS_OOL); folded with TObjectCreator<sUnitContact>::GetType
// FUNCTION: SH3 0x004b2c80
// MsgNet::TObjectCreator<sUnitContact>::`scalar deleting destructor'
// FUNCTION: SH3 0x004b2cc0
// CContactsManager `vector deleting destructor' adjustor (IBaseObject, this-0x40)
// FUNCTION: SH3 0x004b2cd0
// CContactsManager `vector deleting destructor' adjustor (IMessage, this-0x44)
// FUNCTION: SH3 0x004b2ce0
// CContactsManager `vector deleting destructor' adjustor (ISaveLoad, this-0x64)

// FUNCTION: SH3 0x004b2cf0
sUnitContact::sUnitContact(bool remote)
    : sAutoList(0), MsgNet::CMessage(true)
{
    Init();
}

// FUNCTION: SH3 0x004b2de0
// sUnitContact `vector deleting destructor' adjustor (IBaseObject, this-0xc)
// FUNCTION: SH3 0x004b2df0
// sUnitContact `vector deleting destructor' adjustor (IMessage, this-0x10)

// FUNCTION: SH3 0x004b2e00
sUnitContact* g_stabCrewPromptContact;   // GA-09: the contact the layout's crew order prompt is open for (SH3/Pages/PageLayout.cpp); cleared here when it is freed
sUnitContact::~sUnitContact()
{
    STAB_DO(if (g_stabCrewPromptContact == this) g_stabCrewPromptContact = 0)   // GA-09
}

// FUNCTION: SH3 0x004b2e40
float sUnitContact::DistanceTo(CEarthCoords* pos)
{
    double dx = m_samples[0].m_pos.m_dX - pos->m_dX;
    double dz = m_samples[0].m_pos.m_dZ - pos->m_dZ;
    float dy = m_samples[0].m_pos.m_fY - pos->m_fY;
    return (float)sqrt(dy * dy + dz * dz + dx * dx);
}

// FUNCTION: SH3 0x004b2e80
CContactsManager::CContactsManager(sRuntimeInstance** list, SYSTEMTIME* time, CPlatformsInfo* platforms)
    : sController(list), MsgNet::CMessage(true)
{
    g_pContactsMgr = this;
    m_pTime = time;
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
namespace MsgNet { template <> inline IBaseObject *TObjectCreator<sUnitContact, sUnitContact::OBJECT_TYPE>::CreateObject() { return new("../MessageNet/IMessageNet.h", 285) sUnitContact(false); } }  // specialised, body and literal file/line as IMessageNet.h

// FUNCTION: SH3 0x004b3380
sUnitContact::sUnitContact(sUnitContact** list)
    : sAutoList((sAutoList**)list), MsgNet::CMessage(true)
{
    Init();
}

// The creator's dynamic initializer (IObjectCreator::Register) and its atexit destructor:
// FUNCTION: SH3 0x004b3470
// sUnitContact `scalar deleting destructor'

// FUNCTION: SH3 0x004b2f80
void CContactsManager::UpdateClosest()
{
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
        sUnitContact* own = g_pOwnContact; STAB_RET(!own) int ownSide = own->m_side, side = c->m_side;   // MIS-67: no own contact yet (nothing counted so far: the same as skipping every contact)
        if (!((ownSide == 2 && side == 1) || (ownSide == 1 && side == 2)))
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
{
    sUnitContact* c = LookupContact((CTypeID*)unit);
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
sUnitContact* CContactsManager::FindNearest(CEarthCoords* pos, int side, unsigned int flags, float maxDist,
                                            bool (*filter)(int))
{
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
{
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

// The MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream (the out-of-line copies live in
// other objects, except ReadBytes, defined here).
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CContactArchive;

// FUNCTION: SH3 0x004b36b0
bool CNetStream::ReadBytes(void* data, unsigned int n)
{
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
inline const char* InfoName(SPlatformInfo* info)
{
    return info && info->m_pPlatform ? info->m_pPlatform->m_szClassName : "";
}

// Network/save form of a contact: samples, the unit's net ID (unit, report or friendly unit),
// type/flags/side, the platform names of the real and the displayed class, kind, noise,
// lifetime and whether it is the own-boat contact.
// TD-13 (B, FixContactSampleFields): 1.4b writes the three samples as one raw block of 0xc0 bytes (0x4b3c35-0x4b3c48:
// SerializeBlock(this + 0x30, 0xc0), WriteBytes 0x4856b0 / ReadBytes 0x4b36b0), the memory image of ContactSample[3]
// including CEarthCoords' vftable pointer, and a load writes the stored pointer back into the object.  A save or a
// message of another build (another vftable address; on x64 another size of the whole block) then gives the sample's
// position a foreign vftable.  The fix writes each sample field by field in exactly that x86 memory form (0x40 bytes
// per sample, little-endian as the raw block):
//   +00 m_hour (2)  +02 m_minute (2)  +04 m_time (4)  +08 the vftable slot: on x86 the object's own vftable pointer
//   as 1.4b writes it (so a save written with the fix loads as today with the fix off), on x64 0; ignored on load
//   (the object keeps its own)  +0c m_pos.m_lTypeID (4)  +10 m_pos.m_dX (8)  +18 m_pos.m_dZ (8)  +20 m_pos.m_fY (4)  +24 padding
//   (written as 0, ignored)  +28 m_dir[3] (12)  +34 m_fHeading (4)  +38 m_fSpeed (4)  +3c padding (0, ignored)
// so an x86 build reads 1.4b's block (apart from the two padding words, which 1.4b fills with whatever the memory
// held, the bytes are 1.4b's) and an x64 build reads them (it writes 0 into the vftable slot).  A block cut short by
// the end of the stream leaves the samples as they were (1.4b fills them byte by byte up to the end).  The x64 build
// has no raw form to fall back to (its ContactSample is 0x48 bytes): there the field form is used whatever the switch.
// A load reads the field form whatever the switch on x86 too (the user's decision, 2026-12-16): the switch only
// chooses the writer, so an x86 build with the switch off never takes a stored vftable pointer (an x64 save's 0, or
// another build's address) into its samples.  The bytes read are the same in both forms.
static const unsigned int kStabSampleBytes = 0x40;
static void StabPackSample(const ContactSample& c, unsigned char* b)
{
    memset(b, 0, kStabSampleBytes);
    unsigned long t = c.m_time;
    long id = c.m_pos.m_lTypeID;
    memcpy(b + 0x00, &c.m_hour, 2);
    memcpy(b + 0x02, &c.m_minute, 2);
    memcpy(b + 0x04, &t, 4);
#ifndef _WIN64
    memcpy(b + 0x08, &c.m_pos, 4);      // the vftable slot: the object's own pointer, as 1.4b (x64: left 0)
#endif
    memcpy(b + 0x0c, &id, 4);
    memcpy(b + 0x10, &c.m_pos.m_dX, 8);
    memcpy(b + 0x18, &c.m_pos.m_dZ, 8);
    memcpy(b + 0x20, &c.m_pos.m_fY, 4);
    memcpy(b + 0x28, c.m_dir, 12);
    memcpy(b + 0x34, &c.m_fHeading, 4);
    memcpy(b + 0x38, &c.m_fSpeed, 4);
}
static void StabUnpackSample(ContactSample& c, const unsigned char* b)
{
    unsigned long t = 0;
    long id = 0;
    memcpy(&c.m_hour, b + 0x00, 2);
    memcpy(&c.m_minute, b + 0x02, 2);
    memcpy(&t, b + 0x04, 4);
    memcpy(&id, b + 0x0c, 4);
    c.m_time = t;
    c.m_pos.m_lTypeID = id;
    memcpy(&c.m_pos.m_dX, b + 0x10, 8);
    memcpy(&c.m_pos.m_dZ, b + 0x18, 8);
    memcpy(&c.m_pos.m_fY, b + 0x20, 4);
    memcpy(c.m_dir, b + 0x28, 12);
    memcpy(&c.m_fHeading, b + 0x34, 4);
    memcpy(&c.m_fSpeed, b + 0x38, 4);
}
// The three samples in that form, both directions.  Out of line (noinline): inlined, it changed cl's inlining of the
// stream helpers in the rest of Serialize (the later 4-byte blocks then read the stream inline, not through ReadBytes).
static __declspec(noinline) void StabSerializeSamples(CContactArchive* ar, ContactSample* samples)
{
    unsigned char b[3 * kStabSampleBytes];
    int k;
    if (ar->writing) {
        for (k = 0; k < 3; k++)
            StabPackSample(samples[k], b + k * kStabSampleBytes);
        ar->WriteBytes(b, sizeof(b));
    } else if (ar->ReadBytes(b, sizeof(b))) {
        for (k = 0; k < 3; k++)
            StabUnpackSample(samples[k], b + k * kStabSampleBytes);
    }
}
#ifdef _WIN64
#define STAB_SAMPLE_FIELDS() true       // (no raw x86 form on x64: see above)
#else
#define STAB_SAMPLE_FIELDS() STAB_FIX(FixContactSampleFields)
#endif

// FUNCTION: SH3 0x004b3c10
void sUnitContact::Serialize(MsgNet::CMsgStream* s)
{
    CContactArchive* ar = (CContactArchive*)s;
    ar->Serialize(&m_To);
    if (!ar->writing || STAB_SAMPLE_FIELDS())   // TD-13: field by field in the x86 form of 1.4b's raw block (a load always)
        StabSerializeSamples(ar, m_samples);
    else
        ar->SerializeBlock(m_samples, sizeof(m_samples));
    ar->SerializeInt(&m_nSamples);
    if (ar->writing) {
        MsgNet::SIDNet id;
        id.SetNil();
        id.machine = 0;
        if (m_pUnit) {
            switch (m_pUnit->GetTypeID()) {
            case 0x20001000:
                id.id = ((CUnit*)m_pUnit)->m_ID.id;
                break;
            case 0x20001001:
                id.id = ((CUnitGroup*)m_pUnit)->m_ID.id;
                break;
            case 0x20001102:
                id.id = ((CRandomUnitGroupInst*)m_pUnit)->m_ID.id;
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
            m_pUnit = (CTypeID*)CSimData::ms_pstSimData->m_pIDManager->FindObject(id);
        m_pSubObj = 0;
        if (m_pUnit && m_pUnit->GetTypeID() == 0x20001000 && m_pUnit->m_lTypeID)
            m_pSubObj = (CUnitInstance*)((sObject*)((sController*)m_pUnit->m_lTypeID)->target)->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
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
    ar->SerializeUChar((unsigned char*)&m_bShowSensors);
}

// Distance along the ray origin + t*dir to the box {min[3], max[3]}, 0 when missed.

// Contact list navigation: 0 own unit, 1 last contact, 2 next, 3 previous.

// Next/previous selectable target object after `current` (a scene object).

// The periscope/UZO bearing forwarded to the TDC (PeriscopeView.cpp's callers).


// ---------------------------------------------------------------------------
// CSubTargeting: the player's targeting (TDC, selection, guns).
// ---------------------------------------------------------------------------

bool __cdecl IsOrdnanceType(int type);                       // 0x467360
float __cdecl GetSpeedKnots(class unit_Ship* unit);             // 0x4b7f90 (Logging.cpp)

// Contact under the view ray of the periscope/UZO camera (fresh, enemy-visible contacts only).

// True when terrain rises above the contact's depth within `range` metres ahead of it.

// Unit under the view ray (all scene units, not only contacts); with `track` it is also
// reported as a fresh visual contact (g_pHighlighted).

// Per-frame update of the player's targeting.
