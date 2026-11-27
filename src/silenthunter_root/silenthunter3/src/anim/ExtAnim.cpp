// ExtAnim.cpp - anim.act (__FILE__ .\ExtAnim.cpp): ExtAnimCtl and MngExtAnim, see ExtAnim.h and re/docs/anim.md.  EngAlloc lines: 29-31, 54, 232-236, 262, 266, 270, 314.
#include "../Stability/Stability.h"
#include <string.h>
#include "ExtAnim.h"

STAB_SWITCH(FixExtAnimEmptyRange, 0)
#include "../Utils/Utils.h"
inline void __cdecl operator delete(void *p);
inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
ExtAnimCtlClass g_ExtAnimCtlFactory;
MngExtAnimClass g_MngExtAnimFactory;









// ExtAnimCtl turns a value into an animation position: the value, clamped to MinValue..MaxValue,
// maps linearly onto 0..length of AnimName, and the animation is stepped to that time.  The value
// comes from SetValue (IExtAnim, from Message(EXTANIM_INTERFACE)) or from a float that SetInput
// points at, polled by Action.  MngExtAnim drives several ExtAnimCtl with one value.
// (The blank lines in this file are layout padding for the EngAlloc __LINE__ values.)
// The runtime class: properties MinValue, MaxValue, AnimName.
// FUNCTION: ANIM 0x10001de0
ExtAnimCtlClass::ExtAnimCtlClass()
{
    ExportClass("ExtAnimCtl", "ExtAnimCtl Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("MinValue", "float", "Min value to map to zero time of ctl", &((ExtAnimCtl *)0)->m_fMin, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxValue", "float", "Max value to map to end time of ctl", &((ExtAnimCtl *)0)->m_fMax, 4,
        new(__FILE__, __LINE__) CAllocStrProp("AnimName", "Name of the animation to control", &((ExtAnimCtl *)0)->m_pszAnimName, NULL))));
}
// FUNCTION: ANIM 0x100029d0
ExtAnimCtl::ExtAnimCtl(sRuntimeInstance **list, sObject *owner) : sController(list),
    m_fMin(0), m_fMax(0), m_fValue(0), m_pInput(NULL), m_fLength(0), m_pszAnimName(NULL),
    m_fTime(0), m_pObject(NULL), m_pAnimCtl(NULL), m_pAnim(NULL), m_bInit(false)
{
}




// Clone: copies range, value and AnimName; the object binding is redone by the next Action.

