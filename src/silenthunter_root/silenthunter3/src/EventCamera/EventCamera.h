// EventCamera.h - interface of EventCamera.act (original name and directory: __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\eventcamera\EventCamera.h"; the EngAlloc
// lines 77, 92 and 185 must stay).
//
// CEventCamera: the "event camera" controller.  Game code sends it events (torpedo launched,
// torpedo impact, ship sinking, ...; messages 1..17); for each event a waypoint object below
// "EventCamera_Waypoints" (tagged with EventProps) gives the camera and target start waypoints
// and the FollowPath behaviour moves a camera object along them.
// EvLaunch*: small controllers on the game objects that detect the events and send them.
#ifndef EVENTCAMERA_EVENTCAMERA_H
#define EVENTCAMERA_EVENTCAMERA_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
//
//
//
#include "TRuntime.h"

#define EVENTPROPS_CLASSID  0x37DE0241
#define EVENTCAMERA_CLASSID 0x37C60C06
#define MAX_EVENTS          18
#define MSG_EVENT_STOP      -97

// The waypoint tag: which event a waypoint object stands for and how to run it.
class EventProps : public sRuntimeInstance
{
public:
    int   m_nEvent;                 // +0x18  "Event" (enum below)
    int   m_nPriority;              // +0x1C  "Priority" (0x80)
    int   m_nIntrSamePrio;          // +0x20  "IntrSamePrio"
    float m_fLifeTime;              // +0x24  "LifeTime" (10)
    char  m_szCameraStart[32];      // +0x28  "WpCameraStart"
    char  m_szTargetStart[32];      // +0x48  "WpTargetStart"
    // Events (the "Event" enum; also the message numbers CEventCamera::Message accepts):
    //    1  torpedo launched (turned into 2 or 3 by the side of the tube, see GetEventSetup)
    //    2  TORPLAUNCH_LFT            3  TORPLAUNCH_RGT
    //    4  TORPEDOCRUISE             5  TORPEDOTARGET (follows the torpedo to its target)
    //    6  TORPEDOIMPACT_FL          7  TORPEDOIMPACT_FR
    //    8  TORPEDOIMPACT_BL          9  TORPEDOIMPACT_BR
    //   10  DEPTHCHARGE              11  SHIPSINK
    //   12  PLANETORPFIRE            13  PLANESINK
    //   14  PLANEEXPLOSION           15  END_UNDERWATER (end of mission)
    //   16  END_SURFACE              17  DEPTHCHARGES_LAUNCH
    // The display names ("Torpedo Launch Left", ...) are in CEventCamera::m_szEvent.
    //
    // One child of "EventCamera_Waypoints" per event carries an EventProps:
    //   Priority      a running event is only replaced by an event of higher priority
    //   IntrSamePrio  NO / YES / CONDITIONAL ("on same key") -- stored, but the event camera
    //                 code of this file never reads it
    //   LifeTime      seconds until the event view ends by itself (default 10)
    //   WpCameraStart / WpTargetStart  names of the first waypoints of the camera path and of
    //                 the target (look-at) path, searched among the event object's children
    //
    // The two start waypoints are re-parented to the objects of the event (the torpedo, the
    // ship, the player's boat...) for as long as the event runs, so the paths move with them.
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    //
    // (The comment lines above keep Clone's EngAlloc on its original line, 77.)
    EventProps(sRuntimeInstance **list);
    EventProps(EventProps &other);
    virtual ~EventProps();          // inline, defined at the end of EventCamera.cpp
    virtual unsigned int GetClassID() { return EVENTPROPS_CLASSID; }
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) EventProps(*this); }
};
ENG_ASSERT_SIZE(EventProps, 0x68);
//
//

// Its runtime class "EventProps" (category 1002).
class EventPropsClass : public CRuntimeProps
{
public:
    EventPropsClass();
    //
    virtual unsigned int GetClassID() { return EVENTPROPS_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new(__FILE__, __LINE__) EventProps(list);
    }
};
struct sCameraShake
{
    float m_fTime;                  // +0x00  phase; 0 = idle
    float m_fMagnitude;             // +0x04
    float m_fFrequency;             // +0x08
    float m_fDuration;              // +0x0C
    float m_fAxis[3];               // +0x10

