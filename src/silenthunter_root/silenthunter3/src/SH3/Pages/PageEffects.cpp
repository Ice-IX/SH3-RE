#include "StdAfx.h"  // PageEffects.cpp -- the "Page Effects" menu page (0x46bc20-0x46c2ef): the screen fade
// quad, the fade sequence and the reaction to explosions near the camera.
// TU and class names reconstructed.
#include "PagesK_ext.h"
#include "PageEffects.h"
  // FITTED (emission order, fableL12): a late inline (no code) defined on the last line; OnClose, Action and OnEvent call it and so are end-phase functions behind OnOpen as in sh3.exe (OnOpen, the constructor and the destructor are deferred by the inlines of the precompiled header; which inline of the original these three use is not known). Next: the full-screen fade quad (0x3c-byte vertices, .bss 0x547420-0x54750f).
struct SFadeVertex {
    float x, y, z;
    float _rest[12];
};
SFadeVertex g_FadeQuad[4]; SFadeVertex* g_FadeQuadPtrs[4] = { &g_FadeQuad[0], &g_FadeQuad[1], &g_FadeQuad[2], &g_FadeQuad[3] };   // .data 0x53cbb0
// FUNCTION: SH3 0x0051b2c0 dynamic initializer of g_fadeMaterial (.text$yc, `_$E1`)
// FUNCTION: SH3 0x0051c8b0 atexit destructor of g_fadeMaterial (.text$yd, `_$E2`)
sMaterial g_fadeMaterial(0xffff0050, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);   // 0x547510 (name invented): constructed by the object's one dynamic initializer 0x51b2c0, destroyed by 0x51c8b0; no code uses it (scene.cpp's DrawMuseum has the same material as a function static)
// FUNCTION: SH3 0x0046bc20
// (CPageEffects::StartFade, inline in PageEffects.h)

// FUNCTION: SH3 0x0046bc60
void CPageEffects::Refresh() { m_mode = 0; m_timer = 0; m_130 = 0; MenuPage::Refresh(); }   // fableL12: out of line (sh3.exe has it in place behind StartFade, in front of the deferred constructor)

// FUNCTION: SH3 0x0046bc80
// (IExplosive::`scalar deleting destructor')

// FUNCTION: SH3 0x0046bca0
CPageEffects::CPageEffects(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x02000000)
{
    m_114 = 2.0f;
    m_118 = 2.0f;
    m_ctl = NULL;
    m_138 = NULL;
    m_camMgr = NULL;
    m_target = 0;
    m_mode = 0;
    m_timer = 0;
    m_130 = 0;
    m_10c = 0.2f;
    m_110 = 1.0f;
}

// FUNCTION: SH3 0x0046bd40
// (`this`-adjusting thunk of the deleting destructor, IExplosive subobject)

// FUNCTION: SH3 0x0046bd50
// (CPageEffects::`scalar deleting destructor')

// FUNCTION: SH3 0x0046bd70
// (CPageEffects::~CPageEffects, inline in PageEffects.h)

