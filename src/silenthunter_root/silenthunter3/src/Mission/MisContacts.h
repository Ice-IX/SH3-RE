// MisContacts.h -- sensor contacts of the player's side, replicated over the network.
// sh3.exe, Mission subsystem.  The contact list is what the map, the recognition manual, the
// crew reports and the targeting work from; the rules (lifetimes, sensor flags, time
// compression) are described in MisContacts.cpp before CContactsManager::UpdateContact.
// Note: MisNet.cpp names the SimData class ids differently (0x20001001 group, 0x20001102
// event); the names used here are this file's reconstruction and not confirmed.
#ifndef MISCONTACTS_H
#define MISCONTACTS_H

#include "MissionBase.h"

class CPlatformsInfo;
struct SPlatformInfo;

// The objects contacts are made of: units (0x20001000), sensor-less reports (0x20001001)
// and friendly units (0x20001102).  Only the members used here.
struct SContactNode {
    char _a[0x2c];
    struct SContactNode2* m_pNode2; // +2c
};
struct SContactNode2 {
    char _a[0x20];
    sRuntimeInstance* m_pRoot;      // +20
};
struct SContactUnitData {           // dynamic state of a unit (SContactUnit::m_pData)
    CEarthCoords m_pos;             // +00
    char _a[0x4c - 0x20];
    int m_nType;                    // +4c
    char _b[0x5c - 0x50];
    int m_nSide;                    // +5c
    char _c[0x78 - 0x60];
    float m_fSpeed;                 // +78
};
struct SContactUnit {
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    SContactNode* m_pNode;          // +04
    char _a[0x0c - 0x08];
    unsigned short m_wReportID;     // +0c net id of a report (0x20001001)
    char _b[0x2c - 0x0e];
    int m_nCount;                   // +2c units in the reported group
    char _c[0x34 - 0x30];
    SContactUnitData* m_pData;      // +34 (on a group: CUnitGroup::m_pLeader, MIS-74)
    char _d[0x3c - 0x38];
    unsigned short m_wNetID;        // +3c net id of a unit
    char _e[0x54 - 0x3e];
    char* m_pszClass;               // +54
    char _f[0x74 - 0x58];
    SContactUnit* m_pReporter;      // +74 (misnamed, MIS-74: CUnit::m_pGroup, the unit's group; 0 = none)
};

// Controller of a 3d object linking it to its selection target (MisSelection's SelTarget).
struct SelTarget : public sRefTarget {
    void* m_pObject;                // +28
    SelTarget();               // 0x4b8600
};
struct SContactHolder : public sRuntimeInstance {
    char _18[0x2c - 0x18];
    SelTarget* m_pTarget;      // +2c
};
const float kContactUnknown = -1000.0f;     // speed / range of a report that did not measure it (0x529c78)
// One position report of a contact (a contact keeps the last three).
struct ContactSample {
    unsigned short m_reporterId;    // +00 id of the reporting unit (from the manager's owner)
    unsigned short m_reporterId2;   // +02
    unsigned long m_time;           // +04 mission time of the report, seconds
    CEarthCoords m_pos;             // +08
    float m_dir[3];                 // +28 heading vector
    float m_fSpeed;                 // +34 (misnamed, MIS-74: the HEADING) -1000 = unknown
    float m_fRange;                 // +38 (misnamed, MIS-74: the SPEED) -1000 = unknown

    void GetRenderPos(float* out);

    ContactSample()
    {
        m_reporterId2 = 0;
        m_reporterId = 0;
        m_time = 0;
        m_dir[2] = 0.0f;
        m_dir[1] = 0.0f;
        m_dir[0] = 0.0f;
        m_fRange = kContactUnknown;
        m_fSpeed = kContactUnknown;
    }
};

// Where a contact came from (UpdateContact): the reported object's class 0x20001102 gives
// FRIENDLY, 0x20001001 OWN; otherwise SENSOR when the object has a reporting unit, else REPORTED.
// Only SENSOR and REPORTED contacts are candidates for targeting (FindNearest).
enum EContactKind {         // (misnamed, MIS-74: what the values really mean is in the comments)
    CONTACT_OWN = 0,        // a group (its members are kind 1)
    CONTACT_SENSOR = 1,     // a unit in a group
    CONTACT_REPORTED = 2,   // a loose unit (not in a group)
    CONTACT_FRIENDLY = 3,   // a report of a random group
};

