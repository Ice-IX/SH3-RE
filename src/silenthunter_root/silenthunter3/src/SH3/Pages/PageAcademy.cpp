#include "StdAfx.h"  // PageAcademy.cpp -- the "Page Academy" menu page (0x46d570-0x46f18f): one course of the
// naval academy (data/NavalAcademy/<course>/...): text pages, exam mission or video.
// TU and class names reconstructed.  Image: sh3.exe.
// Five courses (CCareer::m_academyCourse): Navigation, Naval Artillery, Flak Artillery, Torpedoes,
// Convoy Attack, each a folder under data/NavalAcademy/.  The language-dependent sub-folder prefix
// and manual page file come from data/cfg/Localization.cfg ([NavalAcademy] / [NavalAcademyManual],
// key = language number).  The manual is a log book file with a [PageImg] section (Nb, Mat<i>,
// Crop<i>) for the pictures; each exam is a sub-folder <prefix><name> holding <name>.mis (the
// exam mission) and <name>.wmv (the video).  Back returns to "Page Naval_Academy" (0x0b000000).
#include "PagesK_ext.h"
#include "PageAcademy.h"
#include <io.h>
#include <shellapi.h>
#include "MenuMovie.h"
#include "CareerUtils.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked

struct CLogMessage; void DrawLogText(void* cam, int page, int pages, MenuItem* item, CLogMessage* list, char* buffer);  // 0x4498c0 (MenuMovie.cpp)

// FUNCTION: SH3 0x0046d570
CPageAcademy::CPageAcademy(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x19000000)
{
    m_110 = 0;
    m_10c = 0;
    m_108 = 0;
    m_textLen = 0;
    m_3c0 = 0;
    m_3bc = 0;
    m_text[0] = 0;
    m_escPage = 0x0b000000;
    m_closeOnFadeOut = true;
}

// FUNCTION: SH3 0x0046d5e0
void CPageAcademy::SaveScrollOrigin()
{
    m_backButton = FindByID(0x1900001c, NULL, false);
    m_backHighlight = FindByID(0x1900001d, NULL, false);
    m_backHighlight->m_state = 0;
    m_32c = FindByID(0x19000008, NULL, false);
    m_324 = (MenuStatBmpArray*)FindByID(0x19000001, NULL, false);
    m_textItem = FindByID(0x19000007, NULL, false);
    m_textItem->m_text = NULL;
    m_title = FindByID(0x19000006, NULL, false);
    m_titleText[0] = 0;
    m_title->m_text = m_titleText;
    m_350 = (MenuListBox*)FindByID(0x19000005, NULL, false);
    m_prev = (MenuControl*)FindByID(0x19000003, NULL, false);
    m_next = (MenuControl*)FindByID(0x19000009, NULL, false);
    m_mission = (MenuCheckBox*)FindByID(0x1900000a, NULL, false);
    m_video = (MenuCheckBox*)FindByID(0x19000004, NULL, false);
    m_mission->m_checked = true;
    m_114 = false;
    m_340 = FindByID(0x1900000e, NULL, false);
    m_344 = FindByID(0x1900000d, NULL, false);
    LinkMenuItemsH(3, true, m_mission, m_video, m_344);
    LinkMenuItemsH(2, true, m_prev, m_next);
    LinkMenuItemsV(3, true, m_mission, m_prev, m_backButton);
    MenuGroup::SaveScrollOrigin();
}

// Loads the pictures of the manual pages ([PageImg] Nb / Mat<i> / Crop<i> "u0,v0,u1,v1").
// FUNCTION: SH3 0x0046d790
void CPageAcademy::LoadPageImages(int course)
{
    CIniFile ini;
    CIniFile* cfg = &ini;
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char path[100];
    char section[32];
    char key[12];
    char file[0x100];
    float uv[4];
    sprintf(path, "data/NavalAcademy/%s/%s", names[course], m_pageFile);
    cfg->CreateIniData(path);
    sprintf(section, "PageImg");
    sprintf(key, "Nb");
    int n = cfg->GetPrivateProfileInt(section, key, -1);
    m_324->Free();
    m_324->Alloc(n);
    for (int i = 0; i < n; i++) {
        sprintf(key, "Mat%d", i);
        cfg->GetPrivateProfileString(section, key, "", file, 0xff);
        sprintf(key, "Crop%d", i);
        char* crop = cfg->GetPrivateProfileStringPtr(section, key, "");
        if (*crop == 0) {
            uv[0] = 0.0f;
            uv[1] = 0.0f;
            uv[2] = 1.0f;
            uv[3] = 1.0f;
        } else {
            sscanf(crop, "%g,%g,%g,%g", &uv[0], &uv[1], &uv[2], &uv[3]);
        }
        m_324->SetBitmapChecked(i, file, 1, 5, -2, uv[0], uv[1], uv[2], uv[3]);
    }
}

