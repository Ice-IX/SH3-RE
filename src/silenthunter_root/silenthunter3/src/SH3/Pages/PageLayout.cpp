// PageLayout.cpp -- the "Page layout" menu page (id 0x3f000000): the in-game layout (the
// HUD: dials, compass, orders bar, crew bar...) that receives the game's 0xaaaa1001
// "layout mode" messages.  sh3.exe.
// Parts of the layout (IDs below 0x3f000000): 0x3f000001 the bottom bar, 0x3f010000 the dials
// and their texts (time compression, speed, depth, ...), 0x3f030000 the six station buttons
// (0x3f030001..6) and their pop-up command menus, 0x3f040000 the message log bar (the "crew bar"
// below: the entries of the units config's log book), 0x3f220000 a status text box,
// 0x3f330000 the order prompt for a contact, 0x3f350000 the flashing hint, 0x3f380001..5 the
// zoom marks.  Messages from the game: 0xaaaa1001 (which parts to show), 0xaaaa1002 (open a
// station button's menu), 0xaaaa1003 (status text / hint / contact prompt), 0xaaaa1004
// (torpedo / shell room toggle); see Message at the end.
// TU name reconstructed; code 0x47b060-0x47f8b0, .rdata 0x524ccc-0x524e87.
// Message 0x47dd10 (0x1bf0 bytes; 0x47f830 is its shared epilogue) expands OPEN_BUTTON_MENU six times.
// STUBs: 0x47b1c0, the ctor 0x47b710, 0x47c670, 0x47db50.  See TU_MAP_473d00-47f800.md.
#include "PagesF_ext.h"
#include <math.h>
#include "MenuUtils.h"
extern const float g_layoutHead0 = 1.5f; extern const float g_layoutHead1 = 5.0f; extern const float g_layoutHead2 = 5.0f;   // FITTED names (tc2 pass): the TU's plain .rdata head 0x524cc0..0x524ccb, before the MenuText vftable 0x524ccc; no code reads them
extern float g_gaugeRecord[12];                             // 0x5fd830 (game/gameinfo.cpp); g_5fd854 / g_5fd858 below are its elements [9] / [10]
char* FormatTime(long time);                                // SimData.dll (through its thunk)
__declspec(noinline) inline int GetUnitCategory(int type);
extern int g_gameMode;                                      // 0x5fd914
extern struct sUnitContact* g_stabCrewPromptContact;        // GA-09 (Mission/MisContacts.cpp): the prompt's contact, 0 once ~sUnitContact ran
// (0x5fd854 = g_gaugeRecord[9], 0x5fd858 = g_gaugeRecord[10])
static float g_layoutZoom[5] = { 1000.0f, 30.0f, 15.0f, 5.0f, 3.0f };   // 0x53cbe0
static float g_layoutZoomTimer = -1.0f;                     // 0x53cbf4
static float g_53cbf8 = 1.0f;                               // 0x53cbf8  flash fade time
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#line 28
// The gui dials (Menu library; m_values[0] +0x10, [1], [5] +0x24, [8] +0x30, [9] are read).
#include "../../Menu/Gui/GuiDials.h"

inline void PL_Late(); inline void PL_Late2();   // FITTED (emission order), defined on the last line
#ifdef CP_ENABLED                   // community-patch hook (stiebler.weather_meter, WP8; docs/community-patches/PLAN.md)
#include "../../CommunityPatches/CPStieblerSim.h"
#else                               // the byte-identical build: nothing (no include: it takes a $L number)
#define CP_WEATHER_METER(zoom)
#endif
#ifdef MOD_ENABLED                  // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../../Modernization/Modernization.h"
#else                               // the byte-identical build: nothing (no include)
#define MOD_UI_NATIVE(cam)
#define MOD_UI_REAPPLY(cam)
#endif
#line 37





// The button index of a layout button id (0x3f030001..6), -1 if none.
// FUNCTION: SH3 0x0047b060
int GetLayoutButtonIndex(unsigned int id)
{
    switch (id) {
    case 0x3f030001:
        return 0;
    case 0x3f030002:
        return 1;
    case 0x3f030003:
        return 2;
    case 0x3f030005:
        return 3;
    case 0x3f030004:
        return 4;
    case 0x3f030006:
        return 5;
    }
    return -1;
}

// Shows or hides an item (a control: enables / disables it), recursively, or only the
// buttons among its children.
// FUNCTION: SH3 0x0047b0c0
inline bool ShowLayoutItem(MenuItem* item, bool show, bool buttonsOnly)
{
    if (!item)
        return false;
    if (item->IsKindOf(0x403)) {
        if (show)
            item->ResetAlpha();
        else
            item->Refresh();
        return true;
    }
    if (buttonsOnly) {
        for (MenuItem* c = item->m_children; c; c = (MenuItem*)c->next) {
            if (c->IsKindOf(0x402)) {
                if (show)
                    c->ResetAlpha();
                else
                    c->Refresh();
            }
        }
        return true;
    }
    if (show) {
        item->ResetAlpha();
        item->m_state = 1;
    } else {
        item->Refresh();
        item->m_state = 0;
    }
    for (MenuItem* c = item->m_children; c; c = (MenuItem*)c->next)
        ShowLayoutItem(c, show, false);
    return true;
}

class CPageLayout : public MenuPage {
public:
    CPageLayout(MenuItem* parent, const char* name);
    virtual ~CPageLayout();         // defined after UpdateClock (FITTED: emission order)
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void OnOpen();
    virtual void OnClose();
    bool IsCrewBarShown();
    bool OnScrollButton(unsigned int id);
    void SetStatus(char* text);
    void OnCrewEvent(int what);
    void ShowItem3f120002(bool show);
    void UpdateFlash(float dt);
    unsigned int HitButton(float x, float y);
    bool FitCrewBar(int maxCount);
    void CloseCrewMenu(int cmd);
    bool OpenCrewMenu(struct SLayoutUnit* unit);
    bool OnLayoutButton(unsigned int id);
    void ShowHint(int id);
    void UpdateCursor();
    void UpdateClock(bool force);
    void Update47c380(float dt);
    void Update47c670();
    void Update47cad0(float dt);
    void UpdateCrewBar(struct SCrewNodeL* first, int sel, bool delayed, int lines);
    void Update47ce20(float dt);