// Network object type 0xc317 ("sUnitContact").
#ifndef MISCONTACTS_ORDER   // FITTED opt-ins (emission order only, pb27; MisContacts.cpp defines both): a class operator delete
// with a late call (??_G sUnitContact in end sweep 4) and GetObjectType defined out of class (at sh3.exe's 0x4b2c70)
#define MISCONTACTS_ORDER(x)
#define MISCONTACTS_OOL(x) x
#endif
struct sUnitContact : public sAutoList, public MsgNet::CMessage {
    enum { OBJECT_TYPE = 0xc317 };
MISCONTACTS_ORDER(static void operator delete(void* p) { EngFree(p); MC_L4(); })  // FITTED opt-in (emission order only)
    ContactSample m_samples[3];     // +030 newest first
    int m_nSamples;                 // +0f0
    SContactUnit* m_pUnit;          // +0f4 the contacted unit (0 when lost)
    struct SContactHolder* m_pSubObj;   // +0f8 selection holder of the unit's 3d object
    int m_type;                     // +0fc
    unsigned int m_flags;           // +100 sensor flags of the last report
    unsigned int m_prevFlags;       // +104
    int m_side;                     // +108
    int m_nSizeClass;               // +10c (CContactSettings::GetSizeClass of the group size)
    bool m_bRemoved;                // +110
    SPlatformInfo* m_pInfo;         // +114
    SPlatformInfo* m_pDisplayInfo;  // +118
    int m_kind;                     // +11c EContactKind
    float m_fNoise;                 // +120
    unsigned long m_lifetime;       // +124 seconds before the contact expires
    bool m_bLocal;                  // +128

    sUnitContact(bool remote);
    sUnitContact(sUnitContact** list);
    virtual ~sUnitContact();
    void Init();
    float DistanceTo(CEarthCoords* pos);

    // IBaseObject
    virtual void* GetInterface(unsigned int iid, unsigned short cls);
    virtual unsigned short GetObjectType() MISCONTACTS_OOL({ return OBJECT_TYPE; })
    // IMessage
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(MsgNet::CMsgStream* s);

    static const char* GetStaticName() { return "sUnitContact"; }
    static MsgNet::TObjectCreator<sUnitContact, OBJECT_TYPE> s_creator;
};

// The contacts manager controller (one per mission, g_pContactsMgr).
struct CContactsManager : public sController, public MsgNet::CMessage, public MsgNet::ISaveLoad {
    enum { CLASS_ID = 0x82347230, OBJECT_TYPE = 0xfdd7 };

    CPlatformsInfo* m_pPlatforms;   // +68
    unsigned int m_newFlags;        // +6c sensor flags of contacts gained since last poll
    sUnitContact* m_pClosest[5];    // +70 closest new contact per class
    float m_fTimer;                 // +84
    struct SOwner* m_pOwner;        // +88
    MsgNet::SIDNet m_id;            // +8c

    CContactsManager(sRuntimeInstance** list, struct SOwner* owner, CPlatformsInfo* platforms);
    virtual ~CContactsManager();

    // sVirtual / sController
    virtual unsigned int GetClassID() { return CLASS_ID; }
    virtual bool IsKindOf(unsigned int id) { return id == CLASS_ID || sController::IsKindOf(id); }
    virtual void Action(float dt);
    // IBaseObject
    virtual void* GetInterface(unsigned int iid, unsigned short cls);
    virtual unsigned short GetObjectType() { return OBJECT_TYPE; }
    virtual MsgNet::SIDNet& GetID() { return m_id; }
    virtual bool HandleMessage(MsgNet::IBaseObject* from);
    // IMessage
    virtual unsigned int GetPhysicalDest() { return 2; }
    virtual void Serialize(MsgNet::CMsgStream* s) {}
    // ISaveLoad
    virtual int InstantSave(MsgNet::IMessenger* m, const char* const a, const char* const b);

    void ClearNewContacts();
    bool SelectContact(SContactUnit* unit);
    sUnitContact* FindContact(SContactUnit* unit);
    void SetDisplayInfo(sUnitContact* c, struct SUnitDesc* desc);
    void ForgetUnit(SContactUnit* unit);
    void RemoveContact(void* unit);                         // 0x4b3120 (void*: MisUnits passes units and groups)
    sUnitContact* GetClosest(int cls);
    void ClearClosest(int cls);
    void UpdateClosest();
    sUnitContact* GetContact(int which, sUnitContact* from);
    void* CycleTarget(void* current, bool backwards);
    void RemoveUnit(SContactUnit* unit);
    sUnitContact* FindNearest(CEarthCoords* pos, int side, unsigned int flags, float maxDist, bool (*filter)(int));
    sUnitContact* FindNearestEx(CEarthCoords* pos, int side, unsigned int flags, float maxDist, void* ctx,
                                bool (*filter)(int), bool (*accept)(sUnitContact*, void*));
    sUnitContact* UpdatePlayerContact(SContactUnit* unit, unsigned long time, CEarthCoords* pos, float* dir,
                                      float speed, float range, int side);
    sUnitContact* UpdateContact(SContactUnit* unit, unsigned long time, CEarthCoords* pos, float* dir, float speed,
                                float range, unsigned int flags, int type, int side, int count);
};

extern sUnitContact* g_pContactList;        // 0x554694
extern sUnitContact* g_pOwnContact;      // 0x554698
extern sUnitContact* g_pSelectedContact;    // 0x55469c
extern CContactsManager* g_pContactsMgr;    // 0x5546a0

#endif // MISCONTACTS_H
