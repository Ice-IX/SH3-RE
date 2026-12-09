// MenuMovie.cpp -- the SH3-side menu controls: "Movie" (0x40e), "Progress bar" (0x40f),
// "Text Img" (0x412), "Anim Scroll" (0x413) and the log-text helpers.
// TU name reconstructed; code 0x448d50-0x44aeef, .rdata 0x520af0-0x520f23.  sh3.exe.
// These are the menu control classes the generic menu library (menubase) does not have; the
// menu ini creates them by class ID (CGame::LoadMenus / CreateControl in Game.cpp).
#include "MenuMovie_inl.h"        // <math.h>, <string>, PagesC_ext.h, FastFtoi: the TU's own PCH (SH3/build.json)
#include "../../Stability/Stability.h"
// Emission order (sh3.exe 0x448d50-0x44aeef; re/docs/cl-emission-order.md, codegen-recipes item 172). Under /Yu the PCH
// inlines (operator new[] / delete[], SetVec3, FastFtoi, MenuItem::IsKindOf, ~MenuStaticBmp) get their IL behind the TU's
// text, so every function that uses one is an end-phase function: the classes' vftable-only virtuals (CloneItem, IsKindOf,
// `??_G`: 0x449d30..), then Load, the progress bar's members, Layout / DrawPage (BuildLogText is defined behind them),
// `??_GCMenuAnimScroll` + its Draw (the inline destructor is defined in front of Draw), and in the second sweep
// CMenuProgressBar::CloneItem and CMenuTextImg's Draw / Action (defined in front of the members they call). The four
// GetClassID are referenced directly by the constructors (the default item name), so they are compiled at their classes.
// FITTED (emission order): ResetMenuCursor is defined in front of MenuMovie.h, because sh3.exe has it in front of the
// four GetClassID, i.e. in front of the class definitions.

// Hides the system cursor, selects menu cursor 0 and puts the menu mouse position at 0, 0.
// FUNCTION: SH3 0x00448d50
void ResetMenuCursor()
{
    if (g_MenuInput.IsSystemCursorVisible())
        g_MenuInput.ShowSystemCursor(false);
    g_MenuInput.ShowMenuCursor(0);
    g_MenuInput.m_mouseX = 0;
    g_MenuInput.m_mouseY = 0;
}

#include "MenuMovie.h"                // the four classes: their GetClassID are emitted here (0x448d90..0x448dc0)
#include "PageBackground.h"
#include "../../movietex/movietex.h"
static const float s_fScrollFade = 0.25f;   // 0x520af0, the head of the object's plain .rdata (4 bytes and 4 of alignment in front of the names table): CMenuAnimScroll::Draw reads it at both fade sites instead of the pooled 0.25f (fableL7)
// Default item names per class ID 0x400..0x413 (this TU's copy, 0x520af8).
static const char s_MenuTypeNames[20][16] = {
    "Menu item", "Menu focus itm", "Menu group", "Menu page", "Menu", "Static text", "Static bmp",
    "Stat bmp array", "Button", "Check box", "Slider", "Edit box", "Radio", "List box", "Movie",
    "Progress bar", "Scroll text", "Horiz list box", "Text Img", "Anim Scroll",
};

// A mission log entry (Mission, list at CGameSim::m_7ec + 0x27c8), as these helpers see it.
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

// movietex (movietex.act) fields the movie control sets.
struct CMovieTexView {
    char _pad_00[0x40];
    char* m_file;                       // +0x40
    char _pad_44[0x4c - 0x44];
    int m_4c;                           // +0x4c
    int _50;
    int m_54;                           // +0x54
    int m_58;                           // +0x58
    char _pad_5c[0x68 - 0x5c];
    int m_frame;                        // +0x68
    char _pad_6c[0x8c - 0x6c];
    int m_8c;                           // +0x8c
    bool m_90;                          // +0x90
};
inline CMovieTexView* MovieTex(movietex* m) { return (CMovieTexView*)m; }

// The menu font (game/font.h CFontBase) with the flags as they are passed here.
class CFontBase {
public:
    virtual ~CFontBase();
    virtual void Reload(char* name);
    virtual int Render(sCamera* cam, float x, float y, float w, float h, char* text, unsigned short flags,
                       unsigned int color, float sx, float sy, bool additive, int* lines, int* drawn,
                       int firstLine);                                  // [2]
    virtual void DrawString(sCamera* cam, float x, float y, char* text, unsigned int color, float sx, float sy,
                            bool additive);                             // [3]
    virtual int GetLineHeight(float scale);                             // [4]
    int GetLinesFit(float height, float scale);                         // 0x50de00
    int ComputeLines(float x, float y, float w, float h, char* text, unsigned short flags, float sx,
                     float sy);                                         // 0x50e280
};