    MenuItem* m_108;                // +0x108
    MenuItem* m_10c;                // +0x10c
    bool m_110;                     // +0x110
    MenuItem* m_114;                // +0x114  rudder direction text
    char m_118[8], m_120[8], m_128[8], m_130[8], m_138[8], m_140[8];   // +0x118  "0"
    MenuItem* m_148[3][2];          // +0x148  crew bar parts (two states each)
    int m_160[3];                   // +0x160
    MenuItem** m_16c;               // +0x16c  [6] the layout buttons 0x3f030001..6
    int m_170;                      // +0x170
    MenuItem* m_174;                // +0x174  the open crew menu
    int m_178, m_17c;               // +0x178  -1
    MenuItem* m_180[2];             // +0x180  0x3f040004/5 (crew group scroll buttons)
    struct SCrewScrollL* m_188;     // +0x188  the crew bar's scroll state
    MenuItem* m_18c;                // +0x18c  0x3f040002
    char m_190[0x400];              // +0x190  its text
    float m_590;                    // +0x590  crew bar refresh delay
    bool m_594;                     // +0x594
    MenuItem* m_598[5];             // +0x598  zoom marks
    float m_5ac;                    // +0x5ac
    MenuItem* m_5b0;                // +0x5b0  time compression limited
    MenuItem* m_5b4;                // +0x5b4
    MenuItem* m_5b8;                // +0x5b8  the status box (0x3f220001: its text)
    MenuItem* m_5bc;                // +0x5bc  the crew menu box
    MenuItem* m_5c0;                // +0x5c0  0x3f340001
    int m_5c4;                      // +0x5c4  its text id
    int m_5c8;                      // +0x5c8
    char m_5cc[0x80];               // +0x5cc  "-"
    unsigned short m_64c;           // +0x64c  minute of the shown clock ('F': none)
    char _pad_64e[2];
    MenuItem* m_650;                // +0x650  flashing item
    float m_654;                    // +0x654  flash time left
    MenuItem* m_658;                // +0x658
};
typedef char size_check_CPageLayout[sizeof(CPageLayout) == 0x65c ? 1 : -1];

// The crew groups of the mission's units config (CGameSim::m_7ec; Mission, names invented).
struct SCrewNodeL {
    int _0;
    SCrewNodeL* next;               // +0x04
    int _8;
    int m_count;                    // +0x0c  (crew bar lines of the group name)
    int _10;
    char* m_name;                   // +0x14
    int _18;
    int m_id;                       // +0x1c  order id (string 0x816 + id), -1: none
    int _20;
    long m_time;                    // +0x24
};
// The order groups are the entries of the units config's log book (Mission/Logging.cpp CLogbook, GameShared.h's
// declaration): CLogbook::GetEntry 0x4b7e20 returns them (read here as SCrewNodeL), m_nCount is the number of
// groups and m_08 the first shown group.  (Was a local view `CCrewListL::Get' + two ints: an ALIAS of GetEntry.)
//
struct CUnitsCfgL {
    char _pad[0x27e8];
    CLogbook m_list;                // +0x27e8  vftable, m_nCount +0x27ec, m_08 +0x27f0, m_pFirst +0x27f4
    //                                 +0x27ec  m_list.m_nCount: number of groups
    //                                 +0x27f0  m_list.m_08: first shown group
    void Prev()
    {
        if (m_list.m_08 > 0)
            m_list.m_08--;
    }
    void Next()
    {
        if (m_list.m_08 < m_list.m_nCount - 1)
            m_list.m_08++;
    }
};
inline CUnitsCfgL* UnitsCfgL()
{
    return *(CUnitsCfgL**)((char*)g_pGame->m_sim + 0x7ec);
}
inline int SumCrew(SCrewNodeL* n)
{
    int sum = 0;
    for (; n; n = n->next)
        sum += n->m_count;
    return sum;
}
struct SCrewScrollL {
    char _pad[0x100];
    int m_100;                      // +0x100
    int m_104;                      // +0x104
};

// FUNCTION: SH3 0x0047b190
bool CPageLayout::IsCrewBarShown()
{
    return m_148[0][0] && m_148[0][0]->m_parent && m_148[0][0]->m_parent->m_state;
}

// FITTED (small, codegen-recipes item 160): the game pointer behind an assertion (`__assume` in the release build; its
// text is not recoverable). Each use then walks m_sim / m_7ec again from the one register that holds g_pGame.
inline CGame* GameL() { CGame* g = g_pGame; __assume(g); return g; }
#define UnitsCfgChecked() ((CUnitsCfgL*)GameL()->m_sim->m_7ec)
inline SCrewNodeL* FirstCrew(CUnitsCfgL* c) { return (SCrewNodeL*)c->m_list.GetEntry(c->m_list.m_08); }
inline void DecAbove0(int& v) { if (v > 0) v--; }
inline int MaxInt(int a, int b) { return a < b ? b : a; }

// Moves the first shown crew group back while the groups from there hold fewer than
// maxCount members.
// FUNCTION: SH3 0x0047b1c0
bool CPageLayout::FitCrewBar(int maxCount)
{
    bool changed = false;
    int n = SumCrew((SCrewNodeL*)UnitsCfgL()->m_list.GetEntry(UnitsCfgL()->m_list.m_08));
    while (UnitsCfgChecked()->m_list.m_08 > 0 && n < maxCount) {
        DecAbove0(UnitsCfgChecked()->m_list.m_08);
        n = SumCrew(FirstCrew(UnitsCfgChecked()));
        if (n >= maxCount) {
            UnitsCfgChecked()->Next();
            break;
        }
        changed = true;
    }
    m_188->m_100 = MaxInt(m_188->m_104 - UnitsCfgChecked()->m_list.m_08, 0);
    int i = UnitsCfgL()->m_list.m_08;
    UnitsCfgL()->m_list.GetEntry(i++);
    UnitsCfgL()->m_list.GetEntry(i++);
    UnitsCfgL()->m_list.GetEntry(i++);
    UnitsCfgL()->m_list.GetEntry(i++);
    return changed;
}

// FUNCTION: SH3 0x0047b390
void CPageLayout::SetStatus(char* text)
{
    if (!m_5b8)
        return;
    MenuItem* t = FindByID(0x3f220001, m_5b8, true);
    if (text && *text) {
        m_5b8->ResetAlpha();
        t->SetText(text);
        g_MenuInput.ShowSystemCursor(false);
    } else {
        m_5b8->Refresh();
        t->SetText("");
    }
}

// FUNCTION: SH3 0x0047b410
void CPageLayout::OnCrewEvent(int what)
{
    switch (what) {
    case 2:
        SendCommand(0x20111, m_5c8, 0, 0);
        break;
    case 3:
        SendCommand(0x200a6, 0, 0, 0);
        break;
    }
}

// FUNCTION: SH3 0x0047b450
void CPageLayout::UpdateFlash(float dt)
{
    if (m_654 > 0.0f) {
        m_650->m_state = 1;
        if ((m_654 -= dt) < 0.0f)
            m_654 = 0;
        if (m_654 > g_53cbf8 || !((dt = m_654 / g_53cbf8) < 1.0f))
            dt = 1.0f;
        if (m_650)
            for (MenuItem* c = m_650->m_children; c; c = (MenuItem*)c->next)
                c->m_tint[3] = dt;
    } else {
        m_650->m_state = 0;
    }
}

// FUNCTION: SH3 0x0047b520
void CPageLayout::ShowItem3f120002(bool show)
{
    MenuItem* item = FindByID(0x3f120002, 0, false);
    if (item)
        item->m_state = show ? 1 : 0;
}

// The id of the layout button (0x3f030001..6) at the point, 0 if none.
// FUNCTION: SH3 0x0047b550
unsigned int CPageLayout::HitButton(float x, float y)
{
    for (int i = 0; i < 6; i++) {
        MenuItem* b = FindByID(i + 0x3f030001, 0, true);
        if (b) {
            float bx, by;
            b->GetAbsPos(&bx, &by);
            if (x >= bx && bx + b->m_w >= x && by - b->m_h <= y && y <= by)
                return i + 0x3f030001;
        }
    }
    return 0;
}

// The career (CGameInfo = CCareer, GameShared.h; gameinfo.h names 0x4e4180 IsFlagSet46a and
// 0x4e41a0 HasPendingFlags, returning bool; the layout tests al).
inline CGameInfo* CareerLayout()
{
    return *(CGameInfo**)((char*)g_pGame->m_sim + 0x83c);
}

