// SMActionInst.cpp - the animation/talk state of a character (StateMachineCtl.act, fourth object,
// 0x10002cf0-0x100036ff; name not attested).  The scripted actions of AnimActions.cpp find it
// below the state machine's object and call it.
#include "StdAfx.h"
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "StateMachineCtl.h"
#include "../Kernel/EngOperators.h"
#include "../Stability/Stability.h"
#define MSG_FIND_EYES   0x30775A24  // Sweep message: collect the eyeball interfaces
#define MSG_GET_EYEBALL 0xC7E9CE64
#define MSG_GET_LIPS    0x41456409
#define MSG_GET_FACIAL  0xD4872CF4
#define LIPS_CLASSID    0x7BE57436
#define FACIAL_CLASSID  0x3F9F5A74
#define ANIMCONTROL_CLASSID 2001

// An animation queued behind the playing one.
class CQueuedAnim : public sAutoList
{
public:
    char  m_szName[0x40];           // +0x0C
    float m_fSpeed;                 // +0x4C
    bool  m_bInterruptible;         // +0x50

    CQueuedAnim(char *name, sAutoList **list, float speed, bool interruptible);
};

// FUNCTION: STATEMACHINECTL 0x10002cf0
CQueuedAnim::CQueuedAnim(char *name, sAutoList **list, float speed, bool interruptible) : sAutoList(0)
{
    m_fSpeed = speed;
    m_bInterruptible = interruptible;
    while (*list)
        list = &(*list)->next;
    Link(list);
    if (name)
        STAB_SEL(StabCopy(m_szName, name, sizeof m_szName), strcpy(m_szName, name));   // MIS-44: 63 characters at most
    else
        m_szName[0] = 0;
}

// The argument block of AnimationControl::Message(1, name, &args).
struct SPlayArgs
{
    int   m_nMode;                  // 2
    float m_fSpeed;
};

// Compares two of Kernel's time-compression values (indices 18 and 13; their meaning is not
// known).  While it is true the animation and speech actions succeed without doing anything.
inline bool TimeStopped() { return GetTimeCompr((E_TimeCompr)18) > GetTimeCompr((E_TimeCompr)13); }

class SMActionInstClass : public sRuntimeClass
{
public:
    SMActionInstClass() : sRuntimeClass("SMActionInst", 0, (RuntimeCategory)1002) {}
    virtual unsigned int GetClassID() { return SMACTIONINST_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new SMActionInst(list); }
};

__forceinline SMActionInst::SMActionInst(sRuntimeInstance **list) : sRuntimeInstance(list), m_bValid(false)
{
    m_fWaitStart = 0; m_pMachine = 0; m_pObj = 0; m_pLips = 0; m_pFacial = 0; m_pQueue = 0; m_pEye1 = 0; m_pEye2 = 0;
    m_bInterruptible = true;
}

// FUNCTION: STATEMACHINECTL 0x10002da0
SMActionInst::SMActionInst(SMActionInst &other) : sRuntimeInstance(other), m_bValid(false)
{
    m_fWaitStart = 0; m_pMachine = 0; m_pObj = 0; m_pLips = 0; m_pFacial = 0; m_pQueue = 0; m_pEye1 = 0; m_pEye2 = 0;
    m_bInterruptible = true;
}

// FUNCTION: STATEMACHINECTL 0x10002df0
SMActionInst::~SMActionInst()
{
    while (m_pQueue)
        delete m_pQueue;
}

// FUNCTION: STATEMACHINECTL 0x10002e30
bool SMActionInst::IsValid()
{
    if (!m_pChildRef.Get())
        m_bValid = false;
    return m_bValid;
}

// FUNCTION: STATEMACHINECTL 0x10002e50
void SMActionInst::Set(sObject *obj, SME::IStateMachine *machine) { m_pObj = obj; m_pMachine = machine; }

SMActionInstClass g_SMActionInstClass;

