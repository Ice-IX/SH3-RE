#include "StdAfx.h"  // PageGuiEventCamera.cpp -- the "Page gui event camera" menu page (id 0x24000000): the
// cinematic event camera, drawn letterboxed to 16:9.
// TU name reconstructed; code 0x47add0-0x47b060, .rdata 0x524c1c-0x524cc8,
// .bss 0x553f18-0x553fc4 (the letterbox material and its guard).
#include "PagesF_ext.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: nothing (no include)
#define MOD_UI_NATIVE(cam)
#define MOD_UI_REAPPLY(cam)
#endif

class CPageGuiEventCamera : public MenuPage {
public:
    CPageGuiEventCamera(MenuItem* parent, const char* name);
    virtual ~CPageGuiEventCamera() {}
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin() {}             // the empty `ret` ICF-folded at 0x4c4d80
};

// FUNCTION: SH3 0x0047add0
CPageGuiEventCamera::CPageGuiEventCamera(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x24000000)
{
}

// While this page is shown the layout page is told (0xaaaa1001, all bits) which parts to
// show; a mouse event (HasEvent(3)) while the time runs sends command 0x1f, which ends the
// cinematic.  The letterbox bars are at least 64 pixels high.
// FUNCTION: SH3 0x0047ae10
void CPageGuiEventCamera::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0, 0);
}

// FUNCTION: SH3 0x0047ae50
void CPageGuiEventCamera::Refresh()
{
    Show(false, 0, true);
    Back();
}

// FUNCTION: SH3 0x0047ae70 CPageGuiEventCamera::`scalar deleting destructor'

// FUNCTION: SH3 0x0047aeb0
void CPageGuiEventCamera::Action(float dt)
{
    if (m_state == 1) {
        g_MenuInput.ShowMenuCursor(0);
        if (GetTimeCompr((E_TimeCompr)0x12) != 0.0f && g_MenuInput.HasEvent(3))
            SendCommand(0x1f, 0, 0, 0);
        MenuPage::Action(dt);
    }
}

// FUNCTION: SH3 0x0047af10
void CPageGuiEventCamera::Draw(void* c)
{
    if (m_state != 1)
        return;
    static sMaterial s_letterbox(0xff, 0, 0.0f, 0.0f, 0.0f, 0, NULL, NULL);
    sCamera* cam = (sCamera*)c;
    MOD_UI_NATIVE(cam) cam->BeginDrawPrimitive(&s_letterbox, 4, false);   // (modernization build: the 16:9 letterbox of the real screen, in screen pixels)
    int w = cam->viewportRight;
    int h = (cam->viewportBottom - w * 9 / 16) / 2;
    if (h < 64)
        h = 64;
    float bar = (float)h;
    cam->DrawBitmap(0.0f, bar, (float)w, bar, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->DrawBitmap(0.0f, (float)cam->viewportBottom, (float)cam->viewportRight, bar, -1.0f,
                    1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    cam->EndDrawPrimitive(); MOD_UI_REAPPLY(cam)
    MenuGroup::Draw(cam);
}
ENG_X64(MenuItem* CPageGuiEventCamera_New(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) CPageGuiEventCamera(parent, name); })   // D11: the x64 factory (MenuPages.h)
