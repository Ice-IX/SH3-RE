// MapTools.cpp -- sh3.exe 0x4a9d20-0x4ad4ff (TU boundaries: Menu/TU_MAP.md): the sub type
// names, the save-date record and the navigation map tools (MapTools.h).  Split from NavMap:
// NavMap calls CMapTools::IsActive (0x4aad90, `return m_cur != -1`) out of line at 0x4a4da9,
// which /Ob2 would inline within one TU; .rdata from 0x529408, .bss 0x554530.
// Image: sh3.exe.  All functions have complete bodies (MenuStub.h is still included, unused).
// Map coordinates are world metres (CEarthCoords x east, z north); the map view passes `off' and
// `scale' (pixels = scale * world + off) and the grid step `size' (metres) to the tools' Draw.
// Distances are drawn in km (value * 0.001) and use the engine's fast square-root bit trick
// (`(bits >> 1) + 0x1fbc4b00'), so they are approximate.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "TVector.h"
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I
#include "../SimData/SimData.h"
#include "MenuStub.h"
using namespace MsgNet;

#include "MapTools.h"

// A date record written next to a career save (PageSaveInGame).
#include "SaveDate.h"
static const float s_fArcStep = 0.08726646f; static const char s_szMapExt[] = "map"; static const char s_szSep[] = ",";   // .rdata 0x529464: 5 degrees (unread: DrawCircle / DrawArcLine get it as an immediate), "map" 0x529468, "," 0x52946c (Save / Load and the label code read these)
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#define CP_TYCHO_RHOMB(step)                step
#define CP_TYCHO_MARK_SIZE(w, h)
#endif
#include "../Stability/Stability.h"
#include "../Stability/StabFile.h"      // A3-FIX-01: the save set (StabSaveSetUsesTmp)
#include "../sh3commands/StabFmt.h"
#if _MSC_VER >= 1900
#include "../SH3/Crt71Fmt.h"           // MSVCR71's %.2f for the saved map tools (CMapPoint::ToString)
#endif
STAB_SWITCH(MissionBoatPreselect, 1)   // UI-39
STAB_SWITCH(FixSaveKeepsCourse, 1)     // A3-G2-13 (+V-03)
STAB_SWITCH(FixMapToolsNameRead, 1)    // TD-09
bool g_stabMapToolsRefused;            // TD-09: CMapTools::Serialize refused the last name it read (a global: the tests name it)
STAB_SWITCH(CheckBrokenFiles, 1)       // BROKEN-FILES: a save date out of range is refused (SSaveDate::Load)
#include "../Stability/StabLog.h"      // BROKEN-FILES
#include "SubTypeList.h"                // CSubTypeList
int g_mapToolCount;                    // 0x554530 point label counter ("Mark %d")

// The MessageNet stream helpers (SH3/Pages/NetStream.h; WriteString 0x409660 and ReadString
// 0x4096f0 are the copies of NetSettings.cpp).
#include "../SH3/Pages/NetStream.h"

// menubase/menuruntime.h
#include "menuruntime.h"   // CMenuStrings, g_MenuStrings 0x566058
bool SendCommand(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);              // 0x50fa20 (sh3commands)
// SH3/Pages/MenuUtils.h (MenuUtils.cpp)
void DrawLine(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color);            // 0x446820
void DrawCrossMark(sCamera* cam, float x, float y, float size, unsigned int color, bool diagonal);   // 0x446870
void DrawFlag(sCamera* cam, float x, float y, float w, float h, unsigned int color);                // 0x446a60
void DrawCircle(sCamera* cam, float x, float y, float r, unsigned int color, float step);           // 0x446b90
void DrawArrow(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color, float size); // 0x448680
void DrawDiamond(sCamera* cam, float x, float y, float size, unsigned int color);                   // 0x446af0
void DrawLabel(sCamera* cam, char* text, float x, float y, unsigned int color, unsigned int flags);  // 0x4487b0
void DrawValue(sCamera* cam, float value, float x, float y, unsigned int color, unsigned int flags,
               char* suffix, int precision);                                // 0x448830
void DrawClock(sCamera* cam, int seconds, float x, float y, unsigned int color, unsigned int flags); // 0x448900
// sh3commands (SH3Commands.cpp)
#include "../sh3commands/SH3Commands.h"   // SH3Commands

// The player's contact (its position report and, through the selection holder, the mission unit).
#include "../Mission/MisContacts.h"

#include "../game/SubAmmoCfg.h"         // SSubAmmoCfg, g_subAmmoCfg (m_year)
sAutoList** GetListTail(sAutoList** pp);                        // 0x4b7950 (Mission/Logging.cpp)

// The list control the sub types are shown in (menucontrols.h MenuItem; slots 39/41/43).
class CSubTypeListCtl {
public:
    virtual void _v00(); virtual void _v01(); virtual void _v02(); virtual void _v03();
    virtual void _v04(); virtual void _v05(); virtual void _v06(); virtual void _v07();
    virtual void _v08(); virtual void _v09(); virtual void _v10(); virtual void _v11();
    virtual void _v12(); virtual void _v13(); virtual void _v14(); virtual void _v15();
    virtual void _v16(); virtual void _v17(); virtual void _v18(); virtual void _v19();
    virtual void _v20(); virtual void _v21(); virtual void _v22(); virtual void _v23();
    virtual void _v24(); virtual void _v25(); virtual void _v26(); virtual void _v27();
    virtual void _v28(); virtual void _v29(); virtual void _v30(); virtual void _v31();
    virtual void _v32(); virtual void _v33(); virtual void _v34(); virtual void _v35();
    virtual void _v36(); virtual void _v37(); virtual void _v38();
    virtual void AddString(char* text);                         // 39 (0x9c)
    virtual void _v40();
    virtual void Clear();                                       // 41 (0xa4)
    virtual void _v42();
    virtual void SetSelection(int i);                           // 43 (0xac)
};

// (CSubTypeItem: SubTypeList.h)
// The sub types for the boat selection (PageNetSession's and PageSingleMission's lists, "Attach"): one entry per
// type and year up to 1945; the player's boat is selected.  The 11 types (IIA .. XXI) and their
// first year (Year0 of the boat configuration g_subAmmoCfg) give "VIIC (1941)"-style entries; the
// player's boat is recognised by its class name "SSType<type>" and the mission's start year.

// FUNCTION: SH3 0x004a9d20
//   = CSubTypeItem::`scalar deleting destructor'

// FUNCTION: SH3 0x004a9d50
void CSubTypeList::Fill(CSubTypeListCtl* list, CMission* mission)
{
    CUnit* unit;
    int year;
    if (mission) {
        unit = mission->FindPlayerUnit();
        year = mission->m_nStartYear;
    } else {
        unit = 0;
        year = 1939;
    }
    int index = 0;
    list->Clear();
    while (m_head)
        delete m_head;
    m_count = 0;
    int types[11] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    char names[11][20] = { "IIA", "IID", "VIIB", "VIIC", "VIIC/41", "VIIC/42", "IXB", "IXC",
                           "IXC/40", "IXD2", "XXI" };
    for (int j = 0; j < 11; j++) {
        int n = 1946 - g_subAmmoCfg[types[j]].m_year[0];
        // (the year is g_subAmmoCfg[types[j]].m_year[0] at each use below; keeps the line numbering)
        size_t baseLen = strlen(names[j]);   // UI-39: the type name's own length
        for (int k = 0; k < n; k++) {
            sprintf(names[j] + strlen(names[j]), " (%d)", g_subAmmoCfg[types[j]].m_year[0] + k);
            list->AddString(names[j]);
            if (STAB_FIX(MissionBoatPreselect))   // UI-39 (B, MissionBoatPreselect): cut back to the type name (the
                names[j][baseLen] = 0;            // fixed 4 / 7 left a space after IIA, IID, IXB, IXC, XXI and IXC/40)
            else
            if (j == 4 || j == 5 || j == 8)
                names[j][7] = 0;
            else
                names[j][4] = 0;
            CSubTypeItem* item = new CSubTypeItem(types[j], g_subAmmoCfg[types[j]].m_year[0] + k,
                                                  unit ? unit->m_pszName : "");
            item->Link(GetListTail((sAutoList**)&m_head));
            m_count++;
            char cls[20];
            sprintf(cls, "SSType%s", names[j]);
            // UI-39 (B, MissionBoatPreselect): the whole class name must match ("SSTypeVIIC" is a prefix of
            // "SSTypeVIIC/41" and "SSTypeVIIC/42", and the last match won)
            bool match = unit && (STAB_FIX(MissionBoatPreselect) ? unit->m_pszClass && !_stricmp(unit->m_pszClass, cls)
                                                                 : !strncmp(unit->m_pszClass, cls, strlen(unit->m_pszClass)));
            if (match && k == year - g_subAmmoCfg[types[j]].m_year[0])
                list->SetSelection(index);
            index++;
        }
    }
}