// FUNCTION: SH3 0x0047b600
bool CGameInfo::IsAbove5fd854()
{
    return g_gaugeRecord[9] > 0.99f;
}

// FUNCTION: SH3 0x0047b620
bool CGameInfo::IsAbove5fd858()
{
    return g_gaugeRecord[10] > 0.99f;
}


// The larger of the two ranges' ends (an object with min/max pairs at +0x64; owner unknown).
struct SLayoutRange {
    char _pad[0x64];
    float m_64, m_68, m_6c, m_70;
    float GetMax();
};
// FUNCTION: SH3 0x0047b640
float SLayoutRange::GetMax()
{
    return max(max(m_64, m_68), max(m_6c, m_70));
}

// Category of a unit type: 0 ships 0..13, 1 other, 2 200..203, 3 300..306, 4 400..408.
// (The type ranges are the unit type numbering of the game's unit configs; categories index
// the gameplay settings' m_nAutoTargeting[], which Utils/GameplaySettings.h names warships,
// merchants, uboats, air, land.)
// FUNCTION: SH3 0x0047b6b0
__declspec(noinline) inline int GetUnitCategory(int type)
{
    if (type >= 0 && type <= 13)
        return 0;
    if (type >= 100 && type <= 104)
        return 1;
    if (type >= 200 && type <= 203)
        return 2;
    if (type >= 300 && type <= 306)
        return 3;
    if (type >= 400 && type <= 408)
        return 4;
    return 1;
}

// FUNCTION: SH3 0x0047b710
CPageLayout::CPageLayout(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x3f000000)
{
    m_138[0] = '0';
    m_140[0] = '0';
    m_130[0] = '0';
    m_118[0] = '0';
    m_120[0] = '0';
    m_128[0] = '0';
    m_138[1] = 0;
    m_140[1] = 0;
    m_130[1] = 0;
    m_118[1] = 0;
    m_120[1] = 0;
    m_128[1] = 0;
    m_108 = 0;
    m_114 = 0;
    m_10c = 0;
    m_174 = 0;
    m_170 = 0;
    m_5b4 = 0;
    m_5b0 = 0;
    m_16c = new MenuItem*[6];
    m_16c[0] = 0;
    m_16c[1] = 0;
    m_16c[2] = 0;
    m_16c[3] = 0;
    m_16c[4] = 0;
    m_16c[5] = 0;
    m_178 = m_17c = -1;
    m_110 = false;
    m_590 = 0;
    m_594 = true;
    m_5ac = 0;
    for (int i = 0; i < 3; i++) {
        // each pair is cleared by an inline memset (sh3.exe: its own xor edi,edi per pair, recipe 17)
        memset(m_148[i], 0, sizeof(m_148[i]));
        m_160[i] = 0;
    }
    m_5b8 = 0;
    m_190[0] = 0;
    m_5bc = 0;
    m_5c0 = 0;
    m_5c4 = 0;
    m_5c8 = 0;
    m_650 = 0;
    m_654 = 0;
    m_658 = 0;
    *(short*)m_5cc = '-';
    m_64c = 'F';
}

// FUNCTION: SH3 0x0047b8a0
void CPageLayout::SaveScrollOrigin()
{
    int i;
    for (i = 0; i < 3; i++)
        m_160[i] = 0;
    m_148[0][0] = FindByID(0x3f1a0000, 0, false);
    m_148[0][1] = FindByID(0x3f1b0000, 0, false);
    m_148[1][0] = FindByID(0x3f1d0000, 0, false);
    m_148[1][1] = FindByID(0x3f1c0000, 0, false);
    m_148[2][0] = FindByID(0x3f1e0000, 0, false);
    m_148[2][1] = FindByID(0x3f1f0000, 0, false);
    m_114 = FindByID(0x3f010016, 0, false);
    m_16c[0] = FindByID(0x3f030001, 0, false);
    m_16c[1] = FindByID(0x3f030002, 0, false);
    m_16c[2] = FindByID(0x3f030003, 0, false);
    m_16c[3] = FindByID(0x3f030005, 0, false);
    m_16c[4] = FindByID(0x3f030004, 0, false);
    m_16c[5] = FindByID(0x3f030006, 0, false);
    m_108 = FindByID(0x3f000002, 0, false);
    m_10c = FindByID(0x3f000003, 0, false);
    m_188 = (SCrewScrollL*)FindByID(0x3f040003, 0, false);
    for (i = 0; i < 2; i++)
        m_180[i] = FindByID(i + 0x3f040004, 0, false);
    m_18c = FindByID(0x3f040002, 0, false);
    if (m_18c)
        m_18c->SetText(m_190);
    for (i = 0; i < 5; i++)
        m_598[i] = FindByID(i + 0x3f380001, 0, false);
    m_5b8 = FindByID(0x3f220000, this, true);
    m_5bc = FindByID(0x3f330000, 0, false);
    m_5c0 = FindByID(0x3f340001, 0, false);
    if (m_5c0)
        m_5c4 = m_5c0->m_textID;
    m_5c8 = 0;
    m_650 = FindByID(0x3f350000, 0, false);
    m_658 = FindByID(0x30000000, m_parent, true);
    if (m_658) {
        m_658->ResetAlpha();
        m_658->m_state = 0;
    }
    MenuItem* item = FindByID(0x3f120002, 0, false);
    if (item)
        item->m_state = 0;
    m_110 = true;
}

// FUNCTION: SH3 0x0047bb40
void CPageLayout::OnClose()
{
    SetStatus("");
}

// The crew bar text (m_190): per group its time, its current order and its name; `sel`
// highlights the order of the selected button, `delayed` the last group.
// FUNCTION: SH3 0x0047bb50
void CPageLayout::UpdateCrewBar(SCrewNodeL* g, int sel, bool delayed, int lines)
{
    char* text = m_190;
    *text = 0;
    int left = 0x400;
    int n = 0;
    while (n < lines) {
        if (!g)
            return;
        if ((left -= 16) > 0)
            strcat(text, delayed && !g->next ? "`C0xD86C00FF`" : "`C0xCCCCCCFF`");
        char* t = FormatTime(g->m_time);
        if ((left -= strlen(t)) > 0)
            strcat(text, t);
        if ((left -= 16) > 0)
            strcat(text, " `T40`");
        int id = g->m_id;
        if (id != -1) {
            if (sel == id && (left -= 16) > 0)
                strcat(text, "`C0xD2AA00FF`");
            char* s = STAB_SEL(g_MenuStrings.GetString(id + 0x816) ? g_MenuStrings.GetString(id + 0x816) : (char*)"", g_MenuStrings.GetString(id + 0x816));   // SH3B-47 / SH3B-52: an order id past the string table gave strlen(NULL)
            if ((left -= strlen(s) + 2) > 0)
                strcat(text, s);
            strcat(text, ": ");
            if (sel == id && (left -= 16) > 0)
                strcat(text, delayed && !g->next ? "`C0xD86C00FF`" : "`C0xCCCCCCFF`");
            strcat(text, " `T68`");
        }
        if ((left -= strlen(g->m_name) + 17) > 0) {
            strcat(text, g->m_name);
            strcat(text, "\n");
        }
        n += g->m_count;
        g = g->next;
    }
}

