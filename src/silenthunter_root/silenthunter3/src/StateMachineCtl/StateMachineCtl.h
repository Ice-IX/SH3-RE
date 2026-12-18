// StateMachineCtl.h - classes of StateMachineCtl.act (original header name unknown; the image has
// no __FILE__ strings).
//
// StateMachineCtl (controller on a character object): loads the state machine graph named
// GraphName through the object's StateMachineWrapper render controller and gives the graph an
// SMActionInst sub-object (animation/talk state) that the scripted actions of AnimActions.cpp
// drive.  FakeActionCtl registers keyboard-driven condition actions; VarActions.cpp registers
// the local/global variable actions (Utils.dll IVariables).
#ifndef STATEMACHINECTL_STATEMACHINECTL_H
#define STATEMACHINECTL_STATEMACHINECTL_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../StateMachine/StateMachine.h"
#include "../Utils/Utils.h"

#define FAKEACTIONCTL_CLASSID       0x373927BA
#define STATEMACHINECTL_CLASSID     0x36E1221D
#define SMACTIONINST_CLASSID        0x375D0E3E
#define STATEMACHINEWRAPPER_CLASSID 0x40CEC094
#define STATEMACHINECLASS_CLASSID   0x36EC7441

// Interfaces of other plugins, reached through Message() (names reconstructed).
class ILipsSync                     // LipsSync.act, Message(0x41456409) of the object's 0x7BE57436 instance
{
public:
    virtual void Stop() = 0;
    virtual bool Say(char *phrase) = 0;
    virtual bool IsTalking() = 0;
    virtual bool ChangeSet(char *set) = 0;
};
class IFacial                       // Message(0xD4872CF4) of the object's 0x3F9F5A74 instance
{
public:
    virtual void Stop() = 0;
    virtual bool ChangeSet(char *set) = 0;
};
class IEyeball                      // answers Message(0xC7E9CE64) during SMActionInst::Init's sweep
{
public:
    virtual void SetTarget(sObject *target, int mode) = 0;
};
// anim.act's AnimationControl (class 2001), slots 14..16 (see src/anim/anim.h).
class IAnimationControl : public sController
{
public:
    virtual int Play(char *name, int flags, float speed) = 0;   // 14
    virtual bool SetSpeed(char *animName, float speed) = 0;     // 15
    virtual bool IsPlaying() = 0;                               // 16
};

// The per-object animation/talk state that the scripted actions drive (SMActionInst.cpp):
// a sub-object of the character (class "SMActionInst").  Slot names are reconstructions.
class SMActionInst : public sRuntimeInstance
{
public:
    bool          m_bValid;         // +0x18
    sAutoPointer  m_pChildRef;      // +0x1C the object's first child (valid while it exists)
    float         m_fWaitStart;     // +0x48 WaitUntilElapsed start time (s)
    SME::IStateMachine *m_pMachine; // +0x4C
    sObject      *m_pObj;           // +0x50
    bool          m_bInterruptible; // +0x54
    ILipsSync    *m_pLips;          // +0x58
    IFacial      *m_pFacial;        // +0x5C
    sAutoList    *m_pQueue;         // +0x60 queued animations (CQueuedAnim)
    IEyeball     *m_pEye1;          // +0x64
    IEyeball     *m_pEye2;          // +0x68

    SMActionInst(sRuntimeInstance **list);
    SMActionInst(SMActionInst &other);
    virtual ~SMActionInst();
    virtual unsigned int GetClassID() { return SMACTIONINST_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SMACTIONINST_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Reset();                                       // 9
    virtual bool IsValid();                                     // 10
    virtual bool Init();                                        // 11
    virtual void Set(sObject *obj, SME::IStateMachine *machine); // 12
    virtual bool PlayAnim(char *name, float speed, bool interruptible);   // 13
    virtual bool PlayAnimIntr(char *name);                      // 14
    virtual bool StopAnim(int);                                 // 15
    virtual bool ChangeAnimSpeed(char *name, float speed);      // 16
    virtual bool PlayPhrase(char *name);                        // 17
    virtual bool SayNumber(unsigned int number, char *prefix);  // 18
    virtual bool IsTalking();                                   // 19
    virtual bool LipsChangeSet(char *name);                     // 20
    virtual bool FacialChangeSet(char *name);                   // 21
    virtual bool WaitForAnim();                                 // 22
    virtual bool IsAnimating();                                 // 23
    virtual bool EyeballSetTarget(char *name);                  // 24
    virtual bool WaitUntilElapsed(char *seconds);               // 25
    virtual void StopFacial();                                  // 26
    virtual void StopLips();                                    // 27
    virtual IAnimationControl *GetAnimCtl();                    // 28
};

// The render controller that owns an object's state machine (StateMachineWrapper.cpp).
ENG_HIDES(4264) class StateMachineWrapper : public sRenderController   // Load() overloads sRuntimeInstance::Load(char *, int)
{
public:
    bool  m_bLoaded;                // +0x40
    int   m_nRetries;               // +0x44 4
    bool  m_bFirst;                 // +0x48 1
    bool  m_bPaused;                // +0x49
    char  m_szGraph[0x40];          // +0x4A "GraphName"
    SME::IStateMachine *m_pMachine; // +0x8C
    char  m_szState[0x40];          // +0x90 debug text
    int   m_nDebugLines;            // +0xD0
    bool  m_bDebugInit;             // +0xD4
    sRefTarget *m_pDebugObj;        // +0xD8
    int   m_nDebugKey;              // +0xDC "ShowDebug"
    bool  m_bDebugDefault;          // +0xE0 "DebugDefault"
    bool  m_bFinished;              // +0xE1
    bool  m_bShowDebug;             // +0xE2

    StateMachineWrapper(sRuntimeInstance **list, sObject *owner);
    StateMachineWrapper(StateMachineWrapper &other);
    virtual ~StateMachineWrapper();
    virtual unsigned int GetClassID() { return STATEMACHINEWRAPPER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == STATEMACHINEWRAPPER_CLASSID || sRenderController::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }
    ENG_HIDES(4263) virtual bool Load();                        // 16
    virtual bool Restart();                                     // 17
    virtual void SetParams(char *graph, int debugKey, bool debugDefault);   // 18
    virtual void Pause() { m_bPaused = true; }                  // 19
    virtual SME::IStateMachine *GetMachine() { return m_pMachine; }   // 20
    void ToggleDebug();
};

// ObjFind.cpp: depth-first search of an object hierarchy for a sub-object by class
// (`local`: the children only, not the siblings).
sRuntimeInstance *FindInHierarchy(sObject *obj, unsigned int classID, bool local);
// StateMachineCtl.cpp: plays one phrase per decimal digit of a number (prefix + digit, "_end" after the last).
bool SayNumber(sObject *obj, SMActionInst *inst, unsigned int number, char *prefix);

#endif // STATEMACHINECTL_STATEMACHINECTL_H