// The game pages that hide the background movie.
inline sRuntimeInstance* FindPage(unsigned id)    // not static: no unreferenced local copy in the object
{
    return g_pGame ? g_pGame->m_children->sRuntimeInstance::FindByID(id, 0, 0) : NULL;
}

// FUNCTION: SH3 0x00448dd0
CMenuMovie::CMenuMovie(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : s_MenuTypeNames[GetClassID() - MCID_ITEM], id)
{
    m_loop = false;
    m_movie = NULL;
    m_file[0] = 0;
    unsigned int ids[26] = {
        0x04000000, 0x07000000, 0x66000000, 0x06000000, 0x08000000, 0x09000000, 0x12000000,
        0x13000000, 0x14000000, 0x15000000, 0x0b000000, 0x0c000000, 0x18000000, 0x17000000,
        0x19000000, 0x1c000000, 0x1b000000, 0x67000000, 0x64000000, 0x35000000, 0x51000000,
        0x58000000, 0x57000000, 0x52000000, 0x59000000, 0x50000000,
    };
    for (int i = 0; i < 26; i++)
        m_pages[i] = FindPage(ids[i]);
    m_background = (CPageBackground*)FindPage(0xf0000000);
}

// FUNCTION: SH3 0x00448f70
CMenuMovie::CMenuMovie(CMenuMovie& src, MenuItem* parent)
    : MenuItem(src, parent)
{
    m_movie = NULL;
    m_loop = src.m_loop;
    strcpy(m_file, src.m_file);
    unsigned int ids[26] = {
        0x04000000, 0x07000000, 0x66000000, 0x06000000, 0x08000000, 0x09000000, 0x12000000,
        0x13000000, 0x14000000, 0x15000000, 0x0b000000, 0x0c000000, 0x18000000, 0x17000000,
        0x19000000, 0x1c000000, 0x1b000000, 0x67000000, 0x64000000, 0x35000000, 0x51000000,
        0x58000000, 0x57000000, 0x52000000, 0x59000000, 0x50000000,
    };
    for (int i = 0; i < 26; i++)
        m_pages[i] = FindPage(ids[i]);
    m_background = (CPageBackground*)FindPage(0xf0000000);
}

// The menu background movie is neither drawn nor advanced while the barracks page (CGame::m_barracks)
// or one of the 26 pages of m_pages (career, museum, academy, multiplayer lobby pages, ...)
// is open; then the background page's mask is hidden too.  The movie texture is drawn with a
// vertical texture offset of frame / texture height.
// FUNCTION: SH3 0x00449120
void CMenuMovie::Draw(void* cam)
{
    MenuItem* game = (MenuItem*)g_pGame->m_barracks;
    if (game && game->m_state == 1)
        return;
    for (int i = 0; i < 26; i++) {
        MenuItem* page = (MenuItem*)m_pages[i];
        if (page && page->m_state == 1) {
            m_background->m_mask->m_state = 0;
            return;
        }
    }
    if (m_mats && m_mats[0]->textures[0] && !(m_alpha < 1e-5f) && m_state) {
        m_background->m_mask->m_state = 1;
        float x, y;
        GetAbsPos(&x, &y);
        float v;
        if (m_movie)
            v = (float)MovieTex(m_movie)->m_frame / m_mats[0]->textures[0]->height;
        else
            v = 0;
        sCamera* c = (sCamera*)cam;
        c->BeginDrawPrimitive(m_mats[0], 4, false);
        c->DrawBitmap(x, y, m_w, m_h, -1.0f, m_tint[0], m_tint[1], m_tint[2], m_tint[3] * m_alpha,
                      0, v, 1.0f, -v);
        c->EndDrawPrimitive();
        MenuItem::Draw(cam);
    }
}

// FUNCTION: SH3 0x00449290
void CMenuMovie::Action(float dt)
{
    MenuItem* game = (MenuItem*)g_pGame->m_barracks;
    if (game && game->m_state == 1)
        return;
    for (int i = 0; i < 26; i++) {
        MenuItem* page = (MenuItem*)m_pages[i];
        if (page && page->m_state == 1) {
            m_background->m_mask->m_state = 0;
            return;
        }
    }
    if (m_state) {
        m_background->m_mask->m_state = 1;
        MenuItem::Action(dt);
        m_movie->Action(dt);
    }
}