// Draws the page, the fade-in shade (m_5ac) and the highlight frames: m_108 around the
// focused item with a menu key, m_10c around the open button and its focused entry.
// FUNCTION: SH3 0x0047be40
void CPageLayout::Draw(void* cam)
{
    if (m_state == 1 && !g_b5449a8_y9) {
        MenuGroup::Draw(cam);
        sCamera* c = (sCamera*)cam;
        if (m_658)
            m_658->m_state = IsTimeStopped() ? 1 : 0;
        float x, y;
        if (m_5ac != 0.0f || IsTimeStopped()) {
            // FUNCTION: SH3 0x0051c8f0 atexit destructor
            static sMaterial s_shade(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, NULL, NULL);
            x = (float)(c->viewportRight - c->viewportLeft);
            y = (float)(c->viewportBottom - c->viewportTop);
            if (m_5ac != 0.0f) {
                MOD_UI_NATIVE(c) c->BeginDrawPrimitive(&s_shade, 4, false);   // (modernization build: the whole screen, in screen pixels)
                c->DrawBitmap(0, y, x, y, -1.0f, 0, 0, 0, m_5ac * 0.6666667f, 0, 0, 1.0f, 1.0f);
                c->EndDrawPrimitive(); MOD_UI_REAPPLY(c)
            }
        }
        if (m_108 && g_MenuFocus_p3 && g_MenuFocus_p3->name && FindMenuKey(g_MenuFocus_p3->name, 0)) {
            m_108->m_state = 1;
            g_MenuFocus_p3->GetAbsPos(&x, &y);
            m_108->MoveTo(x, y, g_MenuFocus_p3->m_w, g_MenuFocus_p3->m_h, 0);
            m_108->Draw(cam);
            m_108->m_state = 0;
        }
        if (m_10c) {
            if (m_178 != -1) {
                m_10c->m_state = 1;
                m_16c[m_178]->GetAbsPos(&x, &y);
                m_10c->MoveTo(x, y, m_16c[m_178]->m_w, m_16c[m_178]->m_h, 0);
                m_10c->Draw(cam);
                m_10c->m_state = 0;
            }
            if (m_170) {
                m_10c->m_state = 1;
                ((MenuItem*)m_170)->GetAbsPos(&x, &y);
                m_10c->MoveTo(x, y, ((MenuItem*)m_170)->m_w, ((MenuItem*)m_170)->m_h, 0);
                m_10c->Draw(cam);
                m_10c->m_state = 0;
            }
        }
        return;
    }
    m_658->m_state = 0;
}

// Shows the cursor when the mouse is over the layout's bar (0x3f000001).
// FUNCTION: SH3 0x0047c130
void CPageLayout::UpdateCursor()
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    if ((g_MenuInput.m_events & 1) && !m_170) {
        MenuItem* bar = FindByID(0x3f000001, 0, false);
        if (bar && bar->m_state) {
            if (g_MenuInput.IsSystemCursorVisible()) {
                g_MenuInput.ShowSystemCursor(false);
                return;
            }
            if (!g_MenuFocus_p3 && !m_174 && m_5b8->m_state != 1 && !g_MenuInput.m_modal) {
                float x, y;
                bar->GetAbsPos(&x, &y);
                float mx = (float)g_MenuInput.m_mouseX;
                float my = (float)g_MenuInput.m_mouseY;
                if (x <= mx && mx <= x + bar->m_w && y - bar->m_h <= my && my <= y)
                    g_MenuInput.ShowSystemCursor(true);
            }
        }
    }
}

// The scroll buttons of the crew bar (0x3f010017..19) and of the crew groups (0x3f040004/5).
// FUNCTION: SH3 0x0047c250
bool CPageLayout::OnScrollButton(unsigned int id)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    switch (id) {
    case 0x3f010018:
        if (IsCrewBarShown()) {
            if (++m_160[1] == 2)
                m_160[1] = 0;
            return true;
        }
        break;
    case 0x3f010017:
        if (IsCrewBarShown()) {
            if (++m_160[0] == 2)
                m_160[0] = 0;
            return true;
        }
        break;
    case 0x3f010019:
        if (m_148[0][0] && m_148[0][0]->m_parent && m_148[0][0]->m_parent->m_state) {
            if (++m_160[2] == 2)
                m_160[2] = 0;
            return true;
        }
        break;
    case 0x3f040005:
        UnitsCfgL()->Next();
        m_594 = true;
        return true;
    case 0x3f040004: {
        int* cur = &UnitsCfgL()->m_list.m_08;
        if (*cur > 0)
            (*cur)--;
        }
        m_594 = true;
        return true;
    }
    return false;
}

// GetTimeComprManager()'s slot 8 (IsLimited) as the layout tests it (a bool in al).
struct ITimeComprL {
    virtual void _v0(); virtual void _v1(); virtual void _v2(); virtual void _v3();
    virtual void _v4(); virtual void _v5(); virtual void _v6(); virtual void _v7();
    virtual bool IsLimited();       // slot 8 (+0x20)
};

// The integer part of a float (the 2^23 trick).
inline int FloatBitsInt(float f)
{
    f += 8388608.0f;
    return *(int*)&f & 0x7fffff;
}

// The crew bar parts, the dials and the dial texts (time compression, speed, depth, ...).
// FUNCTION: SH3 0x0047c380
void CPageLayout::Update47c380(float dt)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    if (m_110) {
        for (int k = 0; k < 3; k++) {
            for (int s = 0; s < 2; s++) {
                MenuItem* it = m_148[k][s];
                if (it) {
                    int on = s == m_160[k];
                    if (it->m_state != on) {
                        ShowLayoutItem(it, on == 1, false);
                        g_pGuiDials->Reset(0x3f000000);
                    }
                }
            }
        }
        g_pGuiDials->Update(dt, 0x3f000000,
                            !IsTimeStopped() && m_148[0][0] && m_148[0][0]->m_parent &&
                            m_148[0][0]->m_parent->m_state && !g_MenuInput.IsSystemCursorVisible());
        if (((ITimeComprL*)GetTimeComprManager())->IsLimited()) {
            m_5b0->m_state = 1;
            m_5b4->m_state = 0;
        } else {
            m_5b0->m_state = 0;
            m_5b4->m_state = 1;
        }
        sprintf(m_118, "%d", FloatBitsInt(GetTimeCompr((E_TimeCompr)0x12)));
        if (g_pGuiDials->m_values[0] != 0.0f)
            sprintf(m_120, "%d", FloatBitsInt((float)fabs(g_pGuiDials->m_values[0])));
        if (g_pGuiDials->m_values[1] != 0.0f)   // m/s shown in knots (1.94175 kn per m/s)
            sprintf(m_128, "%d", FloatBitsInt((float)fabs(g_pGuiDials->m_values[1] * 1.94175f)));
        if (g_pGuiDials->m_values[5] != 0.0f) {
            sprintf(m_130, "%d", FloatBitsInt((float)fabs(g_pGuiDials->m_values[5])));
            m_114->SetText(g_pGuiDials->m_values[5] >= 0.0f ? g_MenuStrings.GetString(0xa90) : g_MenuStrings.GetString(0xa91));
        }
        if (g_pGuiDials) {
            float a = g_pGuiDials->m_values[8] - 0.5f;
            if (0.0f > a)
                a = 0.0f;
            sprintf(m_138, "%02.0f", a);
            a = g_pGuiDials->m_values[9] - 0.5f;
            if (0.0f > a)
                a = 0.0f;
            sprintf(m_140, "%02.0f", a);
        }
    }
}