// Lists the exam sub-folders of the course that start with the language prefix.
// FUNCTION: SH3 0x0046db80
void CPageAcademy::FillCourseList(int course)
{
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    _finddata_t fd;
    char pattern[0x100];
    sprintf(pattern, "data/NavalAcademy/%s/%s*", names[course], m_course);
    long h = _findfirst(pattern, &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, ".."))
            m_350->AddItem(fd.name);
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// FUNCTION: SH3 0x0046de60
void CPageAcademy::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawLogText(cam, m_10c, m_108, m_textItem, (CLogMessage*)m_textLen, m_text);
    }
}

// FUNCTION: SH3 0x0046deb0
// (the two focus tests are a loop of two over the adjacent m_mission/m_video members, which cl unrolls:
// codegen-recipes item 37; written out, the constant 1 and the scratch registers were permuted)
void CPageAcademy::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1) {
        m_mission->m_checked = !m_114;
        m_video->m_checked = m_114;
        for (int i = 0; i < 2; i++)
            if ((&m_mission)[i]->m_checked == true)
                (&m_mission)[i]->m_focusable = 3;
    }
}

// Scalar deleting destructor (the destructor is an empty inline one):
// FUNCTION: SH3 0x0046df30 CPageAcademy::`scalar deleting destructor'
#define PA_SE_PINS for (int zp0 = 0; zp0 < 0; zp0++) ; for (int zp1 = 0; zp1 < 0; zp1++) ; for (int zp2 = 0; zp2 < 0; zp2++) ; for (int zp3 = 0; zp3 < 0; zp3++) ; for (int zp4 = 0; zp4 < 0; zp4++) ; for (int zp5 = 0; zp5 < 0; zp5++) ; for (int zp6 = 0; zp6 < 0; zp6++) ; for (int zp7 = 0; zp7 < 0; zp7++) ; for (int zp8 = 0; zp8 < 0; zp8++) ; for (int zp9 = 0; zp9 < 0; zp9++) ; for (int zp10 = 0; zp10 < 0; zp10++) ; for (int zp11 = 0; zp11 < 0; zp11++) ; for (int zp12 = 0; zp12 < 0; zp12++) ; for (int zp13 = 0; zp13 < 0; zp13++) ; for (int zp14 = 0; zp14 < 0; zp14++) ; for (int zp15 = 0; zp15 < 0; zp15++) ; for (int zp16 = 0; zp16 < 0; zp16++) ; for (int zp17 = 0; zp17 < 0; zp17++) ; for (int zp18 = 0; zp18 < 0; zp18++) ; for (int zp19 = 0; zp19 < 0; zp19++) ; for (int zp20 = 0; zp20 < 0; zp20++) ; for (int zp21 = 0; zp21 < 0; zp21++) ; for (int zp22 = 0; zp22 < 0; zp22++) ; for (int zp23 = 0; zp23 < 0; zp23++) ; for (int zp24 = 0; zp24 < 0; zp24++) ; for (int zp25 = 0; zp25 < 0; zp25++) ; for (int zp26 = 0; zp26 < 0; zp26++) ;  // FITTED (pin pass): 27 zero-trip loops, each its own local, at the head of the equipment loop body: the IL-local count that the [ebx+edx] / [off+career] operand-order ties read (codegen-recipes items 92, 94); only 27 works here; no code
// Prepares the exam mission: date 1 September 1939 with a random time, campaign 1 / version 0
// with the 1939 equipment and crew, then strips the mounts the course does not use (course 1
// keeps mount 1, course 2 keeps mount 2, the others none), writes the player submarine file and
// Main.cfg [PLAYER], and makes the exam's .mis the custom mission.  False if the crew check fails.
// FUNCTION: SH3 0x0046df70 (pin pass: MATCH with PA_SE_PINS in the equipment loop and the bool return written as ?: (test/setne); without the pins the equipment-table address operands are commuted ([off+career] vs [career+off]))
bool CPageAcademy::StartExam(int course)
{
    g_startYear = 1939;
    g_startMonth = 9;
    g_startDay = 1;
    g_startHour = (int)(24.0 * (Random32() * 2.3283064365386963e-10));
    g_startMinute = (int)(60.0 * (Random32() * 2.3283064365386963e-10));
    g_CampaignMode = 1;
    g_subVersion = 0;
    CareerK()->SetCrewConfig(1);
    SetCampaignDate(0);
    char keys[7][4] = {"", "M01", "A01", "A02", "S01", "S02", "S03"};
    switch (course) {
    case 0:
        CareerK()->m_equip[1] = -1;
        CareerK()->m_equip[2] = -1;
        CareerK()->m_equip[3] = -1;
        CareerK()->m_equip[4] = -1;
        CareerK()->m_equip[5] = -1;
        CareerK()->m_equip[6] = -1;
        break;
    case 1:
        CareerK()->m_equip[2] = -1;
        CareerK()->m_equip[3] = -1;
        CareerK()->m_equip[4] = -1;
        CareerK()->m_equip[5] = -1;
        CareerK()->m_equip[6] = -1;
        break;
    case 2:
        CareerK()->m_equip[1] = -1;
        CareerK()->m_equip[3] = -1;
        CareerK()->m_equip[4] = -1;
        CareerK()->m_equip[5] = -1;
        CareerK()->m_equip[6] = -1;
        break;
    case 3:
        CareerK()->m_equip[1] = -1;
        CareerK()->m_equip[2] = -1;
        CareerK()->m_equip[3] = -1;
        CareerK()->m_equip[4] = -1;
        CareerK()->m_equip[5] = -1;
        CareerK()->m_equip[6] = -1;
        break;
    }
    for (int i = 1; i < 7; i++) {
        PA_SE_PINS if (CareerK()->m_equip[i] == -1) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i], "NULL", 0);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], -1, 0);
        } else if (CareerK()->m_equip[i] == -100) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i], "NULL", 0);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], -100, 0);
        } else {
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], CareerK()->m_equip[i], 0);
            for (int j = 0; j < CareerK()->m_equipCats[i].m_count; j++) {
                if (CareerK()->m_equipCats[i].m_ids[j] == CareerK()->m_equip[i])
                    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i],
                                                             CareerK()->m_equipCats[i].m_names[j], 0);
            }
        }
    }
    g_playerSubIni_7.SaveFile(false);
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char path[0x100];
    sprintf(path, "data/NavalAcademy/%s/%s%s/%s.mis", names[g_pGame->m_sim->m_career->m_academyCourse], m_course,
            ((CListBoxH*)m_350)->ItemAt(m_350->m_sel), ((CListBoxH*)m_350)->ItemAt(m_350->m_sel));   // FITTED (order): the PCH inline ItemAt (ListItemK's body) defers StartExam past ??_G as in sh3.exe
    strcpy(g_customMission, path);
    PrepareCareerStart();
    return CheckCareerStart() ? true : false;   // FITTED (pin pass): sh3.exe tests al and setne (0x46e62c); != 0 gives neg/sbb/neg, same value
}

