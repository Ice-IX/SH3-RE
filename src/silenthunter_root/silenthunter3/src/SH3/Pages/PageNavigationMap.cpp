// PageNavigationMap.cpp -- the "Page navigation map" menu page (id 0x31000000): the
// navigation map with its tool bar.
// TU name reconstructed; code 0x473850-0x473fc0, .rdata 0x52406c-0x524110.
// Part of sh3.exe.  The map itself is CMapView 0x23 (Menu/NavMap.cpp) with its drawing tools
// CMapTools (Menu/MapTools.cpp); this page adds the zoom keys / buttons, the tool buttons, a
// header strip (g_pMapBackground) and an overlay drawn additively while the periscope is
// not raised.  Hovering a tip control for 0.8 s sends its command.
#include "PagesF_ext.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO_NEEDLESS(vanilla)          vanilla
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_LW(v)                           v
#endif
#include <string.h>
#include "../../FileManager/FileManager.h"
#include "IMessageNet.h"
#include "../../SimData/SimData.h"
#include "../../Menu/MapTools.h"           // CMapTools (CNavMapView::m_tools): SetTool, Clear
#line 10
class CPageNavigationMap : public MenuPage {
public:
    CPageNavigationMap(MenuItem* parent, const char* name);
    virtual ~CPageNavigationMap();
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    bool UpdateTips(float dt, float x, float y);

    bool m_resetMap;                // +0x108
    CMapView* m_map;                // +0x10c
    MenuItem** m_tips;              // +0x110  [4] 0x31000001..
    MenuItem* m_overlay;            // +0x114  0x31000005
    MenuCheckBox* m_option;         // +0x118  0x311a000a
    float m_tipDelay;               // +0x11c
};

// 0x473850, defined in PeriscopeState.cpp (its own object: c2 must not know its register use here,
// re/docs/sh3exe-link.md).  Returns an int, but Draw tests only its low byte (char).
int IsSunUp();






#include "../../Stability/Stability.h"


// FUNCTION: SH3 0x00473890
void CPageNavigationMap::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    m_map = GetMapView(0x23); STAB_RET(!m_map)   // GB-10: Maps.cfg without the navigation map view
    if (m_resetMap) {
        m_map->Reset();
        m_resetMap = false;
    }
    m_map->Recenter();
    m_tipDelay = 0;
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xef, 0xff, 0);
}

// FUNCTION: SH3 0x00473910
void CPageNavigationMap::Refresh()
{
    MenuPage::Refresh();
    if (m_map)
        m_map->Release();
    m_map = 0;
    Back();
}

// FUNCTION: SH3 0x00473940
void CPageNavigationMap::OnOpen()
{
    m_resetMap = true;
    for (int i = 0; i < 4; i++)
        m_tips[i] = FindByID(0x31000001 + i, this, true);
    m_overlay = FindByID(0x31000005, this, true);
    m_option = (MenuCheckBox*)FindByID(0x311a000a, 0, true);
    if (m_option)
        m_option->m_checked = false;
}

// FUNCTION: SH3 0x004739b0 -- IsSunUp (0x473850) is another object's (PeriscopeState.cpp): defined in this TU, c2 would keep m_overlay in ecx across the call (sh3.exe: ebx; codegen-recipes item 101)
void CPageNavigationMap::Draw(void* c)
{
    sCamera* cam = (sCamera*)c;
    if (m_state == 1) {
        if (m_map) {
            m_map->Draw(cam);
            if (g_pMapBackground[0]) {
                cam->BeginDrawPrimitive(g_pMapBackground[0], CP_TYCHO_NEEDLESS(4), false);
                cam->DrawBitmap(0.0f, 112.0f, MOD_LW(1024.0f), 112.0f, -1.0f, 0.7607843f, 0.8f, 0.7411765f, 1.0f,
                                0.0f, 0.0f, 1.0f, 1.0f);
                cam->EndDrawPrimitive();
            }
        }
        MenuItem* overlay = m_overlay;
        if (overlay) {
            if (!(char)IsSunUp()) {
                overlay->m_state = 1;
                sCamera::SetBlendFunction((BlendFunc)5, (BlendFunc)1);
                m_overlay->Draw(cam);
                sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
            }
            m_overlay->m_state = 0;
        }
        MenuGroup::Draw(cam);
    }
}