// The layout buttons: enabled while their crew slot is filled; the button menu under the
// focus is opened (m_178 = its button, m_170 = the focused entry), and closed when the focus
// leaves it.
// True when `it' or one of its parents has the same ID as `ref' (false without a `ref').  An inline of
// the original (name invented): sh3.exe copies the walk's start before the `ref' test at the first
// site and tests the start itself, not the copy, at the second, i.e. the start is a by-value parameter.
inline bool IsUnderItemL(MenuItem* it, MenuItem* ref)
{
    if (ref) {
        for (; it; it = it->m_parent)
            if (it->ID[0] == ref->ID[0])
                return true;
    }
    return false;
}

// FUNCTION: SH3 0x0047c670 (with m_170 stored first the 0x403 branch of the first m_174 close gets its own return tail; the last walk starts from g_MenuFocus_p3, a copy as sh3.exe 0x47ca56; the career read written out in the loop (not CareerLayout()) fixes the counter/zero registers (permute.py); fableA2: both m_174 walks through IsUnderItemL)
void CPageLayout::Update47c670()
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    for (int i = 0; i < 6; i++) {
        if ((*(CGameInfo**)((char*)g_pGame->m_sim + 0x83c))->IsCrewSlotFilled(i)) {
            ((MenuControl*)m_16c[i])->m_focusable = 1;
        } else {
            ((MenuControl*)m_16c[i])->m_focusable = 0;
            if (m_178 == i) {
                ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
                ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
                ShowLayoutItem(m_174, false, false);
                m_170 = 0;
                m_174 = 0;
                m_178 = -1;
            }
        }
    }
    if (g_MenuInput.m_events & 1) {
        MenuItem* focus = g_MenuFocus_p3;
        if (focus) {
            if (m_178 != -1 && focus->m_parent && focus->m_parent->m_parent == m_16c[m_178]->m_parent) {
                if (m_170 == (int)focus)
                    return;
                ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
                ShowLayoutItem(m_174, false, false);
                m_170 = (int)g_MenuFocus_p3;
                m_174 = 0;
                return;
            }
            int idx = GetLayoutButtonIndex(focus->ID[0]);
            if (idx != -1) {
                if (focus != m_16c[m_178]) {     // (sic: m_178, not idx)
                    if (IsUnderItemL(focus, m_174))
                        goto found;
                    ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
                    ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
                    ShowLayoutItem(m_174, false, false);
                    m_170 = 0;
                    m_174 = 0;
                }
            found:
                m_178 = idx;
                focus = g_MenuFocus_p3;
            }
        }
        if (m_174) {
            if (IsUnderItemL(g_MenuFocus_p3, m_174))
                return;
            ShowLayoutItem(m_174, false, false);
            m_170 = 0;
            m_174 = 0;
        }
    }
}

// The crew group names (their line counts in the crew bar text are measured once) and the
// crew bar refresh.
// FUNCTION: SH3 0x0047cad0
void CPageLayout::Update47cad0(float dt)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    for (int i = UnitsCfgL()->m_list.m_nCount - 1; i >= 0; i--) {
        SCrewNodeL* n = (SCrewNodeL*)((CUnitsCfgL*)g_pGame->m_sim->m_7ec)->m_list.GetEntry(i);
        if (!n || n->m_count)
            break;
        m_594 = true;
        char buf[0x200] = " `T68`";
        char* name = n->m_name;
        if (strlen(name) + strlen(buf) < 0x1ff)
            strcat(buf, name);
        float x = 0, y = 0;
        m_18c->GetAbsPos(&x, &y);
        n->m_count = ((CFontBase*)m_18c->m_font)->ComputeLines(x, y, m_18c->m_w, m_18c->m_h, buf,
                                                         (unsigned short)m_18c->m_format, 1.0f, 1.0f);
        UnitsCfgL()->m_list.m_08 = UnitsCfgL()->m_list.m_nCount - 1;
        m_590 = 5.0f;
    }
    if (m_594) {
        int count = UnitsCfgL()->m_list.m_nCount;
        if (count == 0)
            return;
        if (count < 1)
            count = 1;
        m_188->m_104 = count;
        int sum = 0;
        for (int k = UnitsCfgL()->m_list.m_nCount - 1; k >= 0; k--) {
            SCrewNodeL* g = (SCrewNodeL*)((CUnitsCfgL*)g_pGame->m_sim->m_7ec)->m_list.GetEntry(k);
            if (!g)
                break;
            sum += g->m_count;
            if (sum > 4)
                break;
            m_188->m_104--;
        }
        if (m_188->m_104 <= 0)
            m_188->m_104 = 1;
    }
    if (m_590 > 0.0f) {
        if ((m_590 -= dt) <= 0.0f) {
            m_590 = 0;
            m_594 = true;
        }
    }
    if (FitCrewBar(4))
        m_594 = true;
    if (m_594 || m_178 != m_17c)
        UpdateCrewBar((SCrewNodeL*)((CUnitsCfgL*)g_pGame->m_sim->m_7ec)->m_list.GetEntry(UnitsCfgL()->m_list.m_08), m_178, m_590 > 0.0f, 4);
    m_594 = false;
    m_17c = m_178;
}

// The zoom indicator (m_598[5], 0x53cbe0: the zoom factor of each mark, read once from the
// marks' names): every half second, lights the mark of the UZO / periscope zoom.
// (The marks' group is shown only while the NoNoiseMeter realism switch, m_bSwitch[15], is
// off, so this may rather be the noise meter: the value compared is 1/60 / the largest of four
// ranges of the bridge object 0x3924fc6b.  The "zoom" reading is not confirmed.)
// FUNCTION: SH3 0x0047ce20
void CPageLayout::Update47ce20(float dt)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    STAB_DO(if (m_598[0] && m_598[0]->m_parent) m_598[0]->m_parent->m_state = GetGameplaySettings()->m_bSwitch[15] == 0) STAB_ORIG(m_598[0]->m_parent->m_state = GetGameplaySettings()->m_bSwitch[15] == 0)   // GA-15: the loop below tests m_598[i]
    if (g_layoutZoomTimer < 0.0f) {
        g_layoutZoomTimer = 0;
        for (int i = 0; i < 5; i++) {
            if (m_598[i] && *(char**)((char*)m_598[i] + 0x1c) && atoi(*(char**)((char*)m_598[i] + 0x1c))) {
                g_layoutZoom[i] = (float)atoi(*(char**)((char*)m_598[i] + 0x1c));
                if (m_598[i])
                    m_598[i]->m_state = 0;
            }
        }
    }
    g_layoutZoomTimer += dt;
    if (g_layoutZoomTimer >= 0.5 || dt == 0.0f) {
        g_layoutZoomTimer = 0;
        dt = g_layoutZoom[0];
        sRuntimeInstance* cam = ((sRuntimeInstance*)g_pGame->m_sim->m_7f8)->FindSubObjectByID(0, 0x3924fc6b, 0);
        float zoom;
        if (cam && *(int*)((char*)cam + 0x1e4))
            zoom = (1.0f / 60.0f) / ((SLayoutRange*)((char*)cam + 0x198))->GetMax();
        else
            zoom = dt;
        CP_WEATHER_METER(zoom) int sel = -1;
        if (m_598[0]) {
            m_598[0]->m_state = 0;
            if (zoom <= g_layoutZoom[0])
                sel = 0;
        }
        if (m_598[1]) {
            m_598[1]->m_state = 0;
            if (zoom <= g_layoutZoom[1])
                sel = 1;
        }
        if (m_598[2]) {
            m_598[2]->m_state = 0;
            if (zoom <= g_layoutZoom[2])
                sel = 2;
        }
        if (m_598[3]) {
            m_598[3]->m_state = 0;
            if (zoom <= g_layoutZoom[3])
                sel = 3;
        }
        if (m_598[4]) {
            m_598[4]->m_state = 0;
            if (zoom <= g_layoutZoom[4])
                sel = 4;
        }
        if (sel == -1)
            sel = 0;
        if (m_598[sel])
            m_598[sel]->m_state = 1;
    }
}

