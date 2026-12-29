#include "StdAfx.h"  // PageDeckgun.cpp -- the "Page deckgun" menu page (id 0x38000000): the deck gun sight.
// TU name reconstructed; code 0x477c30-0x478a00, .rdata 0x5247e8-0x52489f.
// Refresh is the ICF-folded copy at 0x478a60 (Page37mmGun.cpp).
// Part of sh3.exe.  The deck gun station: ammunition buttons (CGunSight), the camera zoom
// (at 2x and above the view switches to the gun's sight optics and the zoomed reticle with the
// range scale), and the range scale itself (ticks every 100 m, labels every 500 m, 20 steps).
// Closing posts command 0xc3 (CMD_Deactivate_gun).
#include "PagesF_ext.h"
#include "GunSight.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_SPAN_X(cam, v)               v
#define MOD_UI_SPAN_Y(cam, v)               v
#endif
#include "../../Sim/Turret.h"         // obj_Turret: the manned gun
#include "../../camera/GameCameras.h"   // CCamUserData (the camera tags)
static const float s_fTwo = 2.0f;   // our name: Deckgun's own .rdata 2.0f (0x5247e8, first in its .rdata), read by all 8 sites
class CPageDeckgun : public MenuPage {
public:
    CPageDeckgun(MenuItem* parent, const char* name);
    virtual ~CPageDeckgun() {}
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    void DrawRangeScale(sCamera* cam, float range, int gunFc, float x, float y, float w, float h,
                        int n, int step, int labelStep, float r, float g, float b, float a);   // 0x477fb0

    float m_zoom;                   // +0x108
    CGunSight m_sight;              // +0x10c
    MenuItem* m_zoomedSight;        // +0x124  0x38000010
    MenuItem* m_reticle;            // +0x128  0x38000005
    bool m_reset;                   // +0x12c
};

// Finds the object of a hierarchy with a camera tag (camera/GameCameras.h: CCamUserData) of the camera type id.
// FUNCTION: SH3 0x00477c30
sObject* FindTaggedObject(sObject* obj, int id)
{
    if (!obj)
        return 0;
    for (sRuntimeInstance* c = obj->subObjects; c; c = (sRuntimeInstance*)c->next) {
        if (c->IsKindOf(CAMUSERDATA_CLASSID) && ((CCamUserData*)c)->m_nCamera == id)
            return obj;
    }
    for (sObject* child = obj->child; child; child = child->sibling) {
        sObject* found = FindTaggedObject(child, id);
        if (found)
            return found;
    }
    return 0;
}

// FUNCTION: SH3 0x00477ca0
CPageDeckgun::CPageDeckgun(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x38000000)
{
    m_zoomedSight = 0;
    m_reticle = 0;
    m_reset = false;
    m_zoom = 1.0f;
}

// FUNCTION: SH3 0x00477d00
void CPageDeckgun::SaveScrollOrigin()
{
    m_zoomedSight = FindByID(0x38000010, 0, false);
    m_reticle = FindByID(0x38000005, 0, false);
    m_sight.Init(0x38000001);
}

// FUNCTION: SH3 0x00477d40
void CPageDeckgun::ResetAlpha()
{
    m_reset = true;
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    m_sight.Select(CGunSight::GetGun(), -1);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
}