// Keys as on the attack map; buttons 0x311a0001 / 2 zoom, 0x311a0003..8 toggle map tools 4, 1,
// 2, 0, 3, 6 (SetTool(1, t): pressing the active tool again deselects it), 0x311a0009 clears
// every drawing.
// FUNCTION: SH3 0x00473aa0
int CPageNavigationMap::Message(int msg, unsigned int a, unsigned int b)
{
    STAB_RETV(!m_map, MenuGroup::Message(msg, a, b)) switch (msg) {   // GB-10
    case 0xaaaa0022:                    // key
        switch (a) {
        case 0x46:
            m_map->Zoom(true, false, true);
            break;
        case 0x47:
            m_map->Zoom(false, false, true);
            break;
        case 0x48:
            m_map->Zoom(true, true, true);
            break;
        case 0x49:
            m_map->SetZoom(*(float*)&b > 0.0f);
            break;
        }
        break;
    case 0xaaaa0003:                    // BUTTON_PRESSED
        if (!g_MenuFocus_p3)
            break;
        switch (a) {
        case 0x311a0001:
            m_map->Zoom(true, false, true);
            break;
        case 0x311a0002:
            m_map->Zoom(false, false, true);
            break;
        case 0x311a0006:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 0);
            break;
        case 0x311a0004:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 1);
            break;
        case 0x311a0005:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 2);
            break;
        case 0x311a0007:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 3);
            break;
        case 0x311a0003:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 4);
            break;
        case 0x311a0008:
            ((CNavMapView*)m_map)->m_tools->SetTool(1, 6);
            break;
        case 0x311a0009:
            ((CNavMapView*)m_map)->m_tools->Clear();
            break;
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// The tip controls m_tips[0..3]: after the cursor has rested 0.8 s outside every menu control,
// a tip under the cursor sends its control's command (GetItemCommand) every frame.
// FUNCTION: SH3 0x00473cf0
bool CPageNavigationMap::UpdateTips(float dt, float x, float y)
{
    if (g_MenuFocus_p3) {
        m_tipDelay = 0.8f;
        return false;
    }
    if (m_tipDelay > 0.0f) {
        m_tipDelay -= dt;
        if (m_tipDelay < 0.0f)
            m_tipDelay = 0;
        return false;
    }
    bool shown = false;
    for (int i = 0; i < 4; i++) {
        if (m_tips[i]) {
            float ix, iy;
            m_tips[i]->GetAbsPos(&ix, &iy);
            float w = m_tips[i]->m_w, h = m_tips[i]->m_h;
            if (x >= ix && x <= ix + w && iy - h <= y && y <= iy) {
                int cmd = GetItemCommand(m_tips[i]->ID[0]);
                if (cmd) {
                    shown = true;
                    SendCommand(cmd, 0, 0, 0);
                }
            }
        }
    }
    if (!shown)
        m_tipDelay = 0.8f;
    return shown;
}

// FUNCTION: SH3 0x00473e20
CPageNavigationMap::CPageNavigationMap(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x31000000)
{
    m_resetMap = true;
    m_map = 0;
    m_tips = new MenuItem*[4];
    m_tips[0] = 0;
    m_tips[1] = 0;
    m_tips[2] = 0;
    m_tips[3] = 0;
    m_overlay = 0;
    m_tipDelay = 0;
    m_option = 0;
}

// FUNCTION: SH3 0x00473eb0
void CPageNavigationMap::SaveScrollOrigin()
{
    MenuGroup::SaveScrollOrigin();
}

// The option check box 0x311a000a is passed to the map as m_e4 every frame (its meaning is the
// map's; not identified here).
// FUNCTION: SH3 0x00473ec0
void CPageNavigationMap::Action(float dt)
{
    if (m_state != 1)
        return;
    STAB_DO(if (!m_map) { MenuPage::Action(dt); return; }) if (g_MenuInput.HasEvent(4))   // GB-10
        m_map->ResetView();
    float x = (float)g_MenuInput.m_mouseX;
    float y = (float)g_MenuInput.m_mouseY;
    ((CNavMapView*)m_map)->m_e4 = m_option ? m_option->m_checked : false;
    m_map->Track(x, y, 0);
    m_map->Action(dt);
    MenuPage::Action(dt);
    UpdateTips(dt, x, y);
}

// FITTED (order only): the destructor defined inline here, after Action, makes `??_G` wait for it
// and follow Action as in sh3.exe (cl-emission-order.md "??_G and late callees"); code unchanged.
inline CPageNavigationMap::~CPageNavigationMap()
{
    EngFree(m_tips);
}

// FUNCTION: SH3 0x00473f70 CPageNavigationMap::`scalar deleting destructor'