// FUNCTION: ANIM 0x10001ed0
ExtAnimCtl::ExtAnimCtl(ExtAnimCtl &other) : sController(other),
    m_pInput(NULL), m_fLength(0), m_fTime(0), m_pObject(NULL), m_pAnimCtl(NULL), m_pAnim(NULL), m_bInit(false)
{
    m_fMin = other.m_fMin;
    m_fMax = other.m_fMax;
    m_fValue = other.m_fValue;
    m_pszAnimName = NULL;
    if (other.m_pszAnimName) {
        m_pszAnimName = new(__FILE__, __LINE__) char[strlen(other.m_pszAnimName) + 1];
        strcpy(m_pszAnimName, other.m_pszAnimName);
    }
}
ExtAnimCtl::~ExtAnimCtl() { delete m_pszAnimName; }
// FUNCTION: ANIM 0x10001fc0
sRuntimeClass *ExtAnimCtl::GetRuntimeClass()
{
    return &g_ExtAnimCtlFactory;
}
// FUNCTION: ANIM 0x10001fd0
int ExtAnimCtl::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == EXTANIM_INTERFACE)
        return (int)(IExtAnim *)this;
    return 0;
}
// Action: on the first step (or after the target's first child changed) find or create the
// child's AnimationControl, stop everything on it, look up AnimName and rescale the range.
// FUNCTION: ANIM 0x10001ff0
void ExtAnimCtl::Action(float dt)
{
    sObject *t = (sObject *)target;
    if (m_pObject != t->child || !m_Ref.Get())
        Invalidate();
    if (!m_bInit) {
        if (!t->child || !t->child->child)
            return;
        m_pObject = t->child;
        m_Ref.Assign(m_pObject, NULL, NULL, 0);
        m_pAnimCtl = (AnimationControl *)m_pObject->controllers->FindByID(0, ANIMCONTROL_CLASSID, 0);
        if (!m_pAnimCtl) {
            m_pAnimCtl = (AnimationControl *)sRuntimeClass::Create("AnimationControl", (sRuntimeInstance **)&m_pObject->controllers, 0, 0);
            if (!m_pAnimCtl)
                return;
            m_pAnimCtl->refcount++;
            m_pAnimCtl->Assign(m_pObject, NULL, NULL);
        }
        m_pAnimCtl->Play(m_pszAnimName, 2, 1.0f);   // builds the animation (stopping overlaps)...
        m_pAnimCtl->Play(NULL, 2, 1.0f);            // ...then stops everything: from now on only SetValue moves it
        bool playing = true;
        m_pAnim = m_pAnimCtl->FindAnim(m_pszAnimName, &playing);
        if (!m_pAnim) {
            Stop();
            return;
        }
        m_pAnimCtl->Rewind(m_pAnim);
        m_fLength = m_pAnimCtl->GetLength(m_pAnim);
        if (m_fMin == m_fMax)
            m_fMax = m_fMin + 10.0f;   // empty range: default width 10
        if (m_pInput)
            m_fValue = *m_pInput;
        SetValue(m_fValue, -1);
        m_bInit = true;
    } else if (m_pInput && *m_pInput != m_fValue) {
        SetValue(*m_pInput, -1);
        m_fValue = *m_pInput;
    }
}
// FUNCTION: ANIM 0x10002170
void ExtAnimCtl::Invalidate()
{
    m_pObject = NULL;
    m_pAnimCtl = NULL;
    m_pAnim = NULL;
    m_bInit = false;
}
inline bool ExtAnimCtl::Check()     // the target's first child is still the animated object
{
    if (m_pObject != ((sObject *)target)->child || !m_Ref.Get()) {
        Invalidate();
        return false;
    }
    return m_pAnimCtl != NULL;
}
// FUNCTION: ANIM 0x10002180
bool ExtAnimCtl::Update(float t)
{
    if (!m_pAnim)
        return false;
    if (!Check())
        return false;
    m_pAnimCtl->Step(m_pAnim, t - m_fTime);   // relative step from the last position (may be negative)
    m_fTime = t;
    return true;
}
// FUNCTION: ANIM 0x100021f0
bool ExtAnimCtl::SetValue(float value, int index)
{
    if (value > m_fMax)
        value = m_fMax;
    else if (value < m_fMin)
        value = m_fMin;
    float t = (value - m_fMin) / (m_fMax - m_fMin) * m_fLength;   // value -> animation time
    m_fValue = value;
    return Update(t);
}
float ExtAnimCtl::GetValue()
{
    return m_fValue;
}
void ExtAnimCtl::SetInput(float *input)
{
    m_pInput = input;
}
// FUNCTION: ANIM 0x10002240
int ExtAnimCtl::Play(int flags, float speed)
{
    if (m_pAnimCtl)
        return m_pAnimCtl->Play(m_pszAnimName, flags, speed);
    return 0;
}





























































// The runtime class: properties MinValue, MaxValue, AnimGroup, AnimList (of AnimName).
// FUNCTION: ANIM 0x10002270
MngExtAnimClass::MngExtAnimClass()
{
    ExportClass("MngExtAnim", "MngExtAnim Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("MinValue", "float", "Min value to map to zero time of ctl", &((MngExtAnim *)0)->m_fMin, 4,
        new(__FILE__, __LINE__) CCopyProp("MaxValue", "float", "Max value to map to end time of ctl", &((MngExtAnim *)0)->m_fMax, 4,
        new(__FILE__, __LINE__) CAllocStrProp("AnimGroup", "Name of the animation group", &((MngExtAnim *)0)->m_pszGroup,
        new(__FILE__, __LINE__) CListProp("AnimList", "Define the animation names used (right click -> add new entry)", &((MngExtAnim *)0)->m_ppNames, &((MngExtAnim *)0)->m_nNames, 4,
            new(__FILE__, __LINE__) CAllocStrProp("AnimName", "Name of the animation to link to", 0, NULL), NULL)))));
}
// FUNCTION: ANIM 0x10002400
MngExtAnim::MngExtAnim(sRuntimeInstance **list, sObject *owner) : sController(list),
    m_fMin(0), m_fMax(0), m_fValue(0), m_pInput(NULL), m_pszGroup(NULL), m_ppNames(NULL), m_nNames(0),
    m_pLinks(NULL), m_bInit(false), m_bSingle(false)
{
}