// Attaches a movietex controller (movietex.act) to the control's first bitmap and points it at
// `file` (MovieName of the menu ini); m_loop selects the looping play mode (2 + m_loop).
// FUNCTION: SH3 0x00449ed0
void CMenuMovie::Load(int a, char* file, int texFlags, int texFormat, int color)
{
    MenuMaterials::SetBitmap(0, NULL, texFlags, texFormat, color, 0, 0, 1.0f, 1.0f);
    m_frame = 2;
    m_movie = new movietex((sRuntimeInstance**)&m_mats[0]->controllers, NULL);
    m_movie->Assign(m_mats[0], 0, 0);
    char* name = new char[0x100];
    MovieTex(m_movie)->m_file = name;
    strcpy(MovieTex(m_movie)->m_file, file);
    MovieTex(m_movie)->m_4c = 0x1a;
    MovieTex(m_movie)->m_54 = (m_loop != 0) + 2;
    MovieTex(m_movie)->m_58 = 0;
    MovieTex(m_movie)->m_8c = 0xff;
    MovieTex(m_movie)->m_90 = false;
    m_movie->Action(0);
}

// A screen quad for sCamera::DrawPrimitive (4 points of 15 floats).
struct SQuadPoint {
    float x, y, z;
    float r, g, b, a;
    float u, v;
    float s, t;
    int _b[4];
};
struct SQuad {
    SQuadPoint p[4];
};
// FUNCTION: SH3 0x00449330
void MakeQuad(SQuad& out, float x0, float y0, float x1, float y1, float* c0, float* c1, float* c2, float* c3,
               float a)
{
    SQuad q;
    q.p[0].x = x0;
    q.p[0].y = y0;
    q.p[0].z = -1.0f;
    q.p[0].r = c0[0];
    q.p[0].g = c0[1];
    q.p[0].b = c0[2];
    q.p[0].a = a;
    q.p[0].u = 0;
    q.p[0].v = 1.0f;
    q.p[0].s = 0;
    q.p[0].t = 0;
    memset(q.p[0]._b, 0, sizeof(q.p[0]._b));
    q.p[1].x = x1;
    q.p[1].y = y0;
    q.p[1].z = -1.0f;
    q.p[1].r = c1[0];
    q.p[1].g = c1[1];
    q.p[1].b = c1[2];
    q.p[1].a = a;
    q.p[1].u = 1.0f;
    q.p[1].v = 1.0f;
    q.p[1].s = 0;
    q.p[1].t = 0;
    memset(q.p[1]._b, 0, sizeof(q.p[1]._b));
    q.p[2].x = x1;
    q.p[2].y = y1;
    q.p[2].z = -1.0f;
    q.p[2].r = c2[0];
    q.p[2].g = c2[1];
    q.p[2].b = c2[2];
    q.p[2].a = a;
    q.p[2].u = 1.0f;
    q.p[2].v = 0;
    q.p[2].s = 0;
    q.p[2].t = 0;
    memset(q.p[2]._b, 0, sizeof(q.p[2]._b));
    q.p[3].x = x0;
    q.p[3].y = y1;
    q.p[3].z = -1.0f;
    q.p[3].r = c3[0];
    q.p[3].g = c3[1];
    q.p[3].b = c3[2];
    q.p[3].a = a;
    q.p[3].u = 0;
    q.p[3].v = 0;
    q.p[3].s = 0;
    q.p[3].t = 0;
    memset(q.p[3]._b, 0, sizeof(q.p[3]._b));
    out = q;
}

// Out of line (sh3.exe has it between MakeQuad and the CMenuTextImg constructor).
// FUNCTION: SH3 0x00449590
void CMenuProgressBar::Action(float dt)
{
    MenuItem::Action(dt);
}

// Inline and in front of the constructor: `??_G` (0x44a130) is compiled on demand behind the constructor and calls it,
// and the destructor follows `??_G` (sh3.exe: constructor, IsKindOf, `??_G`, destructor).
// FUNCTION: SH3 0x0044a150
inline CMenuProgressBar::~CMenuProgressBar()
{
    if (m_charText)
        delete[] m_charText;
}

