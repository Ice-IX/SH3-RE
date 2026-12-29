// FacialExpression.cpp - LipsSync.act, second object (0x100018bf-0x10002285; name not attested):
// the FacialExpression controller (FacialExpression.h).
#include <string.h>
#include <stdlib.h>
#include "FacialExpression.h"

static FacialExpressionClass g_FacialExpressionClass;

// FUNCTION: LIPSSYNC 0x100018bf
sRuntimeClass *FacialExpression::GetRuntimeClass()
{
    return &g_FacialExpressionClass;
}

// FUNCTION: LIPSSYNC 0x100018c5
void FacialExpression::Disable()
{
    m_bActive = false;
}

// Gives the played set (the first) the targets of the set named <name>.
// FUNCTION: LIPSSYNC 0x100018ca
bool FacialExpression::SelectExpression(char *name)
{
    if (!name)
        return false;
    int i;
    for (i = 0; i < m_nNames; i++)
        if (m_ppNames[i] && !strcmp(m_ppNames[i], name))
            break;
    if (i < m_nNames) {
        CMorph *m = m_ppMorphs[0];
        if (m) {
            m->Attach(m_ppMorphs[i]);
            return true;
        }
    }
    return false;
}

// Selects the expression and restarts the blink animation with a random delay.
// The played clone gets 7 keys (value = morph target, times in seconds):
//   0: neutral at 0 -> 1, 2: target 0 (eyes open) after InterpTime, held for t/2,
//   3, 4: target 1 (eyes closed) after SpeedDown, held StayDown, 5: open again after SpeedUp,
//   6: end of the cycle t/2 later,
// where t = random(LowTime..HighTime) minus the blink durations (at least 2 * InterpTime).
// name 0 keeps the current expression (Action's restart after each blink).
// FUNCTION: LIPSSYNC 0x10001921
bool FacialExpression::ChangeSet(char *name)
{
    if (m_ppMorphs && m_ppMorphs[0]) {
        SelectExpression(name);
        if (m_ppMorphs[0]->m_nKeys != 7)
            m_ppMorphs[0]->Resize(7);
        m_ppMorphs[0]->SetValue(0, m_ppMorphs[0]->m_nNeutral < m_ppMorphs[0]->m_pCtl->frameInfo[3] ? m_ppMorphs[0]->m_pCtl->frameInfo[3] - 1 : 0);
        m_ppMorphs[0]->SetValue(1, 0);
        m_ppMorphs[0]->SetValue(2, 0);
        m_ppMorphs[0]->SetValue(3, 1);
        m_ppMorphs[0]->SetValue(4, 1);
        m_ppMorphs[0]->SetValue(5, 0);
        m_ppMorphs[0]->SetValue(6, 0);
        float t = (float)rand() * (m_fHighTime - m_fLowTime) * (1.0f / RAND_MAX) + m_fLowTime - m_fSpeedDown - m_fStayDown - m_fSpeedUp;
        if (t < 0)
            t = 0.1f;
        if (m_fInterpTime * 2 > t)
            t = m_fInterpTime * 2;
        m_ppMorphs[0]->SetTime(0, 0);
        m_ppMorphs[0]->SetTime(1, m_fInterpTime);
        t *= 0.5f;
        m_ppMorphs[0]->SetTime(2, t + m_ppMorphs[0]->m_pCtl->keyTimes[1] - m_fInterpTime);
        m_ppMorphs[0]->SetTime(3, m_ppMorphs[0]->m_pCtl->keyTimes[2] + m_fSpeedDown);
        m_ppMorphs[0]->SetTime(4, m_ppMorphs[0]->m_pCtl->keyTimes[3] + m_fStayDown);
        m_ppMorphs[0]->SetTime(5, m_ppMorphs[0]->m_pCtl->keyTimes[4] + m_fSpeedUp);
        m_ppMorphs[0]->SetTime(6, t + m_ppMorphs[0]->m_pCtl->keyTimes[5]);
        m_ppMorphs[0]->m_pCtl->Reset();
    }
    return false;
}

// FUNCTION: LIPSSYNC 0x10001afd
intptr_t FacialExpression::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg != FACIAL_INTERFACE)
        return 0;
    return (intptr_t)(IFacial *)this;
}

// FUNCTION: LIPSSYNC 0x10001b19
void FacialExpression::SetInterpTime(float t)
{
    m_fInterpTime = t;
}