// Mission / video check boxes (the choice is kept per course in g_examPassed[course]); previous /
// next manual page; 0x1900000d starts the selected exam (-> "Page game"); 0x1900000e plays the
// exam's video with the shell's default player.
// FUNCTION: SH3 0x0046e650
int CPageAcademy::Message(int msg, unsigned int id, unsigned int p)
{
    TraceMenuMessage("Academy", msg, id, p);
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char path[0x100];
    float x, y;
    switch (msg) {
    case BUTTON_CHECKED:
        switch (id) {
        case 0x1900000a:
            m_114 = false;
            g_examPassed[g_pGame->m_sim->m_career->m_academyCourse] = false;
            break;
        case 0x19000004:
            m_114 = true;
            g_examPassed[g_pGame->m_sim->m_career->m_academyCourse] = true;
            break;
        }
        break;
    case BUTTON_RELEASED:
        switch (id) {
        case 0x1900001c:
            Open(0x0b000000, 0);
            break;
        case 0x19000003:
            if (m_10c > 0)
                m_10c--;
            m_324->m_current = m_10c;
            if (m_10c == 0)
                m_prev->m_focusable = 0;
            m_next->m_focusable = 1;
            break;
        case 0x19000009: {
            // m_108 - 1 at each use, no local: sh3.exe forms it with `lea ecx,[eax-1]` (codegen-recipes item 68)
            if (m_10c < m_108 - 1)
                m_10c++;
            if (m_10c == m_108 - 1)
                m_next->m_focusable = 0;
            m_prev->m_focusable = 1;
            m_324->m_current = m_10c;
            break;
        }
        case 0x1900000d: {
            int* s = ((CMisUnitsConfigK*)g_pGame->m_sim->m_7ec)->m_2c18;
            s[3] = 0;
            s[0] = 1;
            s[2] = 0;
            s[1] = 0;
            if (m_350->m_numItems != 0 && StartExam(g_pGame->m_sim->m_career->m_academyCourse))
                Open(0x6b000000, 0);
            break;
        }
        case 0x1900000e:
            sprintf(path, "data/NavalAcademy/%s/%s%s/%s.wmv", names[g_pGame->m_sim->m_career->m_academyCourse],
                    m_course, m_350->GetItem(m_350->m_sel), m_350->GetItem(m_350->m_sel));
            ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWDEFAULT);   // logic fix: sh3.exe 0x46eab0 push 0xa
            break;
        }
        break;
    case FOCUS_RECEIVED:
        if (id - 0x1900001c == 0) {
            m_backHighlight->m_state = 1;
            m_backButton->GetAbsPos(&x, &y);
            m_backHighlight->MoveTo(x - 2.0f, y + 2.0f, m_backButton->m_w + 4.0f, m_backButton->m_h + 4.0f, 0);
        } else if (id - 0x19000020 == 0) {
            m_backHighlight->m_state = 0;
        } else if (id - 0x1900000a == 0) {
            m_mission->m_focusable = 2;
        } else if (id - 0x19000004 == 0) {
            m_video->m_focusable = 2;
        } else {
            m_video->m_focusable = 1;
            m_mission->m_focusable = 1;
        }
        break;
    }
    return MenuGroup::Message(msg, id, p);
}

