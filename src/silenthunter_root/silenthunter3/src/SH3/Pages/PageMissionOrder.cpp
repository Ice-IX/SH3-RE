// PageMissionOrder.cpp -- the "Page mission order" menu page (id 0x36000000): the mission
// orders and objectives.
// TU name reconstructed; code 0x4766e0-0x477490, .rdata 0x524698-0x52473f.
// This TU keeps the ICF-folded `if (m_state == 1) MenuPage::Action(dt)` (0x476980) shared
// by the binocular, mission order and 37mm pages (and worker D's PageFore/background).
#include "PagesF_ext.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked

unsigned int g_ObjectiveColors[3] = { 0x3d2a9cff, 0x207220ff, 0xb72222ff }; int g_LineHeight = 5;   // .data 0x53cbd0 (per state), 0x53cbdc
inline void MO_Late();   // FITTED emission-order device (codegen-recipes item 103): an empty inline defined at the end of the TU; its callers wait for its IL, so they follow ??_G as in sh3.exe
// Image: sh3.exe.  (No lines may be added above this point: the last line's comment refers to
// line 9.)  The in-game orders page: either the mission's objectives (single missions: objectives
// of type 0, then those of type 1, each with its state) or, in a career, the patrol orders --
// "reach grid <m_64>" and "patrol grid <m_64> for 24 hours" -- with done / not done.  State
// colours g_ObjectiveColors: 0 pending (blue), 1 done (green), 2 failed (red); state names are
// menu strings 0x107c + state.  Button 0x36000005 shows the orders text, 0x36000006 the objectives.
class CPageMissionOrder : public MenuPage {
public:
    CPageMissionOrder(MenuItem* parent, const char* name);
    virtual ~CPageMissionOrder();   // defined after Action (FITTED: ??_G then waits for its IL)
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual void Back();
    int DrawOrders(int line, void* cam);
    int DrawObjectives(int line, void* cam);
    int DrawObjectiveStates(int line, void* cam);
    void DrawPage(void* cam);

    char m_text[0x6108 - 0x108];    // +0x108
    MenuItem* m_ordersText;         // +0x6108  0x36000002
    MenuItem* m_610c;               // +0x610c  0x36000001
    MenuItem* m_objectivesText;     // +0x6110  0x36000003
    MenuItem* m_statesText;         // +0x6114  0x36000004
    MenuItem* m_ordersButton;       // +0x6118  0x36000005
    MenuItem* m_objectivesButton;   // +0x611c  0x36000006
};

// FUNCTION: SH3 0x004766e0
CPageMissionOrder::CPageMissionOrder(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x36000000)
{
    m_statesText = 0;
    m_objectivesText = 0;
    m_ordersText = 0;
    m_610c = 0;
    m_objectivesButton = 0;
    m_ordersButton = 0;
}

// FUNCTION: SH3 0x00476740
void CPageMissionOrder::SaveScrollOrigin()
{
    m_610c = FindByID(0x36000001, 0, false);
    m_ordersText = FindByID(0x36000002, 0, false);
    m_objectivesText = FindByID(0x36000003, 0, false);
    m_statesText = FindByID(0x36000004, 0, false);
    m_ordersButton = FindByID(0x36000005, 0, false);
    m_objectivesButton = FindByID(0x36000006, 0, false);
    MenuGroup::SaveScrollOrigin();
    m_ordersText->m_text = 0;
    m_objectivesText->m_text = 0;
    m_statesText->m_text = 0;
    g_LineHeight = FontOf(m_objectivesText)->m_height;
}

// FUNCTION: SH3 0x00476810
int CPageMissionOrder::Message(int msg, unsigned int a, unsigned int b)
{
    if (msg == 0xaaaa0004) {            // BUTTON_RELEASED
        switch (a) {
        case 0x36000005:
            m_objectivesText->m_state = 0;
            m_statesText->m_state = 0;
            m_ordersText->m_state = 1;
            break;
        case 0x36000006:
            m_objectivesText->m_state = 1;
            m_statesText->m_state = 1;
            m_ordersText->m_state = 0;
            break;
        }
    }
    return MenuGroup::Message(msg, a, b);
}

