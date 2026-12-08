// ReportCamera.cpp - "ReportCamera" and the state machine actions IntroEscape/EscapeIntroNow (CameraBehavior.act, __FILE__ .\ReportCamera.cpp; EngAlloc lines 27, 28, 54-58, 74, 82 must stay).
#include "../../Stability/Stability.h"     // (before ReportCamera.h: its copy constructor uses STAB_DO)
#include <string.h>
#include "ReportCamera.h"
#include "FollowPath.h"
#include "../../StateMachine/StateMachine.h"

static bool s_bEscape;              // 0x10012618  the escape sequence runs
static bool s_bEscapeNow;           // 0x10012619
sInput g_EscapeInput;               // 0x10012620  (only its imported vftable is stored; our name: bucket 579 puts it first in the dynamic .bss group)

struct CIntroEscape : public SME::CAction
{   virtual bool Execute(void *owner, char *args) { return s_bEscape; } };
struct CEscapeIntroNow : public SME::CAction
{   virtual bool Execute(void *owner, char *args) { return s_bEscape = s_bEscapeNow = true; } };

// Registers the two actions (a global CActionRegister scope, 0x10012e2c).
struct CReportActions : public SME::CActionRegister
{
    CReportActions();
};
//
//
// FUNCTION: CAMERABEHAVIOR 0x10008d10
CReportActions::CReportActions()
{
    SME::CAction::RegisterAction("IntroEscape", new(__FILE__, __LINE__) CIntroEscape, (SME::EActionType)0);
    SME::CAction::RegisterAction("EscapeIntroNow", new(__FILE__, __LINE__) CEscapeIntroNow, (SME::EActionType)1);
}
CReportActions g_ReportActions;

// The shared flags object (class name not attested; vftable 0x1000e638).
struct CReportShared : public sRefTarget, public CReportFlags
{
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    { return msg == REPORTFLAGS_MSG ? (int)(CReportFlags *)this : 0; }
};
// The material of the bars (vftable 0x1000e734).
struct CReportMaterial : public sMaterial
{
    CReportMaterial() : sMaterial(0xFE, 0, 0, 0, 0, 0, 0, 0) {}
};

// ReportCamera is the camera of the intro/report sequences.  State machine scripts use the two
// actions above: the condition "IntroEscape" is true once the escape sequence has started;
// the action "EscapeIntroNow" requests it at once.  The shared flags object (library
// 0x2AB52F64, id 0x226E57A4) tells other modules to hide (first frame) or show interface parts.
// (The comment lines here pad the EngAlloc calls to their original lines 54-58, 74, 82.)
//
// FUNCTION: CAMERABEHAVIOR 0x10008630
CRuntimeReportCamera::CRuntimeReportCamera()
{
    ExportClass("ReportCamera", "ReportCamera Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("EscapeKey", "input", "Escape key code", (void *)offsetof(CReportCamera, m_nEscapeKey), 4,
        new(__FILE__, __LINE__) CCopyProp("EscapeTime", "float", "Total time to go to final point", (void *)offsetof(CReportCamera, m_fEscapeTime), 4,
        new(__FILE__, __LINE__) CAllocStrProp("EscapeEventName", "The name of the event that initiate the escape sequence.", (char **)offsetof(CReportCamera, m_szEscapeEvent),
        new(__FILE__, __LINE__) CCopyProp("DecelTime", "float", "DecelTime < EscapeTime. Part of EscapeTime used for deceleration.", (void *)offsetof(CReportCamera, m_fDecelTime), 4,
        new(__FILE__, __LINE__) CCopyProp("DecelCoef", "float", "0 < DecelDist < 1. Distance (per cent) used for deceleration: e.g. 0.1", (void *)offsetof(CReportCamera, m_fDecelCoef), 4, 0))))));
}
ENG_ASSERT_OFFSET(CReportCamera, m_nEscapeKey, 0x4c);
ENG_ASSERT_OFFSET(CReportCamera, m_fEscapeTime, 0x50);
ENG_ASSERT_OFFSET(CReportCamera, m_szEscapeEvent, 0x5c);
ENG_ASSERT_OFFSET(CReportCamera, m_fDecelTime, 0x54);
ENG_ASSERT_OFFSET(CReportCamera, m_fDecelCoef, 0x58);
CRuntimeReportCamera g_ReportClass;   // our name (rsw pass): bucket 139 orders the .bss as input, actions, class

// FUNCTION: CAMERABEHAVIOR 0x100087f0
sRuntimeClass *CReportCamera::GetRuntimeClass() { return &g_ReportClass; }

// FUNCTION: CAMERABEHAVIOR 0x10008800
int CReportCamera::Load(char *data, int size)
{ if (GetRuntimeClass()) return ((CRuntimeProps *)GetRuntimeClass())->Load(this, data, size); return 0; }

