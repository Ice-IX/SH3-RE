#include "StdAfx.h"  // PageAcademy.cpp -- the "Page Academy" menu page (0x46d570-0x46f18f): one course of the
// naval academy (data/NavalAcademy/<course>/...): text pages, exam mission or video.
// TU and class names reconstructed.  Image: sh3.exe.
// Five courses (CCareer::m_examIdx): Navigation, Naval Artillery, Flak Artillery, Torpedoes,
// Convoy Attack, each a folder under data/NavalAcademy/.  The language-dependent sub-folder prefix
// and manual page file come from data/cfg/Localization.cfg ([NavalAcademy] / [NavalAcademyManual],
// key = language number).  The manual is a log book file with a [PageImg] section (Nb, Mat<i>,
// Crop<i>) for the pictures; each exam is a sub-folder <prefix><name> holding <name>.mis (the
// exam mission) and <name>.wmv (the video).  Back returns to "Page Naval_Academy" (0x0b000000).
#include "PagesK_ext.h"
#include "PageFore.h"         // CPageFore (0x62000000): m_title
#include "PageAcademy.h"
#include <io.h>
#include <shellapi.h>
#include "MenuMovie.h"
#include "CareerUtils.h"
#include "../../Stability/Stability.h"
#include "../../sh3commands/StabFmt.h"   // UI-12: the localised formats below are checked
#include "../../Mission/MisUnitsConfig.h"   // CMisUnitsConfig::m_net (the exam mission: single player)

class CLogText; void DrawLogText(void* cam, int page, int pages, MenuItem* item, CLogText* list, char* buffer);  // 0x4498c0 (MenuMovie.cpp)