// FUNCTION: SH3 0x004aa220
SSaveDate::SSaveDate()
{
    m_year = m_month = m_day = m_hour = m_minute = 0;
}
SSaveDate::~SSaveDate() {}   // the empty out-of-line destructor PageSaveInGame / PageReplay call (sh3.exe: folded into the empty `ret' 0x4c4d80)
// The record is five raw ints: year, month, day, hour, minute.
// FUNCTION: SH3 0x004aa240
bool SSaveDate::Read(FILE* f)
{
    if (fread(&m_year, sizeof(int), 1, f) != 1)
        return false;
    if (fread(&m_month, sizeof(int), 1, f) != 1)
        return false;
    if (fread(&m_day, sizeof(int), 1, f) != 1)
        return false;
    if (fread(&m_hour, sizeof(int), 1, f) != 1)
        return false;
    if (fread(&m_minute, sizeof(int), 1, f) != 1)
        return false;
    return true;
}

// FUNCTION: SH3 0x004aa2c0
bool SSaveDate::Write(FILE* f)
{
    if (fwrite(&m_year, sizeof(int), 1, f) != 1)
        return false;
    if (fwrite(&m_month, sizeof(int), 1, f) != 1)
        return false;
    if (fwrite(&m_day, sizeof(int), 1, f) != 1)
        return false;
    if (fwrite(&m_hour, sizeof(int), 1, f) != 1)
        return false;
    if (fwrite(&m_minute, sizeof(int), 1, f) != 1)
        return false;
    return true;
}

// BROKEN-FILES ([Stability] CheckBrokenFiles, docs/stability/GAMEPLAY_FIXES.md): the five values of a save date must
// be a date and a time: a four-digit year, month 1-12, a day of that month (29 February in leap years), hour 0-23,
// minute 0-59.  1.4b takes any value (month 13, hour 25: the career's start date is set from them).
static bool StabSaveDateOk(const SSaveDate* d, const char* file)
{
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    const char* what = 0;
    if (d->m_year < 1000 || d->m_year > 9999)
        what = "the year";
    else if (d->m_month < 1 || d->m_month > 12)
        what = "the month";
    else {
        int leap = (d->m_year % 4 == 0 && d->m_year % 100 != 0) || d->m_year % 400 == 0;
        if (d->m_day < 1 || d->m_day > kDays[d->m_month - 1] + (d->m_month == 2 ? leap : 0))
            what = "the day";
        else if (d->m_hour < 0 || d->m_hour > 23)
            what = "the hour";
        else if (d->m_minute < 0 || d->m_minute > 59)
            what = "the minute";
    }
    if (!what)
        return true;
    StabBrokenFileLog(file, "%s is out of range (year %d, month %d, day %d, hour %d, minute %d); not loaded (the "
                      "game's handling of an unreadable date file)", what, d->m_year, d->m_month, d->m_day, d->m_hour,
                      d->m_minute);
    return false;
}

// FUNCTION: SH3 0x004aa340
bool SSaveDate::Load(const char* file)
{
    FILE* f = fopen(file, "rb");
    if (!f)
        return false;
    bool r = Read(f);
    fclose(f);
    if (r && STAB_FIX(CheckBrokenFiles) && !StabSaveDateOk(this, file))   // BROKEN-FILES
        r = false;
    return r;
}

// FUNCTION: SH3 0x004aa390
bool SSaveDate::Save(const char* file)
{
    FILE* f = fopen(file, "wb");
    if (!f)
        return false;
    bool r = Write(f);
    fclose(f);
    return r;
}

// A point that refers to coordinates owned elsewhere (e.g. the player's position, a unit's waypoint).
// FUNCTION: SH3 0x004aa3e0
CMapPoint::CMapPoint(sAutoList** list, CEarthCoords* obj) : sAutoList(list)
{
    m_obj = obj;
    m_bShared = true;
}

// FUNCTION: SH3 0x004aa410
CMapPoint::~CMapPoint()
{
    if (!m_bShared && m_obj)
        delete m_obj;
}

// FUNCTION: SH3 0x004aa440
void CMapTool::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
}

// FUNCTION: SH3 0x004aa450
bool CMapTool::HasHover()
{
    return m_hover != 0;
}

// The base behaviour: a click grabs the hovered point (Activate), OnMove drags it, OnClick deletes the
// grabbed point, Hide deletes all points, Highlight / Deactivate switch between the active (dark) and
// idle (grey, translucent) colour.
// FUNCTION: SH3 0x004aa460
bool CMapTool::Activate()
{
    m_drag = m_hover;
    return m_drag != 0;
}

// FUNCTION: SH3 0x004aa470
bool CMapTool::ActivateFirst()
{
    m_drag = m_points;
    return m_drag != 0;
}

// FUNCTION: SH3 0x004aa480
bool CMapTool::OnClick()
{
    m_hover = 0;
    if (!m_drag)
        return false;
    delete m_drag;
    m_drag = 0;
    return true;
}

// FUNCTION: SH3 0x004aa4b0
bool CMapTool::Hide()
{
    bool r = m_points != 0;
    m_drag = 0;
    m_hover = 0;
    while (m_points)
        delete m_points;
    return r;
}

// A3-G2-01: Shift+Delete (CNavMapView::Action -> CMapTools::HideTools) on an unfinished ruler / range / angle
// freed every point but left m_pending (and the angle's m_placed) on the freed first point: the next Draw made it m_drag
// again and OnMove wrote through it (range: a NULL read of m_points).  The overrides forget the pending point as
// Deactivate / OnClick do.  With the fixes off they are CMapTool::Hide, the original's slot.
bool CMapRuler::Hide()
{
    STAB_DO(m_pending = 0)
    return CMapTool::Hide();
}

bool CMapRange::Hide()
{
    STAB_DO(m_pending = 0)
    return CMapTool::Hide();
}

bool CMapAngle::Hide()
{
    STAB_DO(m_pending = 0; m_placed = 0)
    return CMapTool::Hide();
}

// FUNCTION: SH3 0x004aa4f0
bool CMapTool::OnMove(double x, double y)
{
    if (!m_drag)
        return false;
    m_drag->m_obj->m_dX = x;
    m_drag->m_obj->m_dZ = y;
    return true;
}

// FUNCTION: SH3 0x004aa520
void CMapTool::Highlight()
{
    m_color = CP_TYCHO(toolHighlightColor, 0x333333dd);
    m_drag = 0;
    m_hover = 0;
}

// FUNCTION: SH3 0x004aa530
void CMapTool::Deactivate()
{
    m_color = CP_TYCHO(toolDrawnColors[0], 0x55555588);
    m_drag = 0;
    m_hover = 0;
}

// .map file format: one section per tool (its name), PointsNb and Pt0..PtN-1 = "x,z,y" (marks add
// ",label").
// FUNCTION: SH3 0x004aa540
void CMapTool::Load(CIniFile* ini)
{
    int n = ini->GetPrivateProfileInt(m_name, "PointsNb", 0); STAB_DO(if (StabIEq(m_name, "Ruler") || StabIEq(m_name, "Range")) n &= ~1)   // UI-21: the ruler and range points come in pairs
    for (int i = 0; i < n; i++) {
        char key[0x20];
        sprintf(key, "Pt%d", i);
        AddPoint(ini->GetPrivateProfileStringPtr(m_name, key, ""));
    }
}

// FUNCTION: SH3 0x004aa5c0
CMapMark::CMapMark(const char* name) : CMapTool(name)
{ CP_TYCHO_MARK_SIZE(m_markW, m_markH)
}

// The mark counter restarts with the tool (labels "Mark 1", "Mark 2" ... from string 0x8ce).
// FUNCTION: SH3 0x004aa610
CMapMark::~CMapMark()
{
    g_mapToolCount = 0;
}