// Closes the crew order menu; cmd != 0: the chosen order (and "always" for the unit type).
// FUNCTION: SH3 0x0047d020
void CPageLayout::CloseCrewMenu(int cmd)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    if (SH3Commands::IsContextActive("ModalMsg"))
        SH3Commands::PopContext();
    STAB_DO(if (m_5c8 && (sUnitContact*)m_5c8 != g_stabCrewPromptContact) m_5c8 = 0)   // GA-09: the contact was freed while the prompt was open: no category read, no gun target
    STAB_DO(g_stabCrewPromptContact = 0)   // GA-09
    if (m_5c8) {
        int cat = GetUnitCategory(*(int*)(m_5c8 + 0xfc));
        MenuItem* always = FindByID(0x3f340005, m_5bc, true);
        if (always)
            GetGameplaySettings()->m_nAutoTargeting[cat] = *((bool*)always + 0x100) ? cmd : 0;
        if (cmd)
            OnCrewEvent(cmd);
    }
    m_5c8 = 0;
    m_5bc->Refresh();
}

// Shows a hint text for 5 seconds.
// FUNCTION: SH3 0x0047d0c0
void CPageLayout::ShowHint(int id)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    MenuItem* text = FindByID(0x3f350002, m_650, true);
    MenuItem* back = FindByID(0x3f350001, m_650, true);
    if (text) {
        text->SetText(id <= 0 ? "" : g_MenuStrings.GetString(id));
        if (back && text->m_font)
            back->m_w = (float)((MenuFontMetrics*)text->m_font)->GetTextWidth(text->m_text, 1.0f) + text->m_x - back->m_x + 3.0f;
        m_654 = 5.0f;
    }
}

// The date and the local time (by the boat's longitude) of the clock box.  The local hour is
// the game clock's hour plus round(x / 1,800,000) for the own boat's world x coordinate
// (one hour per 1.8e6 world units east), wrapped to 0..23; redrawn when the minute changes.
STAB_SWITCH(FixHudClockDate, 0)         // A3-G1-46
static int StabDaysInMonth(int month, int year)
{
    static const int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12)
        return 31;
    return month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) ? 29 : days[month - 1];
}
// FUNCTION: SH3 0x0047d160
void CPageLayout::UpdateClock(bool force)
{ PL_Late();   // FITTED: emission order (an empty inline defined at the end: end phase after Draw, as sh3.exe)
    SYSTEMTIME* t = (SYSTEMTIME*)((char*)g_pGame->m_sim + 0x82c);
    if (force || m_64c != t->wMinute) {
        int hour = t->wHour;
        // A3-G1-46 (B, FixHudClockDate): the day follows the local hour (the hour was shifted to local time and
        // wrapped, the date stayed the game clock's: a day off for |offset| hours a day)
        int day = t->wDay, month = t->wMonth, year = t->wYear;
        if (g_pOwnContact) {
            hour += (int)ceil((float)(*(double*)((char*)g_pOwnContact + 0x40) * 5.555555555555555e-07) - 0.5f);
            if (hour >= 24) {
                hour -= 24;
                if (STAB_FIX(FixHudClockDate) && ++day > StabDaysInMonth(month, year)) {
                    day = 1;
                    if (++month > 12) {
                        month = 1;
                        year++;
                    }
                }
            } else if (hour < 0) {
                hour += 24;
                if (STAB_FIX(FixHudClockDate) && --day < 1) {
                    if (--month < 1) {
                        month = 12;
                        year--;
                    }
                    day = StabDaysInMonth(month, year);
                }
            }
            m_64c = t->wMinute;
        } else {
            m_64c = 'F';
        }
        FormatDate((unsigned short)day, (unsigned short)month, (unsigned short)year, m_5cc);
        int len = strlen(m_5cc);
        char* fmt = g_MenuStrings.GetString(0xa8f);
        STAB_DO(StabFmtCut(m_5cc + len, len < (int)sizeof(m_5cc) ? sizeof(m_5cc) - len : 0, fmt, "dd", 0, hour, (int)t->wMinute)) STAB_ORIG(sprintf(m_5cc + len, fmt, hour, t->wMinute))   // UI-12: the clock after the date, cut to m_5cc[0x80]
    }
}

// FUNCTION: SH3 0x0047d260 CPageLayout::`scalar deleting destructor'
__forceinline CPageLayout::~CPageLayout() { PL_Late(); EngFree(m_16c); }   // FITTED (emission order: ??_G waits for it, end sweep 2; __forceinline keeps it inlined into ??_G)

// FUNCTION: SH3 0x0047d2b0
void CPageLayout::OnOpen()
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    m_5b0 = FindByID(0x3f010011, 0, false);
    if (m_5b0)
        m_5b0->MenuText::SetText(m_118);
    m_5b4 = FindByID(0x3f010012, 0, false);
    if (m_5b4)
        m_5b4->MenuText::SetText(m_118);
    MenuItem* t = FindByID(0x3f010013, 0, false);
    if (t)
        t->MenuText::SetText(m_120);
    t = FindByID(0x3f010014, 0, false);
    if (t)
        t->MenuText::SetText(m_128);
    t = FindByID(0x3f010015, 0, false);
    if (t)
        t->MenuText::SetText(m_130);
    t = FindByID(0x3f01000a, 0, false);
    if (t)
        t->MenuText::SetText(m_138);
    t = FindByID(0x3f01000b, 0, false);
    if (t)
        t->MenuText::SetText(m_140);
    m_590 = 0;
    m_17c = -1;
    UnitsCfgL()->m_list.m_08 = -1;
    m_594 = true;
    m_190[0] = 0;
    m_188->m_100 = 1;
    m_188->m_104 = 1;
    for (int i = 0; i < 3; i++)
        m_160[i] = 0;
    MenuControl* date = (MenuControl*)FindByID(0x3f01000c, 0, false);
    if (date)
        date->SetLabelText(m_5cc, false);
    UpdateClock(true);
    MenuPage::OnOpen();
}

