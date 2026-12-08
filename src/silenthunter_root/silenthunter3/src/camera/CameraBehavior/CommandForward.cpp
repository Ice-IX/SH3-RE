// CommandForward.cpp - "CommandForward" (CameraBehavior.act, __FILE__ .\CommandForward.cpp;
// EngAlloc line 28 must stay).
#include "CommandForward.h"
#include "../../Utils/utlObject.h"
#include "../../Stability/Stability.h"
#define DIK_SCROLL_KEY 0x46     // sInput::keys index of Scroll Lock

// CommandForward relays camera control to another camera type: every message it receives
// (the camera manager broadcasts the camera commands to the active camera's controllers) is
// broadcast again to the hierarchy of the "ToCamera" camera's behaviour object, which the
// manager supplies (0xCE48E008).  It answers 1 (handled) except for 0xCE48E01E.
//
// While Scroll Lock is held, the controllers that follow this one in its object's controller
// list are stopped; releasing the key resets (restarts) them.
//
// (The comment lines here pad the EngAlloc call to its original line, 28.)
//
//
//
//
//
//
//
// FUNCTION: CAMERABEHAVIOR 0x10003e60
CRuntimeCommandForward::CRuntimeCommandForward()
{
    ExportClass("CommandForward", "CommandForward Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("ToCamera", "enum{Cam_None=-1, Cam_CommandRoomFree, Cam_Free, Cam_Periscope, Cam_InteriorFore, Cam_InteriorAft, Cam_ConningDeck, Cam_Binocular, Cam_DeckGun, Cam_RadioSonarRoom, Cam_FlakGun, Cam_A01Gun, Cam_A02Gun, Cam_NavigatorView, Cam_WeaponsOffView, Cam_ObjectView, Cam_ConningTower, Cam_ConningPeriscope, Cam_DeckGunZoom, Cam_UZO, Cam_RadioRoomFree, Cam_ConningTowerFree, Cam_HelmsmanView, Cam_HydrophoneView, Cam_RadioView, Cam_CaptainsBed, Cam_WatchView, Cam_Museum, Cam_ObsPeriscope}",
            "Will send commands to this virtual camera", (void *)offsetof(CCommandForward, m_nToCamera), 4, 0));
}
ENG_ASSERT_OFFSET(CCommandForward, m_nToCamera, 0x40);
CRuntimeCommandForward g_CommandForwardClass;

// FUNCTION: CAMERABEHAVIOR 0x10003f10
sRuntimeClass *CCommandForward::GetRuntimeClass() { return &g_CommandForwardClass; }

// FUNCTION: CAMERABEHAVIOR 0x10003f20
void CCommandForward::Stop() { sController::Stop(); }

// FUNCTION: CAMERABEHAVIOR 0x10003f30
void CCommandForward::Action(float dt)
{
    if (!sCamera::camlist)
        return;
    if (!m_Camera.Get()) {
        sController *mgr = utl::FindCtl(sCamera::camlist, 0x2E3DDBB1, false);
        if (!mgr)
            return;
        m_Camera.Assign((sRefTarget *)mgr->Message(0xCE48E008, m_nToCamera, 0), 0, 0, 0);
    }
    sInput *in = sInput::Input;
    if (!in)
        return;
    if (in->keys[DIK_SCROLL_KEY] != 0.0f && !m_bStopped) {
        for (sController *c = (sController *)next; c; c = (sController *)c->next)
            c->Stop();
        m_bStopped = true;
    }
    if (in->keys[DIK_SCROLL_KEY] == 0.0f && m_bStopped) {
        for (sController *c = (sController *)next; c; c = (sController *)c->next)
            c->Reset();
        m_bStopped = false;
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10004130
int CCommandForward::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg >= (int)0xCE48E004 && msg <= (int)0xCE48E005)
        Action(0);
    sRefTarget *cam = m_Camera.Get();
    if (!cam)
        return 0;
    sMessageSweep sweep(msg, p1, p2, true);
    STAB_DO(static int s_nDepth = 0; if (s_nDepth >= 8) return msg == 0xCE48E01E ? 0 : 1; s_nDepth++; utl::FullHSweep::Sweep((sObject *)cam, &sweep, 0, 0x19); s_nDepth--) STAB_ORIG(utl::FullHSweep::Sweep((sObject *)cam, &sweep, 0, 0x19))     // GD-15: forwarding loops recursed until the stack overflowed
    if (msg == 0xCE48E01E)
        return 0;
    return 1;
}

// Header (CommandForward.h, CBCommon.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10003ed0
// CCommandForward::GetClassID (folded with CRuntimeCommandForward::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x10003ee0
// CCommandForward::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10004010
// sMessageSweep::Message
// FUNCTION: CAMERABEHAVIOR 0x10004050
// CCommandForward::Clone
// FUNCTION: CAMERABEHAVIOR 0x100040a0
// CRuntimeCommandForward::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100040f0
// CCommandForward::`scalar deleting destructor'
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