// FUNCTION: SH3 0x004768b0
void CPageMissionOrder::ResetAlpha()
{
    m_ordersText->m_text = (char*)g_pGame->m_sim->m_7e4 + 0x4c;
    MenuPage::ResetAlpha();
    Show(true, 0.1f, true);
    m_state = 1;
    m_objectivesText->m_state = 1;
    m_statesText->m_state = 1;
    m_ordersText->m_state = 0;
    SendGameMessage(0x3f000000, 0xaaaa1001, 8, 0xff, 0);
}

// FUNCTION: SH3 0x00476940
void CPageMissionOrder::Refresh()
{
    MenuPage::Refresh();
    m_ordersText->m_text = 0;
    Show(false, 0.1f, true);
    m_state = 0;
}

// FUNCTION: SH3 0x00476980
void CPageMissionOrder::Action(float dt)
{
    if (m_state == 1)
        MenuPage::Action(dt);
}

// FUNCTION: SH3 0x004769a0 CPageMissionOrder::`scalar deleting destructor'
inline CPageMissionOrder::~CPageMissionOrder() {}
// ---- SimData.dll (jump thunks, not dllimport).
void GetDateTimeFromSystemTime(_SYSTEMTIME* st, long* date, long* time);
char* FormatDateTime(long date, long time);

// FUNCTION: SH3 0x004769e0
// Adds the "orders received" entry (string 0x1077) to the mission log (CGameSim::m_7ec + 0x27e8)
// when crew slot 2 is filled.  Called from Mission (0x4bbbe3).
void AddOrdersLogEntry(CGameSim* sim)
{ MO_Late();   // FITTED (no code)
    long date, time;
    if (sim->m_career->IsCrewSlotFilled(2)) {
        GetDateTimeFromSystemTime((_SYSTEMTIME*)sim->m_time, &date, &time);
        ((CLogbook*)((char*)sim->m_7ec + 0x27e8))->AddEntry(
            (CLogEntry*)new CLogText(MenuStr(0x1077), FormatDateTime(date, time), 2, date, time, 0));
    }
}

// MenuFont's virtuals as the mission order page uses them: slot 2 DrawText (menucontrols.h's
// MenuFontMetrics view), slot 4 the height of a text line at a scale.
class MenuFontMO {
public:
    virtual ~MenuFontMO();
    virtual void _v1();
    virtual int DrawText(sCamera* cam, float x, float y, float w, float h, char* text,
                          unsigned short format, unsigned int color, float sx, float sy,
                          int a, int* totalLines, int* visibleLines, int firstLine);
    virtual void _v3();
    virtual int GetLineHeight(float scale);
};
#define FontMO(item) ((MenuFontMO*)(item)->m_font)
// The mission state (CGameSim::m_7ec, Mission) with the fields the orders page reads.
struct SMissionStateMO {
    char _pad_00[0x31];
    bool m_31;                  // +0x31  first order done
    bool m_32;                  // +0x32  second order done
    char _pad_33[0x64 - 0x33];
    int m_64;                   // +0x64  orders grid / patrol area (0: no orders)
};
#define MissionMO() ((SMissionStateMO*)g_pGame->m_sim->m_7ec)
// The mission objectives (CGameSim::m_7e4, Mission).
struct SObjectiveMO {
    char _pad_00[0x14];
    char* m_text;               // +0x14
    char _pad_18[4];
    int m_type;                 // +0x1c  0: objective, 1: shown with the states
    int m_state;                // +0x20  index in g_ObjectiveColors, string 0x107c + state
};
struct SObjectivesMO {
    char _pad_00[0x27f0];
    SObjectiveMO** m_items;     // +0x27f0
    int m_count;                // +0x27f4
};
#define ObjectivesMO() ((SObjectivesMO*)g_pGame->m_sim->m_7e4)
extern unsigned int g_ObjectiveColors[3];                   // 0x53cbd0  per state (.data)

