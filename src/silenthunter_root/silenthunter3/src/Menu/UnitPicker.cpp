// UnitPicker.cpp -- sh3.exe 0x4a29c0-0x4a31cf (TU boundaries: Menu/TU_MAP.md).
// Two small singletons of the in-game GUI:
//  * the crew-order unit list (0x5543e0): up to 6 crew units with pending orders and the
//    selected one (used by the AI state-machine actions, sh3commands AI_SM_Actions);
//  * the unit picker (0x5543e4) of the external/interior views (PageInterior/Exterior).
// Both use the controller id 0x367c55e0 (the crew-order controller), which is why they are
// taken as one TU; .bss 0x5543e0-0x5543e7.  TU name invented.
#include "../Kernel/Kernel.h"
#include "menucontrols.h"           // ../Menubase/ via /I
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_CAM_PICK(cam, x, y, f)          cam->Pick(x, y, 0, 0, 0, f)
#define MOD_CAM_HITTEST(cam, pt, fn, obj)   fn(obj, cam, pt)
#endif
#include "../Stability/Stability.h"
// GD-13 (category B, [Stability] FixCrewHoverZoom): the hover zoom-out goes to the camera that got the zoom-in
STAB_SWITCH(FixCrewHoverZoom, 1)
static void* s_stabZoomCam;     // the camera object that got the hover's zoom-in step (0: none pending)
#include "UnitPicker.h"                 // CUnitList, Focusable3DObj, CUnitPicker

#include "../sh3commands/SH3Commands.h"   // SH3Commands
bool SendCommand(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);              // 0x50fa20 (sh3commands)
extern CMenuFontList* g_pMenuFonts;                             // 0x544998 (Game.cpp)

#include "../SH3/MessageFinder.h"   // CMessageFinder (0x44bf30): a message finder swept over an object tree
sObject* SweepObjects(sObject* root, sVirtual* finder, unsigned int msg, unsigned int flags);   // 0x44cbc0
int GetCrewMemberOfCommand(unsigned int cmd);                       // 0x50edd0 (sh3commands)

#include "../SH3/Game.h"           // CGame::m_cameraManager
extern CGame* g_pGame;                                          // 0x5449b0

#define CREW_ORDER_CTL 0x367c55e0

// (The crew-order controllers are in an object's controller list sObject::renderControllers, sControllers linked
// through next; the game queries go to CGame::m_cameraManager.)

CUnitList* g_pUnitList;                                         // 0x5543e0 (this TU's .bss)


CUnitPicker* g_pUnitPicker;                                     // 0x5543e4 (this TU's .bss)

// FUNCTION: SH3 0x004a29c0
CUnitList::CUnitList()
{
    g_pUnitList = this;
    m_units[0] = 0;
    m_units[1] = 0;
    m_units[2] = 0;
    m_units[3] = 0;
    m_units[4] = 0;
    m_units[5] = 0;
    m_sel = -1;
}

// FUNCTION: SH3 0x004a29f0
CUnitList::~CUnitList()
{
    g_pUnitList = 0;
}

// Adds a crew unit to the list (first free of the 6 slots); false if it is already there or the list is full.
// FUNCTION: SH3 0x004a2a00
bool InitUnitOrders(void* unit)
{
    if (g_pUnitList) {
        for (int i = 0; i < 6; i++) {
            intptr_t u = g_pUnitList->m_units[i];
            if (u == (intptr_t)unit)
                break;
            if (!u) {
                g_pUnitList->m_units[i] = (intptr_t)unit;
                return true;
            }
        }
    }
    return false;
}

// Marks `unit' as the selected crew unit (-1 if it is not in the list).
// FUNCTION: SH3 0x004a2a30
void CUnitPicker::SetTarget(intptr_t unit)
{
    if (g_pUnitList) {
        g_pUnitList->m_sel = -1;
        for (int i = 0; i < 6; i++) {
            if (g_pUnitList->m_units[i] == unit) {
                g_pUnitList->m_sel = i;
                return;
            }
        }
    }
}