// FUNCTION: STATEMACHINECTL 0x10002e70
sRuntimeClass *SMActionInst::GetRuntimeClass() { return &g_SMActionInstClass; }

// FUNCTION: STATEMACHINECTL 0x10002e80
bool SMActionInst::IsAnimating()
{
    IAnimationControl *ctl = GetAnimCtl();
    if (!ctl)
        return false;
    return ctl->IsPlaying();
}

// FUNCTION: STATEMACHINECTL 0x10002ea0
bool SMActionInst::WaitForAnim()
{
    bool playing = IsAnimating();
    if (!playing && m_pQueue) {
        CQueuedAnim *q = (CQueuedAnim *)m_pQueue;
        PlayAnim(q->m_szName, q->m_fSpeed, q->m_bInterruptible);
        m_bInterruptible = ((CQueuedAnim *)m_pQueue)->m_bInterruptible;
        delete m_pQueue;
        return true;
    }
    return playing;
}

// Plays animation `name` on the body's AnimationControl at `speed` (1 = normal), or queues it if
// one is playing.  The name is also shown as the wrapper's debug state text.  The first time an
// animation is started from a state, the machine's next state gets an extra self-transition with
// the condition "WaitForAnim" (prio 1, key 10: ahead of the scripted transitions with higher keys),
// so the machine stays in the state while the animation (and its queue) plays.
// FUNCTION: STATEMACHINECTL 0x10002ee0
bool SMActionInst::PlayAnim(char *name, float speed, bool interruptible)
{
    if (TimeStopped())
        return true;
    IAnimationControl *ctl = GetAnimCtl();
    if (!name || !m_pObj || !ctl || !m_pMachine)
        return false;
    SPlayArgs args;
    args.m_nMode = 2;
    args.m_fSpeed = speed;
    if (IsAnimating())
        new CQueuedAnim(name, &m_pQueue, speed, interruptible);
    else {
        StateMachineWrapper *wrapper = (StateMachineWrapper *)((sRuntimeInstance *)m_pObj->_unk_0xa0)->FindByID(0, STATEMACHINEWRAPPER_CLASSID, 0);
        if (!wrapper)
            return false;
        STAB_SEL(StabCopy(wrapper->m_szState, name, sizeof wrapper->m_szState), strcpy(wrapper->m_szState, name));   // MIS-44: debug text, 63 characters at most
        ctl->Message(1, (unsigned int)name, (unsigned int)&args);
    }
    SME::IStateMachineClass *cls = m_pMachine->GetClass();
    STAB_RETV(!cls, true)     // A2-CPK-03: the class is gone (MIS-47 nulls the cell); the animation is started, no WaitForAnim transition
    int state = m_pMachine->GetNextStateIndex();    // slot [9] (the original's call [eax+0x24])
    if (!cls->GetStateData(state)) {
        cls->AddTransition(state, state, "WaitForAnim", 0, 1, 10);
        cls->SetStateData(state, (void *)1);
    }
    return true;
}

// Interrupting play: stops the current animation if it was started as interruptible, drops the
// interruptible queued entries (a non-interruptible head entry is skipped by advancing the queue
// head past it) and plays `name` at normal speed.
// FUNCTION: STATEMACHINECTL 0x10003020
bool SMActionInst::PlayAnimIntr(char *name)
{
    if (TimeStopped())
        return true;
    IAnimationControl *ctl = GetAnimCtl();
    if (!ctl)
        return false;
    if (m_bInterruptible) {
        SPlayArgs args;
        args.m_nMode = 2;
        args.m_fSpeed = 1.0f;
        ctl->Message(1, 0, (unsigned int)&args);
    }
    while (m_pQueue) {
        if (((CQueuedAnim *)m_pQueue)->m_bInterruptible)
            delete m_pQueue;
        else
            m_pQueue = m_pQueue->next;
    }
    return PlayAnim(name, 1.0f, true);
}

