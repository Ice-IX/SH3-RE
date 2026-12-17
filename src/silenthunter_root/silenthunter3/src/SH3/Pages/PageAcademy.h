// PageAcademy.h -- the "Page Academy" menu page (id 0x19000000): one naval academy course
// (description pages, exam mission or video).  Names reconstructed.  Image: sh3.exe.
#pragma once
#include "menucontrols.h"         // ../Menubase/ via /I

class CPageAcademy : public MenuPage {
public:
    CPageAcademy(MenuItem* parent, const char* name);
    virtual ~CPageAcademy() {} virtual void Refresh();   // == CPageCareerHist::Refresh (0x48f060) (ICF)
    virtual int Message(int msg, unsigned int id, unsigned int p);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void SaveScrollOrigin();
    void LoadPageImages(int course);        // 0x46d790
    void FillCourseList(int course);        // 0x46db80
    bool StartExam(int arg);                // 0x46df70

    int m_nPages;                   // +0x108  text pages (DrawLogText)
    int m_curPage;                  // +0x10c  current page
    int m_logStamp;                 // +0x110
    bool m_bVideo;                  // +0x114  false: mission, true: video
    char m_course[0x104];           // +0x115  course folder (data/NavalAcademy/<name>/<course>)
    char m_pageFile[0x104];         // +0x219  page file of the course
    MenuItem* m_backButton;         // +0x320  0x1900001c
    MenuStatBmpArray* m_pPageImage; // +0x324  0x19000001  page image
    MenuItem* m_backHighlight;      // +0x328  0x1900001d
    MenuItem* m_pageName;           // +0x32c  0x19000008  "ACADEMY" (Name=PageName); the naval academy sets the course name into it
    MenuItem* m_textItem;           // +0x330  0x19000007
    MenuItem* m_title;              // +0x334  0x19000006
    MenuControl* m_prev;            // +0x338  0x19000003
    MenuControl* m_next;            // +0x33c  0x19000009
    MenuItem* m_tutorialButton;     // +0x340  0x1900000e  "View Tutorial"
    MenuItem* m_startButton;        // +0x344  0x1900000d  "Start"
    MenuCheckBox* m_mission;        // +0x348  0x1900000a
    MenuCheckBox* m_video;          // +0x34c  0x19000004
    MenuListBox* m_pCourseList;     // +0x350  0x19000005  course list
    char m_titleText[0x3b8 - 0x354];    // +0x354
    CLogText* m_log;                // +0x3b8  the log book's first entry
    int m_unused_3bc;               // +0x3bc  set to 0 by the ctor, never read
    int m_logCount;                 // +0x3c0
    char m_text[0x193c4 - 0x3c4];   // +0x3c4
};
