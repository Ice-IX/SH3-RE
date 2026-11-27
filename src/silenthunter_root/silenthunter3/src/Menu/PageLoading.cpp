// PageLoading.cpp -- sh3.exe 0x492e10-0x49427f (TU boundaries: Menu/TU_MAP.md).
// sh3.exe.  All functions have complete bodies (MenuStub.h is still included, unused).
// Screen coordinates are the menu's 1024 x 768 layout.
//
// "Page loading" (CLoadingPage, the mission loading screen with the progress path drawn
// on the map) and "Page Load Menu" (CPageLoadMenu, the intro progress bar shown while the
// menus load).  Both report their progress through the FileManager file callback
// (SetFileCallback(page, 0x194e): Message(0x194e, bytes, 0) per chunk) and remember the
// total size in <user>/data/cfg/progress.cfg.
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "../SH3/Game.h"
#include "../SH3/GameShared.h"
#include "MenuStub.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_GWX_LOADING_PATH(vanilla)        vanilla
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_FORCE(cam)
#define MOD_UI_RELEASE(cam)
#define MOD_LOAD_PATH_H(cam, v)             v
#define MOD_LOAD_W(v)                       v
#define MOD_LOAD_H(v)                       v
#endif
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 20
#define LOAD_PROGRESS_MSG 0x194e
static const float s_barColor[4] = { 187.0f / 255.0f, 27.0f / 255.0f, 57.0f / 255.0f, 1.0f };   // rdataA: the object's plain .rdata 0x526510 (nothing reads it: UpdateBar's three uses fold to immediates, the alpha is m_alpha)
extern sVirtual *g_loadProgress;       // 0x56663c (scene.cpp)
extern int g_loadProgressMsg;           // 0x566640
extern char g_LastMission[];            // 0x5fce08 (gameinfo.cpp)
extern char g_customMission[];          // 0x5fd208 (gameinfo.cpp)
extern int g_gameMode;                  // 0x5fd914 (gameinfo.cpp)
extern bool g_bActivated;               // 0x543c1a (Main.cpp)
extern bool g_bFS;                      // 0x543c1b (Main.cpp)
extern CMenuFontList *g_pMenuFonts;     // 0x544998 (Game.cpp)

inline int Clamp(int v, int lo, int hi)
{
    if (v <= hi) {
        if (v < lo)
            v = lo;
    } else
        v = hi;
    return v;
}

inline float MaxF(float a, float b)
{
    return a > b ? a : b;
}

// The sound manager's runtime class, told when a loading screen starts/ends.
inline sRuntimeClass *GetSoundMgrClass()
{
    static sRuntimeClass *cls = sRuntimeClass::GetRuntimeClass("SoundMgr");
    return cls;
}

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
// ctor; same decorated ctor as SH3/Game.cpp's declaration.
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