// Each mark: a diagonal cross and its label; hovered / grabbed marks in red.  The hover box is
// m_markW x m_markH pixels around the point.
// FUNCTION: SH3 0x004aa650
void CMapMark::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
    if (m_hidden)
        return;
    if (!active)
        m_drag = 0;
    m_hover = 0;
    for (CMapPoint* p = m_points; p; p = (CMapPoint*)p->next) {
        float sx = (float)(scale[0] * p->m_obj->m_dX + off[0]);
        float sy = (float)(scale[1] * p->m_obj->m_dZ + off[1]);
        if (active && sx - m_markW <= x && sx + m_markW >= x && sy - m_markH <= y && sy + m_markH >= y)
            m_hover = p;
        unsigned int color = p == m_hover || p == m_drag ? CP_TYCHO(toolDrawColors[0], 0x881111fe) : m_color;
        DrawCrossMark(cam, sx, sy, m_markW, color, true);
        DrawLabel(cam, ((CMapLabelPoint*)p)->m_label, sx, sy - m_markH, color, 1);
    }
}

// FUNCTION: SH3 0x004aa760
CMapRuler::CMapRuler(const char* name) : CMapTool(name)
{
    m_markW = CP_TYCHO(toolMarkSizes[1], 5.0f);
    m_markH = CP_TYCHO(toolMarkSizes[1], 5.0f);
    m_pending = 0;
}

// FUNCTION: SH3 0x004aa7b0
CMapRange::CMapRange(const char* name) : CMapTool(name)
{
    m_markW = CP_TYCHO(toolMarkSizes[2], 5.0f);
    m_markH = CP_TYCHO(toolMarkSizes[2], 5.0f);
    m_pending = 0;
}

// Ruler / range: points come in pairs (one line each); clicking a point deletes its whole pair.
// FUNCTION: SH3 0x004aa800
//   Finds the point pair being dragged and deletes it.
bool CMapRuler::OnClick()
{
    m_hover = 0;
    if (!m_drag)
        return false;
    CMapPoint* a = m_points;
    CMapPoint* b;
    while ((b = (CMapPoint*)a->next) != 0 && a != m_drag && b != m_drag)
        a = (CMapPoint*)b->next;
    if (a && b) {
        delete a;
        delete b;
    }
    m_drag = 0;
    m_pending = 0;
    return true;
}

// Range: dragging the centre moves the whole circle (the end point follows), dragging the end changes the radius.
// FUNCTION: SH3 0x004aa860
//   (finds the dragged point pair, then moves it)
bool CMapRange::OnMove(double x, double y)
{
    if (!m_drag)
        return false;
    CMapPoint* a = m_points;
    CMapPoint* b;

    while ((b = (CMapPoint*)a->next) != 0 && a != m_drag && b != m_drag) {
        a = (CMapPoint*)b->next;

    }
    if (m_drag == a && b) {
        b->m_obj->m_dX += x - m_drag->m_obj->m_dX;
        b->m_obj->m_dZ += y - m_drag->m_obj->m_dZ;
    }
    m_drag->m_obj->m_dX = x;
    m_drag->m_obj->m_dZ = y;
    return true;
}

// FUNCTION: SH3 0x004aa8e0
void CMapRuler::Deactivate()
{
    m_color = CP_TYCHO(toolDrawnColors[1], 0x55555588);
    m_drag = 0;
    m_hover = 0;
    m_pending = 0;
}

// FUNCTION: SH3 0x004aa900
bool CMapRuler::IsBusy()
{
    return m_pending != 0;
}

// FUNCTION: SH3 0x004aa910
CMapAngle::CMapAngle(const char* name) : CMapTool(name)
{
    m_markW = CP_TYCHO(toolMarkSizes[3], 12.0f);
    m_markH = CP_TYCHO(toolMarkSizes[3], 12.0f);
    m_pending = 0;
    m_placed = 0;
}

// Angle: points come in triples (arm end, vertex, arm end); clicking a point deletes its triple.
// FUNCTION: SH3 0x004aa970
//   (the found point is deleted after the loop (null check kept); the !c exit skips it)
bool CMapAngle::OnClick()
{
    m_hover = 0;
    if (!m_drag)
        return false;
    CMapPoint* a = m_points;
    CMapPoint* b;
    CMapPoint* c;
    while (a) {
        b = (CMapPoint*)a->next;
        c = b ? (CMapPoint*)b->next : 0;
        if (a == m_drag || b == m_drag || c == m_drag)
            break;
        if (!c)
            goto del;
        a = (CMapPoint*)c->next;
    }
    delete a;
del:
    delete b;
    delete c;
    m_pending = 0;
    m_drag = 0;
    m_placed = 0;
    return true;
}

// FUNCTION: SH3 0x004aaa00
void CMapAngle::Deactivate()
{
    m_color = CP_TYCHO(toolDrawnColors[2], 0x55555588);
    m_drag = 0;
    m_hover = 0;
    m_pending = 0;
    m_placed = 0;
}

// FUNCTION: SH3 0x004aaa20
bool CMapAngle::IsBusy()
{
    return m_placed != 0;
}

// Cancel = delete the unfinished line (the point still following the mouse).
// FUNCTION: SH3 0x004aaa30
void CMapRuler::Cancel()
{
    m_drag = m_pending;
    OnClick();
}

// CMapRange's members shared with the ruler (folded by /OPT:ICF with 0x4aa800, 0x4aa8e0,
// 0x4aa900, 0x4aaa30).
//   The destructors of the ruler, range and angle tools are empty out-of-line functions (the three vftables' slot 0
//   is CMapTool's scalar deleting destructor 0x4abb40).
CMapRuler::~CMapRuler() {}
CMapRange::~CMapRange() {}
CMapAngle::~CMapAngle() {}

//   OnClick: the body of CMapRuler::OnClick (keep the two in step: the vftable slot is 0x4aa800).
bool CMapRange::OnClick()
{
    m_hover = 0;
    if (!m_drag)
        return false;
    CMapPoint* a = m_points;
    CMapPoint* b;
    if ((b = (CMapPoint*)a->next) != 0 && a != m_drag && b != m_drag) {
        a = (CMapPoint*)b->next;
        bool more = true;
        while (more) {
            if ((b = (CMapPoint*)a->next) != 0 && a != m_drag && b != m_drag)
                a = (CMapPoint*)b->next;
            else
                more = false;
        }
    }
    if (a && b) {
        delete a;
        delete b;
    }
    m_drag = 0;
    m_pending = 0;
    return true;
}

void CMapRange::Deactivate()
{
    m_color = CP_TYCHO(toolDrawnColors[1], 0x55555588);
    m_drag = 0;
    m_hover = 0;
    m_pending = 0;
}

bool CMapRange::IsBusy()
{
    return m_pending != 0;
}

void CMapRange::Cancel()
{
    m_drag = m_pending;
    OnClick();
}

void CMapAngle::Cancel()
{
    m_drag = m_pending;
    OnClick();
}

// FUNCTION: SH3 0x004aaa40
//   = SWaypointPattern::SWaypointPattern (MapTools.h; out of line for the new[] iterator)

// Where a new point goes: after the grabbed point (dropping the points behind it unless `keep'),
// else at the end of the list.
// FUNCTION: SH3 0x004aaa60
sAutoList** CMapTool::GetInsertPos(bool keep)
{
    if (m_drag) {
        if (!keep) {
            CMapPoint* p;
            while ((p = (CMapPoint*)m_drag->next) != 0) {
                p->m_bShared = false;
                delete p;
            }
        }
        return &m_drag->next;
    }
    return GetTail();
}

// Leaving the waypoint tool with the boat's own position grabbed and a course plotted sends
// CMD_Return_to_course (0xb4).
// FUNCTION: SH3 0x004aaac0
void CMapWaypoint::Deactivate()
{
    if (m_points && m_points->next && m_drag == m_points)
        SendCommand(0xb4, 0, 0, 0);
    m_color = CP_TYCHO(toolDrawnColors[3], 0x55555588);
    m_drag = 0;
    m_hover = 0;
}

// The loaded points replace the unit's course at the next Attach; the first one (the boat position
// at save time) is dropped.
// FUNCTION: SH3 0x004aab00
void CMapWaypoint::Load(CIniFile* ini)
{
    STAB_DO(while (m_points) delete m_points) m_attached = false;   // UI-22: the loaded points replace any (shared) points, never appended to them
    m_mapNewer = true;
    CMapTool::Load(ini);
    delete m_points;
}

// FUNCTION: SH3 0x004aab30
CMapTools::~CMapTools()
{
    for (int i = 0; i < MAP_TOOL_COUNT; i++)
        if (m_tools[i])
            delete m_tools[i];
    GetDefaultIDManager()->ReleaseID(m_id);
}

// FUNCTION: SH3 0x004aab90
unsigned short CMapTools::GetObjectType()
{
    return 0x342;
}

