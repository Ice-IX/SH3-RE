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
#endif
#include "../Stability/Stability.h"
// GD-13 (category B, [Stability] FixCrewHoverZoom): the hover zoom-out goes to the camera that got the zoom-in
STAB_SWITCH(FixCrewHoverZoom, 1)
static void* s_stabZoomCam;     // the camera object that got the hover's zoom-in step (0: none pending)
#line 10

class SH3Commands {
public:
    static int GetCommandID(const char* name);                  // 0x50f1c0
    static bool PostCommand(int cmd, int p1, int p2, int p3);   // 0x50f780
};
bool SendCommand(int cmd, int p1, int p2, int p3);              // 0x50fa20 (sh3commands)
extern CMenuFontList* g_pMenuFonts;                             // 0x544998 (Game.cpp)

// SH3/Pages/PageGame.h (worker C): a message finder swept over an object tree.
class CMessageFinder : public sVirtual {
public:
    int m_msg;                  // +0x04
    unsigned int m_p1;          // +0x08
    unsigned int m_p2;          // +0x0c
    bool m_enabled;             // +0x10
    CMessageFinder(int msg, unsigned int p1, unsigned int p2);  // 0x44bf30
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
};
sObject* SweepObjects(sObject* root, sVirtual* finder, unsigned int msg, unsigned int flags);   // 0x44cbc0
int GetCrewMemberOfCommand(unsigned int cmd);                       // 0x50edd0 (sh3commands)

class CGame;
extern CGame* g_pGame;                                          // 0x5449b0

#define CREW_ORDER_CTL 0x367c55e0

// A controller in an object's controller list (sObject+0xa0, linked through +4).
struct sOrderCtl {
    virtual void _v0();
    virtual void _v1();
    virtual bool IsKindOf(unsigned int id);                     // slot 2
    sOrderCtl* m_next;                                          // +0x04
};

struct IGameQuery {
    virtual void _v0();
    virtual void _v1();
    virtual void _v2();
    virtual int Query(unsigned int what, int a, int b);         // slot 3
};

class CUnitList {
public:
    int m_units[6];                 // +0x00 crew units (sRuntimeInstance*) with orders
    int m_sel;                      // +0x18
    CUnitList();
    ~CUnitList();
};
CUnitList* g_pUnitList;                                         // 0x5543e0 (this TU's .bss)

// The crew-order controller of a unit (FindOrderCtl(obj, CREW_ORDER_CTL)).
struct CViewUnit {
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual float Project(void* cam, float* pt, int flags);     // slot 16 (+0x40)
    char _pad_04[0x2c - 0x04];
    int m_2c;                       // +0x2c
    char _pad_30[0x40 - 0x30];
    int m_nameID;                   // +0x40 string id
    char m_cmd[0x20];               // +0x44 command name
    int m_64;                       // +0x64
    bool m_68;                      // +0x68
    sObject* m_6c;                  // +0x6c
    int m_count;                    // +0x70
    int* m_list;                    // +0x74
};

class CUnitPicker {
public:
    CViewUnit* m_selected;          // +0x00 object under the cursor this frame
    CViewUnit* m_4;                 // +0x04 hovered unit
    float m_timer;                  // +0x08 tooltip countdown [s], counts down from 3
    CUnitPicker();
    ~CUnitPicker();
    sOrderCtl* PickAt(sCamera* cam, int x, int y);
    static void SetTarget(int unit);
    void Reset();
    void Update(float dt);
    bool IsSelectable(CViewUnit* u);
    bool IsDragging();
    void DrawName(void* cam, float x, float y, float w, float h);
    CViewUnit* Pick(sCamera* cam, int x, int y, bool flag);
    void DragTo(void* cam, CViewUnit* unit, int x, int y, bool button);
    void Draw(void* cam);
};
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
            int u = g_pUnitList->m_units[i];
            if (u == (int)unit)
                break;
            if (!u) {
                g_pUnitList->m_units[i] = (int)unit;
                return true;
            }
        }
    }
    return false;
}