// FUNCTION: CAMERABEHAVIOR 0x10008ab0
CReportCamera::CReportCamera(sRuntimeInstance **list, sObject *owner) : sRenderController(list), m_bStarted(false), _unk_0x44(0), m_bDraw(true), m_nEscapeKey(0),
    m_fDecelTime(0), m_fDecelCoef(0), m_szEscapeEvent(0), _unk_0x60(0), m_bEscape(false), m_fTime(0), m_pOwner(owner), m_pFlags(0)
{
    s_bEscape = false; s_bEscapeNow = false;
    m_pMat = new(__FILE__, __LINE__) CReportMaterial;
    IObjectLibrary *lib = GetLibrary(0x2AB52F64);
    if (lib) {
        m_pFlags = lib->Get(REPORTFLAGS_ID);
        if (!m_pFlags) {
            //
            //
            //
            m_pFlags = new(__FILE__, __LINE__) CReportShared;
            lib->Add(REPORTFLAGS_ID, m_pFlags, true);
            ((CReportShared *)m_pFlags)->m_bShow = false;
            ((CReportShared *)m_pFlags)->m_bHide = false;
        }
    }
}

// A follow-path event named EscapeEventName (the waypoint events of the camera's FollowPath)
// starts the escape sequence.
// FUNCTION: CAMERABEHAVIOR 0x10008830
int CReportCamera::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != FOLLOWPATH_EVENT)
        return 0;
    if (!p1)
        return 0;
    if (STAB_SEL(m_szEscapeEvent && !strcmp(m_szEscapeEvent, (char *)p1), !strcmp(m_szEscapeEvent, (char *)p1)))     // GD-06: EscapeEventName not set
        StartEscape();
    return 1;
}

// FUNCTION: CAMERABEHAVIOR 0x100088a0
void CReportCamera::StartEscape()
{
    if (m_bEscape)
        return;
    sObject *obj = (sObject *)target;
    m_Tr = obj->world;
    m_fTime = m_fEscapeTime;
    sController *fp = (sController *)obj->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0);
    if (fp)
        fp->Stop();
    m_bEscape = true;
    s_bEscape = true;
}

// The cinematic letterbox: a bar at the top and one at the bottom of the screen, each half of
// the height left over by a 16:9 picture (at least 64 pixels).  During the escape the height
// is scaled by m_fTime / EscapeTime (StartEscape sets m_fTime = EscapeTime; nothing in this
// file counts it down, and EscapeKey/DecelTime/DecelCoef are not read here either).
// FUNCTION: CAMERABEHAVIOR 0x100088f0
bool CReportCamera::Render(sCamera *, Transform3D *, bool)
{
    if (m_bDraw) {
        sCamera *cam = sCamera::activeCamera;
        cam->BeginDrawPrimitive(m_pMat, 4, false);
        int w = cam->viewportRight;
        float h = (float)(cam->viewportBottom - w * 9 / 16) * 0.5f;
        if (h < 64.0f)
            h = 64.0f;
        if (m_bEscape)
            h = m_fTime / m_fEscapeTime * h;
        cam->DrawBitmap(0, h, (float)w, h, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, 1.0f, 1.0f);
        cam->DrawBitmap(0, (float)cam->viewportBottom, (float)cam->viewportRight, h, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
    }
    return true;
}

// FUNCTION: CAMERABEHAVIOR 0x10008c70
void CReportCamera::Action(float dt)
{
    if (!m_bStarted) {
        m_bDraw = false;
        m_bStarted = true;
        if (m_pFlags) {
            ((CReportShared *)m_pFlags)->m_bHide = true;
            ((CReportShared *)m_pFlags)->m_bShow = false;
        }
        sController *fp = (sController *)((sObject *)target)->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0);
        if (fp)
            fp->Stop();
    } else if (m_pFlags) {
        ((CReportShared *)m_pFlags)->m_bHide = false;
        ((CReportShared *)m_pFlags)->m_bShow = false;
    }
}

// Header (ReportCamera.h, StateMachine.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10008610
// CIntroEscape::Execute
// FUNCTION: CAMERABEHAVIOR 0x10008620
// CEscapeIntroNow::Execute
// FUNCTION: CAMERABEHAVIOR 0x100087b0
// CReportCamera::GetClassID (folded with the runtime class's)
// FUNCTION: CAMERABEHAVIOR 0x100087c0
// CReportCamera::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10008a10
// CReportShared::Message
// FUNCTION: CAMERABEHAVIOR 0x10008a30
// CReportCamera::Clone
// FUNCTION: CAMERABEHAVIOR 0x10008a80
// SME::CAction::DeleteMe
// FUNCTION: CAMERABEHAVIOR 0x10008a90
// CIntroEscape::`scalar deleting destructor' (folded with CEscapeIntroNow's)
// FUNCTION: CAMERABEHAVIOR 0x10008be0
// CReportMaterial::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10008c00
// CReportCamera::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10008c50
// CReportShared::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10008cd0
// CRuntimeReportCamera::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000ba20
// dynamic initializer
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