// FUNCTION: LIPSSYNC 0x10001b23
void FacialExpression::SetLowTime(float t)
{
    m_fLowTime = t;
}

// FUNCTION: LIPSSYNC 0x10001b2d
void FacialExpression::SetHighTime(float t)
{
    m_fHighTime = t;
}

// FUNCTION: LIPSSYNC 0x10001b37
void FacialExpression::SetSpeedDown(float t)
{
    m_fSpeedDown = t;
}

// FUNCTION: LIPSSYNC 0x10001b41
void FacialExpression::SetSpeedUp(float t)
{
    m_fSpeedUp = t;
}

// FUNCTION: LIPSSYNC 0x10001b4b
void FacialExpression::SetStayDown(float t)
{
    m_fStayDown = t;
}

// FUNCTION: LIPSSYNC 0x10001b55
FacialExpressionClass::FacialExpressionClass()
{
    ExportClass("FacialExpression", "FacialExpression Action Controller.", (RuntimeCategory)1000,
        new CCopyProp("InterpTime", "float", "Interpolation time between expressions", &((FacialExpression *)0)->m_fInterpTime, 4,
        new CCopyProp("LowTime", "float", "Blink lowest time interval", &((FacialExpression *)0)->m_fLowTime, 4,
        new CCopyProp("HighTime", "float", "Blink highest time interval", &((FacialExpression *)0)->m_fHighTime, 4,
        new CCopyProp("SpeedDown", "float", "Time for eyelid to close", &((FacialExpression *)0)->m_fSpeedDown, 4,
        new CCopyProp("SpeedUp", "float", "Time for eyelid to open", &((FacialExpression *)0)->m_fSpeedUp, 4,
        new CCopyProp("StayDown", "float", "Time the eyelid is closed", &((FacialExpression *)0)->m_fStayDown, 4,
        new CListProp("ExpressionNames", "Define the expression names (right click -> add new entry)",
                      &((FacialExpression *)0)->m_ppNames, &((FacialExpression *)0)->m_nNames, sizeof(char *),
            new CAllocStrProp("Expression", "Name of the expression", 0, 0), 0))))))));
}

// FUNCTION: LIPSSYNC 0x10001da2
FacialExpression::FacialExpression(FacialExpression &other) : sController(other)
{
    m_bActive = false;
    m_fInterpTime = other.m_fInterpTime;
    m_fLowTime = other.m_fLowTime;
    m_fHighTime = other.m_fHighTime;
    m_fSpeedDown = other.m_fSpeedDown;
    m_fSpeedUp = other.m_fSpeedUp;
    m_fStayDown = other.m_fStayDown;
    m_bBlink = false;
    m_nNeutral = 0;
    m_nNames = other.m_nNames;
    m_ppNames = new char *[m_nNames];
    for (int i = 0; i < m_nNames; i++) {
        char *s = other.m_ppNames[i];
        m_ppNames[i] = new char[strlen(s) + 1];
        strcpy(m_ppNames[i], s);
    }
    m_pCurrent = 0;
    m_ppMorphs = 0;
}

// FUNCTION: LIPSSYNC 0x10001e5f
unsigned int FacialExpression::GetClassID()
{
    return FACIAL_CLASSID;
}

// FUNCTION: LIPSSYNC 0x10001e65
bool FacialExpression::IsKindOf(unsigned int classID)
{
    return classID == FACIAL_CLASSID || sController::IsKindOf(classID);
}

// defaults (seconds): blink every 1..8 s, close 0.08, closed 0.04, open 0.15, expression change
// 0.6; four default expression sets (the names are morph data block names, see FindMorphCtl)
// FUNCTION: LIPSSYNC 0x10001e87
void FacialExpression::Init()
{
    m_fLowTime = 1.0f;
    m_fInterpTime = 0.6f;
    m_fHighTime = 8.0f;
    m_fSpeedDown = 0.08f;
    m_fSpeedUp = 0.15f;
    m_fStayDown = 0.04f;
    m_bBlink = false;
    m_nNeutral = 0;
    m_nNames = 4;
    m_ppNames = new char *[4];
    m_ppNames[0] = new char[strlen("ExpressionNormal") + 1];
    strcpy(m_ppNames[0], "ExpressionNormal");
    m_ppNames[1] = new char[strlen("ExpressionHappy") + 1];
    strcpy(m_ppNames[1], "ExpressionHappy");
    m_ppNames[2] = new char[strlen("ExpressionAngry") + 1];
    strcpy(m_ppNames[2], "ExpressionAngry");
    m_ppNames[3] = new char[strlen("ExpressionScared") + 1];
    strcpy(m_ppNames[3], "ExpressionScared");
    m_pCurrent = 0;
    m_ppMorphs = 0;
}