// FUNCTION: SH3 0x00449fe0
CMenuProgressBar::CMenuProgressBar(MenuItem* parent, const char* name, unsigned int id, float r0, float g0,
                                   float b0, float r1, float g1, float b1, float value, bool horizontal,
                                   bool dir, const char* text, float tr, float tg, float tb, int border)
    : MenuStaticBmp(parent, name ? name : s_MenuTypeNames[GetClassID() - MCID_ITEM], id)
{
    MenuMaterials::SetBitmap(0, "", 0, 0, (unsigned int)-2, 0, 0, 1.0f, 1.0f);
    m_rgb[0][0] = r0;
    m_rgb[0][1] = g0;
    m_rgb[0][2] = b0;
    m_rgb[1][0] = r1;
    m_rgb[1][1] = g1;
    m_rgb[1][2] = b1;
    m_value = value;
    m_horizontal = horizontal;
    m_dir = dir;
    m_border = border;
    STAB_DO(if (!text) text = "") if (text) {   // SH3A-17: never an uninitialised caption pointer
        m_charText = new char[STAB_SEL(strlen(text) + 1 > 0x19 ? strlen(text) + 1 : 0x19, 0x19)];   // SH3A-17: a longer caption gets its own size
        strcpy(m_charText, text);
    }
    m_tint[0] = tr;
    m_tint[1] = tg;
    m_tint[2] = tb;
}

// FUNCTION: SH3 0x0044a1a0
CMenuProgressBar::CMenuProgressBar(CMenuProgressBar& src, MenuItem* parent)
    : MenuStaticBmp(src, parent)
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            m_rgb[i][j] = src.m_rgb[i][j];
    m_value = src.m_value;
    m_horizontal = src.m_horizontal;
    m_dir = src.m_dir;
    STAB_DO(m_border = src.m_border; if (!src.m_charText) { m_charText = new char[1]; m_charText[0] = 0; }) if (src.m_charText) {   // SH3A-17
        m_charText = new char[STAB_SEL(strlen(src.m_charText) + 1 > 0x19 ? strlen(src.m_charText) + 1 : 0x19, 0x19)];   // SH3A-17
        strcpy(m_charText, src.m_charText);
    }
    m_tint[0] = src.m_tint[0];
    m_tint[1] = src.m_tint[1];
    m_tint[2] = src.m_tint[2];
}

// FUNCTION: SH3 0x0044a270
void CMenuProgressBar::SetText(char* text)
{
    if (m_charText)
        delete[] m_charText;
    STAB_DO(if (!text) text = (char*)"") m_charText = new char[STAB_SEL(strlen(text) + 1 > 0x19 ? strlen(text) + 1 : 0x19, 0x19)];   // SH3A-17
    strcpy(m_charText, text);
}

