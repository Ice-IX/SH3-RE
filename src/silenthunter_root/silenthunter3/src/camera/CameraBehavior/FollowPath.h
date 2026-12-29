// FollowPath.h - CFollowPath, the exported render controller that moves its object along a chain of
// Bezier waypoints (name attested by __FILE__).  IsKindOf and SetSpeedCoef are
// exported inline members (from 0x100052a0).
// re/archive/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_FOLLOWPATH_H
#define CAMERABEHAVIOR_FOLLOWPATH_H
#include "CBCommon.h"

#define FOLLOWPATH_CLASSID 0x1FEABC00
#define FOLLOWPATH_INTERFACE 0xDA6D6757 // Message: -> IFollowPath *;  FOLLOWPATH_FINDNAME (p1 = object): p1 if named as the start waypoint
#define FOLLOWPATH_FINDNAME 0x7534D237
#define FOLLOWPATH_EVENT 0xC1525E07     // sent to the object's controllers: (event name, IFollowPath *);  BEZIERWP_INTERFACE: -> IBezierWP *
// (BEZIERWP_INTERFACE comes from BezierWaypoint.h below; this line keeps the line numbering)

// BezierWaypoint.act's curve (sBezier) and waypoint interface.  The interface stays declared here as IBezierWP, with
// IBezierWaypoint's slots up to GetEventName: CameraBehavior's exports spell it "class IBezierWP" (BezierWaypoint.h's
// IBezierWaypoint is a struct), so the class name is part of the exported members' names.
#include "../../BezierWaypoint/BezierWaypoint.h"   // sBezier, BEZIERWP_INTERFACE
class IBezierWP
{   public:
    virtual float GetSpeed() = 0; virtual void SetSpeed(float speed) = 0; virtual int IsLinInterpSpeed() = 0;
    virtual void SetLinInterpSpeed(bool on) = 0; virtual IBezierWP *GetNext() = 0; virtual unsigned int *GetLink() = 0;
    virtual sBezier *GetBezier() = 0; virtual sBezier *UpdateBezier(bool recurse) = 0; virtual float GetWaitTime() = 0;
    virtual void SetTangent(float (&t)[3]) = 0; virtual float *GetTangent() = 0; virtual void SetLink(unsigned int *id, void *from) = 0;
    virtual void ClearLink() = 0; virtual int GetEventCount() = 0; virtual float GetEventCoef(int i) = 0;
    virtual char *GetEventName(int i) = 0;
};

// The interface CFollowPath answers to message 0xDA6D6757 (vftable 0x1000d9d0: three pure slots).
class IFollowPath
{ public: virtual void Freeze(bool b) = 0; virtual void GoNow() = 0; virtual void SetSpeedCoef(float c) = 0; };

class CAMERABEHAVIOR_API CFollowPath : public sRenderController, public IFollowPath
{
public:
    char       m_szStart[32];       // +0x44  "Start_waypoint"
    char       m_szTarget[32];      // +0x64  "Target_waypoint"
    bool       m_bInit;             // +0x84
    sObject   *m_pRoot;             // +0x88  searched for the start waypoint (else the global list)
    unsigned int m_nWPClassID;      // +0x8C  the class ID of "BezierWP"
    sObject   *m_pTarget;           // +0x90  "CameraTarget#"
    IBezierWP *m_pWP;               // +0x94
    float      m_fT;                // +0x98
    float      m_fWait;             // +0x9C
    bool       m_bFrozen;           // +0xA0

    CFollowPath(sRuntimeInstance **list, sObject *root); CFollowPath(CFollowPath &other);
    virtual ~CFollowPath();
    virtual unsigned int GetClassID(); virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPATH_CLASSID || sRenderController::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Stop();
    virtual bool Render(sCamera *cam, Transform3D *tr, bool b) { return true; }
    virtual void Freeze(bool b); virtual void GoNow(); virtual void SetSpeedCoef(float c) {}

    IBezierWP *GetFirstBezierWP(); CFollowPath *GetTargetFP(); void Initialize();
    void CheckForEvents(float from, float to, IBezierWP *wp); void ActionMove(float dt, sBezier *bz, IBezierWP *next, float (&pos)[3]);
};
#ifdef CAMERABEHAVIOR_EXPORTS    // the runtime class is the camera DLL's own
class CRuntimeFollowPath : public CRuntimeProps
{
public:
    CRuntimeFollowPath();
    virtual unsigned int GetClassID() { return FOLLOWPATH_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPATH_CLASSID || sRuntimeClass::IsKindOf(id); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    { return new(__FILE__, __LINE__) CFollowPath(list, (sObject *)id0); }
};
#endif
#endif // CAMERABEHAVIOR_FOLLOWPATH_H