// FUNCTION: SH3 0x00476a80 -- the state rows read y1, not y2 (original; y2 is fetched but unused)
// Draws the patrol orders (strings 0x1072, 0x1074, 0x1075) and whether they are done.
int CPageMissionOrder::DrawOrders(int line, void* cam)
{ MO_Late();   // FITTED (no code)
    char text[0x1000];
    int n1 = 1;
    int n2 = 1;
    float x1, y1, x2, y2;
    m_objectivesText->GetAbsPos(&x1, &y1);
    m_statesText->GetAbsPos(&x2, &y2);
    if (MissionMO()->m_64 == 0)
        return line;
    char* s = MenuStr(0x1072);
    FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
        y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
        m_objectivesText->m_w, m_objectivesText->m_h, s, (unsigned short)m_objectivesText->m_format,
        0xff, 1.0f, 1.0f, 0, &n1, 0, 0);
    line += n1;
    s = MenuStr(0x1074);
    STAB_DO(char* g_ = (char*)MissionMO()->m_64; StabFmtCut(text, sizeof(text), s, "s", StabSLen(g_), g_)) STAB_ORIG(sprintf(text, s, MissionMO()->m_64))   // UI-12 (m_64 is the grid's name, MisEvTrigObj.h m_pszGrid: the stock 0x1074 takes it with %s)
    int done = MissionMO()->m_31 != 0;
    FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
        y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
        m_objectivesText->m_w, m_objectivesText->m_h, text, (unsigned short)m_objectivesText->m_format,
        g_ObjectiveColors[done], 1.0f, 1.0f, 0, &n1, 0, 0);
    FontMO(m_statesText)->DrawText((sCamera*)cam, x2,
        y1 - (float)((FontMO(m_statesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
        m_statesText->m_w, m_statesText->m_h,
        MenuStr(done + 0x107c), (unsigned short)m_statesText->m_format,
        g_ObjectiveColors[done], 1.0f, 1.0f, 0, &n2, 0, 0);
    line += n2 > n1 ? n2 : n1;
    s = MenuStr(0x1075);
    STAB_DO(char* g_ = (char*)MissionMO()->m_64; StabFmtCut(text, sizeof(text), s, "sd", StabSLen(g_), g_, 24)) STAB_ORIG(sprintf(text, s, MissionMO()->m_64, 24))   // UI-12
    done = MissionMO()->m_32 != 0;
    FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
        y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
        m_objectivesText->m_w, m_objectivesText->m_h, text, (unsigned short)m_objectivesText->m_format,
        g_ObjectiveColors[done], 1.0f, 1.0f, 0, &n1, 0, 0);
    FontMO(m_statesText)->DrawText((sCamera*)cam, x2,
        y1 - (float)((FontMO(m_statesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
        m_statesText->m_w, m_statesText->m_h,
        MenuStr(done + 0x107c), (unsigned short)m_statesText->m_format,
        g_ObjectiveColors[done], 1.0f, 1.0f, 0, &n2, 0, 0);
    return (n2 > n1 ? n2 : n1) + line;
}

// FUNCTION: SH3 0x00476ea0
// Draws the objectives of type 0 under the header string 0x1072, with their states. The states column uses y1, not y2 (original: y2 is fetched but never read; this decides the frame order x2 < y2).
int CPageMissionOrder::DrawObjectives(int line, void* cam)
{ MO_Late();   // FITTED (no code)
    int n1 = 1;
    int n2 = 1;
    bool header = false;
    float x2, y2, x1, y1;
    m_statesText->GetAbsPos(&x2, &y2);
    m_objectivesText->GetAbsPos(&x1, &y1);
    for (int i = 0; i < ObjectivesMO()->m_count; i++) {
        SObjectiveMO* o = ObjectivesMO()->m_items[i];
        if (o->m_type != 0)
            continue;
        if (!header) {
            header = true;
            char* s = MenuStr(0x1072);
            FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
                y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
                m_objectivesText->m_w, m_objectivesText->m_h, s, (unsigned short)m_objectivesText->m_format,
                0xff, 1.0f, 1.0f, 0, &n1, 0, 0);
            line += n1;
        }
        FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
            y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
            m_objectivesText->m_w, m_objectivesText->m_h, o->m_text, (unsigned short)m_objectivesText->m_format,
            g_ObjectiveColors[o->m_state], 1.0f, 1.0f, 0, &n1, 0, 0);
        char* s = MenuStr(o->m_state + 0x107c);
        FontMO(m_statesText)->DrawText((sCamera*)cam, x2,
            y1 - (float)((FontMO(m_statesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
            m_statesText->m_w, m_statesText->m_h, s, (unsigned short)m_statesText->m_format,
            g_ObjectiveColors[o->m_state], 1.0f, 1.0f, 0, &n2, 0, 0);
        line += n2 > n1 ? n2 : n1;
    }
    return line;
}

// FUNCTION: SH3 0x00477140
// Draws the objectives of type 1 under the header string 0x1073, with their states. The states column uses y1 (as DrawObjectives).
int CPageMissionOrder::DrawObjectiveStates(int line, void* cam)
{ MO_Late();   // FITTED (no code)
    int n1 = 1;
    int n2 = 1;
    bool header = false;
    float x2, y2, x1, y1;
    m_statesText->GetAbsPos(&x2, &y2);
    m_objectivesText->GetAbsPos(&x1, &y1);
    for (int i = 0; i < ObjectivesMO()->m_count; i++) {
        SObjectiveMO* o = ObjectivesMO()->m_items[i];
        if (o->m_type != 1)
            continue;
        if (!header) {
            header = true;
            char* s = MenuStr(0x1073);
            FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
                y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
                m_objectivesText->m_w, m_objectivesText->m_h, s, (unsigned short)m_objectivesText->m_format,
                0xff, 1.0f, 1.0f, 0, &n1, 0, 0);
            line += n1;
        }
        FontMO(m_objectivesText)->DrawText((sCamera*)cam, x1,
            y1 - (float)((FontMO(m_objectivesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
            m_objectivesText->m_w, m_objectivesText->m_h, o->m_text, (unsigned short)m_objectivesText->m_format,
            g_ObjectiveColors[o->m_state], 1.0f, 1.0f, 0, &n1, 0, 0);
        char* s = MenuStr(o->m_state + 0x107c);
        FontMO(m_statesText)->DrawText((sCamera*)cam, x2,
            y1 - (float)((FontMO(m_statesText)->GetLineHeight(1.0f) + g_LineHeight) * line),
            m_statesText->m_w, m_statesText->m_h, s, (unsigned short)m_statesText->m_format,
            g_ObjectiveColors[o->m_state], 1.0f, 1.0f, 0, &n2, 0, 0);
        line += n2 > n1 ? n2 : n1;
    }
    return line;
}

// FUNCTION: SH3 0x004773e0
void CPageMissionOrder::DrawPage(void* cam)
{
    if (!m_objectivesText || m_objectivesText->m_state != 1 || !m_statesText || m_statesText->m_state != 1)
        return;
    if (*(int*)((char*)g_pGame->m_sim->m_7e4 + 0x27f4)) {
        int line = DrawObjectives(0, cam);
        DrawObjectiveStates(line + 1, cam);
    } else
        DrawOrders(0, cam);
}

// FUNCTION: SH3 0x00477460
void CPageMissionOrder::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawPage(cam);
    }
}

// ICF-folded into 0x477500 (annotated in PageRadioMessages.cpp).
void CPageMissionOrder::Back()
{
    MenuPage::Back();
} inline void MO_Late() {}   // FITTED, see line 9