// FUNCTION: SH3 0x004aaba0
SIDNet& CMapTools::GetID()
{
    return m_id;
}

// Draws every tool; the current one (or all of them in mode 6) reacts to the mouse.
// FUNCTION: SH3 0x004aabb0
void CMapTools::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size)
{
    int i = 0;
    if (m_tools) {

        while (i < MAP_TOOL_COUNT) {
            if (m_tools[i])
                m_tools[i]->Draw(cam, x, y, off, scale, size, i == m_cur || m_cur == 6);
            i++;

        }
    }
}

// Tool selection: mode 0 none, 1 toggle tool `tool', 2 next tool, 3 previous tool (cycling through
// the slots; -1 = no tool).  Tool slots: 0 Mark, 1 Ruler, 2 Range, 3 Angle, 4 Waypoint, 5 and 6 empty;
// index 6 is also used as "all tools" by HasHover / ActivateTool / Draw (an eraser-like mode, inferred).
// FUNCTION: SH3 0x004aac30
int CMapTools::SetTool(int mode, int tool)
{
    if (m_cur != -1 && m_tools[m_cur])
        m_tools[m_cur]->Deactivate();
    switch (mode) {
    case 2:
        while (++m_cur != MAP_TOOL_COUNT) {
            if (!m_tools[m_cur])
                goto done;
        }
        m_cur = -1;
        break;
    case 0:
        m_cur = -1;
        break;
    case 3:
        do {
            if (m_cur-- == -1)
                m_cur = MAP_TOOL_COUNT - 1;
            else if (m_cur == -1)
                break;
        } while (m_tools[m_cur]);
        break;
    case 1:
        m_cur = m_cur == tool ? -1 : tool;
        break;
    }
done:
    if (m_cur != -1 && m_tools[m_cur])
        m_tools[m_cur]->Highlight();
    return m_cur;
}

// Right click / escape on the map: cancel = drop the tool; otherwise an unfinished line or angle is
// deleted first (the tool stays), else the tool ends with its first point grabbed.
// FUNCTION: SH3 0x004aad00
//   (both EndTool calls use MapTools.h's inline)
bool CMapTools::Finish(bool cancel)
{
    if (m_cur == -1)
        return true;
    if (cancel) {
        EndTool();
        return true;
    }
    if (m_tools[m_cur]) {
        if (m_tools[m_cur]->IsBusy()) {
            m_tools[m_cur]->Cancel();
            return false;
        }
        m_tools[m_cur]->ActivateFirst();
    }
    EndTool();


    return false;
}

// FUNCTION: SH3 0x004aad90
bool CMapTools::IsActive()
{
    return m_cur != -1;
}

// FUNCTION: SH3 0x004aada0
bool CMapTools::AddPointAt(double x, double z, float y, bool a)
{
    if (m_cur != -1 && m_tools[m_cur]) {
        m_tools[m_cur]->m_drag = m_tools[m_cur]->NewPoint(x, z, y, a);
        return true;
    }
    return false;
}

// FUNCTION: SH3 0x004aadf0
bool CMapTools::HasHover()
{
    if (m_cur == -1)
        return false;
    if (m_cur != 6) {
        if (!m_tools[m_cur])
            return false;
        return m_tools[m_cur]->HasHover();
    }
    for (int i = 0; i < MAP_TOOL_COUNT; i++)
        if (m_tools[i] && m_tools[i]->HasHover())
            return true;
    return false;
}

// Mode 6: the first tool with a hovered point grabs it and then deletes that point or line
// (OnClick) -- or, with `click', all of that tool's points (Hide).
// FUNCTION: SH3 0x004aae50
bool CMapTools::ActivateTool(bool click)
{
    if (m_cur == -1)
        return false;
    if (m_cur != 6) {
        if (!m_tools[m_cur])
            return false;
        return m_tools[m_cur]->Activate();
    }
    for (int i = 0; i < MAP_TOOL_COUNT; i++) {
        if (m_tools[i] && m_tools[i]->m_hover) {
            m_tools[i]->Activate();
            if (click)
                return m_tools[i]->Hide();
            return m_tools[i]->OnClick();
        }
    }
    return false;
}

// FUNCTION: SH3 0x004aaed0
bool CMapTools::MoveTool(double x, double y)
{
    if (m_cur != -1 && m_tools[m_cur])
        return m_tools[m_cur]->OnMove(x, y);
    return false;
}

// FUNCTION: SH3 0x004aaf10
bool CMapTools::ClickTool()
{
    if (m_cur != -1 && m_tools[m_cur])
        return m_tools[m_cur]->OnClick();
    return false;
}

// FUNCTION: SH3 0x004aaf30
bool CMapTools::HideTools(bool current)
{
    bool r = false;
    if (current) {
        if (m_cur != -1 && m_tools[m_cur])
            return m_tools[m_cur]->Hide();
    } else {
        for (int i = 0; i < MAP_TOOL_COUNT; i++)
            if (m_tools[i])
                r |= m_tools[i]->Hide();
    }
    return r;
}

// FUNCTION: SH3 0x004aaf80
void CMapTools::CancelTool()
{
    if (m_cur != -1 && m_tools[m_cur]) {
        m_tools[m_cur]->Cancel();
        EndTool();


    }
}

// Erases the marks, rulers, ranges and angles (not the waypoints).
// FUNCTION: SH3 0x004aafc0
void CMapTools::Clear()
{
    if (m_cur != -1) EndTool();
    for (int i = 0; i < 4; i++)
        if (m_tools[i])
            m_tools[i]->Hide();
}

// FUNCTION: SH3 0x004ab010
CMapTool* CMapTools::GetTool(int i)
{
    if (m_tools)
        return m_tools[i];
    return 0;
}

// Saving a game: the message goes into the save (so loading replays OnReceive) and the points are
// written to "<path>/<save name>.map".
// FUNCTION: SH3 0x004ab030
int CMapTools::InstantSave(IMessenger* messenger, char const* const file, char const* const name)
{
    messenger->Post(this, 0, 0);
    Save(file, name, s_szMapExt);
    return 1;
}

// The tools' save file is reloaded when the message arrives.
// FUNCTION: SH3 0x004ab070
bool CMapTools::OnReceive(IMessenger* messenger)
{
    if (STAB_FIX(FixMapToolsNameRead) && g_stabMapToolsRefused) {     // TD-09: a refused name: the message loads nothing
        g_stabMapToolsRefused = false;
        return true;
    }
    Load(GetSaveLoadPath(), GetSaveLoadFile(), s_szMapExt);
    return true;
}

// FUNCTION: SH3 0x004ab0a0
void CMapTools::Save(const char* path, const char* file, const char* ext)
{
    char name[MAX_PATH + 8];
    // A3-FIX-01 (A): the .map belongs to the save set (StabFile.h): written as <file>.sh3tmp, which the commit in
    // Multiplayer.act's CPageModeC::Load (InstantSave's only caller) puts in place with the rest of the save or
    // not at all (written in place, a refused or failed save left the new marks next to the old .sav).  The
    // original deletes the old file first; when nothing is written after that, an empty temporary tells the commit
    // to remove the old file.  Off (or a path too long for the temporary names): the original.
    bool stabTmp = StabSaveSetUsesTmp(path, file) != 0;
    sprintf(name, stabTmp ? "%s/%s.%s" STAB_TMP_SUFFIX : "%s/%s.%s", path, file, ext);
    DeleteFileA(name);
    {
        CIniFile ini(name, false);
        for (int i = 0; i < MAP_TOOL_COUNT; i++)
            if (m_tools[i])
                m_tools[i]->Save(&ini);
        ini.SaveFile(false);
    }
    if (stabTmp && !StabFileExists(name)) {
        FILE* f = fopen(name, "wb");
        if (f)
            fclose(f);
    }
}

// FUNCTION: SH3 0x004ab140
void CMapTools::Load(const char* path, const char* file, const char* ext)
{
    char name[MAX_PATH];
    sprintf(name, "%s/%s.%s", path, file, ext);
    CIniFile ini(name, false);
    for (int i = 0; i < MAP_TOOL_COUNT; i++)
        if (m_tools[i])
            m_tools[i]->Load(&ini);
}

// FUNCTION: SH3 0x004ab1c0
//   = [thunk] CMapTools::`vector deleting destructor'`adjustor{4}' (IMessage vtable)

// FUNCTION: SH3 0x004ab1d0
//   = [thunk] CMapTools::`vector deleting destructor'`adjustor{36}' (ISaveLoad vtable)

