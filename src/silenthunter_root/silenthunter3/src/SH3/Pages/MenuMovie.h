// MenuMovie.h -- the SH3-side menu controls (MenuMovie.cpp, code 0x448d50-0x44aeef):
// "Movie" (0x40e), "Progress bar" (0x40f), "Text Img" (0x412) and "Anim Scroll" (0x413),
// plus the log-text helpers the log/captain-log pages use.  Names are reconstructed.
#pragma once
#include "menucontrols.h"                // MenuItem, MenuStaticBmp, the MCID_ class ids (../Menubase/ via /I)

// The inline virtuals are declared CloneItem, GetClassID, IsKindOf, as menucontrols.h declares them: sh3.exe emits
// the vftable-only ones in that order (0x449d30 CloneItem, 0x449d60 IsKindOf, 0x449d90 `??_G`).  IsKindOf goes through the
// base class's inline.  CMenuProgressBar::Action and the destructors of CMenuProgressBar / CMenuAnimScroll are defined in
// MenuMovie.cpp (the two destructors inline there: only this TU emits these classes' vftables).
class movietex;
class CPageBackground;
// A mission log entry (Mission, list at CGameSim::m_7ec + 0x27c8), as the log pages see it: Mission/Logging.h's CLogText
// (m_lines is CLogEntry::m_nC, IsValid its IsKindOf).
struct CLogMessage {
    virtual void _v0();
    virtual void _v1();
    virtual bool IsValid(int);          // slot 2
    CLogMessage* m_next;                // +0x04
    int _08;
    int m_lines;                        // +0x0c  wrapped lines (0: not laid out yet)
    int _10;
    char* m_text;                       // +0x14
    char* m_title;                      // +0x18
};

// "Movie" (0x40e, 0x23c bytes): a Bink movie played into the item's first bitmap.  Hidden
// (and the background mask shown) while one of 26 game pages is open.
class CMenuMovie : public MenuItem {
public:
    CMenuMovie(MenuItem* parent, const char* name, unsigned int id);   // 0x448dd0
    CMenuMovie(CMenuMovie& src, MenuItem* parent);                     // 0x448f70
    virtual ~CMenuMovie() {}

    virtual MenuItem* CloneItem(MenuItem* parent) { return new CMenuMovie(*this, parent); }
    virtual unsigned int GetClassID() { return MCID_MOVIE; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_MOVIE || MenuItem::IsKindOf(id); }
    virtual void Action(float dt);                                      // 0x449290
    virtual void Draw(void* cam);                                       // 0x449120
    // Opens a Bink movie (texFlags/texFormat/color are passed to the bitmap slot).
    void Load(int a, char* file, int texFlags, int texFormat, int color);   // 0x449ed0

    movietex* m_movie;                  // +0x0c8
    char m_file[0x100];                 // +0x0cc  MovieName (menu ini)
    sRuntimeInstance* m_pages[26];      // +0x1cc  pages that hide the movie
    CPageBackground* m_background;      // +0x234  page 0xf0000000
    bool m_loop;                        // +0x238
};

// "Progress bar" (0x40f, 0xfc bytes).
class CMenuProgressBar : public MenuStaticBmp {
public:
    CMenuProgressBar(MenuItem* parent, const char* name, unsigned int id, float r0, float g0, float b0,
                     float r1, float g1, float b1, float value, bool horizontal, bool dir, const char* text,
                     float tr, float tg, float tb, int border);   // 0x449fe0
    CMenuProgressBar(CMenuProgressBar& src, MenuItem* parent);     // 0x44a1a0
    virtual ~CMenuProgressBar();                                    // 0x44a150

    virtual MenuItem* CloneItem(MenuItem* parent) { return new CMenuProgressBar(*this, parent); }
    virtual unsigned int GetClassID() { return MCID_PROGRESS_BAR; }
    virtual bool IsKindOf(unsigned int id)
    {
        return id == MCID_PROGRESS_BAR || MenuStaticBmp::IsKindOf(id);
    }
    virtual void Action(float dt);         // 0x449590
    virtual void Draw(void* cam);                                   // 0x44a2b0
    virtual void SetText(char* text);                               // 0x44a270 (MenuText slot 3)

