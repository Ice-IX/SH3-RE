// MisContacts.h -- sensor contacts of the player's side, replicated over the network.
// sh3.exe, Mission subsystem.  The contact list is what the map, the recognition manual, the
// crew reports and the targeting work from; the rules (lifetimes, sensor flags, time
// compression) are described in MisContacts.cpp before CContactsManager::UpdateContact.
#ifndef MISCONTACTS_H
#define MISCONTACTS_H

#include "MissionBase.h"

class CPlatformsInfo;
struct SPlatformInfo;

// The objects contacts are made of (SimData): a CUnit (0x20001000), a CUnitGroup (0x20001001) or a
// CRandomUnitGroupInst (0x20001102), held as their common base CTypeID.  On a unit, CTypeID::m_lTypeID
// holds the unit's controller (sController*, MisUnits.cpp); its target is the unit's 3d object.

// Controller of a 3d object linking it to its selection target (defined in MisSelection.cpp).
struct SelTarget : public sRefTarget {
    sObject* m_pObject;             // +28 the unit's 3d object
    SelTarget();               // 0x4b8600
    virtual ~SelTarget();
};
// The unit's instance node under its 3d object (class 0x7c5c6cff): game/scene.h's CUnitInstance, seen from here.
struct SContactHolder : public sRefTarget {
    CUnit* m_pUnit;            // +28 the unit (CUnitInstance::m_object)
    SelTarget* m_pTarget;      // +2c the selection target (CUnitInstance::m_extra)
};
const float kContactUnknown = -1000.0f;     // speed / range of a report that did not measure it (0x529c78)
// One position report of a contact (a contact keeps the last three).
struct ContactSample {
    unsigned short m_hour;          // +00 game time of the report (the manager's owner is the game time, a SYSTEMTIME:
    unsigned short m_minute;        // +02 its wHour / wMinute; NavMap shows them as the report's time)
    unsigned long m_time;           // +04 mission time of the report, seconds
    CEarthCoords m_pos;             // +08
    float m_dir[3];                 // +28 heading vector
    float m_fHeading;               // +34 degrees; -1000 = unknown
    float m_fSpeed;                // +38 knots; -1000 = unknown

    void GetRenderPos(float* out);

    ContactSample()
    {
        m_minute = 0;
        m_hour = 0;
        m_time = 0;
        m_dir[2] = 0.0f;
        m_dir[1] = 0.0f;
        m_dir[0] = 0.0f;
        m_fSpeed = kContactUnknown;
        m_fHeading = kContactUnknown;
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
#ifndef MISCONTACTS_OOL   // FITTED opt-in (emission order only, pb27; MisContacts.cpp defines it): GetObjectType defined out of class (at sh3.exe's 0x4b2c70)
#define MISCONTACTS_OOL(x) x
#endif
struct sUnitContact : public sAutoList, public MsgNet::CMessage {
    enum { OBJECT_TYPE = 0xc317 };
    ContactSample m_samples[3];     // +030 newest first
    int m_nSamples;                 // +0f0
    CTypeID* m_pUnit;               // +0f4 the contacted unit, group or group instance (0 when lost)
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
    bool m_bShowSensors;            // +128 the map shows the contact's labels and sensor arcs (NavMap: set by a click
                                    //      on its symbol, cleared while it is a bearing line); the save stream
                                    //      reuses it to mark the own contact (InstantSave, HandleMessage)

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
    bool SelectContact(CTypeID* unit);
    sUnitContact* FindContact(CTypeID* unit);
    void SetDisplayInfo(sUnitContact* c, struct SUnitDesc* desc);
    void ForgetUnit(CTypeID* unit);
    void RemoveContact(void* unit);                         // 0x4b3120 (void*: MisUnits passes units and groups)
    sUnitContact* GetClosest(int cls);
    void ClearClosest(int cls);
    void UpdateClosest();
    sUnitContact* GetContact(int which, sUnitContact* from);
    void* CycleTarget(void* current, bool backwards);
    void RemoveUnit(CTypeID* unit);
    sUnitContact* FindNearest(CEarthCoords* pos, int side, unsigned int flags, float maxDist, bool (*filter)(int));
    sUnitContact* FindNearestEx(CEarthCoords* pos, int side, unsigned int flags, float maxDist, void* ctx,
                                bool (*filter)(int), bool (*accept)(sUnitContact*, void*));
    sUnitContact* UpdatePlayerContact(CTypeID* unit, unsigned long time, CEarthCoords* pos, float* dir,
                                      float heading, float speed, int side);
    sUnitContact* UpdateContact(CTypeID* unit, unsigned long time, CEarthCoords* pos, float* dir, float heading,
                                float speed, unsigned int flags, int type, int side, int count);
};

extern sUnitContact* g_pContactList;        // 0x554694
extern sUnitContact* g_pOwnContact;      // 0x554698
extern sUnitContact* g_pSelectedContact;    // 0x55469c
extern CContactsManager* g_pContactsMgr;    // 0x5546a0

#endif // MISCONTACTS_H