// Opening a course: the title shows the grade of the course (menu string 0x582 + grade, 0 when
// never taken), the exams are listed and the manual loaded into the career's second log book;
// g_gameMode becomes 2 (academy).
// FUNCTION: SH3 0x0046ec10
void CPageAcademy::ResetAlpha()
{
    MenuPage::ResetAlpha();
    (*(MenuItem**)((char*)FindGameObjectL(0x62000000) + 0x108))->m_state = 0;   // FITTED (object span): the PCH's non-static copy; FindGameObjectK is static and leaves an unreferenced local COMDAT
    m_backHighlight->m_state = 0;
    m_350->Clear();
    g_pGame->m_7a0 = 0x19000000;
    int grade;
    if (g_AcademyResults[g_pGame->m_sim->m_career->m_academyCourse] == -1.0f)
        grade = 0;
    else
        grade = g_pGame->m_sim->m_career->GetExamGrade(g_pGame->m_sim->m_career->m_academyCourse);
    char* fmt = g_MenuStrings.GetString(0x591);
    STAB_DO(char* s_ = g_MenuStrings.GetString(grade + 0x582); StabFmtCut(m_titleText, sizeof(m_titleText), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(m_titleText, fmt, g_MenuStrings.GetString(grade + 0x582)))   // UI-12
    m_114 = g_examPassed[g_pGame->m_sim->m_career->m_academyCourse];
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char key[20];
    char path[0x100];
    int lang = GetLanguage(0);
    m_course[0] = 0;
    m_pageFile[0] = 0;
    CIniFile ini("data/cfg/Localization.cfg", false);
    itoa(lang, key, 10);   // the old CRT name (oldnames.lib): sh3.exe loads `_itoa' first at MapGrid.obj (IAT load order, sh3exe-link.md fableL8)
    ini.GetPrivateProfileString("NavalAcademy", key, "", m_course, MAX_PATH);
    ini.GetPrivateProfileString("NavalAcademyManual", key, "", m_pageFile, MAX_PATH);
    sprintf(path, "data/NavalAcademy/%s/%s", names[g_pGame->m_sim->m_career->m_academyCourse], m_pageFile);
    FillCourseList(g_pGame->m_sim->m_career->m_academyCourse);
    CLogbook* log = &((CCareer*)g_pGame->m_sim->m_career)->m_log2;
    log->~CLogbook(); if (0) { int y, m; ReadMissionDate(0, &y, &m); }   // FITTED (tc2 pass): a dead call of the PCH inline ReadMissionDate (PagesL_ext.h): its end-phase COMDAT puts "Month", "Year", "Mission" (0x5237ac..) after ??_7CLogbook, as Academy.obj first defined them; never called, so /OPT:REF drops the code
    ((CCareer*)g_pGame->m_sim->m_career)->m_log2.Load(path, true);
    m_textLen = (int)((CCareer*)g_pGame->m_sim->m_career)->m_log2.m_pFirst;
    m_3c0 = ((CCareer*)g_pGame->m_sim->m_career)->m_log2.m_nCount;
    g_gameMode = 2;
    LoadPageImages(g_pGame->m_sim->m_career->m_academyCourse);
    InitLogText(&m_110, m_3c0, &m_10c, (CLogMessage*)m_textLen, m_textItem, m_text, &m_108);
    m_324->m_current = m_10c;
    if (m_10c == 0)
        m_prev->m_focusable = 0;
    else
        m_prev->m_focusable = 1;
    if (m_10c == m_108 - 1)
        m_next->m_focusable = 0;
    else
        m_next->m_focusable = 1;
    Show(true, 0, true);
}

typedef char size_check_CPageAcademy[sizeof(CPageAcademy) == 0x193c4 ? 1 : -1];

// Folded (ICF) with CPageCareerHist::Refresh (0x48f060): the vftable slot points there.
void CPageAcademy::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