// FUNCTION: SH3 0x004a2a60
bool IsCameraFollowing(void* unit)
{
    if (g_pUnitList && g_pUnitList->m_sel != -1)
        return (intptr_t)unit == g_pUnitList->m_units[g_pUnitList->m_sel];
    return false;
}

// The order a unit's crew-order controller holds: command id from its command name (+0x44) and a
// state word (+0x64).
// FUNCTION: SH3 0x004a2a90
bool GetUnitPendingOrder(void* unit, int* cmd, int* state)
{
    sRuntimeInstance* o = unit ? ((sRuntimeInstance*)unit)->FindSubObjectByID(0, CREW_ORDER_CTL, 0) : 0;
    if (!o)
        return false;
    *cmd = SH3Commands::GetCommandID(((Focusable3DObj*)o)->m_Command);
    *state = ((Focusable3DObj*)o)->m_nParam;
    return true;
}

// True for a crew order command (ids 0x85..0x12a) when some listed unit's pending order belongs to the
// crew station `category' (GetCrewMemberOfCommand).  Note that `cmd' is overwritten by the loop.
// FUNCTION: SH3 0x004a2ae0
bool IsCrewOrderAccepted(int cmd, int category)
{
    int state;
    if (((unsigned)cmd & 0xffff) < 0x85 || ((unsigned)cmd & 0xffff) > 0x12a)
        return false;
    if (g_pUnitList && category != -1) {
        for (int i = 0; i < 6; i++) {
            if (g_pUnitList->m_units[i]) {
                GetUnitPendingOrder((void*)g_pUnitList->m_units[i], &cmd, &state);
                if (GetCrewMemberOfCommand(cmd) == category)
                    return true;
            }
        }
        return false;
    }
    return false;
}

inline sController* FindCtlIn(sObject* obj, unsigned int id)
{
    for (sController* p = (sController*)obj->renderControllers; p; p = (sController*)p->next)
        if (p->IsKindOf(id))
            return p;
    return 0;
}

// Walks from obj up its parents (+0x2c) to the first object that has a controller of class `id' and
// is enabled (+0xaf); *owner = that object.
// FUNCTION: SH3 0x004a2b60
sController* FindOrderCtl(sObject* obj, unsigned int id, sObject** owner)
{
    sController* r = 0;
    for (; obj; obj = obj->parent) {
        r = FindCtlIn(obj, id);
        if (r && obj->visible) {
            if (owner)
                *owner = obj;
            break;
        }
    }
    return r;
}

// Mouse-pick filter for sCamera::Pick: enabled objects with pickable geometry, no hidden parent (+0xb1
// bit 0), and either geometry data +0x44 or a crew-order controller.  The flag meanings are inferred.
// FUNCTION: SH3 0x004a2bc0
bool PickFilter(sObject* o)
{
    sObject* p = o;
    if (p && p->visible) {
        sGeometry* d = p->geometry;
        if (d && (d->geoFlags & 0x11) != 0x11) {
            for (sObject* q = p->parent; q; q = q->parent)
                if (q->renderFlags & 1)
                    return false;
            if (d->faces || FindOrderCtl(p, CREW_ORDER_CTL, 0))
                return true;
        }
    }
    return false;
}

// FUNCTION: SH3 0x004a2c30
CUnitPicker::CUnitPicker()
{
    g_pUnitPicker = this;
    m_selected = 0;
    m_hovered = 0;
    m_timer = 0;
}

// FUNCTION: SH3 0x004a2c50
CUnitPicker::~CUnitPicker()
{
    g_pUnitPicker = 0;
}

// FUNCTION: SH3 0x004a2c60
void CUnitPicker::Reset()
{
    m_hovered = 0;
}

// FUNCTION: SH3 0x004a2c70
void CUnitPicker::Update(float dt)
{
    m_timer -= dt;
    if (m_timer < 0.0f)
        m_timer = 0.0f;
}