    sCameraShake() { m_fTime = 0; m_fMagnitude = 1.0f; m_fAxis[0] = 1.0f; m_fAxis[1] = 1.0f; m_fAxis[2] = 1.0f; m_fFrequency = 5.0f; m_fDuration = 5.0f; }
    bool IsActive();
    void Apply(Transform3D &tr);
    void Start(float magnitude, float frequency, float duration);
    void Update(float dt);
};

class CEventCamera;
class IExplosive;           // SH3Collisions/Explosive.h (CHitListener, EventCamera.cpp)
// CEventCamera messages (Message; p1/p2 as noted):
//   1..17   start the event (p1 = source object, p2 = destination object); the view also
//           ends at once when the camera or target object is too far from the player
//   -97     stop the running event (MSG_EVENT_STOP; also sent by the auto pointers when the
//           event's objects are deleted)
//   -98     -> is an event running        -96  -> the event view object (m_Target)
//   -95     fill p1[3]: blur intensity (0..1, fading), camera object, target object
//   -94     -> current event number; p1 receives its name, p2 the remaining lifetime
//   -100    copy the event view's transform onto camera p1 (or the scene camera)
//   -93     torpedo launch events: a small shake when object p1 passes within 0.6 units
//   -92     p1 was hit: torpedo impact shake + blur if p1 is the event's target
//   -91     end-of-mission events: stop the camera path (or the event)
// The camera only reacts while the gameplay option switch 12 is off (UpdateEnabled; the
// option's name is not known from this code).
//
//

class CEventCamera : public sController
{
public:
    sObject      *m_pRoot;                  // +0x040
    sObject      *m_pWaypoints;             // +0x044  "EventCamera_Waypoints"
    sObject       m_Camera;                 // +0x048
    sObject       m_Target;                 // +0x0FC
    sObject      *m_pEventWaypoint[MAX_EVENTS];   // +0x1B0
    sObject      *m_pWaypoint;              // +0x1F8  active event's waypoint object
    sObject      *m_pCameraStart;           // +0x1FC
    sObject      *m_pTargetStart;           // +0x200
    sAutoPointer *m_pCameraObj;             // +0x204
    sAutoPointer *m_pTargetObj;             // +0x208
    int           m_nPriority;              // +0x20C
    int           m_nEvent;                 // +0x210
    int           m_nUnused;                // +0x214
    sCameraShake  m_Shake;                  // +0x218
    float         m_fLifeTime;              // +0x234
    float         m_fBlurTime;              // +0x238
    float         m_fBlurIntensity;         // +0x23C
    bool          m_bActive;                // +0x240
    bool          m_bInitialized;           // +0x241
    bool          m_bEnabled;               // +0x242
    char          m_szEvent[MAX_EVENTS][32];// +0x243
    float         m_fShakeMagnitude;        // +0x484
    float         m_fShakeFrequency;        // +0x488
    float         m_fShakeDuration;         // +0x48C
    float         m_fBlurIntensityCfg;      // +0x490
    float         m_fBlurDuration;          // +0x494
    IExplosive     *m_pListener;            // +0x498
    // UI-38 (new members, fixes on only): the hit-listener registry m_pListener was registered with, and a
    // link to the instance that answered it (the game's collision manager at m_pRoot+0x818; the registry
    // lives exactly as long as it), so that ~CEventCamera can unregister while it still exists.
    void         *m_pReg;                   // 0: not registered through the tracked path
    sAutoPointer  m_RegRef;                 // Get() == 0 once the registry's owner is deleted

    CEventCamera(sRuntimeInstance **list, sObject *root);
    virtual ~CEventCamera();
    virtual unsigned int GetClassID() { return EVENTCAMERA_CLASSID; }
    virtual bool IsKindOf(unsigned int classID);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);

    bool GetEventSetup(int *event, sObject *src, sObject *dst, sObject **camParent, sObject **tgtParent, Transform3D *camTr, Transform3D *tgtTr);
    void OnHit(sObject *obj);
    void StartEvent(int event, sObject *src, sObject *dst);
    sRefTarget *GetTarget();
    void UpdateEnabled();
};
ENG_ASSERT_SIZE(CEventCamera, 0x49C + 4 + sizeof(sAutoPointer));   // UI-38: m_pReg, m_RegRef appended

// The runtime class "EventCamera".
class CEventCameraClass : public CRuntimeProps
{
public:
    CEventCameraClass();            // inline, EventCamera.cpp
    //
    virtual unsigned int GetClassID() { return EVENTCAMERA_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) CEventCamera(list, (sObject *)id0);
    }
};

#endif // EVENTCAMERA_EVENTCAMERA_H