// FUNCTION: STATEMACHINECTL 0x100030d0
bool SMActionInst::StopAnim(int)
{
    IAnimationControl *ctl = GetAnimCtl();
    if (!ctl)
        return false;
    SPlayArgs args;
    args.m_nMode = 2;
    args.m_fSpeed = 1.0f;
    int r = ctl->Message(1, 0, (unsigned int)&args);
    while (m_pQueue)
        delete m_pQueue;
    return r ? true : false;
}

// FUNCTION: STATEMACHINECTL 0x10003130
bool SMActionInst::ChangeAnimSpeed(char *name, float speed)
{
    IAnimationControl *ctl = GetAnimCtl();
    if (!ctl)
        return false;
    ctl->SetSpeed(name, speed);
    if (!name) {
        for (CQueuedAnim *q = (CQueuedAnim *)m_pQueue; q; q = (CQueuedAnim *)q->next)
            q->m_fSpeed = speed;
    }
    return true;
}

// FUNCTION: STATEMACHINECTL 0x10003180
bool SMActionInst::PlayPhrase(char *name)
{
    if (TimeStopped())
        return true;
    if (m_pLips)
        return m_pLips->Say(name);
    return false;
}

// FUNCTION: STATEMACHINECTL 0x100031d0
bool SMActionInst::SayNumber(unsigned int number, char *prefix)
{
    if (TimeStopped())
        return true;
    if (m_pObj)
        return ::SayNumber(m_pObj, this, number, prefix);
    return false;
}

// FUNCTION: STATEMACHINECTL 0x10003230
bool SMActionInst::IsTalking()
{
    if (m_pLips)
        return m_pLips->IsTalking();
    return false;
}

// FUNCTION: STATEMACHINECTL 0x10003250
bool SMActionInst::LipsChangeSet(char *name)
{
    if (m_pLips)
        return m_pLips->ChangeSet(name);
    return false;
}

// FUNCTION: STATEMACHINECTL 0x10003270
bool SMActionInst::FacialChangeSet(char *name)
{
    if (m_pFacial)
        return m_pFacial->ChangeSet(name);
    return false;
}

// FUNCTION: STATEMACHINECTL 0x10003290
void SMActionInst::Reset()
{
    m_bValid = false;
    if (m_pChildRef.Get()) {
        StopFacial();
        StopLips();
        StopAnim(1);
        return;
    }
    while (m_pQueue)
        delete m_pQueue;
    m_pLips = 0;
    m_pFacial = 0;
    m_pEye1 = 0;
    m_pEye2 = 0;
}

// Points both eyeballs at a target: "CrtCamera" (the current camera), "Cursor" (the camera, mode
// 1), "Neutral" or NULL (no target), or else the sub-object of that name below the nearest
// ancestor of kind 9.  Fails if the character has fewer than two eyeballs.
// FUNCTION: STATEMACHINECTL 0x100032f0
bool SMActionInst::EyeballSetTarget(char *name)
{
    if (!m_pEye1 || !m_pEye2 || !m_pObj)
        return false;
    sObject *target = 0;
    int mode = 0;
    if (name) {
        if (!strcmp(name, "CrtCamera") || (!strcmp(name, "Cursor") && (mode = 1) != 0)) {
            target = sCamera::camlist;
            if (target)
                goto apply;
        }
        if (strcmp(name, "Neutral")) {
            sObject *o = m_pObj;
            do {
                if (o->IsKindOf(9))
                    break;
                o = o->parent;
            } while (o);
            if (!o)
                return false;
            target = utl::FindSubObjectByName(o, name);
        }
    }
apply:
    if (m_pEye1)
        m_pEye1->SetTarget(target, mode);
    if (m_pEye2)
        m_pEye2->SetTarget(target, mode);
    return true;
}