// Draws the bar: a dark frame, the caption (when it fits), the filled part (a gradient between
// the two colours) and the empty part (grey) as screen quads.
inline void SubVec3(float* d, float* a, float* b) { d[0] = a[0] - b[0]; d[1] = a[1] - b[1]; d[2] = a[2] - b[2]; }
inline void ScaleVec3(float* v, float s) { v[0] *= s; v[1] *= s; v[2] *= s; }
inline void AddVec3(float* v, float* a) { v[0] += a[0]; v[1] += a[1]; v[2] += a[2]; }
// FUNCTION: SH3 0x0044a2b0 (the gradient as three inline vector helpers, `m_dir ? 1 : -1`, `th + (..)` sums; the two horizontal-only quads convert m_border in place, the four others through an `int b` local: no conversion temp shared by more than two calls, so `f` opens the frame group that every int conversion joins, codegen-recipes item 170)
void CMenuProgressBar::Draw(void* cam)
{
    if (m_alpha < 0.00001f)
        return;
    if (!m_state)
        return;
    sCamera* c = (sCamera*)cam;
    float x, y;
    GetAbsPos(&x, &y);
    SetVec3(m_mats[0]->colorVec, 0.3f, 0.3f, 0.3f);
    m_mats[0]->alpha = 1.0f;
    float a = m_tint[3] * m_alpha;
    c->BeginDrawPrimitive(m_mats[0], 4, false);
    c->DrawBitmap(x, y, m_w, m_h, -1.0f, 0.3f, 0.3f, 0.3f, 1.0f, 0, 0, 1.0f, 1.0f);
    c->EndDrawPrimitive();
    if (m_tint[0] == 0 && m_tint[1] == 0 && m_tint[2] == 0) {
        float* rgb = m_rgb[m_horizontal != 0];
        m_tint[0] = rgb[0];
        m_tint[1] = rgb[1];
        m_tint[2] = rgb[2];
    }
    MenuFontMetrics* font = (MenuFontMetrics*)g_pMenuFonts->GetFont(m_horizontal ? 6 : 1);
    int tw = font->GetTextWidth(m_charText, 1.0f);
    int th = font->m_height;
    if (tw < m_w - 3.0f) {
        Quat q;
        q.x = m_tint[0];
        q.y = m_tint[1];
        q.z = m_tint[2];
        q.w = a;
        font->DrawText(c, x, y, m_w, m_h, m_charText, m_horizontal ? 4 : 9, QuatToColor(q), 1.0f, 1.0f, 0, 0, 0, 0);
    } else {
        th = 0;
        tw = 0;
    }
    SQuad quad;
    sPoint* pts[5];
    pts[0] = (sPoint*)&quad.p[0];
    pts[1] = (sPoint*)&quad.p[1];
    pts[2] = (sPoint*)&quad.p[2];
    pts[3] = (sPoint*)&quad.p[3];
    pts[4] = NULL;
    float grey[3];
    grey[0] = 0.1882353f;
    grey[1] = 0.1882353f;
    grey[2] = 0.1882353f;
    c->BeginDrawPrimitive(m_mats[0], 4, false);
    float cur[3];
    SubVec3(cur, m_rgb[0], m_rgb[1]);
    float f = (float)(m_dir ? 1 : -1) * m_value;
    ScaleVec3(cur, f);
    AddVec3(cur, m_rgb[m_dir != 0]);
    if (m_dir) {
        if (m_horizontal)
            MakeQuad(quad, x + (float)m_border + tw, y - (float)m_border, x + (float)m_border + tw + (m_w - (float)(m_border * 2) - tw) * m_value,
                     y - m_h + (float)m_border, m_rgb[1], cur, cur, m_rgb[1], a);
        else { int b = m_border;   // the quads of a vertical bar take the border through an int local, the two horizontal-only ones read m_border in place (see the note above)
            MakeQuad(quad, x + b, y - b, x + m_w - b, y - (m_h - (float)(b * 2) - th) * m_value - b,
                     m_rgb[1], m_rgb[1], cur, cur, a); }
        c->DrawPrimitive(pts, true);
        if (m_value != 1.0f && !m_horizontal) { int b = m_border;
            MakeQuad(quad, x + b, th + (y - m_h + b), x + m_w - b,
                     y - (m_h - (float)(b * 2) - th) * m_value - b, grey, grey, grey, grey, a);
            c->DrawPrimitive(pts, true);
        }
    } else { int b = m_border;
        MakeQuad(quad, x + b, th + (y - m_h + b + (m_h - (float)(b * 2) - th) * m_value), x + m_w - b,
                 th + (y - m_h + b), cur, cur, m_rgb[0], m_rgb[0], a);
        c->DrawPrimitive(pts, true);
        if (m_value != 1.0f && !m_horizontal) { int b = m_border;
            MakeQuad(quad, x + b, y - b, x + m_w - b, th + (y - m_h + (m_h - (float)(b * 2) - th) * m_value + b),
                     grey, grey, grey, grey, a);
            c->DrawPrimitive(pts, true);
        }
    }
    if (m_value != 1.0f && m_horizontal) {
        MakeQuad(quad, x + (float)m_border + tw + (m_w - (float)(m_border * 2) - tw) * m_value, y - m_h + (float)m_border, x + m_w - (float)m_border, y - (float)m_border,
                 grey, grey, grey, grey, a);
        c->DrawPrimitive(pts, true);
    }
    c->EndDrawPrimitive();
}

// FUNCTION: SH3 0x004495a0
CMenuTextImg::CMenuTextImg(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : s_MenuTypeNames[GetClassID() - MCID_ITEM], id)
{
    m_layoutStamp = 0;
    m_page = 0;
    m_pages = 0;
    m_list = NULL;
    m_stamp = 0;
    m_buffer[0] = 0;
}

// FUNCTION: SH3 0x00449610
CMenuTextImg::CMenuTextImg(CMenuTextImg& src, MenuItem* parent)
    : MenuItem(src, parent)
{
    m_pages = src.m_pages;
    m_page = src.m_page;
    m_layoutStamp = src.m_layoutStamp;
    m_list = src.m_list;
    m_stamp = src.m_stamp;
    strcpy(m_buffer, src.m_buffer);
}

// FUNCTION: SH3 0x0044ade0
void CMenuTextImg::Draw(void* cam)
{
    if (!(m_alpha < 1e-5f) && m_state) {
        float x, y;
        GetAbsPos(&x, &y);
        if (m_font && m_text && *m_text)
            ((CFontBase*)m_font)->Render((sCamera*)cam, x, y, m_w, m_h, m_text, (unsigned short)m_format,
                                         QuatToColor(*(Quat*)m_tint), 1.0f, 1.0f, false, 0, 0, 0);
        DrawPage(cam, m_page);
        MenuItem::Draw(cam);
    }
}

