// EffectChoices.h - the "EffectChoices" controller: replaces its object by a clone of another one
// when a condition holds (the water condition: the object is under/over a height).  The condition
// is a second base class (vptr at +0x40), returned by Message(0x134EC827).  EngAlloc lines 27 and
// 44 must stay.  Names not attested.
#ifndef SH3CONTROLLERS_EFFECTCHOICES_H
#define SH3CONTROLLERS_EFFECTCHOICES_H
#include "SH3CtlCommon.h"

#define EFFECTCHOICES_CLASSID 0x9D0F187A
#define MSG_GETCONDITION      0x134EC827

// chooses the object to show at a position (def when the condition does not hold)
struct EffectCondition
{
    virtual sObject *Choose(sObject *def, float *pos) = 0;
};

class EffectChoices : public sController, public EffectCondition
{
public:
    sObject *m_pAlt;                // +0x44  "Alternative"
    bool     m_bUnder;              // +0x48  "Under"
    float    m_fHeight;             // +0x4C  "Height"

//
//
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) EffectChoices(*this); }
    __forceinline EffectChoices(sRuntimeInstance **list) : sController(list) { m_bUnder = true; m_fHeight = 0; m_pAlt = 0; }
    __forceinline EffectChoices(EffectChoices &other) : sController(other) { m_bUnder = other.m_bUnder; m_fHeight = other.m_fHeight; m_pAlt = other.m_pAlt; }
    virtual unsigned int GetClassID() { return EFFECTCHOICES_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == EFFECTCHOICES_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Message(int msg, unsigned int p1, unsigned int p2) { if (msg != MSG_GETCONDITION) return sController::Message(msg, p1, p2); return (int)(EffectCondition *)this; }
    virtual sObject *Choose(sObject *def, float *pos) { if (m_bUnder ? pos[1] < m_fHeight : pos[1] > m_fHeight) return m_pAlt; return def; }
    virtual void Action(float dt);
};
class EffectChoicesClass : public CRuntimeProps
{
public:
    EffectChoicesClass();
    virtual unsigned int GetClassID() { return EFFECTCHOICES_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) EffectChoices(list); }
};

#endif // SH3CONTROLLERS_EFFECTCHOICES_H
