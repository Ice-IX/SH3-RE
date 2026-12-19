// PageEventCamera.cpp -- "Page event camera" (id 0x23000000).
// TU name reconstructed; code 0x44d560-0x44dc4f, .rdata 0x5213d0-0x52149f.
#define PAGEEVENTCAMERA_OPDEL static void operator delete(void* p);
#include "PageEventCamera.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_MENUINI_W(v)                    v
#define MOD_MENUINI_H(v)                    v
#endif
#include "../../Stability/Stability.h"
inline void CPageEventCamera::operator delete(void* p) { ::operator delete(p); }

// FUNCTION: SH3 0x0044d560
CPageEventCamera::CPageEventCamera(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x23000000)
{
    CGameSim* sim = SimC();
    m_camera = (IEventCamera*)sRuntimeClass::Create("EventCamera", &sim->subObjects, (uintptr_t)sim, 0);
    m_eventView = m_camera ? m_camera->Message(-0x60, 0, 0) : 0;
    m_active = false;
    m_bMainView = false;
    m_debug = false;
    m_bPatrolEndShot = false;
    m_eventCamGroup = 0;
    m_bShowInset = true;
    m_view[0] = 0.021f;
    m_view[1] = 0.059f;
    m_view[2] = 0.248f;
    m_view[3] = 0.28f;
}

// FUNCTION: SH3 0x0044d630
void CPageEventCamera::SaveScrollOrigin()
{
    m_eventCamGroup = FindByID(0x23010000, 0, 0);
    MenuItem* view = FindByID(0x23010001, 0, 0);
    if (view) {
        view->GetAbsPos(&m_view[0], &m_view[1]);
        m_view[0] = m_view[0] / MOD_MENUINI_W((float)(int)g_pGame->m_width);
        m_view[1] = (m_view[1] - view->m_h) / MOD_MENUINI_H((float)(int)g_pGame->m_height);
        m_view[2] = view->m_w / MOD_MENUINI_W((float)(int)g_pGame->m_width) + m_view[0];
        m_view[3] = view->m_h / MOD_MENUINI_H((float)(int)g_pGame->m_height) + m_view[1];
    }
}

// Also CPageForeground::ResetAlpha (folded, ICF):
// FUNCTION: SH3 0x0044d6e0
void CPageEventCamera::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
}

// Per frame: while the patrol state (CGameInfo::m_reportState) is in 0x4d..0x55 (the end of a
// patrol / mission) the event camera is pointed once at the player's boat (message 16 when the
// boat's value at +0x94 is above -0.6, else 15; presumably surfaced vs submerged) and released
// (-0x61) afterwards.  The camera object runs on game time (dt * time compression).  When it
// stops showing an event, command 0x22 is posted.  Messages to the camera (negative codes):
// -0x60 init, -0x61 release, -0x62 "showing an event", -0x5f the current targets, -0x5e debug
// name / value, -0x64 prepare the view.
// FUNCTION: SH3 0x0044d700
void CPageEventCamera::Action(float dt)
{
    if (m_state != 1 || !m_camera)
        return;
    if (m_bShowInset)
        MenuPage::Action(dt);
    int mode = SimC()->m_gameInfo->m_reportState;
    if (mode >= 0x4d && mode <= 0x55) {
        sObject* unit = SimC()->m_player;
        if (unit && !m_bPatrolEndShot) {
            bool isFar = unit->world.t[1] > -0.6f;
            m_camera->Message(isFar ? 16 : 15, (uintptr_t)unit, (uintptr_t)unit);
            m_bPatrolEndShot = true;
        }
    } else if (m_bPatrolEndShot) {
        m_camera->Message(-0x61, 0, 0);
        m_bPatrolEndShot = false;
        m_active = false;
    }
    m_camera->Action(GetTimeCompr((E_TimeCompr)0x12) * dt);
    bool active = m_camera->Message(-0x62, 0, 0) != 0;
    if (m_active != active) {
        m_active = active;
        if (!active)
            SH3Commands::PostCommand(0x22, 0, 0, 0);
    }
    if (m_bMainView) {
        sRefTarget *t[3];       // x64: the message fills {float blur; target pointers [1], [2]} (was float t[3]:
                                //      12 bytes, the handler wrote 24)
        m_camera->Message(-0x5f, (uintptr_t)t, 0);
        if (*(float *)&t[0] > 0.0f) {
            SimC()->m_postEffectMode = 2;
            SimC()->m_postEffect = *(float *)&t[0];
        }
    }
    STAB_DO(if (m_eventCamGroup) m_eventCamGroup->m_state = m_camera && m_camera->Message(-0x62, 0, 0)) STAB_ORIG(m_eventCamGroup->m_state = m_camera && m_camera->Message(-0x62, 0, 0))   // GA-15
}