// FUNCTION: SH3 0x0046d570
CPageAcademy::CPageAcademy(MenuItem* parent, const char* name)
    : MenuPage(parent, name, 0x19000000)
{
    m_logStamp = 0;
    m_curPage = 0;
    m_nPages = 0;
    m_log = 0;
    m_logCount = 0;
    m_unused_3bc = 0;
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
    m_pageName = FindByID(0x19000008, NULL, false);
    m_pPageImage = (MenuStatBmpArray*)FindByID(0x19000001, NULL, false);
    m_textItem = FindByID(0x19000007, NULL, false);
    m_textItem->m_text = NULL;
    m_title = FindByID(0x19000006, NULL, false);
    m_titleText[0] = 0;
    m_title->m_text = m_titleText;
    m_pCourseList = (MenuListBox*)FindByID(0x19000005, NULL, false);
    m_prev = (MenuControl*)FindByID(0x19000003, NULL, false);
    m_next = (MenuControl*)FindByID(0x19000009, NULL, false);
    m_mission = (MenuCheckBox*)FindByID(0x1900000a, NULL, false);
    m_video = (MenuCheckBox*)FindByID(0x19000004, NULL, false);
    m_mission->m_checked = true;
    m_bVideo = false;
    m_tutorialButton = FindByID(0x1900000e, NULL, false);
    m_startButton = FindByID(0x1900000d, NULL, false);
    LinkMenuItemsH(3, true, m_mission, m_video, m_startButton);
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
    m_pPageImage->Free();
    m_pPageImage->Alloc(n);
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
        m_pPageImage->SetBitmapChecked(i, file, 1, 5, -2, uv[0], uv[1], uv[2], uv[3]);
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
    intptr_t h = _findfirst(pattern, &fd);
    if (h == -1) {
        _findclose(h);
        return;
    }
    do {
        if ((fd.attrib & _A_SUBDIR) && strcmp(fd.name, ".") && strcmp(fd.name, ".."))
            m_pCourseList->AddItem(fd.name);
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
}

// FUNCTION: SH3 0x0046de60
void CPageAcademy::Draw(void* cam)
{
    if (m_state == 1) {
        MenuGroup::Draw(cam);
        DrawLogText(cam, m_curPage, m_nPages, m_textItem, m_log, m_text);
    }
}

// FUNCTION: SH3 0x0046deb0
// (the two focus tests are a loop of two over the adjacent m_mission/m_video members)
void CPageAcademy::Action(float dt)
{
    MenuPage::Action(dt);
    if (m_state == 1) {
        m_mission->m_checked = !m_bVideo;
        m_video->m_checked = m_bVideo;
        for (int i = 0; i < 2; i++)
            if ((&m_mission)[i]->m_checked == true)
                (&m_mission)[i]->m_focusable = 3;
    }
}

// Scalar deleting destructor (the destructor is an empty inline one):
// FUNCTION: SH3 0x0046df30 CPageAcademy::`scalar deleting destructor'
// Prepares the exam mission: date 1 September 1939 with a random time, campaign 1 / version 0
// with the 1939 equipment and crew, then strips the mounts the course does not use (course 1
// keeps mount 1, course 2 keeps mount 2, the others none), writes the player submarine file and
// Main.cfg [PLAYER], and makes the exam's .mis the custom mission.  False if the crew check fails.
// FUNCTION: SH3 0x0046df70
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
        CareerK()->m_guns[1] = -1;
        CareerK()->m_guns[2] = -1;
        CareerK()->m_guns[3] = -1;
        CareerK()->m_guns[4] = -1;
        CareerK()->m_guns[5] = -1;
        CareerK()->m_guns[6] = -1;
        break;
    case 1:
        CareerK()->m_guns[2] = -1;
        CareerK()->m_guns[3] = -1;
        CareerK()->m_guns[4] = -1;
        CareerK()->m_guns[5] = -1;
        CareerK()->m_guns[6] = -1;
        break;
    case 2:
        CareerK()->m_guns[1] = -1;
        CareerK()->m_guns[3] = -1;
        CareerK()->m_guns[4] = -1;
        CareerK()->m_guns[5] = -1;
        CareerK()->m_guns[6] = -1;
        break;
    case 3:
        CareerK()->m_guns[1] = -1;
        CareerK()->m_guns[2] = -1;
        CareerK()->m_guns[3] = -1;
        CareerK()->m_guns[4] = -1;
        CareerK()->m_guns[5] = -1;
        CareerK()->m_guns[6] = -1;
        break;
    }
    for (int i = 1; i < 7; i++) {
        if (CareerK()->m_guns[i] == -1) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i], "NULL", 0);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], -1, 0);
        } else if (CareerK()->m_guns[i] == -100) {
            g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i], "NULL", 0);
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], -100, 0);
        } else {
            g_MainCfg.SetPrivateProfileInt("PLAYER", keys[i], CareerK()->m_guns[i], 0);
            for (int j = 0; j < CareerK()->m_gunCfg[i].m_nbGuns; j++) {
                if (CareerK()->m_gunCfg[i].m_idx[j] == CareerK()->m_guns[i])
                    g_playerSubIni_7.SetPrivateProfileString("PLAYER_SUBMARINE", keys[i],
                                                             CareerK()->m_gunCfg[i].m_dummy[j], 0);
            }
        }
    }
    g_playerSubIni_7.SaveFile(false);
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char path[0x100];
    sprintf(path, "data/NavalAcademy/%s/%s%s/%s.mis", names[g_pGame->m_sim->m_gameInfo->m_examIdx], m_course,
            ((CListBoxH*)m_pCourseList)->ItemAt(m_pCourseList->m_sel), ((CListBoxH*)m_pCourseList)->ItemAt(m_pCourseList->m_sel));
    strcpy(g_customMission, path);
    PrepareCareerStart();
    return CheckCareerStart() ? true : false;
}

