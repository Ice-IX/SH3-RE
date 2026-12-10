// PageLoading.h -- "Page loading", the mission loading screen (code in PageLoading.cpp, sh3.exe 0x492e10-0x49427f).
#ifndef MENU_PAGELOADING_H
#define MENU_PAGELOADING_H
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"   // CIniFile
#include "menucontrols.h"                  // MenuPage, MenuStaticText, MenuStaticBmp (../Menubase/ via /I)
#ifdef MOD_ENABLED
#include "../Modernization/Modernization.h"   // MOD_UI_RELEASE
#elif !defined(MOD_UI_RELEASE)                  // the byte-identical build: the vanilla tokens
#define MOD_UI_RELEASE(cam)
#endif
class CGame;

// "Page loading" (0x7238 bytes; vtable 0x526550/0x526548/0x52652c).
class CLoadingPage : public MenuPage {
public:
    CLoadingPage(CGame *parent, const char *name);      // 0x493160
    virtual __forceinline ~CLoadingPage()
    {
        MOD_UI_RELEASE(&m_camera) if (m_ini)   // (modernization build: the camera's loading-mapping slot is freed)
            delete m_ini;
        if (m_point)
            delete m_point;
    }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Draw(void *cam);
    void Start(char *mission);          // 0x493ce0
    void Finish();                      // 0x492f20
    bool UpdateProgress();
    void AddSegment(float x0, float y0, float x1, float y1);
    void LoadPath(char *path);
    void ReadBriefing(const char *file)
    {
        CIniFile ini(file, false);
        ini.GetPrivateProfileString("Mission", "Briefing", " ", m_text, 10000);
    }

    int m_progress;                     // +0x108 bytes loaded
    int m_total;                        // +0x10c bytes expected
    char m_text[0x2710];                // +0x110 briefing text shown at the right (max 10000 chars)
    MenuStaticText *m_label;            // +0x2820
    MenuStaticBmp *m_map;               // +0x2824 the background map (data/menu/Loading/<Map>)
    MenuStaticBmp *m_endZone;           // +0x2828 the target-zone marker (endzone.tga, 76 x 76)
    sMaterial *m_point;                 // +0x282c the dot the progress path is drawn with (point.tga)
    float m_pathPts[0x200];             // +0x2830 x,y pairs read from the cfg
    int m_nPathPts;                     // +0x3030 number of control points (pairs)
    float m_path[0x800][2];             // +0x3034 the path as dots one pixel apart (max 2048)
    int m_nPath;                        // +0x7034
    int m_drawn;                        // +0x7038 dots drawn so far (progress * m_nPath / total)
    int m_lastDrawn;                    // +0x703c -1 forces a redraw
    float m_color[4];                   // +0x7040 dot colour 0..1 ("Color", 0..255 in the cfg)
    float m_endX;                       // +0x7050 end zone ("EndZone" x,y; -1,-1: none)
    float m_endY;                       // +0x7054
    sCamera m_camera;                   // +0x7058
    CIniFile *m_ini;                    // +0x7234
};

// "Page Load Menu" (0x300 bytes; vtable 0x5266b8/0x5266ac/0x526690).  Created by CGame's
// ctor (SH3/Game.cpp).
class CPageLoadMenu : public MenuPage {
public:
    CPageLoadMenu(MenuItem *parent, const char *name);  // 0x493670
    virtual ~CPageLoadMenu();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    bool UpdateBar();

    int m_progress;                     // +0x108 bytes loaded
    int m_total;                        // +0x10c bytes expected ([Intro] DataSize of progress.cfg)
    int m_bar;                          // +0x110 bar length in pixels (0..410)
    int m_lastBar;                      // +0x114 -1 forces a redraw
    MenuStaticBmp *m_back;              // +0x118
    sMaterial *m_barMat;                // +0x11c
    sCamera m_camera;                   // +0x120
    CIniFile *m_ini;                    // +0x2fc
};

#endif
