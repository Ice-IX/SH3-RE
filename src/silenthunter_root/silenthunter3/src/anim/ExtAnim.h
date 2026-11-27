// ExtAnim.h - anim.act (__FILE__ e:\...\src\anim\ExtAnim.h): controllers that map an external
// value onto the time of an animation of AnimationControl (anim.h).  Keep the EngAlloc lines
// 36 (ExtAnimCtl::Clone), 78 (ExtAnimCtlClass), 106 (MngExtAnim::Clone), 140 (MngExtAnimClass).
#ifndef ANIM_EXTANIM_H
#define ANIM_EXTANIM_H
#include "anim.h"
#include "../property/property.h"
#include "../Stability/Stability.h"     // StabOn (ExtAnimLink::Ctl)
#define EXTANIMCTL_CLASSID  0xef37efe4
#define MNGEXTANIM_CLASSID  0xa42d1514
#define EXTANIM_INTERFACE   0x8edf18b4      // Message(EXTANIM_INTERFACE) -> IExtAnim *
#define EXTANIM_SWEEP       0x768c00f4      // MngExtAnim's FullHSweep message: p1 = instance
class IExtAnim                              // the value interface of both controllers
{
public:
    virtual bool SetValue(float value, int index) = 0;
    virtual float GetValue() = 0;
    virtual void SetInput(float *input) = 0;
    virtual bool Update(float t) = 0;
    virtual float GetMin() = 0;
    virtual float GetMax() = 0;
    virtual char *GetName() = 0;
    virtual int Play(int flags, float speed) = 0;
};
// ExtAnimCtl: plays AnimName of the AnimationControl of the target's first child (value -> time).
class ExtAnimCtl : public sController, public IExtAnim
{
public:
    ExtAnimCtl(sRuntimeInstance **list, sObject *owner);
    ExtAnimCtl(ExtAnimCtl &other);
    virtual ~ExtAnimCtl();
    virtual unsigned int GetClassID() { return EXTANIMCTL_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == EXTANIMCTL_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ExtAnimCtl(*this); }
    virtual void Invalidate();                                       // 14
    virtual bool SetValue(float value, int index);
    virtual float GetValue();
    virtual void SetInput(float *input);
    virtual bool Update(float t);
    virtual float GetMin() { return m_fMin; }
    virtual float GetMax() { return m_fMax; }
    virtual char *GetName() { return m_pszAnimName; }
    virtual int Play(int flags, float speed);
    bool Check();
    float  m_fMin;                  // +0x44  "MinValue"
    float  m_fMax;                  // +0x48  "MaxValue"
    float  m_fValue;                // +0x4C  current (clamped) value
    float *m_pInput;                // +0x50  value polled by Action (SetInput), or NULL
    float  m_fLength;               // +0x54  animation length, seconds (last key time)
    char  *m_pszAnimName;           // +0x58  "AnimName"
    float  m_fTime;                 // +0x5C  animation time last stepped to
    sObject *m_pObject;             // +0x60  the animated object: the target's first child
    AnimationControl *m_pAnimCtl;   // +0x64  its AnimationControl (created if missing)
    Animation *m_pAnim;             // +0x68  AnimName on it
    bool   m_bInit;                 // +0x6C  binding done (Invalidate clears)
    sAutoPointer m_Ref;             // +0x70  keeps m_pObject
};











class ExtAnimCtlClass : public CRuntimeProps
{
public:
    ExtAnimCtlClass();
    virtual unsigned int GetClassID() { return EXTANIMCTL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) ExtAnimCtl(list, (sObject *)id0);
    }
};
struct ExtAnimLink : public sAutoList               // MngExtAnim's list of controllers
{
    ExtAnimCtl *m_pCtl;             // +0x0C
    sAutoPointer m_Ref;             // COL-96 (stage 2, A part): cleared when the linked controller is deleted
    ExtAnimLink(sAutoList **list, ExtAnimCtl *ctl) : sAutoList(list) { m_pCtl = ctl; if (StabOn()) m_Ref.Assign(ctl, NULL, NULL, 0); }     // A2-CPK-08: no link into the controller with the fixes off (v1.3)
    // the linked controller is alive (with the fixes off: always, as the original, which keeps a raw pointer)
    ExtAnimCtl *Ctl() { return StabOn() && !m_Ref.Get() ? NULL : m_pCtl; }
};







// MngExtAnim: forwards its value to every ExtAnimCtl below its target whose AnimName is in
// AnimList (collected once by a hierarchy sweep), rescaled to each one's range.
class MngExtAnim : public sController, public IExtAnim
{
public:
    MngExtAnim(sRuntimeInstance **list, sObject *owner);
    MngExtAnim(MngExtAnim &other);
    virtual ~MngExtAnim();
    virtual unsigned int GetClassID() { return MNGEXTANIM_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == MNGEXTANIM_CLASSID || sController::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) MngExtAnim(*this); }
    virtual bool SetValue(float value, int index);
    virtual float GetValue();
    virtual void SetInput(float *input);
    virtual bool Update(float t);
    virtual float GetMin() { return m_fMin; }
    virtual float GetMax() { return m_fMax; }
    virtual char *GetName() { return m_pszGroup; }
    virtual int Play(int flags, float speed);

    float  m_fMin;                  // +0x44  "MinValue"
    float  m_fMax;                  // +0x48  "MaxValue"
    float  m_fValue;                // +0x4C  current (clamped) value
    float *m_pInput;                // +0x50  value polled by Action, or NULL
    char  *m_pszGroup;              // +0x54  "AnimGroup" (returned by GetName)
    char **m_ppNames;               // +0x58  "AnimList"
    int    m_nNames;                // +0x5C
    ExtAnimLink *m_pLinks;          // +0x60  the collected ExtAnimCtl
    bool   m_bInit;                 // +0x64  sweep done (the interface is offered only then)
    bool   m_bSingle;               // +0x65  SetValue(v, index) for one controller only
};






class MngExtAnimClass : public CRuntimeProps
{
public:
    MngExtAnimClass();
    virtual unsigned int GetClassID() { return MNGEXTANIM_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) MngExtAnim(list, (sObject *)id0);
    }
};
#endif // ANIM_EXTANIM_H