// Marks `unit' as the selected crew unit (-1 if it is not in the list).
// FUNCTION: SH3 0x004a2a30
void CUnitPicker::SetTarget(int unit)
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
        return (int)unit == g_pUnitList->m_units[g_pUnitList->m_sel];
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
    *cmd = SH3Commands::GetCommandID((char*)o + 0x44);
    *state = *(int*)((char*)o + 0x64);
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

inline sOrderCtl* FindCtlIn(char* obj, unsigned int id)
{
    for (sOrderCtl* p = *(sOrderCtl**)(obj + 0xa0); p; p = p->m_next)
        if (p->IsKindOf(id))
            return p;
    return 0;
}

// Walks from obj up its parents (+0x2c) to the first object that has a controller of class `id' and
// is enabled (+0xaf); *owner = that object.
// FUNCTION: SH3 0x004a2b60
sOrderCtl* FindOrderCtl(char* obj, unsigned int id, char** owner)
{
    sOrderCtl* r = 0;
    for (; obj; obj = *(char**)(obj + 0x2c)) {
        r = FindCtlIn(obj, id);
        if (r && *(bool*)(obj + 0xaf)) {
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
    char* p = (char*)o;
    if (p && *(bool*)(p + 0xaf)) {
        char* d = *(char**)(p + 0x28);
        if (d && (*(unsigned char*)(d + 0xa5) & 0x11) != 0x11) {
            for (char* q = *(char**)(p + 0x2c); q; q = *(char**)(q + 0x2c))
                if (*(unsigned char*)(q + 0xb1) & 1)
                    return false;
            if (*(int*)(d + 0x44) || FindOrderCtl(p, CREW_ORDER_CTL, 0))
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
    m_4 = 0;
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
    m_4 = 0;
}

// FUNCTION: SH3 0x004a2c70
void CUnitPicker::Update(float dt)
{
    m_timer -= dt;
    if (m_timer < 0.0f)
        m_timer = 0.0f;
}

// FUNCTION: SH3 0x004a2ca0
sOrderCtl* CUnitPicker::PickAt(sCamera* cam, int x, int y)
{
    sObject* o = cam && !g_MenuFocus_p3 ? MOD_CAM_PICK(cam, x, y, PickFilter) : 0;   // cam->Pick(x, y, 0, 0, 0, PickFilter) (modernization build: layout -> screen pixels)
    return FindOrderCtl((char*)o, CREW_ORDER_CTL, 0);
}

// A clickable object may be limited to some views: its list holds the values game query 0xce48e00a
// (presumably the current view / camera) must have.  An empty list means always.
// FUNCTION: SH3 0x004a2d00
bool CUnitPicker::IsSelectable(CViewUnit* u)
{
    if (!u->m_count)
        return true;
    int cur = (*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e00a, 0, 0);
    for (int i = 0; i < u->m_count; i++)
        if (cur == u->m_list[i])
            return true;
    return false;
}

// FUNCTION: SH3 0x004a2d50
bool CUnitPicker::IsDragging()
{
    return m_4 || (m_selected && m_selected->m_6c && IsSelectable(m_selected));
}

// The tooltip under the cursor: the hovered object's name (string id) with a dark shadow, shown only
// while m_timer is between 1 and 2, i.e. from 1 s to 2 s after the pointer moved onto it.
// FUNCTION: SH3 0x004a2d80
void CUnitPicker::DrawName(void* cam, float x, float y, float w, float h)
{
    if (!g_MenuInput.IsSystemCursorVisible() && !g_MenuFocus_p3 && m_selected) {
        int id = m_selected->m_nameID;
        if (id > 0 && m_timer > 1.0f && m_timer < 2.0f) {
            MenuFontMetrics* f = (MenuFontMetrics*)g_pMenuFonts->GetFont(5);
            f->DrawText((sCamera*)cam, x - 1.0f, y - 1.0f, w, h, g_MenuStrings.GetString(id), 0, 0x111111aa,
                        1.0f, 1.0f, 0, 0, 0, 0);
            f = (MenuFontMetrics*)g_pMenuFonts->GetFont(5);
            f->DrawText((sCamera*)cam, x, y, w, h, g_MenuStrings.GetString(m_selected->m_nameID), 0, 0xffffffaa,
                        1.0f, 1.0f, 0, 0, 0, 0);
        }
    }
}

// A click: tracks the highlighted object (game queries 0xce48e023 / 0xce48e024 when highlighting
// starts / stops, 0xce48e007 with its +0x2c value) and posts the hovered object's command (its
// command name, parameter +0x64).
// FUNCTION: SH3 0x004a2ec0
CViewUnit* CUnitPicker::Pick(sCamera* cam, int x, int y, bool flag)
{
    char* owner;
    sObject* o = cam && !g_MenuFocus_p3 ? MOD_CAM_PICK(cam, x, y, PickFilter) : 0;   // cam->Pick(x, y, 0, 0, 0, PickFilter) (modernization build: layout -> screen pixels)
    CViewUnit* u = (CViewUnit*)FindOrderCtl((char*)o, CREW_ORDER_CTL, &owner);
    if (u == m_4)
        u = 0;
    // GD-13: a camera switched away from resets its zoom (CameraParams, 0xce48e004), so once the active camera
    // object (0xce48e009) differs from the one that got the zoom-in, no zoom-out is pending any more
    // A2-EXE-19: the camera is queried only while a zoom-out is pending, or below just before a zoom-in
    void* camNow = STAB_FIX(FixCrewHoverZoom) && s_stabZoomCam ? (void*)(*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e009, 0, 0) : 0;
    if (s_stabZoomCam && camNow != s_stabZoomCam)
        s_stabZoomCam = 0;
    if (u != m_4) {
        bool was = m_4 && m_4->m_68;
        bool is = u && u->m_68 && IsSelectable(u);
        if (was != is) {
            if (!STAB_FIX(FixCrewHoverZoom))
                (*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(is ? 0xce48e023 : 0xce48e024, 0, 0);
            else if (is) {
                if (!camNow)    // A2-EXE-19
                    camNow = (void*)(*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e009, 0, 0);
                (*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e023, 0, 0);
                s_stabZoomCam = camNow;
            } else if (s_stabZoomCam) {     // GD-13: only to the camera that got the zoom-in
                (*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e024, 0, 0);
                s_stabZoomCam = 0;
            }
        }
        m_4 = is ? u : 0;
    } else
        u = 0;
    if (!cam) {
        m_selected = 0;
        m_4 = 0;
    } else if (m_selected && IsSelectable(m_selected)) {
        int cmd = SH3Commands::GetCommandID(m_selected->m_cmd);
        if (cmd)
            SH3Commands::PostCommand(cmd, m_selected->m_64, 1, 0);
    }
    (*(IGameQuery**)((char*)g_pGame + 0xe4))->Query(0xce48e007, m_4 ? m_4->m_2c : 0, 0);
    return u;
}

// Dragging on an object with a sub-tree (+0x6c): the pointer is projected onto the object and message
// 0xf763dfb7 is swept over the tree with the position; a part that answers fills in a command, which is
// sent with flag 0x40000 and the part's parameter (e.g. a lever or wheel moved by the mouse; inferred).
// FUNCTION: SH3 0x004a3000
void CUnitPicker::DragTo(void* cam, CViewUnit* unit, int x, int y, bool button)
{
    if (unit && unit->m_6c && g_pGame && *(IGameQuery**)((char*)g_pGame + 0xe4)) {
        float pt[2];
        pt[0] = (float)x;
        pt[1] = (float)y;
        if (IsSelectable(unit) && unit->Project(cam, pt, 0) != 0.0f) {
            struct { float x, y; bool button; int cmd, param; } drag;
            drag.x = pt[0];
            drag.y = pt[1];
            drag.button = button;
            drag.cmd = 0;
            drag.param = 0;
            CMessageFinder finder(0xf763dfb7, (unsigned int)&drag, 0);
            SweepObjects(unit->m_6c, &finder, 0, 0x1d);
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
    CViewUnit* u = (CViewUnit*)PickAt((sCamera*)cam, x, y);
    if (u) {
        if (u != m_selected)
            m_timer = 3.0f;
        g_MenuInput.SetCursor(7);
    } else
        g_MenuInput.SetCursor(0);
    m_selected = u;
    DrawName(cam, (float)x, (float)(y + 20), 500.0f, 32.0f);
}