// FUNCTION: SH3 0x004a2ca0
sController* CUnitPicker::PickAt(sCamera* cam, int x, int y)
{
    sObject* o = cam && !g_MenuFocus_p3 ? MOD_CAM_PICK(cam, x, y, PickFilter) : 0;   // cam->Pick(x, y, 0, 0, 0, PickFilter) (modernization build: layout -> screen pixels)
    return FindOrderCtl(o, CREW_ORDER_CTL, 0);
}

// A clickable object may be limited to some views: its list holds the values game query 0xce48e00a
// (presumably the current view / camera) must have.  An empty list means always.
// FUNCTION: SH3 0x004a2d00
bool CUnitPicker::IsSelectable(Focusable3DObj* u)
{
    if (!u->m_nCameras)
        return true;
    int cur = g_pGame->m_cameraManager->Message(0xce48e00a, 0, 0);
    for (int i = 0; i < u->m_nCameras; i++)
        if (cur == u->m_pCameras[i])
            return true;
    return false;
}

// FUNCTION: SH3 0x004a2d50
bool CUnitPicker::IsDragging()
{
    return m_hovered || (m_selected && m_selected->m_pLink && IsSelectable(m_selected));
}

// The tooltip under the cursor: the hovered object's name (string id) with a dark shadow, shown only
// while m_timer is between 1 and 2, i.e. from 1 s to 2 s after the pointer moved onto it.
// FUNCTION: SH3 0x004a2d80
void CUnitPicker::DrawName(void* cam, float x, float y, float w, float h)
{
    if (!g_MenuInput.IsSystemCursorVisible() && !g_MenuFocus_p3 && m_selected) {
        int id = m_selected->m_nTooltip;
        if (id > 0 && m_timer > 1.0f && m_timer < 2.0f) {
            CFont* f = g_pMenuFonts->GetFont(5);
            f->Render((sCamera*)cam, x - 1.0f, y - 1.0f, w, h, g_MenuStrings.GetString(id), 0, 0x111111aa,
                        1.0f, 1.0f, 0, 0, 0, 0);
            f = g_pMenuFonts->GetFont(5);
            f->Render((sCamera*)cam, x, y, w, h, g_MenuStrings.GetString(m_selected->m_nTooltip), 0, 0xffffffaa,
                        1.0f, 1.0f, 0, 0, 0, 0);
        }
    }
}

// A click: tracks the highlighted object (game queries 0xce48e023 / 0xce48e024 when highlighting
// starts / stops, 0xce48e007 with its +0x2c value) and posts the hovered object's command (its
// command name, parameter +0x64).
// FUNCTION: SH3 0x004a2ec0
Focusable3DObj* CUnitPicker::Pick(sCamera* cam, int x, int y, bool flag)
{
    sObject* owner;
    sObject* o = cam && !g_MenuFocus_p3 ? MOD_CAM_PICK(cam, x, y, PickFilter) : 0;   // cam->Pick(x, y, 0, 0, 0, PickFilter) (modernization build: layout -> screen pixels)
    Focusable3DObj* u = (Focusable3DObj*)FindOrderCtl(o, CREW_ORDER_CTL, &owner);
    if (u == m_hovered)
        u = 0;
    // GD-13: a camera switched away from resets its zoom (CameraParams, 0xce48e004), so once the active camera
    // object (0xce48e009) differs from the one that got the zoom-in, no zoom-out is pending any more
    // A2-EXE-19: the camera is queried only while a zoom-out is pending, or below just before a zoom-in
    void* camNow = STAB_FIX(FixCrewHoverZoom) && s_stabZoomCam ? (void*)g_pGame->m_cameraManager->Message(0xce48e009, 0, 0) : 0;
    if (s_stabZoomCam && camNow != s_stabZoomCam)
        s_stabZoomCam = 0;
    if (u != m_hovered) {
        bool was = m_hovered && m_hovered->m_bAllowSelection;
        bool is = u && u->m_bAllowSelection && IsSelectable(u);
        if (was != is) {
            if (!STAB_FIX(FixCrewHoverZoom))
                g_pGame->m_cameraManager->Message(is ? 0xce48e023 : 0xce48e024, 0, 0);
            else if (is) {
                if (!camNow)    // A2-EXE-19
                    camNow = (void*)g_pGame->m_cameraManager->Message(0xce48e009, 0, 0);
                g_pGame->m_cameraManager->Message(0xce48e023, 0, 0);
                s_stabZoomCam = camNow;
            } else if (s_stabZoomCam) {     // GD-13: only to the camera that got the zoom-in
                g_pGame->m_cameraManager->Message(0xce48e024, 0, 0);
                s_stabZoomCam = 0;
            }
        }
        m_hovered = is ? u : 0;
    } else
        u = 0;
    if (!cam) {
        m_selected = 0;
        m_hovered = 0;
    } else if (m_selected && IsSelectable(m_selected)) {
        int cmd = SH3Commands::GetCommandID(m_selected->m_Command);
        if (cmd)
            SH3Commands::PostCommand(cmd, m_selected->m_nParam, 1, 0);
    }
    g_pGame->m_cameraManager->Message(0xce48e007, m_hovered ? (intptr_t)m_hovered->target : 0, 0);
    return u;
}