// Clone: copies range, value, group name and AnimList; the links are collected again.
// FUNCTION: ANIM 0x100024b0
MngExtAnim::MngExtAnim(MngExtAnim &other) : sController(other),
    m_pInput(NULL), m_ppNames(NULL), m_nNames(0), m_pLinks(NULL), m_bInit(false), m_bSingle(false)
{
    m_fMin = other.m_fMin;
    m_fMax = other.m_fMax;
    m_fValue = other.m_fValue;
    m_pszGroup = NULL;
    if (other.m_pszGroup) {
        m_pszGroup = new(__FILE__, __LINE__) char[strlen(other.m_pszGroup) + 1];
        strcpy(m_pszGroup, other.m_pszGroup);
    }
    m_nNames = other.m_nNames;
    m_ppNames = new(__FILE__, __LINE__) char *[m_nNames];
    for (int i = 0; i < m_nNames; i++) {
        char *s = other.m_ppNames[i]; STAB_DO(if (!s) { m_ppNames[i] = NULL; continue; })   // COL-96: an empty AnimList entry is copied as NULL

        m_ppNames[i] = new(__FILE__, __LINE__) char[strlen(s) + 1];
        strcpy(m_ppNames[i], s);
    }
}
// FUNCTION: ANIM 0x100025c0
MngExtAnim::~MngExtAnim()
{
    EngFree(m_pszGroup);
    if (m_ppNames) {
        for (int i = 0; i < m_nNames; i++)
            if (m_ppNames[i])
                EngFree(m_ppNames[i]);
        EngFree(m_ppNames);
    }
    while (m_pLinks)
        delete m_pLinks;
}
// FUNCTION: ANIM 0x10002640
sRuntimeClass *MngExtAnim::GetRuntimeClass()
{
    return &g_MngExtAnimFactory;
}










// Message(EXTANIM_SWEEP, instance): sweep callback (Action) collecting the ExtAnimCtl of AnimList.
// FUNCTION: ANIM 0x10002650
int MngExtAnim::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case EXTANIM_INTERFACE:
        return m_bInit ? (int)(IExtAnim *)this : 0;
    case EXTANIM_SWEEP: {
        ExtAnimCtl *ctl = (ExtAnimCtl *)p1;
        if (ctl->IsKindOf(EXTANIMCTL_CLASSID))
            for (int i = 0; i < m_nNames; i++)
                if (STAB_SEL(m_ppNames[i] && ctl->m_pszAnimName && !strcmp(m_ppNames[i], ctl->m_pszAnimName), !strcmp(m_ppNames[i], ctl->m_pszAnimName))) {   // COL-96: an empty AnimName / AnimList entry (NULL)
                    new(__FILE__, __LINE__) ExtAnimLink((sAutoList **)&m_pLinks, ctl);
                    break;
                }
    }   }
    return 0;
}
// First step: sweep the hierarchy below the target (utl::FullHSweep, mode 9) to collect the
// ExtAnimCtl named in AnimList; then forward the polled input value every step.
// FUNCTION: ANIM 0x10002740
void MngExtAnim::Action(float dt)
{
    if (!m_bInit) {
        utl::FullHSweep::Sweep((sObject *)target, this, EXTANIM_SWEEP, 9);
        m_bInit = true;
        // COL-96 (B, FixExtAnimEmptyRange): an empty MinValue..MaxValue range gets the default width 10, as
        // ExtAnimCtl does; the original divides by zero in SetValue (NaN for every linked controller)
        if (STAB_FIX(FixExtAnimEmptyRange) && m_fMin == m_fMax)
            m_fMax = m_fMin + 10.0f;
    }
    if (m_pInput)
        SetValue(*m_pInput, -1);
}
// FUNCTION: ANIM 0x10002780
void MngExtAnim::SetInput(float *input)
{
    m_pInput = input;
}
// The clamped value is mapped linearly from this controller's range to each linked one's range;
// index != -1 sets only the index-th link (in collection order).
// FUNCTION: ANIM 0x10002790
bool MngExtAnim::SetValue(float value, int index)
{
    m_bSingle = index != -1;
    if (value > m_fMax)
        value = m_fMax;
    else if (value < m_fMin)
        value = m_fMin;
    int i = 0;
    for (ExtAnimLink *l = m_pLinks; l; l = (ExtAnimLink *)l->next, i++) {
        if (!l->Ctl())      // COL-96 (A part): the linked ExtAnimCtl was deleted
            continue;
        float min = l->m_pCtl->GetMin();
        float max = l->m_pCtl->GetMax();
        min = (value - m_fMin) * (max - min) / (m_fMax - m_fMin) + min;
        if (!m_bSingle || i == index)
            l->m_pCtl->SetValue(min, -1);
    }
    m_fValue = value;
    return m_pLinks ? true : false;
}
// FUNCTION: ANIM 0x10002850
int MngExtAnim::Play(int flags, float speed)
{
    int r = 0;
    for (ExtAnimLink *l = m_pLinks; l; l = (ExtAnimLink *)l->next)
        if (l->Ctl())       // COL-96 (A part): the linked ExtAnimCtl was deleted
            r = l->m_pCtl->Play(flags, speed);
    return r;
}
// FUNCTION: ANIM 0x10002880
float MngExtAnim::GetValue()
{
    return m_fValue;
}
// FUNCTION: ANIM 0x10002890
bool MngExtAnim::Update(float t)
{
    for (ExtAnimLink *l = m_pLinks; l; l = (ExtAnimLink *)l->next)
        if (l->Ctl())       // COL-96 (A part): the linked ExtAnimCtl was deleted
            l->m_pCtl->Update(t);
    return m_pLinks ? true : false;
}