// Wraps a map position around the globe: x into +-21 600 000 (period 43 200 000), z into
// +-10 800 000 (period 21 600 000): +-180 / +-90 degrees at the game's 120 000 m per degree.
// FUNCTION: SH3 0x004ab1e0
inline void CEarthCoords::NormalizeCoords()
{
    if (m_dX > 21600000.0)
        m_dX -= 43200000.0;
    if (m_dX < -21600000.0)
        m_dX += 43200000.0;
    if (m_dZ > 10800000.0)
        m_dZ -= 21600000.0;
    if (m_dZ < -10800000.0)
        m_dZ += 21600000.0;
}

// FUNCTION: SH3 0x004ab260
float CEarthCoords::FastDistanceTo(CEarthCoords& to)
{
    double dx = m_dX - to.m_dX;
    double dz = m_dZ - to.m_dZ;
    float dy = m_fY - to.m_fY;
    float d = (float)(dx * dx + dz * dz + dy * dy);
    *(unsigned int*)&d = (*(unsigned int*)&d >> 1) + 0x1fbc4b00;
    return d;
}

// FUNCTION: SH3 0x004ab2b0

CMapPoint::CMapPoint(sAutoList** list, double x, double z, float y) : sAutoList(list)
{
    m_obj = new CEarthCoords(x, z, y);
    m_bShared = false;
}

// FUNCTION: SH3 0x004ab320
//   = CMapPoint::`scalar deleting destructor' (~CMapPoint inlined: /Ob2)

// FUNCTION: SH3 0x004ab360  (text "x,z,y")
CMapPoint::CMapPoint(sAutoList** list, const char** text) : sAutoList(list)
{
    double x = atof(*text);
    while (**text && *(*text)++ != ',') ;
    double z = atof(*text);
    while (**text && *(*text)++ != ',') ;
    double y = atof(*text);
    while (**text && *(*text)++ != ',') ;
    m_obj = new CEarthCoords(x, z, (float)y);
    m_bShared = false;
}

// FUNCTION: SH3 0x004ab440
char* CMapPoint::ToString()
{
    char* buf = new char[0xa0];
#if _MSC_VER >= 1900   // VS2022: the map tools are saved as this text (Save): MSVCR71's %.2f, not the UCRT's (SH3/Crt71Fmt.h)
    char x[400], z[400], y[400];
    sprintf(buf, "%s%s%s%s%s", Crt71FormatFixed(x, m_obj->m_dX, 2), s_szSep, Crt71FormatFixed(z, m_obj->m_dZ, 2), s_szSep,
            Crt71FormatFixed(y, (double)m_obj->m_fY, 2));
#else
    sprintf(buf, "%.2f%s%.2f%s%.2f", m_obj->m_dX, s_szSep, m_obj->m_dZ, s_szSep, m_obj->m_fY);
#endif
    return buf;
}

// FUNCTION: SH3 0x004ab4a0
//   = CMapLabelPoint::`scalar deleting destructor'

// FUNCTION: SH3 0x004ab4c0
char* CMapLabelPoint::ToString()
{
    char* pos = CMapPoint::ToString();
    char* buf = new char[strlen(pos) + strlen(m_label) + 2];
    sprintf(buf, "%s%s%s", pos, s_szSep, m_label);
    delete pos;
    return buf;
}

// FUNCTION: SH3 0x004ab520
void CMapTool::Save(CIniFile* ini)
{
    int n = 0;
    CMapPoint* p; for (p = m_points; p; p = (CMapPoint*)p->next)   // p declared before the loop: VC7.1's for-scope, standard C++
        n++;
    ini->SetPrivateProfileInt(m_name, "PointsNb", n, 0);
    p = m_points;
    for (int i = 0; i < n; i++) {
        char key[0x20];
        sprintf(key, "Pt%d", i);
        char* text = p->ToString();
        ini->SetPrivateProfileString(m_name, key, text, 0);
        delete text;
        p = (CMapPoint*)p->next;
    }
}

// FUNCTION: SH3 0x004ab5d0
CMapPoint* CMapTool::NewPoint(double x, double z, float y, bool a)
{
    return new CMapPoint(GetTail(), x, z, y);
}

// FUNCTION: SH3 0x004ab630
CMapPoint* CMapTool::AddPoint(const char* text)
{
    return new CMapPoint(GetTail(), &text);
}

// FUNCTION: SH3 0x004ab680
//   = CMapMark::`scalar deleting destructor'

// FUNCTION: SH3 0x004ab6a0
CMapPoint* CMapMark::AddPoint(const char* text)
{
    return new CMapLabelPoint(GetTail(), &text);
}

// Ruler: each pair as a line with crosses at both ends, a diamond and a km label every `size' metres
// (the map grid step) and the total length at the end; a line still being placed follows the mouse.
// Very short lines (under 16 px in both axes) are skipped.
// FUNCTION: SH3 0x004ab710
void CMapRuler::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
    if (m_pending) {
        m_drag = m_pending;
        m_hover = 0;
        active = false;
        float inv = 1.0f / scale[1];
        OnMove((x - off[0]) * inv, (y - off[1]) * inv);
    }
    if (m_hidden)
        return;
    if (!active)
        m_drag = 0;
    m_hover = 0;
    for (CMapPoint* p = m_points; STAB_SEL(p && p->next, p); p = (CMapPoint*)p->next->next) {   // UI-21: an unpaired last point
        CMapPoint* q = (CMapPoint*)p->next;
        float sx0 = (float)(scale[0] * p->m_obj->m_dX + off[0]);
        float sy0 = (float)(scale[1] * p->m_obj->m_dZ + off[1]);
        float sx1 = (float)(scale[0] * q->m_obj->m_dX + off[0]);
        float sy1 = (float)(scale[1] * q->m_obj->m_dZ + off[1]);
        if (p == m_pending || q == m_pending || !(fabs(sx1 - sx0) < 16.0f) || !(fabs(sy1 - sy0) < 16.0f)) {
            if (active) {
                if (sx0 - m_markW <= x && sx0 + m_markW >= x && sy0 - m_markH <= y && sy0 + m_markH >= y)
                    m_hover = p;
                if (sx1 - m_markW <= x && sx1 + m_markW >= x && sy1 - m_markH <= y && sy1 + m_markH >= y)
                    m_hover = q;
            }
            unsigned int color = p == m_hover || p == m_drag || q == m_hover || q == m_drag || q == m_pending
                ? CP_TYCHO(toolDrawColors[1], 0x881111fe) : m_color;
            DrawCrossMark(cam, sx0, sy0, m_markW, color, false);
            DrawCrossMark(cam, sx1, sy1, m_markW, color, false);
            DrawLine(cam, sx0, sy0, sx1, sy1, color);
            float dx = sx1 - sx0;
            float dy = sy1 - sy0;
            float d = (float)sqrt(dx * dx + dy * dy);
            if (!(d < 10.0f)) {
                float stepX = (CP_TYCHO_RHOMB(dx / d)) * (size * scale[0]);
                float stepY = (CP_TYCHO_RHOMB(dy / d)) * (size * scale[1]);
                float t2 = stepX * stepX + stepY * stepY;
                float tick;
                *(unsigned int*)&tick = (*(unsigned int*)&t2 >> 1) + 0x1fbc4b00;
                float px = sx0;
                float py = sy0;
                int flags = (dx > 0.0f ? 2 : 0) | (dy > 0.0f ? 8 : 0);
                DrawValue(cam, 0.0f, sx0, sy0, color, flags, "", CP_TYCHO(toolDecimals[0], 1));
                for (float pos = tick, val = size; pos < d; pos += tick, val += size) {
                    px += stepX;
                    py += stepY;
                    DrawDiamond(cam, px, py, 2.0f, color);
                    if (pos < d - tick * 0.2f)
                        DrawValue(cam, val * 0.001f, px, py, color, flags, "", CP_TYCHO(toolDecimals[1], 1));
                }
                if (q == m_pending)
                    flags |= 2;
                DrawValue(cam, d / scale[0] * 0.001f, sx1, sy1, color, flags, "", CP_TYCHO(toolDecimals[2], 1));
            }
        }
    }
}

// FUNCTION: SH3 0x004abb40
//   = CMapTool::`scalar deleting destructor' (~CMapTool inlined; also Ruler/Range/Angle via ICF)