// FUNCTION: SH3 0x0044aeb0
void CMenuTextImg::Action(float dt)
{
    if (m_state == 1) {
        if (m_layoutStamp != m_stamp) {
            Layout();
            CountPages();
        }
        MenuItem::Action(dt);
    }
}

// Paging of the log messages: a page holds as many whole messages (title line + text lines,
// plus one blank line each) as fit into the item's height in the font's line height.
// m_layoutStamp != m_stamp makes Action re-measure (messages with m_lines == 0) and recount.
// (As in sh3.exe, an invalid message is skipped without testing the next pointer for NULL.)
// FUNCTION: SH3 0x004496a0
void CMenuTextImg::CountPages()
{
    m_pages = 0;
    int lines = ((CFontBase*)m_font)->GetLinesFit(m_h, 1.0f);
    int used = 0;
    CLogMessage* msg = m_list;
    while (msg) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01: several invalid messages, or one last
            msg = msg->m_next;
        if (msg->m_lines + used < lines) {
            used += msg->m_lines + 1;
            msg = msg->m_next;
        } else {
            STAB_DO(if (!used) { m_pages++; msg = msg->m_next; continue; }) used = 0;   // SH3A-01: a message taller than the box is a page of its own (the loop never ended)
            m_pages++;
        }
    }
    if (used)
        m_pages++;
}

// FUNCTION: SH3 0x0044a940
void CMenuTextImg::Layout()
{
    float x, y;
    GetAbsPos(&x, &y);
    for (CLogMessage* msg = m_list; msg; msg = msg->m_next) {
        if (msg->m_lines == 0 && msg->IsValid(0)) {
            BuildLogText(msg, m_buffer);
            msg->m_lines = ((CFontBase*)m_font)->ComputeLines(x, y, m_w, m_h, m_buffer, (unsigned short)m_format,
                                                              1.0f, 1.0f);
        }
    }
    m_layoutStamp = m_stamp;
}

// FUNCTION: SH3 0x0044a9f0
void CMenuTextImg::DrawPage(void* cam, int page)
{
    int used = 0;
    int skipped = 0;
    if (page >= m_pages)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    int lines = ((CFontBase*)m_font)->GetLinesFit(m_h, 1.0f);
    CLogMessage* msg = m_list;
    if (!msg)
        return;
    while (msg && page > 0) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01
            msg = msg->m_next;
        if (msg->m_lines + used < lines) {
            used += msg->m_lines + 1;
            msg = msg->m_next;
        } else {
            STAB_DO(if (!used) { msg = msg->m_next; if (++skipped == page) break; continue; }) used = 0;   // SH3A-01: as CountPages
            if (++skipped == page)
                break;
        }
    }
    used = 0;
    while (msg) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01
            msg = msg->m_next;
        if (STAB_SEL(msg->m_lines + used >= lines && used, msg->m_lines + used >= lines))   // SH3A-01: a tall message is drawn alone (clipped)
            break;
        BuildLogText(msg, m_buffer);
        ((CFontBase*)m_font)->Render((sCamera*)cam, x, y - (float)(((CFontBase*)m_font)->GetLineHeight(1.0f) * used), m_w, m_h, m_buffer,
                  (unsigned short)m_format, QuatToColor(*(Quat*)m_tint), 1.0f, 1.0f, false, 0, 0, 0);
        used += msg->m_lines + 1;
        msg = msg->m_next;
    }
}

// The free-function forms below do the same paging for any text item (the log pages call
// them with their own page counters): BuildLogText = "title\ntext".
// FUNCTION: SH3 0x00449720
void BuildLogText(CLogMessage* msg, char* out)
{
    out[0] = 0;
    if (msg->m_title) {
        STAB_DO(StabCopy(out, msg->m_title, 0x237e - 1)) STAB_ORIG(strcat(out, msg->m_title))   // SH3A-18: the smallest caller buffer is CPageCaptainLog::m_pageText (0x237e)
        strcat(out, "\n");
    }
    if (msg->m_text)
        { STAB_DO(unsigned int n = strlen(out); StabCopy(out + n, msg->m_text, 0x237e - n)) STAB_ORIG(strcat(out, msg->m_text)) }   // SH3A-18
}

// FUNCTION: SH3 0x004497b0
void LayoutLogText(CLogMessage* list, MenuItem* item, int* stamp, int value, char* buffer)
{
    float x, y;
    item->GetAbsPos(&x, &y);
    for (CLogMessage* msg = list; msg; msg = msg->m_next) {
        if (msg->m_lines == 0 && msg->IsValid(0)) {
            BuildLogText(msg, buffer);
            msg->m_lines = ((CFontBase*)item->m_font)->ComputeLines(x, y, item->m_w, item->m_h, buffer,
                                                                    (unsigned short)item->m_format, 1.0f, 1.0f);
        }
    }
    *stamp = value;
}

