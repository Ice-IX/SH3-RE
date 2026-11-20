// PeriscopePage.cpp -- sh3.exe 0x4ae050-0x4aed3f (TU boundaries: Menu/TU_MAP.md).
// CPeriscopePage, the base of the attack/observation periscope and UZO pages (vtable
// 0x5298e8; derived pages in SH3/Pages: PageAttackPeriscope, PageObsPeriscope, PageUZO).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../SH3/Game.h"
#include "../SH3/_pending_game_decls.h"
#include "Periscope.h"
#include "MenuStub.h"
extern const float g_pp5298b8 = -1e10f;   // FITTED (fableL7): the object's plain .rdata is one -1e10f at 0x5298b8 that no code reads, in front of the first literal "x0" (the TDC "unset" value, MisTDC.obj's 0x529e88: a named header constant whose uses fold; name unknown)
// SH3 (Game.cpp; same declarations as SH3/Pages/PagesF_ext.h, which this TU does not include:
// its CTDC view lacks the observation members)
bool IsPageActive(unsigned id);                                                  // 0x402b00
sRuntimeInstance* SendGameMessage(unsigned id, int msg, unsigned p1, unsigned p2, int* result);   // 0x402b50
bool SendCommand(int cmd, int p1, int p2, int p3);                              // 0x50fa20
void ResetMenuCursor();                                         // 0x448d50 (MenuMovie.cpp)

// Mission (MisEvTrigObj.h): the torpedo data computer, observation values.
class CTDC {
public:
    char _pad_00[0x64];
    float m_fObsRange;              // +0x64
    float m_fObsAoB;                // +0x68
    float m_fObsSpeed;              // +0x6c
    float m_f70;                    // +0x70  value being edited
    void ApplyObservation(bool partial, bool relative);                         // 0x4b6c50
};
#define TDC_UNSET 0xd01502f9
// Mission (MisContacts.cpp): the player's weapon/targeting object.
struct CSubTargeting {
    CTDC* m_pTDC;                   // +0x00
    void SetObservedBearing(float v);                                           // 0x4b4510
    struct sUnitContact* FindContactInView(struct SCamera* cam, bool normalize);  // 0x4b4530
};
extern CSubTargeting* g_pSubWeapon;                                             // 0x5546c4
extern bool g_bRealismRecognition;                              // 0x5546c8 (MisContacts.cpp)
struct sUnitContact;
extern sUnitContact* g_pSourceContact;                          // 0x5547ec (MisSelection.cpp)
#include "Gui\GuiDials.h"                                       // g_pGuiDials 0x5543dc
// game/GameInfoSensor.h (view: the torpedo list)
class CGameInfoTorpedo {
public:
    char _pad_00[0x68];
    CGameInfoTorpedo* m_next;       // +0x68
    static CGameInfoTorpedo* s_head;    // 0x5fefc4
    static CGameInfoTorpedo* s_current; // 0x5fefc8
};
// SH3/Pages/PageRecognitionManual.cpp (0x47a880, not reconstructed there; name invented)
class CPageRecognitionManual {
public:
    void ShowContact(sUnitContact* c);                          // 0x47a880
};
// CPeriscopeView members read here (PeriscopeView.cpp has the full layout; Periscope.h pads it)
struct SPeriscopeViewP {
    char _pad_00[0x14];
    int* m_14;                      // +0x14  &MenuStatBmpArray::m_current
    int* m_tubeState[6];            // +0x18
    char _pad_30[0x7c - 0x30];
    float m_7c;                     // +0x7c
    float m_80;                     // +0x80
    char _pad_84[0x1c4 - 0x84];
    int m_1c4;                      // +0x1c4  observation value being edited (1 range, 2 AoB, 3 speed)
};
#define VIEWP(v) ((SPeriscopeViewP*)(v))

inline unsigned RoundToUInt(float f) { f += 8388608.0f; return *(unsigned*)&f & 0x7fffff; }

// FUNCTION: SH3 0x004ae050
void CPeriscopePage::SaveScrollOrigin()
{
    m_view->SaveScrollOrigin();
    if (m_keys)
        m_keys->SaveScrollOrigin();
    MenuItem* zoom = FindByID(m_id + 0x60009, 0, true);
    if (zoom)
        zoom->SetText(m_114);
    strcpy(m_114, "x0");
    MenuGroup::SaveScrollOrigin();
}