// Condition helper: true until `seconds` (a decimal string) of wall-clock time (GetTickCount,
// not game time) have passed since the first call; then false once and the timer re-arms.
// FUNCTION: STATEMACHINECTL 0x100033e0
bool SMActionInst::WaitUntilElapsed(char *seconds)
{
    float now = GetTickCount() * 0.001f;
    if (m_fWaitStart == 0.0f)
        m_fWaitStart = now;
    double wait = (seconds && *seconds) ? atof(seconds) : 0.0f;
    if (now - m_fWaitStart > wait) {
        m_fWaitStart = 0;
        return false;
    }
    return true;
}

// FUNCTION: STATEMACHINECTL 0x10003470
void SMActionInst::StopFacial() { if (m_pFacial) m_pFacial->Stop(); }
// FUNCTION: STATEMACHINECTL 0x10003480
void SMActionInst::StopLips() { if (m_pLips) m_pLips->Stop(); }

// FUNCTION: STATEMACHINECTL 0x10003490
IAnimationControl *SMActionInst::GetAnimCtl()
{
    if (m_pObj && m_pObj->child)
        return (IAnimationControl *)m_pObj->child->controllers->FindByID(0, ANIMCONTROL_CLASSID, 0);
    return 0;
}

// FUNCTION: STATEMACHINECTL 0x100034c0
sRuntimeInstance *SMActionInst::Clone() { return new SMActionInst(*this); }

// Binds to the character's current body (first child): makes sure it has an AnimationControl,
// finds the LipsSync and facial controllers in the object's hierarchy and collects up to two
// eyeball interfaces with a hierarchy sweep (answered in Message below).
// FUNCTION: STATEMACHINECTL 0x100035b0
bool SMActionInst::Init()
{
    if (!m_pObj)
        return false;
    m_pChildRef.Assign(m_pObj->child, 0, 0, 0);
    sObject *child = m_pObj->child;
    if (!child) {
        m_bValid = false;
        return false;
    }
    if (!GetAnimCtl()) {
        sController *ctl = (sController *)sRuntimeClass::Create("AnimationControl", (sRuntimeInstance **)&child->controllers, 0, 0);
        if (ctl) {
            ctl->refcount++;
            ctl->Assign(child, 0, 0);
        }
    }
    sRuntimeInstance *inst = FindInHierarchy(m_pObj, LIPS_CLASSID, true);
    if (inst)
        m_pLips = (ILipsSync *)inst->Message(MSG_GET_LIPS, 0, 0);
    else
        m_pLips = 0;
    inst = FindInHierarchy(m_pObj, FACIAL_CLASSID, true);
    if (inst)
        m_pFacial = (IFacial *)inst->Message(MSG_GET_FACIAL, 0, 0);
    else
        m_pFacial = 0;
    m_pEye1 = 0;
    m_pEye2 = 0;
    utl::FullHSweep::Sweep(m_pObj, this, MSG_FIND_EYES, 9);
    m_bValid = true;
    return true;
}

// FUNCTION: STATEMACHINECTL 0x100036a0
int SMActionInst::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != MSG_FIND_EYES)
        return 0;
    sVirtual *inst = (sVirtual *)p1;
    if (inst) {
        IEyeball *eye = (IEyeball *)inst->Message(MSG_GET_EYEBALL, 0, 0);
        if (eye) {
            if (!m_pEye1)
                m_pEye1 = eye;
            else if (!m_pEye2) {
                m_pEye2 = eye;
                return (int)inst;
            }
        }
    }
    return 0;
}

// Compiler-generated and inline members of this object (bound by sh3match):
// FUNCTION: STATEMACHINECTL 0x10002d60
// ?GetClassID@SMActionInst (folded with SMActionInstClass::GetClassID)
// FUNCTION: STATEMACHINECTL 0x10002d70
// ?IsKindOf@SMActionInst
// FUNCTION: STATEMACHINECTL 0x100034f0
// ?CreateInstance@SMActionInstClass
// FUNCTION: STATEMACHINECTL 0x10003550
// ??_GSMActionInstClass
// FUNCTION: STATEMACHINECTL 0x10003570
// ??_GCQueuedAnim
// FUNCTION: STATEMACHINECTL 0x10003590
// ??_GSMActionInst