// FUNCTION: SH3 0x00449850
void CountLogPages(int* pages, CLogMessage* list, MenuItem* item)
{
    int used = 0;
    *pages = used;
    int lines = ((CFontBase*)item->m_font)->GetLinesFit(item->m_h, 1.0f);
    CLogMessage* msg = list;
    while (msg) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01
            msg = msg->m_next;
        if (msg->m_lines + used < lines) {
            used += msg->m_lines + 1;
            msg = msg->m_next;
        } else {
            STAB_DO(if (!used) { (*pages)++; msg = msg->m_next; continue; }) used = 0;   // SH3A-01
            (*pages)++;
        }
    }
    if (used)
        (*pages)++;
}

// FUNCTION: SH3 0x004498c0
void DrawLogText(void* cam, int page, int pages, MenuItem* item, CLogMessage* list, char* buffer)
{
    int used = 0;
    int skipped = 0;
    if (page >= pages)
        return;
    float x, y;
    item->GetAbsPos(&x, &y);
    int lines = ((CFontBase*)item->m_font)->GetLinesFit(item->m_h, 1.0f);
    CLogMessage* msg = list;
    if (!msg)
        return;
    while (msg && page > 0) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01
            msg = msg->m_next;
        if (msg->m_lines + used < lines) {
            used += msg->m_lines + 1;
            msg = msg->m_next;
        } else {
            STAB_DO(if (!used) { msg = msg->m_next; if (++skipped == page) break; continue; }) used = 0;   // SH3A-01
            if (++skipped == page)
                break;
        }
    }
    used = 0;
    while (msg) {
        STAB_DO(while (msg && !msg->IsValid(0)) msg = msg->m_next; if (!msg) break) if (!msg->IsValid(0))   // SH3A-01
            msg = msg->m_next;
        if (STAB_SEL(msg->m_lines + used >= lines && used, msg->m_lines + used >= lines))   // SH3A-01
            break;
        BuildLogText(msg, buffer);
        ((CFontBase*)item->m_font)->Render((sCamera*)cam, x, y - (float)(((CFontBase*)item->m_font)->GetLineHeight(1.0f) * used), item->m_w, item->m_h, buffer,
                  (unsigned short)item->m_format, QuatToColor(*(Quat*)item->m_tint), 1.0f, 1.0f, false, 0, 0, 0);
        used += msg->m_lines + 1;
        msg = msg->m_next;
    }
}

// FUNCTION: SH3 0x00449a20
void InitLogText(int* stamp, int value, int* page, CLogMessage* list, MenuItem* item, char* buffer, int* pages)
{
    *stamp = 0;
    LayoutLogText(list, item, stamp, value, buffer);
    CountLogPages(pages, list, item);
    *page = 0;
}

// FUNCTION: SH3 0x00449a70
CMenuAnimScroll::CMenuAnimScroll(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : s_MenuTypeNames[GetClassID() - MCID_ITEM], id)
{
    for (int i = 0; i < 1000; i++)
        m_lines[i] = "";
    m_lineHeight = 0;
    m_numLines = 0;
    m_107c = 0;
    m_time = 0;
    m_spacing = 20;
    m_1078 = 16;
}

// FUNCTION: SH3 0x00449af0
CMenuAnimScroll::CMenuAnimScroll(CMenuAnimScroll& src, MenuItem* parent)
    : MenuItem(src, parent)
{
    for (int i = 0; i < 1000; i++)
        m_lines[i] = "";
    m_numLines = 0;
    m_lineHeight = src.m_lineHeight;
    m_1078 = src.m_1078;
    m_time = src.m_time;
    m_lineHeight = 0;
    m_numLines = 0;
    m_spacing = 20;
}

// FUNCTION: SH3 0x00449b80
void CMenuAnimScroll::Restart()
{
    for (int i = 0; i < 1000; i++)
        m_lines[i] = "";
    m_numLines = 0;
}

// The scroller (credits): position = m_speed * time in pixels; it shows m_lineHeight lines of
// m_spacing pixels starting at line position / m_spacing, the first and last four lines faded
// (the colour's low byte, the alpha of the 0xRRGGBBAA colours, scaled in steps of 0.25), and restarts after the last line.  m_1078 is the
// inner margin in pixels.  Time wraps after 30000 s.
// FUNCTION: SH3 0x00449bb0
void CMenuAnimScroll::Action(float dt)
{
    m_time += dt;
    if (m_time > 30000.0f)
        m_time = 0;
    MenuItem::Action(dt);
}