// FUNCTION: SH3 0x0047d450
void CPageLayout::ResetAlpha()
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    MenuPage::ResetAlpha();
    Show(true, 0, true);
    SetStatus("");
    MenuItem* t = FindByID(0x3f030007, 0, false);
    if (t)
        t->SetText("");
    MenuItem* bar = FindByID(0x3f000001, 0, false);
    if (bar)
        bar->m_tint[3] = 0;
    ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
    ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
    m_178 = -1;
    m_174 = 0;
    m_170 = 0;
    if (m_108)
        m_108->m_state = 0;
    if (m_10c)
        m_10c->m_state = 0;
    g_pGuiDials->Reset(0x3f000000);
    m_5ac = 1.5f;
    CloseCrewMenu(0);
}

// FUNCTION: SH3 0x0047d5b0
void CPageLayout::Refresh()
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    CloseCrewMenu(0);
    MenuPage::Refresh();
    ShowLayoutItem(m_174, false, false);
    m_178 = -1;
    if (m_108)
        m_108->m_state = 0;
    if (m_10c)
        m_10c->m_state = 0;
    Show(false, 0, true);
    Back();
    if (m_658)
        m_658->m_state = 0;
}

// Per frame while shown (frozen while the time is stopped and the console page 0x21000000 is
// up): the cursor over the bar, the dials, the station buttons, the message log, the zoom
// marks, the hint flash and the clock.  m_5ac is the 1.5 s dark fade drawn after opening.
// FUNCTION: SH3 0x0047d670
void CPageLayout::Action(float dt)
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    if (m_state == 1) {
        m_5ac = m_5ac <= 0.0f ? 0.0f : m_5ac - dt;
        if (IsTimeStopped() && IsPageActive(0x21000000))
            return;
        if (!g_b5449a8_y9)
            MenuPage::Action(dt);
        UpdateCursor();
        Update47c380(dt);
        Update47c670();
        Update47cad0(dt);
        Update47ce20(dt);
        UpdateFlash(dt);
        UpdateClock(false);
        if (m_5bc->m_state == 1 || m_5b8->m_state == 1)
            g_MenuInput.ShowSystemCursor(false);
    }
}

// Copies a menu key name up to the next key character.
#define COPY_KEY(buf, p, n) \
    while (*p && !IsMenuKey(*p, 3)) { buf[n] = *p; p++; n++; }

// The commands and sub menus of a layout item (a macro: Message expands it six times, cl
// would not inline a function that large there).  key 2 names a menu and its entries, key
// 1 a menu; EXIT leaves after a command, END ends the expansion (labels must be unique).
#define OPEN_BUTTON_MENU(id, EXIT, END, top, done) {                    \
    int cmd = GetItemCommand(id);                                       \
    if (cmd) {                                                          \
        SH3Commands::PostCommand(cmd | 0x60000, 0, 0, 0);               \
        m_170 = 0;                                                      \
        EXIT;                                                           \
    }                                                                   \
    bool handled = false;                                               \
    MenuItem* keep = 0;                                                 \
    MenuItem* item = FindByID(id, this, false);                         \
    if (item && item->name) {                                           \
        char* p = FindMenuKey(item->name, 2);                           \
        if (p && *p) {                                                  \
            char* buf = new char[strlen(p) + 1];                        \
            int n = 0;                                                  \
            COPY_KEY(buf, p, n);                                        \
            buf[n] = 0;                                                 \
            item = FindItemByKeyName(buf, (MenuItem*)g_pGame);          \
            if (item) {                                                 \
                ShowLayoutItem(item, true, false);                      \
                ShowLayoutItem(item, false, true);                      \
            }                                                           \
            keep = m_178 != -1 && m_170 ? item : 0;                     \
            if (item) {                                                 \
            top:                                                        \
                while ((p = FindMenuKey(p, 1)) != NULL && *p) {         \
                    n = 0;                                              \
                    COPY_KEY(buf, p, n);                                \
                    buf[n] = 0;                                         \
                    MenuItem* sub = FindItemByKeyName(buf, item);       \
                    if (!sub)                                           \
                        goto top;                                       \
                    ShowLayoutItem(sub, true, false);                   \
                    goto top;                                           \
                }                                                       \
            }                                                           \
            EngFree(buf);                                               \
        } else {                                                        \
            p = FindMenuKey(item->name, 1);                             \
            if (p && *p && (item = FindItemByKeyName(p, (MenuItem*)g_pGame)) != NULL) { \
                ShowLayoutItem(item, true, false);                      \
                keep = m_178 != -1 && m_170 ? item : 0;                 \
                handled = true;                                         \
            }                                                           \
        }                                                               \
    }                                                                   \
    if (m_174 && m_174 != keep) {                                       \
        for (MenuItem* it = item; it; it = it->m_parent)                \
            if (it->ID[0] == m_174->ID[0])                              \
                goto done;                                              \
        ShowLayoutItem(m_174, false, false);                            \
        m_170 = 0;                                                      \
    }                                                                   \
done:                                                                   \
    m_174 = keep;                                                       \
    END;                                                                \
}

// A click on a layout item: the crew menu answers, then the commands and sub menus.
// FUNCTION: SH3 0x0047d750
bool CPageLayout::OnLayoutButton(unsigned int id)
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    switch (id) {
    case 0x3f340002:
        CloseCrewMenu(2);
        return true;
    case 0x3f220002:
        SetStatus("");
        return true;
    case 0x3f340003:
        CloseCrewMenu(1);
        return true;
    case 0x3f340004:
        CloseCrewMenu(3);
        return true;
    }
    OPEN_BUTTON_MENU(id, return true, return handled, top, done);
}

// The unit the crew order menu is opened for (a contact; fields the layout reads).
struct SLayoutUnit {
    char _pad_00[0xfc];
    int m_type;                     // +0xfc  unit type (GetUnitCategory)
    char _pad_100[0x110 - 0x100];
    bool m_110;                     // +0x110
};

// Opens the crew order menu for a unit, or gives the "always" order of its category.
// Only outside the condition CGameSim::IsInRange(player platform), in a career-flagged game
// (m_1da484) that is not game mode 2, and only for unit categories whose crew flags allow it
// (category 4 never, category 3 / others gated by the career's flags and g_gaugeRecord[10] /
// [9] below 0.99).  The answer chosen with "always" checked is stored per category in the
// gameplay settings (m_nAutoTargeting) and given automatically from then on.
STAB_SWITCH(AutoEngageDefault, 1)       // GA-01
// FUNCTION: SH3 0x0047db50 (an IsAbove test per arm, cross-jumped by cl; the explicit return after the menu setup lets cl push edi after the early returns)
bool CPageLayout::OpenCrewMenu(SLayoutUnit* unit)
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    if (!unit) {
        CloseCrewMenu(0);
        return false;
    }
    if (!g_pGame->m_sim->IsInRange((sObject*)GetPlayerContactPlatform(), false)) {
        CGameInfo* career = CareerLayout();
        if (career->m_1da484 && g_gameMode != 2 && !unit->m_110) {
            if (m_5bc->m_state == 1 || g_MenuInput.m_modal)
                return false;
            int cat = GetUnitCategory(unit->m_type);
            if (cat == 4)
                return true;
            if (cat == 3) {
                if (!career->HasPendingFlags())
                    return true;
                if (CareerLayout()->IsAbove5fd858())
                    return true;
            } else {
                if (!career->IsFlagSet46a())
                    return true;
                if (CareerLayout()->IsAbove5fd854())
                    return true;
            }

            if (GetGameplaySettings()->m_nAutoTargeting[cat]) {
                // GA-01 (B, AutoEngageDefault): the default order is given for this contact, as when it is chosen
                // by hand (OnCrewEvent(2) sends the engage order with m_5c8 as the target; the original called it
                // with m_5c8 == 0, so the gun crew was never ordered)
                if (STAB_FIX(AutoEngageDefault)) {
                    int prev = m_5c8;
                    m_5c8 = (int)unit;
                    OnCrewEvent(GetGameplaySettings()->m_nAutoTargeting[cat]);
                    m_5c8 = prev;
                } else
                    OnCrewEvent(GetGameplaySettings()->m_nAutoTargeting[cat]);
                return true;
            }
            if (!SH3Commands::IsContextActive("ModalMsg"))
                EnterContext("ModalMsg");
            m_5c8 = (int)unit;
            STAB_DO(g_stabCrewPromptContact = (sUnitContact*)unit)   // GA-09: watched by ~sUnitContact
            m_5bc->ResetAlpha();
            m_5c0->SetTextID(m_5c4 + cat);
            g_MenuInput.ShowSystemCursor(false);
            MenuItem* always = FindByID(0x3f340005, m_5bc, true);
            if (always)
                *((bool*)always + 0x100) = GetGameplaySettings()->m_nAutoTargeting[cat] != 0;
            return true; }
    }
    return true;
}