// Range: an arrow from the centre to the end point, a circle through it (5 degree segments) and the
// radius in km; circles wider than the viewport are not drawn.
// FUNCTION: SH3 0x004abb80
void CMapRange::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
    if (m_pending) {
        m_drag = m_pending;
        m_hover = 0;
        active = false;
        float inv = 1.0f / scale[1];
        OnMove((x - off[0]) * inv, (y - off[1]) * inv);
    }
    if (m_hidden)
        return;
    if (!active)
        m_drag = 0;
    m_hover = 0;
    for (CMapPoint* p = m_points; STAB_SEL(p && p->next, p); p = (CMapPoint*)p->next->next) {   // UI-21: an unpaired last point
        CMapPoint* q = (CMapPoint*)p->next;
        float sx0 = (float)(scale[0] * p->m_obj->m_dX + off[0]);
        float sy0 = (float)(scale[1] * p->m_obj->m_dZ + off[1]);
        float sx1 = (float)(scale[0] * q->m_obj->m_dX + off[0]);
        float sy1 = (float)(scale[1] * q->m_obj->m_dZ + off[1]);
        float dx = sx1 - sx0;
        float dy = sy1 - sy0;
        float d = (float)sqrt(dx * dx + dy * dy);
        if (!((float)(cam->viewportRight - cam->viewportLeft) < d)) {
            if (d != 0.0f) {
                float inv = 1.0f / d;
                dx = inv * m_markW * dx;
                dy = inv * m_markH * dy;
            } else {
                dy = 0.0f;
                dx = 0.0f;
            }
            if (active) {
                if (sx0 - m_markW <= x && sx0 + m_markW >= x && sy0 - m_markH <= y && sy0 + m_markH >= y)
                    m_hover = p;
                float ex = sx1 - dx;
                if (ex - m_markW <= x && ex + m_markW >= x) {
                    float ey = sy1 - dy;
                    if (ey - m_markH <= y && ey + m_markH >= y)
                        m_hover = q;
                }
            }
            unsigned int color = p == m_hover || p == m_drag || q == m_hover || q == m_drag || q == m_pending
                ? CP_TYCHO(toolDrawColors[2], 0x881111fe) : m_color;
            DrawCrossMark(cam, sx0, sy0, m_markW, color, false);
            DrawArrow(cam, sx0, sy0, sx1, sy1, color, m_markW * 2.0f);
            DrawCircle(cam, sx0, sy0, d, color, s_fArcStep);
            if (!(d < 10.0f)) {
                int flags = (dx > 0.0f ? 2 : 0) | (dy > 0.0f ? 0 : 8);
                DrawValue(cam, d / scale[0] * 0.001f, sx0, sy0, color, flags, "", CP_TYCHO(toolDecimals[3], 1));
            }
        }
    }
}

// First click: a pair at the click, the second point then follows the mouse (m_pending); second click: fixes it.
// FUNCTION: SH3 0x004abe90
CMapPoint* CMapRuler::NewPoint(double x, double z, float y, bool a)
{
    if (m_pending) {
        CMapPoint* p = m_pending;
        m_pending = 0;
        return p;
    }
    new CMapPoint(GetTail(), x, z, y);
    m_pending = new CMapPoint(GetTail(), x, z, y);
    return m_pending;
}

// CMapRange::NewPoint: = 0x4abe90 (ICF)
CMapPoint* CMapRange::NewPoint(double x, double z, float y, bool a)
{
    if (m_pending) {
        CMapPoint* p = m_pending;
        m_pending = 0;
        return p;
    }
    new CMapPoint(GetTail(), x, z, y);
    m_pending = new CMapPoint(GetTail(), x, z, y);
    return m_pending;
}

void DrawArcLine(sCamera* cam, float x, float y, float r, float a0, float a1, unsigned int color,
                 float step);                                               // 0x4484e0 (MenuUtils.cpp)
// Angle: two arrows from the vertex (second point) to the arm ends, an arc of radius 10 px between
// them and the angle in degrees (0..180).
// FUNCTION: SH3 0x004abf50
void CMapAngle::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
    if (m_pending) {
        m_drag = m_pending;
        m_hover = 0;
        active = false;
        float inv = 1.0f / scale[1];
        OnMove((x - off[0]) * inv, (y - off[1]) * inv);
    }
    if (m_hidden)
        return;
    if (!active)
        m_drag = 0;
    m_hover = 0;
    for (CMapPoint* p = m_points; p; ) {
        CMapPoint* q = p->next ? (CMapPoint*)p->next : p;
        CMapPoint* r = q->next ? (CMapPoint*)q->next : q;
        float px = (float)(scale[0] * p->m_obj->m_dX + off[0]);
        float py = (float)(scale[1] * p->m_obj->m_dZ + off[1]);
        float qx = (float)(scale[0] * q->m_obj->m_dX + off[0]);
        float qy = (float)(scale[1] * q->m_obj->m_dZ + off[1]);
        float rx = (float)(scale[0] * r->m_obj->m_dX + off[0]);
        float ry = (float)(scale[1] * r->m_obj->m_dZ + off[1]);
        if (active) {
            if (px - m_markW <= x && px + m_markW >= x && py - m_markH <= y && py + m_markH >= y)
                m_hover = p;
            if (qx - m_markW <= x && qx + m_markW >= x && qy - m_markH <= y && qy + m_markH >= y)
                m_hover = q;
            if (rx - m_markW <= x && rx + m_markW >= x && ry - m_markH <= y && ry + m_markH >= y)
                m_hover = r;
        }
        unsigned int color = p == m_hover || p == m_drag || q == m_hover || q == m_drag
            || r == m_hover || r == m_drag || q == m_pending || r == m_pending ? CP_TYCHO(toolDrawColors[3], 0x881111fe) : m_color;
        DrawArrow(cam, qx, qy, px, py, color, m_markW);
        DrawArrow(cam, qx, qy, rx, ry, color, m_markW);
        float a0 = (float)atan2(qx - px, qy - py);
        float da = (float)atan2(qx - rx, qy - ry) - a0;
        float ad = (float)fabs(da);
        float s = fastsin(da) >= 0.0f ? 1.0f : -1.0f;
        if (ad > 3.1415925f)
            ad = 6.283185f - ad;
        float sad = s * ad;
        DrawArcLine(cam, qx, qy, 10.0f, -(a0 + 1.5707963f), -(sad + a0 + 1.5707963f), color, s_fArcStep);
        float mid = sad * 0.5f + a0;
        int fy = fastsin(mid) >= 0.0f ? 0 : 2;
        DrawValue(cam, ad * 57.295784f, qx, qy, color, (fastcos(mid) >= 0.0f ? 8 : 0) | fy, "\xb0", CP_TYCHO(toolDecimals[4], 0));
        p = (CMapPoint*)r->next;
    }
}

// Three clicks: first arm end + vertex, then the second arm end, then the angle is fixed (m_placed counts).
// FUNCTION: SH3 0x004ac310
CMapPoint* CMapAngle::NewPoint(double x, double z, float y, bool a)
{
    CMapPoint* r = 0;
    switch (m_placed) {
    case 0:
        new CMapPoint(GetTail(), x, z, y);
        m_pending = new CMapPoint(GetTail(), x, z, y);
        m_placed = 2;
        r = m_pending;
        break;
    case 2:
        m_pending = new CMapPoint(GetTail(), x, z, y);
        m_placed = 3;
        r = m_pending;
        break;
    case 3:
        r = m_pending;
        m_pending = 0;
        m_placed = 0;
        break;
    }
    return r;
}

// The pattern's waypoints relative to the first one (which is removed).
inline void OffsetCoords(CEarthCoords* c, double dx, double dz)
{
    c->m_dX += dx;
    c->m_dZ += dz;
    c->NormalizeCoords();
}

// A search pattern file is a mission-style file; the waypoints of its "Unit 1" become offsets from
// the first waypoint.
// FUNCTION: SH3 0x004ac460
void SWaypointPattern::Load(const char* file)
{
    CIniFile ini(file, false);
    m_list.Load(&ini, "Unit 1");
    if (m_list.m_waypoints.m_size > 0) {
        CWaypoint* first = m_list.m_waypoints[0];
        for (int i = 1; i < m_list.m_waypoints.m_size; i++)
            OffsetCoords(m_list.m_waypoints[i], -first->m_dX, -first->m_dZ);
        delete first;
        m_list.m_waypoints.erase(0);
    }
}

// FUNCTION: SH3 0x004ac540
CMapWaypoint::~CMapWaypoint()
{
    delete[] m_patterns;
}