// Mission / video check boxes (the choice is kept per course in g_examPassed[course]); previous /
// next manual page; 0x1900000d starts the selected exam (-> "Page game"); 0x1900000e plays the
// exam's video with the shell's default player.
// FUNCTION: SH3 0x0046e650
intptr_t CPageAcademy::Message(int msg, uintptr_t id, uintptr_t p)
{
    TraceMenuMessage("Academy", msg, id, p);
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char path[0x100];
    float x, y;
    switch (msg) {
    case BUTTON_CHECKED:
        switch (id) {
        case 0x1900000a:
            m_bVideo = false;
            g_examPassed[g_pGame->m_sim->m_gameInfo->m_examIdx] = false;
            break;
        case 0x19000004:
            m_bVideo = true;
            g_examPassed[g_pGame->m_sim->m_gameInfo->m_examIdx] = true;
            break;
        }
        break;
    case BUTTON_RELEASED:
        switch (id) {
        case 0x1900001c:
            Open(0x0b000000, 0);
            break;
        case 0x19000003:
            if (m_curPage > 0)
                m_curPage--;
            m_pPageImage->m_current = m_curPage;
            if (m_curPage == 0)
                m_prev->m_focusable = 0;
            m_next->m_focusable = 1;
            break;
        case 0x19000009: {
            if (m_curPage < m_nPages - 1)
                m_curPage++;
            if (m_curPage == m_nPages - 1)
                m_next->m_focusable = 0;
            m_prev->m_focusable = 1;
            m_pPageImage->m_current = m_curPage;
            break;
        }
        case 0x1900000d: {
            CMisUnitsConfig::SNetSlots* s = &g_pGame->m_sim->m_units->m_net;
            s->m_unused_2c24 = 0;
            s->m_nMaxPlayers = 1;
            s->m_nServerSlot = 0;
            s->m_nLocalSlot = 0;
            if (m_pCourseList->m_numItems != 0 && StartExam(g_pGame->m_sim->m_gameInfo->m_examIdx))
                Open(0x6b000000, 0);
            break;
        }
        case 0x1900000e:
            sprintf(path, "data/NavalAcademy/%s/%s%s/%s.wmv", names[g_pGame->m_sim->m_gameInfo->m_examIdx],
                    m_course, m_pCourseList->GetItem(m_pCourseList->m_sel), m_pCourseList->GetItem(m_pCourseList->m_sel));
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
    ((CPageFore*)FindGameObjectL(0x62000000))->m_title->m_state = 0;
    m_backHighlight->m_state = 0;
    m_pCourseList->Clear();
    g_pGame->m_returnPage = 0x19000000;
    int grade;
    if (g_AcademyResults[g_pGame->m_sim->m_gameInfo->m_examIdx] == -1.0f)
        grade = 0;
    else
        grade = g_pGame->m_sim->m_gameInfo->GetExamGrade(g_pGame->m_sim->m_gameInfo->m_examIdx);
    char* fmt = g_MenuStrings.GetString(0x591);
    STAB_DO(char* s_ = g_MenuStrings.GetString(grade + 0x582); StabFmtCut(m_titleText, sizeof(m_titleText), fmt, "s", StabSLen(s_), s_)) STAB_ORIG(sprintf(m_titleText, fmt, g_MenuStrings.GetString(grade + 0x582)))   // UI-12
    m_bVideo = g_examPassed[g_pGame->m_sim->m_gameInfo->m_examIdx];
    char names[5][50] = {"Navigation", "Naval Artillery", "Flak Artillery", "Torpedoes", "Convoy Attack"};
    char key[20];
    char path[0x100];
    int lang = GetLanguage(0);
    m_course[0] = 0;
    m_pageFile[0] = 0;
    CIniFile ini("data/cfg/Localization.cfg", false);
    itoa(lang, key, 10);   // the old CRT name (oldnames.lib)
    ini.GetPrivateProfileString("NavalAcademy", key, "", m_course, MAX_PATH);
    ini.GetPrivateProfileString("NavalAcademyManual", key, "", m_pageFile, MAX_PATH);
    sprintf(path, "data/NavalAcademy/%s/%s", names[g_pGame->m_sim->m_gameInfo->m_examIdx], m_pageFile);
    FillCourseList(g_pGame->m_sim->m_gameInfo->m_examIdx);
    CLogbook* log = &((CCareer*)g_pGame->m_sim->m_gameInfo)->m_log2;
    log->~CLogbook();
    ((CCareer*)g_pGame->m_sim->m_gameInfo)->m_log2.Load(path, true);
    m_log = (CLogText*)((CCareer*)g_pGame->m_sim->m_gameInfo)->m_log2.m_pFirst;
    m_logCount = ((CCareer*)g_pGame->m_sim->m_gameInfo)->m_log2.m_nCount;
    g_gameMode = 2;
    LoadPageImages(g_pGame->m_sim->m_gameInfo->m_examIdx);
    InitLogText(&m_logStamp, m_logCount, &m_curPage, m_log, m_textItem, m_text, &m_nPages);
    m_pPageImage->m_current = m_curPage;
    if (m_curPage == 0)
        m_prev->m_focusable = 0;
    else
        m_prev->m_focusable = 1;
    if (m_curPage == m_nPages - 1)
        m_next->m_focusable = 0;
    else
        m_next->m_focusable = 1;
    Show(true, 0, true);
}

typedef char size_check_CPageAcademy[sizeof(void *) != 4 || sizeof(CPageAcademy) == 0x193c4 ? 1 : -1];

// Folded (ICF) with CPageCareerHist::Refresh (0x48f060): the vftable slot points there.
void CPageAcademy::Refresh()
{
    MenuPage::Refresh();
    Show(false, 0.001f, true);
}