// Focusable3DObj::HitTest for MOD_CAM_HITTEST (the modernization build runs it with the pick's screen point and
// camera state: Mod_CameraHitTest)
static float UnitHitTest(void* unit, sCamera* cam, float* pt)
{
    return (float)((Focusable3DObj*)unit)->HitTest(cam, pt, false);
}

// Dragging on an object with a sub-tree (+0x6c): the pointer is projected onto the object and message
// 0xf763dfb7 is swept over the tree with the position; a part that answers fills in a command, which is
// sent with flag 0x40000 and the part's parameter (e.g. a lever or wheel moved by the mouse; inferred).
// FUNCTION: SH3 0x004a3000
void CUnitPicker::DragTo(void* cam, Focusable3DObj* unit, int x, int y, bool button)
{
    if (unit && unit->m_pLink && g_pGame && g_pGame->m_cameraManager) {
        float pt[2];
        pt[0] = (float)x;
        pt[1] = (float)y;
        if (IsSelectable(unit) && MOD_CAM_HITTEST((sCamera*)cam, pt, UnitHitTest, unit) != 0.0f) {   // unit->HitTest(cam, pt, false) (modernization build: layout -> screen pixels, as the pick)
            struct { float x, y; bool button; int cmd, param; } drag;   // SH3Controllers' DialMouse; param = its float value's bits (the commands read *(float *)&p1), 4 bytes on x64 too
            drag.x = pt[0];
            drag.y = pt[1];
            drag.button = button;
            drag.cmd = 0;
            drag.param = 0;
            CMessageFinder finder(0xf763dfb7, (uintptr_t)&drag, 0);
            SweepObjects((sObject*)unit->m_pLink, &finder, 0, 0x1d);
            if (drag.cmd)
                SendCommand(drag.cmd | 0x40000, drag.param, 0, 0);
        }
    }
}

// Per frame in the 3D views: drag handling, hover pick (cursor 7 over a clickable object, else 0;
// a new object restarts the 3 s tooltip timer) and the tooltip.
// FUNCTION: SH3 0x004a3100
void CUnitPicker::Draw(void* cam)
{
    int x = g_MenuInput.m_mouseX;
    int y = g_MenuInput.m_mouseY;
    if (!g_MenuFocus_p3 && m_selected && (g_MenuInput.m_lButton || g_MenuInput.HasEvent(3))
        && !g_MenuInput.IsSystemCursorVisible())
        DragTo(cam, m_selected, x, y, g_MenuInput.m_lButton);
    Focusable3DObj* u = (Focusable3DObj*)PickAt((sCamera*)cam, x, y);
    if (u) {
        if (u != m_selected)
            m_timer = 3.0f;
        g_MenuInput.SetCursor(7);
    } else
        g_MenuInput.SetCursor(0);
    m_selected = u;
    DrawName(cam, (float)x, (float)(y + 20), 500.0f, 32.0f);
}