inline void __cdecl operator delete(void *p) { EngFree(p); }

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: ANIM 0x10001f70
//   ExtAnimCtl::GetClassID (in-class; ICF folds ExtAnimCtlClass::GetClassID)
// FUNCTION: ANIM 0x10001f80
//   ExtAnimCtl::IsKindOf (in-class)
// FUNCTION: ANIM 0x10001fb0
//   ExtAnimCtl::GetName (in-class)
// FUNCTION: ANIM 0x100023f0
//   MngExtAnimClass::GetClassID (in-class; ICF folds MngExtAnim::GetClassID)
// FUNCTION: ANIM 0x10002450
//   MngExtAnim::IsKindOf (in-class)
// FUNCTION: ANIM 0x10002480
//   MngExtAnim::GetMin (in-class; ICF folds ExtAnimCtl::GetMin)
// FUNCTION: ANIM 0x10002490
//   MngExtAnim::GetMax (in-class; ICF folds ExtAnimCtl::GetMax)
// FUNCTION: ANIM 0x100024a0
//   MngExtAnim::GetName (in-class)
// FUNCTION: ANIM 0x100028d0
//   CListProp scalar deleting destructor (local vftable of the dllimport class)
// FUNCTION: ANIM 0x100028f0
//   CCopyProp scalar deleting destructor
// FUNCTION: ANIM 0x10002910
//   CAllocStrProp scalar deleting destructor
// FUNCTION: ANIM 0x10002930
//   ExtAnimCtl::Clone (in-class, ExtAnim.h line 36)
// FUNCTION: ANIM 0x10002960
//   MngExtAnim::Clone (in-class, ExtAnim.h line 106)
// FUNCTION: ANIM 0x10002990
//   MngExtAnimClass::CreateInstance (in-class, ExtAnim.h line 140)
// FUNCTION: ANIM 0x10002a30
//   ExtAnimCtlClass scalar deleting destructor (ICF: MngExtAnimClass's too)
// FUNCTION: ANIM 0x10002a50
//   MngExtAnim scalar deleting destructor
// FUNCTION: ANIM 0x10002a70
//   ExtAnimCtlClass::CreateInstance (in-class, ExtAnim.h line 78)
// FUNCTION: ANIM 0x10002ab0
//   ExtAnimCtl scalar deleting destructor