// Messages:
//   SLIDER_UPDATE          the message log scroll bar moved: first shown log entry.
//   BUTTON_PRESSED / _RELEASED  scroll buttons, prompt answers, station button menus.
//   0xaaaa001c, a = 0x10   (a mouse event on the focused item, as far as the callers show) on a
//                          station button: sends its station command (0x27, 0x28, 0x29, 0x2c,
//                          0x2a, 0x11).
//   0xaaaa1001 (a, b)      layout mode: bits of `a` select the parts (bit 4 bar, 0 dials,
//                          3 0x3f020000, 2 station buttons, 1 message log, 5 0x3f120000); b = 0
//                          inverts the selection.  Closes any open menu.
//   0xaaaa1002 (a, b)      opens (b != 0) the menu of station button a (0..5) or closes all.
//   0xaaaa1003 (a, b)      a = 0x100 status text b, 0x400 hint string id b, 0x800 show item
//                          0x3f120002, 0x200 order prompt for the unit b.
//   0xaaaa1004             closes the open menu and opens the torpedo room page (0x40000000),
//                          unless the open menu was that page or the shell page (a toggle).
// FUNCTION: SH3 0x0047dd10
int CPageLayout::Message(int msg, unsigned int a, unsigned int b)
{ PL_Late2();   // FITTED: emission order (an empty inline defined at the end, itself deferred: end sweep 2 after ??_G, as sh3.exe)
    switch (msg) {
    case SLIDER_UPDATE: {
        int v = m_188->m_104 - m_188->m_100;
        CUnitsCfgL* cfg = UnitsCfgL();
        v = v > 0 ? v : 0;
        cfg->m_list.m_08 = v < cfg->m_list.m_nCount - 1 ? v : cfg->m_list.m_nCount - 1;
        m_594 = true;
        return 1;
    }
    case BUTTON_PRESSED:
        if (g_MenuFocus_p3 && OnScrollButton(a))
            return 0;
        break;
    case BUTTON_RELEASED:
        if (g_MenuFocus_p3 && OnLayoutButton(a))
            return 0;
        break;
    case 0xaaaa001c:
        if (g_MenuFocus_p3 && a == 0x10) {
            unsigned int id = g_MenuFocus_p3->ID[0];
            if (id == 0x3f030008)
                id = HitButton((float)g_MenuInput.m_mouseX, (float)g_MenuInput.m_mouseY);
            int cmd;
            switch (id) {
            case 0x3f030001:
                cmd = 0x27;
                break;
            case 0x3f030002:
                cmd = 0x28;
                break;
            case 0x3f030003:
                cmd = 0x29;
                break;
            case 0x3f030005:
                cmd = 0x2c;
                break;
            case 0x3f030004:
                cmd = 0x2a;
                break;
            case 0x3f030006:
                cmd = 0x11;
                break;
            default:
                goto def;
            }
            SendCommand(cmd, 0, 0, 0);
            return 1;
        }
        break;
    case 0xaaaa1001: {
        bool off = b == 0;
        ShowLayoutItem(FindByID(0x3f000001, 0, false), ((a >> 4) & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f010000, 0, false), (a & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f020000, 0, false), ((a >> 3) & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f030000, 0, false), ((a >> 2) & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f040000, 0, false), ((a >> 1) & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f120000, 0, false), ((a >> 5) & 1) ^ off, false);
        ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
        ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
        ShowLayoutItem(m_174, false, false);
        m_174 = 0;
        m_170 = 0;
        m_178 = m_17c = -1;
        Update47ce20(0);
        bool master = CareerLayout()->m_1fea5c;
        MenuItem* item = FindByID(0x3f120002, 0, false);
        if (item)
            item->m_state = master ? 1 : 0;
        break;
    }
    case 0xaaaa1004: {
        MenuItem* p1 = FindByID(0x40000000, (MenuItem*)g_pGame, false);
        MenuItem* p2 = FindByID(0x1000000, (MenuItem*)g_pGame, false);
        if (!p1 || !p2)
            break;
        bool show = m_174 != p1 && m_174 != p2;
        ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
        ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
        ShowLayoutItem(m_174, false, false);
        m_170 = 0;
        m_174 = 0;
        m_178 = -1;
        if (show) {
            ShowLayoutItem(p1, true, false);
            g_MenuInput.ShowSystemCursor(false);
        }
        return 1;
    }
    case 0xaaaa1003:
        switch (a) {
        case 0x200:
            return OpenCrewMenu((SLayoutUnit*)b);
        case 0x100:
            SetStatus((char*)b);
            return 1;
        case 0x400:
            ShowHint(b);
            return 1;
        case 0x800:
            ShowItem3f120002(b != 0);
            return 1;
        }
        break;
    case 0xaaaa1002:
        ShowLayoutItem(FindByID(0x3f0b0000, 0, false), false, true);
        ShowLayoutItem(FindByID(0x3f030000, 0, false), false, true);
        ShowLayoutItem(m_174, false, false);
        m_174 = 0;
        m_170 = 0;
        m_178 = -1;
        if (b) {
            m_178 = a;
            switch (a) {
            case 0:
                OPEN_BUTTON_MENU(0x3f030001, break, ;, top0, done0);
                break;
            case 1:
                OPEN_BUTTON_MENU(0x3f030002, break, ;, top1, done1);
                break;
            case 2:
                OPEN_BUTTON_MENU(0x3f030003, break, ;, top2, done2);
                break;
            case 5:
                OPEN_BUTTON_MENU(0x3f030006, break, ;, top3, done3);
                break;
            case 4:
                OPEN_BUTTON_MENU(0x3f030004, break, ;, top4, done4);
                break;
            case 3:
                OPEN_BUTTON_MENU(0x3f030005, break, ;, top5, done5);
                break;
            default:
                m_178 = -1;
                break;
            }
        }
        break;
    }
def:
    return MenuGroup::Message(msg, a, b);
} inline void PL_Late() {} inline void PL_Late3(); inline void PL_Late2() { PL_Late3(); } inline void PL_Late3() {}   // FITTED: no code