// The page plus the first m_drawn dots of the progress path.
// FUNCTION: SH3 0x00492e10
void CLoadingPage::Draw(void *c)
{
    if (m_state == 1) {
        sCamera *cam = (sCamera *)c;
        MenuGroup::Draw(cam);
        if (m_point && m_nPath > 0) {
            float w = 8.0f;
            float h = 8.0f;
            if (m_point->textures[0]) {
                w = (float)m_point->textures[0]->width;
                h = (float)m_point->textures[0]->height;
            }
            cam->BeginDrawPrimitive(m_point, 4, false);
            for (int i = 0; i < m_drawn; i++)
                cam->DrawBitmap(m_path[i][0], MOD_LOAD_PATH_H(cam, (float)cam->viewportBottom) - m_path[i][1], w, h, -1.0f,
                                m_color[0], m_color[1], m_color[2], m_alpha * m_color[3],
                                0.0f, 0.0f, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
        }
    }
}

// Loading done: unhooks the progress callback, stores the byte count as this mission's DataSize (so the
// next load of the same mission scales the path correctly), fades the page out (20 frames of 30 ms) and
// returns to the previous page.
// FUNCTION: SH3 0x00492f20
void CLoadingPage::Finish()
{
    g_loadProgress = 0;
    SetFileCallback(0, 0);
    sRuntimeClass *snd = GetSoundMgrClass();
    if (snd)
        snd->Message(0, 0, 0);
    if (m_ini) {
        m_ini->SetPrivateProfileInt(g_LastMission, "DataSize", m_progress, 0);
        m_ini->SaveFile(false);
    }
    Show(false, 0.5f, true);
    for (int i = 20; i; i--) {
        Sleep(30);
        Action(0.033f);
        Message(LOAD_PROGRESS_MSG, 0, 0);
    }
    if (m_map)
        delete m_map;
    m_map = 0;
    Refresh();
    Back();
}

// Redraws the intro bar (at 303, 89; up to 410 x 14 px, dark red) and presents the frame directly:
// loading runs inside one game frame, so the page swaps buffers itself (and quits if the device is lost).
// FUNCTION: SH3 0x00493020
bool CPageLoadMenu::UpdateBar()
{
    m_bar = (int)((double)m_progress / m_total * 410.0);
    m_bar = Clamp(m_bar, 0, 410);
    if (m_bar != m_lastBar) {
        sCamera *cam = &m_camera;
        cam->ClearViewport(3, 0, 0);
        MenuGroup::Draw(cam);
        cam->BeginDrawPrimitive(m_barMat, 4, false);
        cam->DrawBitmap(303.0f, 89.0f, (float)m_bar, 14.0f, -1.0f,
                        s_barColor[0], s_barColor[1], s_barColor[2], m_alpha,
                        0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        if ((g_bActivated || !g_bFS) && BufferSwap() == 2)
            RequestQuit();
    }
    m_lastBar = m_bar;
    return true;
}

// The file callback: p1 = bytes just read (0 = force a redraw).
// FUNCTION: SH3 0x00493120
int CPageLoadMenu::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == LOAD_PROGRESS_MSG) {
        m_progress += p1;
        if (!p1)
            m_lastBar = -1;
        UpdateBar();
    }
    return 0;
}

// FUNCTION: SH3 0x00493160
CLoadingPage::CLoadingPage(CGame *parent, const char *name)
    : MenuPage(parent, name, 0x80000000),
      m_camera(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 20.0f, 0.05f, 0.5f, 1.0f)
{
    char path[1024];

    m_camera.Remove();
    m_text[0] = 0;
    m_map = 0;
    m_point = new sMaterial((unsigned int)-2, 0, 0, 0, 0, 0, 0, 0);
    if (m_point)
        m_point->textures[0] = LoadTgaTexture("data/menu/loading/point.tga", 0x29, 9, 0);
    m_endZone = 0;
    m_endZone = new MenuStaticBmp(this, 0, 0x80000002);
    if (m_endZone) {
        m_endZone->SetBitmap(0, "data/menu/loading/endzone.tga", 0x29, 9, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
        m_endZone->m_frame = 0;
    }
    m_label = new MenuStaticText(this, 0, 0x80000003);
    m_label->MenuText::SetTextEx(m_text, g_pMenuFonts->GetFont(5), 0x10);
    m_label->MoveTo(648.0f, 580.0f, 344.0f, 340.0f, 0.0f);
    m_nPathPts = 0;
    m_nPath = 0;
    m_drawn = 0;
    m_lastDrawn = -1;
    m_total = 0;
    m_progress = 0;
    m_endX = 0;
    m_endY = 0;
    m_color[3] = 1.0f;
    m_color[2] = 1.0f;
    m_color[1] = 1.0f;
    m_color[0] = 1.0f;
    sprintf(path, "%s/data/cfg/progress.cfg", GetUserPath());
    m_ini = new CIniFile(path, false);
}

// FUNCTION: SH3 0x004933c0
//   = sMaterial::`scalar deleting destructor' (local copy for the dllimport class)

// FUNCTION: SH3 0x004933e0
//   = CLoadingPage::`scalar deleting destructor' (~CLoadingPage inlined)

// Same for the mission loading page: the path grows with the bytes loaded; a text (string 0x3c1) is
// drawn under it once g_loadProgress has been cleared (the scene stopped reporting).
// FUNCTION: SH3 0x00493450
bool CLoadingPage::UpdateProgress()
{
    int n = m_nPath;
    m_drawn = (int)((double)m_progress * n / m_total);
    if (m_drawn < 0)
        m_drawn = 0;
    if (m_drawn > n)
        m_drawn = n;
    if (m_drawn != m_lastDrawn) {
        sCamera *cam = &m_camera;
        cam->ClearViewport(3, 0, 0);
        Draw(cam);
        if (!g_loadProgress) {
            MenuFontMetrics *font = (MenuFontMetrics *)g_pGame->GetFonts()->GetFont(0);
            font->DrawText(cam, 312.0f, 600.0f, 400.0f, 32.0f, g_MenuStrings.GetString(0x3c1), 5, (unsigned int)-1,
                           1.0f, 1.0f, 0, 0, 0, 0);
        }
        if ((g_bActivated || !g_bFS) && BufferSwap() == 2)
            RequestQuit();
    }
    m_lastDrawn = m_drawn;
    return true;
}

// FUNCTION: SH3 0x00493570
int CLoadingPage::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == LOAD_PROGRESS_MSG) {
        m_progress += p1;
        if (!p1)
            m_lastDrawn = -1;
        UpdateProgress();
    }
    return 0;
}