// FUNCTION: SH3 0x004ae0c0
void CPeriscopePage::ResetAlpha()
{
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
    m_view->ResetAlpha();
}

// FUNCTION: SH3 0x004ae100
void CPeriscopePage::OnOpen()
{
    m_view->OnOpen();
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x004ae120
void CPeriscopePage::OnClose()
{
    m_view->OnClose();
    MenuGroup::OnClose();
}

// FUNCTION: SH3 0x004ae140
void CPeriscopePage::Draw(void* cam)
{
    if (m_state == 1) {
        bool active = m_keys ? m_keys->IsActive() : true;
        DrawBack(cam);
        MenuGroup::Draw(cam);
        DrawView(cam, active);
        if (active && g_pSubWeapon)
            g_pSubWeapon->FindContactInView((struct SCamera*)cam, true);
    }
}

// A button pressed on the page.  Button ids are relative to the page id m_id:
//   0x20001-0x20005  stopwatch (CGuiDials::Toggle) and stop following a torpedo
//   0x40041          open the recognition manual on the selected contact
//   0x40042/3/4 (and 0x4005x)  start editing the observed range / AoB / speed (manual targeting only,
//                    g_bRealismRecognition); the value edited is TDC +0x70
//   0x80005          CMD_Fire_torpedo     0x80006  CMD_Lock_target / CMD_Unlock_target (toggles)
//   0xa0001          confirm: store the edited value, or with nothing edited send the observation to the TDC
//   0xa0002          cancel an edit, or take the bearing of the current view (camera query 0xce48e025, rad)
//   0x10001-0x10006  select torpedo tube 1-6 (CMD_Set_salvo_mode 1, then CMD_Select_torpedo_tube)
//   0x50001-0x50006  follow the torpedo fired from that tube (CGameInfoTorpedo::s_current)
// FUNCTION: SH3 0x004ae1b0
void CPeriscopePage::OnButton(unsigned int id)
{
    CTDC* tdc = g_pSubWeapon->m_pTDC;
    switch (id - m_id) {
    case 0x20001:
    case 0x20002:
    case 0x20003:
    case 0x20004:
    case 0x20005:
        PostEvent(1000, 7, (g_pGuiDials && g_pGuiDials->Toggle()) ? 1 : 0);
        CGameInfoTorpedo::s_current = 0;
        return;
    case 0x40041:
        ((CPageRecognitionManual*)m_view->GetRecognitionItem())->ShowContact(g_pSourceContact);
        return;
    case 0x40042:
    case 0x40052:
        if (!g_bRealismRecognition)
            return;
        tdc->m_f70 = tdc->m_fObsRange;
        VIEWP(m_view)->m_1c4 = 1;
        VIEWP(m_view)->m_7c = -1e10f;
        return;
    case 0x40043:
    case 0x40053:
        if (!g_bRealismRecognition)
            return;
        tdc->m_f70 = *(unsigned int*)&tdc->m_fObsAoB == TDC_UNSET ? 0.0f : tdc->m_fObsAoB;
        VIEWP(m_view)->m_1c4 = 2;
        return;
    case 0x40044:
    case 0x40054:
        if (!g_bRealismRecognition)
            return;
        tdc->m_f70 = tdc->m_fObsSpeed;
        VIEWP(m_view)->m_1c4 = 3;
        VIEWP(m_view)->m_80 = -1e10f;
        return;
    case 0x80005:
        PostEvent(1000, 8, 1);
        SH3Commands::PostCommand(0xcb, 0, 0, 0);
        return;
    case 0x80006:
        PostEvent(1000, 2, 1);
        SH3Commands::PostCommand((VIEWP(m_view)->m_14 && !*VIEWP(m_view)->m_14) ? 0x71 : 0x72, 0, 0, 0);
        return;
    case 0xa0001:
        switch (VIEWP(m_view)->m_1c4) {
        case 1:
            tdc->m_fObsRange = tdc->m_f70;
            break;
        case 2:
            tdc->m_fObsAoB = tdc->m_f70;
            break;
        case 3:
            tdc->m_fObsSpeed = tdc->m_f70;
            break;
        case 0:
            tdc->ApplyObservation(false, false);
            break;
        }
        VIEWP(m_view)->m_1c4 = 0;
        memcpy(g_MenuFocus_p3->m_uv[2], g_MenuFocus_p3->m_uv[3], sizeof(g_MenuFocus_p3->m_uv[3]));
        return;
    case 0xa0002:
        tdc->m_f70 = 0;
        if (VIEWP(m_view)->m_1c4) {
            VIEWP(m_view)->m_1c4 = 0;
        } else {
            float bearing;
            if (g_pGame->m_cameraManager) {
                int r = g_pGame->m_cameraManager->Query(0xce48e025, 2, 0);
                bearing = -(*(float*)&r * 57.295784f);
            } else {
                bearing = 0;
            }
            g_pSubWeapon->SetObservedBearing(bearing);
            tdc->ApplyObservation(false, false);
        }
        memcpy(g_MenuFocus_p3->m_uv[2], g_MenuFocus_p3->m_uv[3], sizeof(g_MenuFocus_p3->m_uv[3]));
        return;
    }
    if (id - m_id >= 0x10001 && id - m_id < 0x10007) {
        PostEvent(1000, 5, 1);
        SH3Commands::PostCommand(0xd8, 1, 0, 0);
        SH3Commands::PostCommand(0xcc, id - m_id - 0x10001, 0, 0);
    }
    if (id >= m_id + 0x50001 && id < m_id + 0x50007) {
        int tube = id - m_id - 0x50001;
        if (!VIEWP(m_view)->m_tubeState[tube]) {
            if (CGameInfoTorpedo::s_current) {
                g_pGuiDials->m_144 = false;
                g_pGuiDials->m_140 = 0;
            }
            CGameInfoTorpedo::s_current = 0;
            return;
        }
        CGameInfoTorpedo* t = CGameInfoTorpedo::s_head;
        for (int i = 0; t && i < tube; i++)
            t = t->m_next;
        CGameInfoTorpedo::s_current = t;
        *VIEWP(m_view)->m_tubeState[tube] = 1;
    }
}

// A button released: 0x400ff toggles manual / automatic recognition (button text strings 0x7fc /
// 0x7fd), 7 shows the recognition manual, 0xb0004 / 0xd0004 zoom in / out (when the scope is active).
// FUNCTION: SH3 0x004ae600
void CPeriscopePage::OnCommand(unsigned int id)
{
    switch (id - m_id) {
    case 0x400ff:
        g_bRealismRecognition = !g_bRealismRecognition;
        g_MenuFocus_p3->SetTextID(g_bRealismRecognition ? 0x7fc : 0x7fd);
        m_view->SetRecognition(g_bRealismRecognition);
        break;
    case 7:
        m_view->GetRecognitionItem()->m_state = 1;
        break;
    case 0xa0001:
    case 0xa0002:
        memcpy(g_MenuFocus_p3->m_uv[2], g_MenuFocus_p3->m_uv[1], sizeof(g_MenuFocus_p3->m_uv[1]));
        break;
    case 0xb0004:
        if ((!m_keys || m_keys->IsActive()) && m_view->ZoomIn()) {
            SendGameMessage(0x3f000000, 0xaaaa1001, 0x10, 0, 0);
            ResetMenuCursor();
        }
        break;
    case 0xd0004:
        if ((!m_keys || m_keys->IsActive()) && m_view->ZoomOut()) {
            SendGameMessage(0x3f000000, 0xaaaa1001, 0x10, 0, 0);
            ResetMenuCursor();
        }
        break;
    }
}

// The view overlay; `zoom' is the camera manager's answer to query 0xce48e025 (a float in an int).
// FUNCTION: SH3 0x004ae730
void CPeriscopePage::DrawView(void* cam, bool active)
{
    float zoom = 0;
    if (g_pGame->m_cameraManager)
        *(int*)&zoom = g_pGame->m_cameraManager->Query(0xce48e025, 0, 0);
    m_view->Draw(cam, zoom, active);
}

// Shows the menu cursor when the scope cannot be raised further or zoomed out further.
// FUNCTION: SH3 0x004ae780
void CPeriscopePage::UpdateActiveCursor()
{
    if (!m_view->CanRaise()) {
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
        g_MenuInput.ShowMenuCursor(1);
    }
    if (!m_view->CanZoomOut()) {
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
        g_MenuInput.ShowMenuCursor(1);
    }
}

// FUNCTION: SH3 0x004ae800
void CPeriscopePage::UpdateCursor()
{
    if (m_view->CanZoomIn()) {
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
        g_MenuInput.ShowMenuCursor(1);
    }
    if (m_view->CanLower()) {
        SendGameMessage(0x3f000000, 0xaaaa1001, 0xff, 0xff, 0);
        g_MenuInput.ShowMenuCursor(1);
    }
}

// FUNCTION: SH3 0x004ae880
CPeriscopePage::CPeriscopePage(MenuItem* parent, const char* name, unsigned int id)
    : MenuPage(parent, name, id)
{
    m_id = id;
    m_view = new CPeriscopeView(this);
    m_keys = new CPeriscopeKeys(this);
    m_114[0] = 0;
}

// FUNCTION: SH3 0x004ae920
CPeriscopePage::~CPeriscopePage()
{
    delete m_view;
    delete m_keys;
}

// FUNCTION: SH3 0x004ae960
void CPeriscopePage::Refresh()
{
    PostEvent(1000, 7, 0);
    UpdateCursor();
    MenuPage::Refresh();
    m_view->Refresh();
    Show(false, 0, true);
    Back();
}

// FUNCTION: SH3 0x004ae9a0
void CPeriscopePage::Action(float dt)
{
    if (m_state == 1) {
        bool active = m_keys ? m_keys->IsActive() : true;
        if (active)
            UpdateActiveCursor();
        else
            UpdateCursor();
        if (!IsPageActive(0x40000000) && !IsPageActive(0x1000000))
            MenuPage::Action(dt);
        if (m_keys)
            m_keys->Action(dt);
        m_view->Action(dt, active);
    }
}

// Menu messages: pressed / released buttons go to OnButton / OnCommand.  0xaaaa001c on the up/down
// handle (item m_id + 0x80009): event 8 = released (key command 0), event 1 = pressed, upper half of
// the handle sends key command 1, lower half key command 2 (the scope's raise / lower keys, inferred).
// FUNCTION: SH3 0x004aea50
int CPeriscopePage::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case BUTTON_PRESSED:
        if (g_MenuFocus_p3)
            OnButton(a);
        break;
    case BUTTON_RELEASED:
        if (g_MenuFocus_p3)
            OnCommand(a);
        break;
    case 0xaaaa001c:
        if (g_MenuFocus_p3 && m_keys && g_MenuFocus_p3->ID[0] == m_id + 0x80009) {
            MenuStatBmpArray* handle = (MenuStatBmpArray*)FindByID(m_id + 0x80008, 0, false);
            if (handle) {
                switch (a) {
                case 8:
                    handle->m_current = 0;
                    SendCommand(m_keys->m_keys[0], 0, 0, 0);
                    break;
                case 1:
                    float angle;
                    if (g_MenuFocus_p3->HitTest(&angle, (float)g_MenuInput.m_mouseX, (float)g_MenuInput.m_mouseY, 5.0f, false)) {
                        if (fabs(angle) < 1.5707963f) {
                            handle->m_current = 1;
                            SendCommand(m_keys->m_keys[1], 0, 0, 0);
                            PostEvent(1000, 3, 1);
                        } else {
                            handle->m_current = 2;
                            SendCommand(m_keys->m_keys[2], 0, 0, 0);
                            PostEvent(1000, 4, 1);
                        }
                    }
                    break;
                }
            }
        }
        break;
    }
    return MenuGroup::Message(msg, a, b);
}

// Key hints, then the zoom indicator; the zoom text is "X<magnification>" rounded to 0.1 (camera
// query 0xce48e01e).
// FUNCTION: SH3 0x004aec40
void CPeriscopePage::DrawBack(void* cam)
{
    if (m_keys)
        m_keys->Draw(cam);
    float zoom = 1.0f;
    if (g_pGame->m_cameraManager) {
        int r = g_pGame->m_cameraManager->Query(0xce48e01e, 0, 0);
        zoom = *(float*)&r;
        sprintf(m_114, "X%g", RoundToUInt(zoom * 10.0f) * 0.1f);
    }
    m_view->DrawZoom(cam, zoom);
}

// FUNCTION: SH3 0x004aecf0
//   = CPeriscopePage::`scalar deleting destructor'