// Defined here, inline: `??_GCMenuAnimScroll` (0x44ab60) gets its place in front of Draw (sh3.exe: behind DrawPage).
inline CMenuAnimScroll::~CMenuAnimScroll()
{
}

// FUNCTION: SH3 0x0044aba0 (the colour written as (color & 0xffffff00) + .. in the Render call, no rgb local; b is the product, then += 2^23 as in FastFtoi: the in-place add is an x87 copy node, codegen-recipes item 155)
void CMenuAnimScroll::Draw(void* cam)
{
    if (!(m_tint[3] < 1e-5f) && m_state) {
        float x, y;
        GetAbsPos(&x, &y);
        unsigned int color = QuatToColor(*(Quat*)m_tint);
        int pos = FastFtoi(m_speed * m_time);
        int line = pos / m_spacing;
        int rem = pos % m_spacing;
        if (line >= m_numLines) {
            line = 0;
            rem = 0;
            m_time = 0;
        }
        float offset = (float)rem;
        float frac = offset / (float)(m_spacing - 1);
        if (m_lineHeight > 0) {
            for (int i = 0; i < m_lineHeight; i++) {
                float f;
                if (i < 4)
                    f = ((float)(i + 1) - frac) * s_fScrollFade;
                else if (i >= m_lineHeight - 4)
                    f = ((float)(m_lineHeight - i - 1) + frac) * s_fScrollFade;
                else
                    f = 1.0f;
                float b = (float)(color & 0xff) * f; b += 8388608.0f;
                ((CFontBase*)m_font)->Render((sCamera*)cam, x + m_1078, y + offset - m_1078 - i * m_spacing,
                                             m_w - 2 * m_1078, (float)m_spacing, m_lines[line + i], (unsigned short)m_format,
                                             (color & 0xffffff00) + *(unsigned char*)&b, 1.0f, 1.0f, false, 0, 0, 0);
            }
        }
        MenuItem::Draw(cam);
    }
}

// Vector helpers (exported to other TUs).
// FUNCTION: SH3 0x00449be0
void VecSub(float* out, float* a, float* b)
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

// FUNCTION: SH3 0x00449c10
void VecAdd(float* out, float* a, float* b)
{
    out[0] = a[0] + b[0];
    out[1] = a[1] + b[1];
    out[2] = a[2] + b[2];
}

// FUNCTION: SH3 0x00449c40
void VecScale(float* out, float* in, float s)
{
    out[0] = s * in[0];
    out[1] = s * in[1];
    out[2] = s * in[2];
}

// Compiler-placed inline virtuals of this object, in sh3.exe's address order (bound by name).
// FUNCTION: SH3 0x00448d90 CMenuMovie::GetClassID (inline)
// FUNCTION: SH3 0x00448da0 CMenuProgressBar::GetClassID (inline)
// FUNCTION: SH3 0x00448db0 CMenuTextImg::GetClassID (inline)
// FUNCTION: SH3 0x00448dc0 CMenuAnimScroll::GetClassID (inline)
// FUNCTION: SH3 0x00449c70 MenuStaticBmp::CloneItem
// FUNCTION: SH3 0x00449cb0 MenuStaticBmp::GetClassID
// FUNCTION: SH3 0x00449cc0 MenuStaticBmp::IsKindOf
// FUNCTION: SH3 0x00449cf0 MenuStaticBmp::`scalar deleting destructor'
// FUNCTION: SH3 0x00449d30 CMenuMovie::CloneItem
// FUNCTION: SH3 0x00449d60 CMenuMovie::IsKindOf
// FUNCTION: SH3 0x00449d90 CMenuMovie::`scalar deleting destructor'
// FUNCTION: SH3 0x00449dd0 CMenuTextImg::CloneItem
// FUNCTION: SH3 0x00449e00 CMenuTextImg::IsKindOf
// FUNCTION: SH3 0x00449e30 CMenuTextImg::`scalar deleting destructor'
// FUNCTION: SH3 0x00449e70 CMenuAnimScroll::CloneItem
// FUNCTION: SH3 0x00449ea0 CMenuAnimScroll::IsKindOf
// FUNCTION: SH3 0x0044a0f0 CMenuProgressBar::IsKindOf
// FUNCTION: SH3 0x0044a130 CMenuProgressBar::`scalar deleting destructor'
// FUNCTION: SH3 0x0044ab60 CMenuAnimScroll::`scalar deleting destructor'
// FUNCTION: SH3 0x0044adb0 CMenuProgressBar::CloneItem
