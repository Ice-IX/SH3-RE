// WatchMan.h - "WatchMan" (a watch man on the deck: sweeps a sector, turns to contacts) and
// "WatchOfficer" controllers (__FILE__ "e:\ubi_projects\silenthunter_root\silenthunter3\src\
// sh3controllers\WatchMan.h"; EngAlloc lines 30, 68, 87 and 110 must stay).  The watch interface
// IWatchMan is in SH3CtlCommon.h (its header is not attested).  Names not attested except the
// class, property and action names.
#ifndef SH3CONTROLLERS_WATCHMAN_H
#define SH3CONTROLLERS_WATCHMAN_H
#include "SH3CtlCommon.h"

#define WATCHMAN_CLASSID     0x40C064B2
#define WATCHOFFICER_CLASSID 0x40C06992
#define MSG_GET_WATCH        0xDAF54344   // Message: returns the IWatchMan interface

class WatchMan : public sController, public IWatchMan
{
public:
    WatchMan(sRuntimeInstance **list, unsigned int id);
    WatchMan(WatchMan &other);
    virtual ~WatchMan() {}
    virtual unsigned int GetClassID() { return WATCHMAN_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == WATCHMAN_CLASSID || sController::IsKindOf(id); }
    virtual int Message(int msg, unsigned int a, unsigned int b) { return msg == (int)MSG_GET_WATCH ? (int)(IWatchMan *)this : 0; }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt); void Turn(float dt);
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) WatchMan(*this); }
    virtual void SetSector(float from, float to);
    virtual void GetSector(float *from, float *to) { *from = m_fLeft; *to = m_fRight; }
    virtual void StartRotate(float speed, bool b);
    virtual void StopRotate() { m_bActive = false; }
    virtual void RotateToTarget();
    virtual void RotateToRest() { m_bActive = false; m_fTarget = m_fRest; m_bTargetSet = false; }   // COL-86: the rest keeps the bearing test
    virtual bool IsAtMargin() { return m_fAngle > m_fRight || m_fAngle < m_fLeft; }
    virtual bool IsWatchActive() { return m_bActive || m_fTarget != -1.0f; }

    float m_fRotSpeed;              // +0x44  "RotSpeed" (0.1)
    float m_fLeft, m_fRight;        // +0x48  "LeftLimit", "RightLimit"
    float m_fIniAngle;              // +0x50  "IniAngle"
    bool  m_bActive;                // +0x54  "Active"
    int   m_n58;                    // +0x58  1
    float m_fAngle;                 // +0x5C
    float m_fTarget;                // +0x60  -1: none
    float m_fRest;                  // +0x64
    Transform3D m_Rest;             // +0x68
    float m_vAngles[3];             // +0x9C  the rest orientation (ToRadAngles)
    sObject *m_pRef;                // +0xA8  the first ancestor moved by a unit
    // stage-2 members (not in the original layout)
    bool  m_bTargetSet;             // COL-86 (FixLookoutDeadAhead): RotateToTarget set m_fTarget (also a bearing of 0)
    unsigned char m_nRadMask;       // COL-85 (FixLookoutSweepSpeed): already in radians: 1 RotSpeed, 2 Left/Right, 4 IniAngle
};

class WatchManClass : public CRuntimeProps
{
public:
    WatchManClass();
    virtual unsigned int GetClassID() { return WATCHMAN_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int)
//
//
//
//
//
//
//
//
//
    { return new(__FILE__, __LINE__) WatchMan(list, id); }
};

class WatchOfficer : public sController, public IWatchMan
{
public:
    sRuntimeInstance *m_pSocleUZO;          // +0x44  "SocleUZO"
    sRuntimeInstance *m_pSpeakingTrumpet;   // +0x48  "SpeakingTrumpet"

    __forceinline WatchOfficer(sRuntimeInstance **list) : sController(list) { m_pSocleUZO = 0; m_pSpeakingTrumpet = 0; }
    __forceinline WatchOfficer(WatchOfficer &other) : sController(other) { m_pSocleUZO = 0; m_pSpeakingTrumpet = 0; }   // not copied (the original stores 0: rsw pass logic fix)
    virtual ~WatchOfficer() {}
    virtual unsigned int GetClassID() { return WATCHOFFICER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == WATCHOFFICER_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt) {}
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) WatchOfficer(*this); }
    virtual void SetSector(float from, float to) {}
    virtual void GetSector(float *from, float *to) {}
    virtual void StartRotate(float speed, bool b) {}
    virtual void StopRotate() {}
    virtual void RotateToTarget() {}
    virtual void RotateToRest() {}
    virtual bool IsAtMargin() { return false; }
    virtual bool IsWatchActive() { return false; }
};

class WatchOfficerClass : public CRuntimeProps
{
public:
    WatchOfficerClass();
    virtual unsigned int GetClassID() { return WATCHOFFICER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
//
//
//
//
//
//
    { return new(__FILE__, __LINE__) WatchOfficer(list); }
};

#endif // SH3CONTROLLERS_WATCHMAN_H