// FUNCTION: SH3 0x00477d90
intptr_t CPageDeckgun::Message(int msg, uintptr_t a, uintptr_t b)
{
    switch (msg) {
    case 0xaaaa0003:                    // BUTTON_PRESSED
        if (!g_MenuFocus_p3)
            break;
        m_sight.Select(CGunSight::GetGun(), a - 0x38000001);
        return 0;
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x00477de0 CPageDeckgun::`scalar deleting destructor'

// The camera manager's 0xce48e005 argument: the gun model part to look through.
struct SGunViewPart {
    int m_id;                       // +0x00  tag id, -1: none
    sObject* m_obj;                 // +0x04
    bool m_8, m_9, m_a;             // +0x08
};

// Syncs the zoom with the camera manager (0xce48e01e/0xce48e01f); crossing zoom 2 switches
// the view to the gun model's sight part (tag 0x11) or back to tag 7.
// FUNCTION: SH3 0x00477e20
void CPageDeckgun::Action(float dt)
{   (void)&MenuStr;   // `(void)&MenuStr': no code
    if (m_state == 1) {
        CCameraManager* cm = g_pGame->m_cameraManager;
        if (cm) {
            if (m_reset) {
                m_zoom = 1.0f;
                cm->Message(0xce48e01f, *(int*)&m_zoom, 0);
            }
            int z = cm->Message(0xce48e01e, 0, 0);
            float zoom = *(float*)&z;
            if (m_zoom != zoom) {
                SGunViewPart part;
                part.m_id = -1;
                part.m_obj = 0;
                part.m_a = false;
                part.m_9 = false;
                if (zoom >= s_fTwo && m_zoom < s_fTwo) {
                    part.m_obj = FindTaggedObject(g_pGame->m_sim->m_player, 0x11);
                    part.m_id = 0x11;
                    part.m_8 = false;
                    cm->Message(0xce48e005, (intptr_t)&part, 0);
                } else if (zoom < s_fTwo && m_zoom >= s_fTwo) {
                    part.m_obj = FindTaggedObject(g_pGame->m_sim->m_player, 7);
                    part.m_id = 7;
                    part.m_8 = false;
                    cm->Message(0xce48e005, (intptr_t)&part, 0);
                }
                cm->Message(0xce48e01f, z, 0);
                m_zoom = zoom;
            }
        }
        m_reset = false;
        MenuPage::Action(dt);
    }
}

sObject* SweepObjects(sObject* root, sVirtual* finder, unsigned int msg, unsigned int flags);   // 0x44cbc0 (PageGame.cpp)

#include <math.h>
extern CMenuFontList* g_pMenuFonts;         // 0x544998 (Game.cpp)

#include "../../game/MathInline.h"   // SetVector, FtoU, RoundToUInt

// The range scale beside the sight: n + 1 ticks `step` metres apart around `range` (a label
// every `labelStep` metres, faded out towards the ends), a gradient bar of height 2 * h and a
// pointer triangle at the centre.  `gunFc` (the gun's +0xfc) and `w` are not used.
// FUNCTION: SH3 0x00477fb0
void CPageDeckgun::DrawRangeScale(sCamera* cam, float range, int gunFc, float x, float y, float w, float h,
                                  int n, int step, int labelStep, float r, float g, float b, float a)
{
    if (!(m_zoom < s_fTwo)) {
        Quat q;
        q.x = r;
        q.y = g;
        q.z = b;
        q.w = a;
        unsigned int color = QuatToColor(q);
        int v = FtoU(((float)(n * step) * 0.5f + range) / step) * step;
        float half = h * 0.5f;
        float yy = ((float)v - range) * h / (float)(n * step) + y;
        for (int i = 0; i <= n; i++) {
            float d = (float)fabs((yy - y) * (1.0f / half));
            if (d < 1.0f) {
                color = color & 0xffffff00 | (unsigned char)FtoU((1.0f - d) * 255.0f);
                if (v / labelStep * labelStep == v) {
                    cam->BeginLines(false);
                    cam->MoveTo2D(x, yy, color);
                    cam->LineTo2D(x + 6.0f, yy, 0u);
                    cam->EndLines();
                    char label[16];
                    sprintf(label, "%d m", v);
                    g_pMenuFonts->GetFont(1)->Render(cam, x + 9.0f, yy + 16.0f, 80.0f, 32.0f,
                                                                           label, 4, color, 1.0f, 1.0f, 0, 0, 0, 0);
                } else {
                    cam->BeginLines(false);
                    cam->MoveTo2D(x, yy, color);
                    cam->LineTo2D(x + 3.0f, yy, 0u);
                    cam->EndLines();
                }
            }
            yy -= h / n;
            v -= step;
        }
        // FUNCTION: SH3 0x0051c8c0 atexit destructor
        static sMaterial s_mat(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, NULL, NULL);
        cam->BeginDrawPrimitive(&s_mat, 4, false);
        sPoint* bar[4];
        sPoint* tip[3];
        sPoint quad[4];
        sPoint tri[3];
        float x3 = x - 3.0f;
        quad[0].x = x3;
        quad[0].y = y - half;
        quad[0].z = 0;
        quad[0].r = r;
        quad[0].g = g;
        quad[0].b = b;
        quad[0].a = 0;
        quad[0].u = 0;
        quad[0].v = 0;
        memset(&quad[0].su, 0, 24);
        quad[1].x = x;
        quad[1].y = y - half;
        quad[1].z = 0;
        quad[1].r = r;
        quad[1].g = g;
        quad[1].b = b;
        quad[1].a = 0;
        quad[1].u = 0;
        quad[1].v = 0;
        memset(&quad[1].su, 0, 24);
        quad[2].x = x;
        quad[2].y = y;
        quad[2].z = 0;
        quad[2].r = r;
        quad[2].g = g;
        quad[2].b = b;
        quad[2].a = a;
        quad[2].u = 0;
        quad[2].v = 0;
        memset(&quad[2].su, 0, 24);
        quad[3].x = x3;
        quad[3].y = y;
        quad[3].z = 0;
        quad[3].r = r;
        quad[3].g = g;
        quad[3].b = b;
        quad[3].a = a;
        quad[3].u = 0;
        quad[3].v = 0;
        memset(&quad[3].su, 0, 24);
        bar[0] = &quad[0];
        bar[1] = &quad[1];
        bar[2] = &quad[2];
        bar[3] = &quad[3];
        cam->DrawPrimitive(bar, true);
        quad[0].y = quad[1].y = half + y;
        cam->DrawPrimitive(bar, true);
        cam->EndDrawPrimitive();
        cam->BeginDrawPrimitive(&s_mat, 3, false);
        tri[0].x = x3 - s_fTwo;
        tri[0].y = y;
        tri[0].z = 0;
        tri[0].r = r;
        tri[0].g = g;
        tri[0].b = b;
        tri[0].a = a;
        tri[0].u = 0;
        tri[0].v = 0;
        memset(&tri[0].su, 0, 24);
        tri[1].x = x - 15.0f;
        tri[1].y = y - 5.0f;
        tri[1].z = 0;
        tri[1].r = r;
        tri[1].g = g;
        tri[1].b = b;
        tri[1].a = a;
        tri[1].u = 0;
        tri[1].v = 0;
        memset(&tri[1].su, 0, 24);
        tri[2].x = tri[1].x;
        tri[2].y = y + 5.0f;
        tri[2].z = 0;
        tri[2].r = r;
        tri[2].g = g;
        tri[2].b = b;
        tri[2].a = a;
        tri[2].u = 0;
        tri[2].v = 0;
        memset(&tri[2].su, 0, 24);
        tip[0] = &tri[0];
        tip[1] = &tri[1];
        tip[2] = &tri[2];
        cam->DrawPrimitive(tip, true);
        cam->EndDrawPrimitive();
    }
}

// Draws the sight, the centre cross (below zoom 2) and the range scale of the targeted unit.
// The range comes from a sweep of the gun's model with a CMessageFinder for message
// 0x790e9087; the sweep's return value is reinterpreted as the float range in metres
// (`*(float*)&target', as the original does).  The scale is dimmer (alpha 0.6) when the
// sun is below the horizon (sim m_sun's +0x94 negative): the test IsSunUp (PeriscopeState.cpp)
// makes, here with the opposite sense.
// FUNCTION: SH3 0x00478790
void CPageDeckgun::Draw(void* cam)
{
    if (m_state == 1) {
        if (m_zoomedSight && g_pGame->m_cameraManager) {
            int zoomed = m_zoom >= s_fTwo;
            m_reticle->m_state = zoomed;
            m_zoomedSight->m_state = zoomed;
        }
        if (!g_b5449a8_y9)
            MenuGroup::Draw(cam);
        else
            m_zoomedSight->Draw(cam);
        void* gun = CGunSight::GetGun();
        if (gun) {
            m_sight.Draw(cam, gun);
            sCamera* c = (sCamera*)cam;
            int w = MOD_UI_SPAN_X(c, c->viewportRight - c->viewportLeft);   // (modernization build: the layout size)
            int h = MOD_UI_SPAN_Y(c, c->viewportBottom - c->viewportTop);
            if (m_zoom < s_fTwo)
                DrawCross(c, (float)(w >> 1), (float)(h >> 1), 20.0f, 8.0f, 0xff000070);
            CMessageFinder finder(0x790e9087, 0, 0);
            sObject* target = SweepObjects((sObject*)((sController*)gun)->target, &finder, 0, 9);
            float color[4] = { 0.4f, 0.7f, 0.4f, 0.9f };   // RGBA of the range scale (frame: alpha is color[3])
            sObject* o = g_pGame->m_sim->m_sun;
            if (o && o->world.t[1] < 0.0f)
                color[3] = 0.6f;
            float x = (float)((w >> 4) + 30);
            float y = (float)(h >> 1);
            float sw = 32.0f;
            float sh = 128.0f;
            if (m_reticle) {
                m_reticle->GetAbsPos(&x, &y);
                sw = m_reticle->m_w * 0.5f;
                sh = m_reticle->m_h * 0.5f;
                y -= sh;
            }
            if (!g_b5449a8_y9)
                DrawRangeScale(c, *(float*)&target, *(int*)&((obj_Turret*)gun)->m_Pitch.m_fAngle, x, y, sw, sh, 20, 100, 500, color[0], color[1], color[2], color[3]);
        }
    }
}

// ICF-folded into 0x478a60 (annotated in Page37mmGun.cpp).
void CPageDeckgun::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0, true);
    Back();
    SendCommand(0xc3, 0, 0, 0);
}
ENG_X64(MenuItem* CPageDeckgun_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageDeckgun(parent, name); })   // D11: the x64 factory (MenuPages.h)