    float m_rgb[2][3];                  // +0x0d4  empty / full colour
    float m_value;                      // +0x0ec  0..1
    bool m_horizontal;                  // +0x0f0
    bool m_dir;                         // +0x0f1
    char* m_charText;                   // +0x0f4  CharText
    int m_border;                       // +0x0f8
};

// "Text Img" (0x412, 0x50dc bytes): pages of mission log messages.
class CMenuTextImg : public MenuItem {
public:
    CMenuTextImg(MenuItem* parent, const char* name, unsigned int id);   // 0x4495a0
    CMenuTextImg(CMenuTextImg& src, MenuItem* parent);                   // 0x449610
    virtual ~CMenuTextImg() {}

    virtual MenuItem* CloneItem(MenuItem* parent) { return new CMenuTextImg(*this, parent); }
    virtual unsigned int GetClassID() { return MCID_TEXT_IMG; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_TEXT_IMG || MenuItem::IsKindOf(id); }
    virtual void Action(float dt);                                      // 0x44aeb0
    virtual void Draw(void* cam);                                       // 0x44ade0

    void CountPages();                                                  // 0x4496a0
    void Layout();                                                      // 0x44a940
    void DrawPage(void* cam, int page);                                 // 0x44a9f0

    int m_pages;                        // +0x0c8
    int m_page;                         // +0x0cc
    int m_layoutStamp;                  // +0x0d0
    CLogMessage* m_list;                // +0x0d4
    int m_stamp;                        // +0x0d8
    char m_buffer[0x5000];              // +0x0dc
};

// "Anim Scroll" (0x413, 0x1088 bytes): scrolling text lines (credits).
class CMenuAnimScroll : public MenuItem {
public:
    CMenuAnimScroll(MenuItem* parent, const char* name, unsigned int id);   // 0x449a70
    CMenuAnimScroll(CMenuAnimScroll& src, MenuItem* parent);               // 0x449af0
    virtual ~CMenuAnimScroll();

    virtual MenuItem* CloneItem(MenuItem* parent) { return new CMenuAnimScroll(*this, parent); }
    virtual unsigned int GetClassID() { return MCID_ANIM_SCROLL; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_ANIM_SCROLL || MenuItem::IsKindOf(id); }
    virtual void Action(float dt);                                      // 0x449bb0
    virtual void Draw(void* cam);                                       // 0x44aba0
    void Restart();                                                     // 0x449b80
    void AddLine(char* s) { m_lines[m_numLines] = s; m_numLines++; }

    char* m_lines[1000];                // +0x0c8
    int m_1068;                         // +0x1068
    float m_speed;                      // +0x106c
    int m_numLines;                     // +0x1070
    int m_spacing;                      // +0x1074  pixels per line
    int m_1078;                         // +0x1078
    int m_107c;                         // +0x107c
    float m_time;                       // +0x1080
    int m_lineHeight;                   // +0x1084  visible lines
};

// Log text helpers (used by the captain log / log pages).
void BuildLogText(CLogMessage* msg, char* out);                                         // 0x449720
void LayoutLogText(CLogMessage* list, MenuItem* item, int* stamp, int value, char* buffer);   // 0x4497b0
void CountLogPages(int* pages, CLogMessage* list, MenuItem* item);                      // 0x449850
void DrawLogText(void* cam, int page, int pages, MenuItem* item, CLogMessage* list, char* buffer);   // 0x4498c0
void InitLogText(int* stamp, int value, int* page, CLogMessage* list, MenuItem* item, char* buffer,
                 int* pages);                                                           // 0x449a20
void ResetMenuCursor();                                                                 // 0x448d50