// FUNCTION: SH3 0x0046bda0
void CPageEffects::OnOpen()
{
    m_ctl = utl::FindCtl(g_pGame->m_sim ? g_pGame->m_sim->m_player : NULL, 0x3420f55b, false);
    m_138 = utl::FindCtl(g_pGame->m_sim, 0x2fa942f6, false);
    m_camMgr = utl::FindCtl(sCamera::camlist, 0x2e3ddbb1, false);
    if (m_ctl)
        ((IHitListeners*)m_ctl->Message(0x95bc8d4, 0, 0))->Register(this);
    SetVec3(&g_FadeQuad[0].x, 0, (float)g_pGame->m_sim->m_camera.viewportBottom, g_pGame->m_sim->m_camera.zNear * 1.001f);
    SetVec3(&g_FadeQuad[1].x, (float)g_pGame->m_sim->m_camera.viewportRight, (float)g_pGame->m_sim->m_camera.viewportBottom, g_pGame->m_sim->m_camera.zNear * 1.001f);
    SetVec3(&g_FadeQuad[2].x, (float)g_pGame->m_sim->m_camera.viewportRight, 0, g_pGame->m_sim->m_camera.zNear * 1.001f);
    SetVec3(&g_FadeQuad[3].x, 0, 0, g_pGame->m_sim->m_camera.zNear * 1.001f);
    m_timer = 0;
    m_130 = 0;
    m_mode = 0;
    ResetAlpha();
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x0046bf20
void CPageEffects::OnClose()
{
    if (m_ctl)
        ((IHitListeners*)m_ctl->Message(0x95bc8d4, 0, 0))->Unregister(this);
    m_ctl = NULL;
    m_138 = NULL;
    m_camMgr = NULL;
    m_target = 0;
    Refresh();
    MenuGroup::OnClose();
}

// The effect sequence (m_mode): 1 -> 2 after the first timer (a fade of m_110 = 1 s), 2 -> 3
// after it (a fade to 0xffffff00 over m_114 = 2 s), 3 -> 4, then 4 counts m_130 down from
// m_118 = 2 s.  In modes 3 and 4 the simulation's event camera state is set (m_900 = 2,
// m_904 = remaining fraction 1 -> 0).  The sequence is dropped when the camera manager's
// target object changes.  Timers do not run while the time is stopped.
// FUNCTION: SH3 0x0046bf80
void CPageEffects::Action(float dt)
{
    if (m_state == 1) {
    if (m_mode && m_camMgr && m_target != m_camMgr->Message(0xce48e009, 0, 0)) {
        m_mode = 0;
        m_timer = 0;
    }
    CGameSim* sim = g_pGame->m_sim;
    if (m_timer > 0.0f && !IsTimeStopped())
        m_timer -= dt;
    switch (m_mode) {
    case 1:
        if (m_timer <= 0.0f) {
            m_mode = 2;
            float t = m_timer;
            StartFade(-1, -1, m_110);
            m_timer += t;
        }
        break;
    case 2:
        if (m_timer <= 0.0f) {
            m_mode = 3;
            float t = m_timer;
            StartFade(-1, 0xffffff00, m_114);
            m_timer += t;
        }
        break;
    case 3:
        if (m_timer <= 0.0f) {
            m_mode = 4;
            m_130 = m_118 + m_timer;
        }
        sim->m_postEffect = 1.0f;
        sim->m_900 = 2;
        break;
    case 4:
        if (!IsTimeStopped()) {
            m_130 -= dt;
            if (m_130 < 0.0f) {
                m_mode = 0;
                m_130 = 0;
            }
        }
        sim->m_postEffect = m_130 / m_118;
        sim->m_900 = 2;
        break;
    }
    MenuPage::Action(dt);
    }
}


// A game event of the player's unit (the page listens to it from OnOpen to OnClose): the time
// compression is set to entry 6 of the manager; if the camera manager is in mode 3 and its
// target belongs to the player's unit, the event's effect emitter (class 0x368b14fe) is asked
// for its level at the camera's distance (distance from a fast square-root approximation, the
// emitter's m_28 doubled for the query), level * 0.2 capped at 50 is sent to the simulation
// controller 0x2fa942f6 as message 0x67, and the effect sequence starts at mode 3.
// FUNCTION: SH3 0x0046c160
bool CPageEffects::OnHit(SRayHit* hit)
{
    GetTimeComprManager()->SetTimeCompr(6, 1.0f);
    if (m_camMgr && m_camMgr->Message(0xce48e028, 0, 0) == 3) {
        m_target = m_camMgr->Message(0xce48e009, 0, 0);
        if (m_target) {
            sObject* o;
            for (o = (sObject*)m_target; o; o = o->parent)
                if (o == (sObject*)m_ctl->target)
                    break;
            if (o) {
                sCamera* cam = sCamera::camlist;
                sObject* src = (sObject*)hit->m_pSource;   // the shooter's controller: its +0x2c target read as sObject::parent
                sAmmoDamageInfo* e;
                if (src && src->parent
                    && (e = (sAmmoDamageInfo*)src->parent->subObjects->FindByID(0, AMMODAMAGEINFO_CLASSID, 0)) != NULL) {
                    {
                        float save = e->m_fMaxRadius;
                        e->m_fMaxRadius = e->m_fMaxRadius + e->m_fMaxRadius;
                        float v[3];
                        VectorInverseTransform(v, cam->world, hit->m_vPoint);
                        float d = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
                        *(unsigned*)&d = (*(unsigned*)&d >> 1) + 0x1fbc4b00;
                        float level = e->GetDamage(d, 0, 0) * 0.2f;
                        if (50.0f < level)
                            level = 50.0f;
                        e->m_fMaxRadius = save;
                        if (level != 0.0f) {
                            m_mode = 3;
                            m_timer = 0;
                            if (m_138) {
                                m_138->Message(0x67, (int)level, 0); return false; }   // FITTED: this return and the one two lines down are redundant; they place `push esi` (0x46c1ef) in the m_44 block
                        }
                    }
                }
                return false; }
        }
    }
    return false;
}

typedef char size_check_CPageEffects[sizeof(CPageEffects) == 0x144 ? 1 : -1];

// Folded (ICF) with the shared `ret 4` (0x516bd0): the vftable slot points there.
void CPageEffects::Draw(void* cam)
{
}   // FITTED: see the declaration at the head of the file