// the saved data replaces the default expression names
// FUNCTION: LIPSSYNC 0x10001f6e
int FacialExpression::Load(char *data, int size)
{
    if (m_ppNames) {
        for (int i = 0; i < m_nNames; i++)
            if (m_ppNames[i])
                delete m_ppNames[i];
        delete m_ppNames;
    }
    m_ppNames = 0;
    m_nNames = 0;
    return sController::Load(data, size);
}

// First run (or after Disable): clone the morph controller of every expression set; the first
// clone is attached to the face geometry and played, the others only lend their targets and are
// dropped when their target count differs (or there are fewer than 2 targets).  Later frames:
// once the clone has passed the closed-eyes key and looped back, a new blink cycle is started.
// FUNCTION: LIPSSYNC 0x10001fbd
void FacialExpression::Action(float dt)
{
    if (!m_bActive) {
        sObject *obj = (sObject *)target;
        sGeometry *geom = obj->geometry;
        if (!geom)
            return;
        if (!m_pCurrent) {
            if (!m_ppMorphs) {
                m_ppMorphs = new CMorph *[m_nNames];
                memset(m_ppMorphs, 0, m_nNames * sizeof(CMorph *));
            }
            for (int i = 0; i < m_nNames; i++) {
                if (!m_ppNames[i])
                    continue;
                sRuntimeInstance *ctl = FindMorphCtl(m_ppNames[i], obj);
                if (!ctl || !ctl->IsKindOf(24))
                    continue;
                m_ppMorphs[i] = new CMorph(ctl, i != 0);
                sFloatArrayController *c = m_ppMorphs[i]->m_pCtl;
                if (!c)
                    continue;
                if (i == 0) {
                    m_nNeutral = m_ppMorphs[i]->m_nNeutral;
                    c->Assign(geom->vertices, (bool *)&geom->verticesChanged, 0);
                    c->Link((sAutoList **)&geom->controllers);
                    m_pCurrent = c;
                }
                c->Stop();
                if (m_nNeutral < 2 || m_nNeutral != m_ppMorphs[i]->m_nNeutral) {
                    CMorph *m = m_ppMorphs[i];
                    if (m) {
                        m->Release();
                        delete m;
                    }
                    m_ppMorphs[i] = 0;
                }
            }
            if (!m_pCurrent)
                return;
        }
        ChangeSet(0);
        m_bActive = true;
    } else {
        sFloatArrayController *c = m_pCurrent;
        float *times = c->keyTimes;
        if (c->time > times[4])
            m_bBlink = true;
        else if (m_bBlink && c->time < times[1]) {   // back before the eyes-open key (1.4b's compare)
            m_bBlink = false;
            ChangeSet(0);
        }
    }
}

// FUNCTION: LIPSSYNC 0x10002170
sRuntimeInstance *FacialExpression::Clone()
{
    return new FacialExpression(*this);
}

// FUNCTION: LIPSSYNC 0x10002194
FacialExpression::FacialExpression(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_bActive = false;
    Init();
}

// FUNCTION: LIPSSYNC 0x100021c6
FacialExpression::~FacialExpression()
{
    if (m_ppNames) {
        for (int i = 0; i < m_nNames; i++)
            if (m_ppNames[i])
                delete m_ppNames[i];
        delete m_ppNames;
    }
    if (m_ppMorphs) {
        for (int i = 0; i < m_nNames; i++)
            if (CMorph *m = m_ppMorphs[i]) {
                m->Release();
                delete m;
            }
        delete m_ppMorphs;
    }
}

// FUNCTION: LIPSSYNC 0x10002240
sRuntimeInstance *FacialExpressionClass::CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t id1)
{
    return new FacialExpression(list, (sObject *)id0);
}

// In-class and compiler-generated members:
// FUNCTION: LIPSSYNC 0x10001d48
//   CListProp::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x10001d66
//   CAllocStrProp::`scalar deleting destructor'
// FUNCTION: LIPSSYNC 0x10001d84
//   FacialExpressionClass::`scalar deleting destructor' (EyeBallClass's and LipsSyncClass's folded into it)
// FUNCTION: LIPSSYNC 0x10002269
//   FacialExpression::`scalar deleting destructor'