// Rebuilds the map points from the player unit: its live position first, then its waypoints (shared).
// FUNCTION: SH3 0x004ac5c0
bool CMapWaypoint::ReadUnit(sUnitContact* c)
{
    CUnit* unit = 0;
    if (c && c->m_pSubObj)
        unit = c->m_pSubObj->m_unit;
    if (!unit)
        return false;
    while (m_points)
        delete m_points;
    new CMapPoint((sAutoList**)&m_points, &c->m_samples[0].m_pos);
    for (int i = 0; i < unit->m_waypoints.m_size; i++)
        new CMapPoint(GetTail(), unit->m_waypoints[i]);
    return true;
}

// FUNCTION: SH3 0x004ac6b0
//   = CMapTools::`scalar deleting destructor' (compiler-generated)

// FUNCTION: SH3 0x004ac6d0
CMapLabelPoint::CMapLabelPoint(sAutoList** list, double x, double z, float y)
    : CMapPoint(list, x, z, y)
{
    g_mapToolCount++;
    char* fmt = g_MenuStrings.GetString(0x8ce);
    STAB_DO(char t_[0x200]; if (StabFmtOk(fmt, "d", sizeof(t_), 0)) sprintf(t_, fmt, g_mapToolCount); else StabFmtPlain(t_, fmt, sizeof(t_)); StabCopy(m_label, t_, sizeof(m_label))) STAB_ORIG(sprintf(m_label, fmt, g_mapToolCount))   // UI-23: m_label[0x14], a checked format
}

// FUNCTION: SH3 0x004ac740
CMapPoint* CMapMark::NewPoint(double x, double z, float y, bool a)
{
    return new CMapLabelPoint(GetTail(), x, z, y);
}

// FUNCTION: SH3 0x004ac7a0
//   = CMapWaypoint::`scalar deleting destructor'

// TD-09 (B, FixMapToolsNameRead): 1.4b reads the name (a length byte and that many characters, up to 255) into
// the 8-byte stack buffer with no bound (ReadString 0x4096f0), so a longer name from a save or a peer overruns
// the stack.  The fix reads at most 7 characters; a longer name is refused: its characters are skipped (the stream
// stays in step; a stream that ends inside them sets the error flag, as 1.4b's read), nothing is stored, and the
// message loads nothing (OnReceive returns at once).  The stream's error flag is not set for a refused name: it is
// sticky for the rest of the packet in CMessenger::Update and would spoil the messages after this one.
// g_stabMapToolsRefused (declared at the top: OnReceive reads it): the last message read carried such a name
// (cleared by OnReceive and by a write).
static bool StabReadMapToolsName(CNetStream* s, char* name, unsigned int size)
{
    unsigned char len;
    if (!s->ReadByteI(&len))
        return true;                    // (a short stream: the error flag, as 1.4b)
    unsigned int i;
    if (len >= size) {
        unsigned char c;
        for (i = 0; i < len; i++)
            if (!s->ReadByte(&c))
                break;
        return false;
    }
    for (i = 0; i < len; i++)
        if (!s->ReadByte(name + i))
            return true;
    name[len] = 0;
    return true;
}

// FUNCTION: SH3 0x004ac7c0
void CMapTools::Serialize(CMsgStream* stream)
{
    char name[] = "MapTool";
    CNetStream* s = (CNetStream*)stream;
    if (s->writing) {
        if (STAB_FIX(FixMapToolsNameRead))
            g_stabMapToolsRefused = false;     // TD-09
        s->WriteString(name);
    } else if (STAB_FIX(FixMapToolsNameRead))
        g_stabMapToolsRefused = !StabReadMapToolsName(s, name, sizeof(name));   // TD-09
    else
        s->ReadString(name);
}

// The map points (after the unit's own position) become the unit's waypoints.
// FUNCTION: SH3 0x004ac800
bool CMapWaypoint::WriteUnit(sUnitContact* c)
{
    CUnit* unit = 0;
    if (m_points && c && c->m_pSubObj)
        unit = (*m_contact)->m_pSubObj->m_unit;
    if (!unit)
        return false;
    TVector<CWaypoint*>& v = unit->m_waypoints;
    v.clear();
    int n = 0;
    if (m_points) {
        for (CMapPoint* p = (CMapPoint*)m_points->next; p; p = (CMapPoint*)p->next) {
            v.insert(n, (CWaypoint*)p->m_obj);
            p->m_bShared = true;
            n++;
        }
    }
    return true;
}

// Like WriteUnit, but the unit gets new CWaypoint copies (used after loading, when the points are the
// newer data).
// FUNCTION: SH3 0x004ac8a0
void CMapWaypoint::CopyToUnit(sUnitContact* c)
{
    if (!m_points || !c || !c->m_pSubObj)
        return;
    CUnit* unit = (*m_contact)->m_pSubObj->m_unit;
    if (!unit)
        return;
    for (int i = 0; i < unit->m_waypoints.m_size; i++)
        delete unit->m_waypoints[i];
    unit->m_waypoints.clear();
    int n = 0;
    if (m_points) {
        for (CMapPoint* p = (CMapPoint*)m_points->next; p; p = (CMapPoint*)p->next) {
            CEarthCoords* w = new CWaypoint(p->m_obj->m_dX, p->m_obj->m_dZ, p->m_obj->m_fY);
            delete p->m_obj;
            unit->m_waypoints.insert(n, (CWaypoint*)w);
            p->m_obj = w;
            p->m_bShared = true;
            n++;
        }
    }
}

// Drops the map points of the waypoints the unit has already passed.
// FUNCTION: SH3 0x004ac9c0
bool CMapWaypoint::DropReached(CUnit* unit)
{
    if (!unit->m_waypoints.m_size)
        return false;
    int cur = unit->m_nCurWaypoint;
    if (cur <= 0 || cur == 1000000)
        return false;
    bool r = false;
    CWaypoint* w = cur < unit->m_waypoints.m_size ? unit->m_waypoints[cur] : 0;
    CMapPoint* p;
    while ((p = (CMapPoint*)m_points->next) != 0 && p->m_obj != w) {
        if (p == m_drag)
            m_drag = 0;
        p->m_bShared = false;
        delete p;
        r = true;
    }
    if (r) {
        WriteUnit(*m_contact);
        unit->m_nCurWaypoint = 0;
    }
    return r;
}

// A click on the map adds a waypoint (after the grabbed one; `a' keeps the rest of the course) and
// gives the course to the unit at once.
// FUNCTION: SH3 0x004aca60
CMapPoint* CMapWaypoint::NewPoint(double x, double z, float y, bool a)
{
    CMapPoint* p = new CMapPoint(GetInsertPos(a), new CWaypoint(x, z, y));
    WriteUnit(*m_contact);
    return p;
}

// FUNCTION: SH3 0x004acaf0
CMapPoint* CMapWaypoint::InsertPoint(CEarthCoords* pos)
{
    CMapPoint* p = new CMapPoint(m_drag ? &m_drag->next : GetTail(), pos);
    WriteUnit(*m_contact);
    return p;
}

// Clicking a waypoint deletes it (never the boat's own position) and grabs the next one (or the last).
// FUNCTION: SH3 0x004acb80
bool CMapWaypoint::OnClick()
{
    bool r = false;
    CMapPoint* next = 0;
    if (m_drag && m_drag != m_points) {
        next = (CMapPoint*)m_drag->next;
        m_drag->m_bShared = false;
        r = CMapTool::OnClick();
        WriteUnit(*m_contact);
    }
    if (!next) {
        for (next = m_points; next && next->next; next = (CMapPoint*)next->next)
            ;
    }
    m_drag = next;
    return r;
}

// Deletes the whole course (keeps the boat's position).
// FUNCTION: SH3 0x004acbf0
bool CMapWaypoint::Hide()
{
    m_drag = 0;
    m_hover = 0;
    CMapPoint* p = m_points ? (CMapPoint*)m_points->next : 0;
    bool r = p != 0;
    while (p) {
        p->m_bShared = false;
        delete p;
        p = (CMapPoint*)m_points->next;
    }
    WriteUnit(*m_contact);
    return r;
}

// Binds the tool to the player's contact once it exists: loaded points win (CopyToUnit), otherwise
// the unit's course is read.
// FUNCTION: SH3 0x004acc40
void CMapWaypoint::Attach(sUnitContact* c)
{
    if (!c || m_attached)
        return;
    m_attached = true;
    if (m_mapNewer) {
        m_mapNewer = false;
        CMapPoint* p = new CMapPoint((sAutoList**)&m_points, &c->m_samples[0].m_pos);
        p->m_bShared = true;
        CopyToUnit(c);
    } else {
        ReadUnit(c);
    }
    m_hover = 0;
    m_drag = 0;
}

