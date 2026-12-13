// FollowPath.h - CFollowPath, the exported render controller that moves its object along a chain
// of Bezier waypoints (original name and directory: __FILE__ "e:\ubi_projects\silenthunter_root\
// silenthunter3\src\camera\camerabehavior\FollowPath.h"; EngAlloc line 69 must stay).  The
// exported inline members IsKindOf and SetSpeedCoef are emitted with the class definition, at the
// start of FollowPath.obj (0x100052a0).  re/docs/camerabehavior.md.
#ifndef CAMERABEHAVIOR_FOLLOWPATH_H
#define CAMERABEHAVIOR_FOLLOWPATH_H
#include "CBCommon.h"

#define FOLLOWPATH_CLASSID 0x1FEABC00
#define FOLLOWPATH_INTERFACE 0xDA6D6757 // Message: -> IFollowPath *;  FOLLOWPATH_FINDNAME (p1 = object): p1 if named as the start waypoint
#define FOLLOWPATH_FINDNAME 0x7534D237
#define FOLLOWPATH_EVENT 0xC1525E07     // sent to the object's controllers: (event name, IFollowPath *);  BEZIERWP_INTERFACE: -> IBezierWP *
#define BEZIERWP_INTERFACE 0xDBCD5934

// BezierWaypoint.act's curve and waypoint interface (BezierWaypoint.h there: sBezier and
// IBezierWaypoint; CameraBehavior's exports spell the waypoint "class IBezierWP").
struct sBezier
{ virtual void Init(float (&p0)[3], float (&p1)[3], float (&t0)[3], float (&t1)[3]); virtual void GetPoint(float (&p)[3], float t); virtual void GetTangent(float (&p)[3], float t); };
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
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Stop();
    virtual bool Render(sCamera *cam, Transform3D *tr, bool b) { return true; }
    virtual void Freeze(bool b); virtual void GoNow(); virtual void SetSpeedCoef(float c) {}

    IBezierWP *GetFirstBezierWP(); CFollowPath *GetTargetFP(); void Initialize();
    void CheckForEvents(float from, float to, IBezierWP *wp); void ActionMove(float dt, sBezier *bz, IBezierWP *next, float (&pos)[3]);
};
#ifdef CAMERABEHAVIOR_EXPORTS    // the runtime class is the camera DLL's own (blank lines kept: __LINE__ 69)
class CRuntimeFollowPath : public CRuntimeProps
{
public:
    CRuntimeFollowPath();
    virtual unsigned int GetClassID() { return FOLLOWPATH_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FOLLOWPATH_CLASSID || sRuntimeClass::IsKindOf(id); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    { return new(__FILE__, __LINE__) CFollowPath(list, (sObject *)id0); }
};
#endif
#endif // CAMERABEHAVIOR_FOLLOWPATH_H