// Appends dots along a straight segment, one per pixel of its longer axis.
// FUNCTION: SH3 0x004935b0
void CLoadingPage::AddSegment(float x0, float y0, float x1, float y1)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
    for (int i = 0; i < len && m_nPath < 0x800; i++) {
        float r = 1.0f / len;
        m_path[m_nPath][0] = 1.0f / len * i * dx + x0;
        m_path[m_nPath][1] = r * i * dy + y0;

        m_nPath++;
    }
}

// Shown at start-up over intro.tga; hooks the file callback and fades in (10 frames of 30 ms).  Its
// destructor saves [Intro] DataSize and fades out.
// FUNCTION: SH3 0x00493670
CPageLoadMenu::CPageLoadMenu(MenuItem *parent, const char *name)
    : MenuPage(parent, name, 0x86000000),
      m_camera(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 20.0f, 0.05f, 0.5f, 1.0f)
{
    char path[1024];

    m_camera.Remove();
    m_back = new MenuStaticBmp(this, 0, 0x80000001);
    m_back->SetBitmap(0, "data/menu/Loading/intro.tga", 0, 8, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    m_back->m_frame = 0;
    m_back->MoveTo(0.0f, MOD_LOAD_H(768.0f), MOD_LOAD_W(1024.0f), MOD_LOAD_H(768.0f), 0.0f);   // (modernization build: the loading-screen layout size)
    m_barMat = new sMaterial((unsigned int)-2, 0, 0, 0, 0, 0, 0, 0);
    sprintf(path, "%s/data/cfg/progress.cfg", GetUserPath());
    m_ini = new CIniFile(path, false);
    m_total = m_ini ? m_ini->GetPrivateProfileInt("Intro", "DataSize", 0) : 0;
    if (m_total <= 0)
        m_total = 100000000;
    m_progress = 0;
    m_lastBar = 0;
    m_bar = 0;
    g_loadProgress = this;
    g_loadProgressMsg = LOAD_PROGRESS_MSG;
    SetFileCallback(this, LOAD_PROGRESS_MSG);
    sRuntimeClass *snd = GetSoundMgrClass();
    if (snd)
        snd->Message(0, (unsigned int)this, LOAD_PROGRESS_MSG);
    sCamera *cam = &m_camera;
    cam->SetActive(); MOD_UI_FORCE(cam)   // (modernization build: the loading page in layout pixels)
    ResetAlpha();
    Show(true, 0.3f, true);
    for (int i = 10; i; i--) {
        Sleep(30);
        Action(0.033f);
        m_lastBar = -1;
        UpdateBar();
    }
}

// FUNCTION: SH3 0x004938e0
CPageLoadMenu::~CPageLoadMenu()
{
    MOD_UI_RELEASE(&m_camera) g_loadProgress = 0;   // (modernization build: the camera's loading-mapping slot is freed)
    SetFileCallback(0, 0);
    sRuntimeClass *snd = GetSoundMgrClass();
    if (snd)
        snd->Message(0, 0, 0);
    if (m_ini) {
        m_ini->SetPrivateProfileInt("Intro", "DataSize", m_progress, 0);
        m_ini->SaveFile(false);
    }
    Show(false, 0.3f, true);
    for (int i = 10; i; i--) {
        Sleep(30);
        Action(0.033f);
        m_lastBar = -1;
        UpdateBar();
    }
    Refresh();
    Back();
    if (m_barMat)
        delete m_barMat;
    if (m_ini)
        delete m_ini;
}

// FUNCTION: SH3 0x00493cc0
//   = CPageLoadMenu::`scalar deleting destructor'

// Opens the loading screen for the mission about to load.  The briefing text comes by game mode:
// 3 museum (data/museum/museum.mis), 0 / 4 / 6 the last mission file, 1 / 7 the career patrol's
// description, 2 the custom mission.  media.cfg next to that file, section [Loading]: Map (background
// tga, default map.tga), Path (control points "x,y, x,y, ..." in screen pixels, joined by Bezier
// curves), EndZone (x,y of the marker; absent = none) and Color (r,g,b,a 0..255).  The expected size
// is [<mission file>] DataSize of <user>/data/cfg/progress.cfg (default 100 000 000 bytes).
// FUNCTION: SH3 0x00493ce0
void CLoadingPage::Start(char *mission)
{
    m_total = m_ini ? m_ini->GetPrivateProfileInt(g_LastMission, "DataSize", 0) : 0;
    if (m_total <= 0)
        m_total = 100000000;
    m_progress = 0;
    g_loadProgress = this;
    g_loadProgressMsg = LOAD_PROGRESS_MSG;
    SetFileCallback(this, LOAD_PROGRESS_MSG);
    sRuntimeClass *snd = GetSoundMgrClass();
    if (snd)
        snd->Message(0, (unsigned int)this, LOAD_PROGRESS_MSG);
    m_nPathPts = 0;
    m_nPath = 0;
    m_drawn = 0;
    m_lastDrawn = -1;
    char map[64] = "map.tga";
    char path[0x200];
    char buf[0x1000];
    if (g_pGame->m_sim->m_career) {
        switch (g_gameMode) {
        case 3: {
            strcpy(path, "data/museum/museum.mis");
            CIniFile ini("data/museum/museum.mis", false);
            ini.GetPrivateProfileString("Mission", "Briefing", " ", m_text, 10000);
            break;
        }
        case 0:
        case 4:
        case 6: {
            STAB_DO(StabCopy(path, g_LastMission, sizeof(path))) STAB_ORIG(strcpy(path, g_LastMission))   // UI-44: path[0x200]
            CIniFile ini(g_LastMission, false);
            ini.GetPrivateProfileString("Mission", "Briefing", " ", m_text, 10000);
            break;
        }
        case 1:
        case 7: {
            STAB_DO(StabCopy(path, g_LastMission, sizeof(path))) STAB_ORIG(strcpy(path, g_LastMission))   // UI-44: path[0x200]
            int patrol = g_pGame->m_sim->m_career->m_curPatrol;
            int cur = g_pGame->m_sim->m_career->GetCurrentCareer();
            strncpy(m_text, g_pGame->m_sim->m_career->m_patrols[cur][patrol].m_desc, 10000);
            break;
        }
        case 2: {
            STAB_DO(StabCopy(path, g_customMission, sizeof(path))) STAB_ORIG(strcpy(path, g_customMission))   // UI-44
            CIniFile ini(g_customMission, false);
            ini.GetPrivateProfileString("Mission", "Briefing", " ", m_text, 10000);
            break;
        }
        }
        int sep = FindPathSepReverse(path, 0x200);
        if (STAB_SEL(sep >= 0 && sep + 11 <= (int)sizeof(path), sep >= 0)) {   // UI-44: room for "media.cfg"
            strcpy(path + sep + 1, "media.cfg");
            CIniFile ini(path, false);
            ini.GetPrivateProfileString("Loading", "Map", map, map, 0x40);
            ini.GetPrivateProfileString("Loading", "Path", CP_GWX_LOADING_PATH("59,690, 250,690, 550,690"), buf, 0x1000);
            LoadPath(buf);
            ini.GetPrivateProfileString("Loading", "EndZone", "", buf, 0x1000);
            if (sscanf(buf, "%f,%f", &m_endX, &m_endY) != 2) {
                m_endX = -1.0f;
                m_endY = -1.0f;
            }
            sscanf(ini.GetPrivateProfileStringPtr("Loading", "Color", "255,255,255,255"), "%f,%f,%f,%f",
                   &m_color[0], &m_color[1], &m_color[2], &m_color[3]);
            float *c = m_color;     // FITTED (not original): rgb through a pointer, alpha direct
            c[0] /= 255.0f;
            c[1] /= 255.0f;
            c[2] /= 255.0f;
            m_color[3] /= 255.0f;
        }
    }
    strcpy(path, "data/menu/Loading/");
    strcat(path, map);
    m_camera.SetActive(); MOD_UI_FORCE(&m_camera)   // (modernization build: the loading page in layout pixels)
    m_map = new MenuStaticBmp(this, 0, 0x80000001);
    if (m_map) {
        m_map->SetBitmap(0, path, 0, 8, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
        m_map->m_frame = 0;
        m_map->MoveTo(0.0f, MOD_LOAD_H(768.0f), MOD_LOAD_W(1024.0f), MOD_LOAD_H(768.0f), 0.0f);
    }
    if (m_endX == -1.0f && m_endY == -1.0f)
        m_endZone->m_state = 0;
    m_endZone->MoveTo(m_endX, MOD_LOAD_H(768.0f) - m_endY, 76.0f, 76.0f, 0.0f);
    ResetAlpha();
    Show(true, 0.5f, true);
    for (int i = 20; i; i--) {
        Sleep(30);
        Action(0.033f);
        Message(LOAD_PROGRESS_MSG, 0, 0);
    }
}

// Defined after its caller Start: Start waits for it and is compiled in the end phase, behind
// ??_GCPageLoadMenu, which gives sh3.exe's order (LoadPath 0x493a10, ??_G 0x493cc0, Start 0x493ce0).
// FUNCTION: SH3 0x00493a10
void CLoadingPage::LoadPath(char *str)
{
    m_nPathPts = 0;
    m_nPath = 0;
    m_drawn = 0;
    m_lastDrawn = -1;
    char sep[] = ", ";
    char *tok = strtok(str, sep);
    float *pts = m_pathPts;
    for (; tok && m_nPathPts < sizeof(m_pathPts) / sizeof(m_pathPts[0]); tok = strtok(0, sep))
        pts[m_nPathPts++] = (float)atoi(tok);
    m_nPathPts /= 2;
    for (int i = 0; i < m_nPathPts - 1 && m_nPath < 0x800; i++) {
        float in0, in1, out0, out1, prev[2], cur[2];
        Quat q[2];
        in0 = 0.0f;
        out0 = GetDefBezierTangents(pts, m_nPathPts, 2, i, &in0);
        in1 = 0.0f;
        out1 = GetDefBezierTangents(pts + 1, m_nPathPts, 2, i, &in1);
        GetBezierCoefs(q[0], m_pathPts[i * 2], m_pathPts[i * 2 + 2], in0, out0);
        GetBezierCoefs(q[1], m_pathPts[i * 2 + 1], m_pathPts[i * 2 + 3], in1, out1);
        float dx = m_pathPts[i * 2 + 2] - m_pathPts[i * 2], dy = m_pathPts[i * 2 + 3] - m_pathPts[i * 2 + 1]; float len = __max(fabsf(dx), fabsf(dy));
        prev[0] = m_pathPts[i * 2];
        prev[1] = m_pathPts[i * 2 + 1];
        float lim = len - 1.0f;
        for (int j = 14; j < lim; j += 14) {
            float t[3];     // t, t^2, t^3: one 12-byte frame object (sh3.exe's 0x38..0x44, only t[1] spilled)
            t[0] = j / len;
            t[1] = t[0] * t[0]; t[2] = t[0] * t[0] * t[0];
            cur[0] = q[0].z * t[2] + q[0].y * t[1] + q[0].x * t[0] + q[0].w;
            cur[1] = q[1].z * t[2] + q[1].y * t[1] + q[1].x * t[0] + q[1].w;
            AddSegment(prev[0], prev[1], cur[0], cur[1]);
            prev[0] = cur[0];
            prev[1] = cur[1];
        }
        AddSegment(prev[0], prev[1], m_pathPts[i * 2 + 2], m_pathPts[i * 2 + 3]);
    }
}