// Appends the search pattern bound to command `key' at the end of the course, mirrored (dirX / dirY
// = +-1) to continue in the direction of the last leg.
// FUNCTION: SH3 0x004accf0
void CMapWaypoint::AddPattern(int key, float dirX, float dirY)
{
    Attach(*m_contact);
    CWaypointList* list = 0;
    int i = 0;
    while (!list && i < m_nPatterns) {
        if (m_patterns[i].m_key == key)
            list = &m_patterns[i].m_list;
        i++;
    }
    if (list && list->m_waypoints.m_size > 0) {
        double x = 0.0;
        double z = 0.0;
        CMapPoint* prev = 0;
        for (m_drag = m_points; m_drag && m_drag->next; m_drag = (CMapPoint*)m_drag->next)
            prev = m_drag;
        if (m_drag) {
            CEarthCoords* pos = m_drag->m_obj;
            x = pos->m_dX;
            z = pos->m_dZ;
            if (prev) {
                dirX = pos->m_dX > prev->m_obj->m_dX ? 1.0f : -1.0f;
                dirY = pos->m_dZ > prev->m_obj->m_dZ ? 1.0f : -1.0f;
            }
        }
        for (int j = 0; j < list->m_waypoints.m_size; j++) {
            CWaypoint* w = list->m_waypoints[j];
            m_drag = NewPoint(dirX * w->m_dX + x, dirY * w->m_dZ + z, w->m_fY, false);
        }
    } else if (WriteMessage) {
        WriteMessage("No search pattern found!");
    }
}

// FUNCTION: SH3 0x004ace40
// A3-G2-13 (+V-03): Draw attaches the tool to the player's unit (Attach) and tests m_points before DropReached;
// Save did neither.  Loaded points that no map draw has attached yet are unshared copies, so DropReached (a
// waypoint passed) deleted the whole course in the tool, the file and the live unit, and without a passed waypoint
// the file lacked the boat-position head, so the next Load dropped the first waypoint.  FixSaveKeepsCourse does
// first what the first map draw would have done (same file form: head + waypoints).  Under the master switch alone:
// no DropReached on an empty list (its `m_points->next' read through NULL).
void CMapWaypoint::Save(CIniFile* ini)
{
    if (STAB_FIX(FixSaveKeepsCourse))
        Attach(*m_contact);
    if (*m_contact && (*m_contact)->m_pSubObj && (*m_contact)->m_pSubObj->m_unit)
        if (m_points || !StabOn())
            DropReached((*m_contact)->m_pSubObj->m_unit);
    CMapTool::Save(ini);
}

// Reads data/menu//Patterns/Patterns.cfg: [Patterns] PatternsNb, [Pattern<n>] Name, Command (the
// command that adds it, CMD_Search_pattern_1..3 = 0xb5..0xb7) and File (the pattern's waypoint file).
// FUNCTION: SH3 0x004ace80
CMapWaypoint::CMapWaypoint(const char* name, sUnitContact** contact) : CMapTool(name)
{
    m_markW = CP_TYCHO(toolMarkSizes[4], 8.0f);
    m_markH = CP_TYCHO(toolMarkSizes[5], 12.0f);
    m_attached = false;
    m_mapNewer = false;
    m_contact = contact;
    Attach(*contact);
    CIniFile ini("data/menu//Patterns/Patterns.cfg", false);
    m_nPatterns = ini.GetPrivateProfileInt("Patterns", "PatternsNb", 0);
    if (m_nPatterns <= 0) {
        m_patterns = 0;
        m_nPatterns = 0;
    } else {
        m_patterns = new SWaypointPattern[m_nPatterns];
        for (int i = 0; i < m_nPatterns; i++) {
            char section[0x20];
            sprintf(section, "Pattern%d", i + 1);
            char* name = ini.GetPrivateProfileStringPtr(section, "Name", "");
            SWaypointPattern* pat = &m_patterns[i];
            strcpy(pat->m_name = new char[strlen(name) + 1], name);
            char* cmd = ini.GetPrivateProfileStringPtr(section, "Command", "");
            pat = &m_patterns[i];
            pat->m_key = SH3Commands::GetCommandID(cmd);
            m_patterns[i].Load(ini.GetPrivateProfileStringPtr(section, "File", ""));
        }
    }
}

// The plotted course: lines between waypoints (the first leg green while the unit's current
// waypoint index is 0), flags at the waypoints, and at points far enough apart the distance so far (km, string
// 0xa8a) and the time to get there at the current speed (speed * 30.9, i.e. knots to metres per
// minute, inferred; -1 below 0.5).  With the tool active a dim line runs from the last point to the
// mouse.
// FUNCTION: SH3 0x004ad050
void CMapWaypoint::Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active)
{
    Attach(*m_contact);
    CUnit* unit;
    if (!m_points || !*m_contact || !(*m_contact)->m_pSubObj || !(unit = (*m_contact)->m_pSubObj->m_unit))
        return;
    DropReached(unit);
    if (m_hidden)
        return;
    if (!active)
        m_drag = 0;
    m_hover = 0;
    unsigned int color = !unit->m_nCurWaypoint ? CP_TYCHO(courseHighlightColor, 0x114411fe) : m_color;
    CMapPoint* prev = m_points;
    float sx = (float)(scale[0] * prev->m_obj->m_dX) + off[0];
    float dist = 0;
    float sy = (float)(scale[1] * prev->m_obj->m_dZ) + off[1];
    float speed = (float)fabs((*m_contact)->m_samples[0].m_fSpeed * 30.89996f);
    for (CMapPoint* p = (CMapPoint*)prev->next; p; p = (CMapPoint*)p->next) {
        CEarthCoords* a = prev->m_obj;
        CEarthCoords* b = p->m_obj;
        double dx = b->m_dX - a->m_dX;
        double dz = b->m_dZ - a->m_dZ;
        float dy = b->m_fY - a->m_fY;
        float d = (float)(dx * dx + dz * dz + dy * dy);
        *(unsigned int*)&d = (*(unsigned int*)&d >> 1) + 0x1fbc4b00;
        dist += d;
        prev = p;
        int secs;
        if (speed >= 0.5f) {
            float t = dist / speed + 0.5f;
            t += 8388608.0f;
            secs = *(int*)&t & 0x7fffff;
        } else
            secs = -1;
        float px = sx;
        sx = (float)(scale[0] * p->m_obj->m_dX) + off[0];
        float py = sy;
        sy = (float)(scale[1] * p->m_obj->m_dZ) + off[1];
        DrawLine(cam, px, py, sx, sy, color);
        color = m_color;
        if (active && sx - m_markW <= x && sx + m_markW >= x && y >= sy && sy + m_markH >= y)
            m_hover = p;
        unsigned int c = p == m_hover || p == m_drag ? CP_TYCHO(toolDrawColors[4], 0x881111fe) : color;
        DrawFlag(cam, sx, sy, m_markW, m_markH, c);
        if (fabs(px - sx) > 30.0f || fabs(py - sy) > 30.0f) {
            DrawValue(cam, dist * 0.001f, sx + m_markW, sy + m_markH, c, 0, g_MenuStrings.GetString(0xa8a), 0);
            DrawClock(cam, secs, sx + m_markW, sy + m_markH, c, 8);
        }
    }
    if (m_drag)
        prev = m_drag;
    if (m_color == CP_TYCHO(toolHighlightColor, 0x333333dd) && !m_hover && prev)
        DrawLine(cam, (float)(scale[0] * prev->m_obj->m_dX) + off[0], (float)(scale[1] * prev->m_obj->m_dZ) + off[1],
                 x, y, CP_TYCHO(toolDrawColors[5], 0x33333322));
}

// `a' is the address of the player's contact pointer (g_pOwnContact) for the waypoint tool.  The
// message registers a net id in world 0.
// FUNCTION: SH3 0x004ad3a0
CMapTools::CMapTools(intptr_t a) : CMessage(true)
{
    m_tools[0] = new CMapMark("Mark");
    m_tools[1] = new CMapRuler("Ruler");
    m_tools[2] = new CMapRange("Range");
    m_tools[3] = new CMapAngle("Angle");
    m_tools[4] = new CMapWaypoint("Waypoint", (sUnitContact**)a);
    m_tools[5] = 0;
    m_tools[6] = 0;
    m_cur = -1;
    SetFlags(0x104);
    unsigned char world = GetDefaultIDManager()->SetCrtWorld(0);
    {
        SIDNet id = GetDefaultIDManager()->RegisterObject(this);
        m_id = id;
    }
    GetDefaultIDManager()->SetCrtWorld(world);
}