// The camera slots used by the draw (sObject/sCamera virtuals 13 and 17).
struct CEventViewCam {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3();
    virtual void _v4(); virtual void _v5(); virtual void _v6(); virtual void _v7();
    virtual void _v8(); virtual void _v9(); virtual void _v10(); virtual void _v11();
    virtual void _v12();
    virtual void Update(CGameSim* world);               // slot 13 (+0x34)
    virtual void _v14(); virtual void _v15(); virtual void _v16();
    virtual void SetActive();                           // slot 17 (+0x44)
};

// Draws the event camera's view into the page's viewport (and its debug text).
// FUNCTION: SH3 0x0044d8d0 -- the -0x5f message fills three target pointers; sh3.exe prints [1] and [2] or "0" (0x52149c); the saved parameters read x0, x1, y0, y1, zNear, e4, zFar
void CPageEventCamera::Draw(void* cam)
{
    if (m_state == 1 && m_bShowInset) {
        if (m_camera && m_camera->Message(-0x62, 0, 0)) {
            char text[256] = "";
            if (m_debug) {
                char name[32] = "";
                float value = -99.0f;
                m_camera->Message(-0x5e, (uintptr_t)name, (uintptr_t)&value);
                sRefTarget* objs[3];
                m_camera->Message(-0x5f, (uintptr_t)objs, 0);
                sprintf(text, "[%s: %.2f]\nc=%s\nt=%s", name, value,
                        objs[1] && objs[1]->name ? objs[1]->name : "0",
                        objs[2] && objs[2]->name ? objs[2]->name : "0");
                if (m_bMainView || m_bPatrolEndShot)
                    ((sCamera*)cam)->WriteText(8, 0x60, -1, text, 0xffffffff, -1);
            }
            if (m_bMainView || m_bPatrolEndShot)
                return;
            sCamera* view = sCamera::camlist;
            float* params = &view->viewLeft;
            Transform3D world = view->world;
            float x0 = params[0], x1 = params[2], y0 = params[1], y1 = params[3];
            float zNear = view->zNear, e4 = view->scaleX, zFar = view->zFar;
            if (m_camera)
                m_camera->Message(-0x64, 0, 0);
            view->SetParameters(m_view[0], m_view[1], m_view[2], m_view[3], view->zFar, 0.08f, 0.5f, 1.0f, 0, 0);
            ((CEventViewCam*)view)->Update(g_pGame->m_sim);
            sObject::sFrame++;
            g_pGame->m_sim->DrawMuseum();
            if (m_debug)
                view->WriteText(8, 0x1a, -1, text, 0xffffffff, -1);
            view->world = world;
            view->SetParameters(x0, y0, x1, y1, zFar, zNear, e4, 1.0f, 0, 0);
            ((CEventViewCam*)view)->Update(g_pGame->m_sim);
            ((CEventViewCam*)view)->SetActive();
        }
        MenuGroup::Draw(cam);
    }
}

// Clicking the event view (0x23010001) sends command 0x22, the second button (0x23010002)
// command 0x21 (the command table of sh3commands names them; not looked up here).
// FUNCTION: SH3 0x0044dbc0
intptr_t CPageEventCamera::Message(int msg, uintptr_t id, uintptr_t p)
{
    if (msg == 0xaaaa0004) {
        switch (id) {
        case 0x23010001:
            SendCommand(0x22, 0, 0, 0);
            break;
        case 0x23010002:
            SendCommand(0x21, 0, 0, 0);
            break;
        }
    }
    return MenuGroup::Message(msg, id, p);
}

// FUNCTION: SH3 0x0044dc10 CPageEventCamera::`scalar deleting destructor'

// Folded (ICF) with CPageGuiEventCamera::Refresh (0x47ae50): the vftable slot points there.
void CPageEventCamera::Refresh()
{
    Show(false, 0, true);
    Back();
}
