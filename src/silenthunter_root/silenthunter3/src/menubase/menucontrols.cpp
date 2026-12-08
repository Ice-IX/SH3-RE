// menucontrols.cpp -- the concrete menu items (sh3.exe 0x4ccd10-0x4d6640).
//
// Notes (matching):
//  * ~MenuControl is inline in menucontrols.h; cl emits it first in the TU (0x4ccd10).
//  * Constructors are emitted at the end of the TU (0x4d4630..): their vtables reference
//    virtuals defined later, so cl defers them.  Their EngAlloc __LINE__s (2294..2891) show
//    they sit before the class's other functions in the source.
//  * In constructors, calls to the class's own virtuals are resolved statically and inlined
//    (MenuControl copy ctor: SetSounds(src...) reproduces the load/store order).
//  * Copy constructors read src members before zeroing own members.
//  * An "empty" case in Group::Message (0xaaaa001c) needs a body that vanishes after
//    switch lowering (call to an empty inline), else cl drops it and picks another tree.
//  * Scalar deleting destructors of controls without own data need an explicit
//    `virtual ~X() {}`; the implicit one is not inlined into ??_G.
//  * The .bss of this TU is laid out by cl independently of definition order (offsets
//    follow reverse first-reference order); 0x566194.. not reproduced yet.
//  * FITTED emission-order devices (fableL21, re/docs/cl-emission-order.md): the empty late inlines MC_L1 / MC_L2
//    (defined on the last line) and, with MENUCONTROLS_CPP defined, MC_G_DELETE of menucontrols.h.
#define MENUCONTROLS_CPP
inline void MC_L1(); inline void MC_L2(); inline void MC_L2b();  // FITTED (emission order): declared here, defined on the last line
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <windows.h>
#include "menucontrols.h"
#include "../SH3/input.h"
#ifdef CP_ENABLED                           // community-patch hooks (docs/community-patches/PLAN.md, WP7)
#include "../CommunityPatches/CPStieblerCmd.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_MENU_BUTTON_RELEASED(id)
#define CP_STATBMP_RELEASED(id)
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_VIEWPORT(w, h)               GetViewport(w, h)
#define MOD_UI_TEXFLAGS(f)                  f
#endif
#include "../Stability/Stability.h"
STAB_SWITCH(FixToolTipFadeIn, 1)   // A3-G2-22
#line 29

// ---------------------------------------------------------------------------
// Functions defined inline in menucontrols.h.  They are emitted at the end of
// this TU (or next to the constructor whose vtable needs them), some by earlier
// TUs of the game (COMDATs: the linker keeps the first copy).  sh3match binds
// annotations by byte similarity, and several scalar deleting destructors are
// identical except for their vtable relocations, so they are listed first, in
// the order cl emits them.  0x449cf0 is MenuStaticBmp's (an earlier game TU emitted
// its vtable 0x520e28 first); 0x4d5b90 is MenuListBox's (it calls ~MenuListBox).
// FUNCTION: SH3 0x004d4320
// FUNCTION: SH3 0x0048d590
// FUNCTION: SH3 0x00449cf0
// FUNCTION: SH3 0x004d43c0
// FUNCTION: SH3 0x004d4ef0
// FUNCTION: SH3 0x004d5120
// FUNCTION: SH3 0x004d4320
// FUNCTION: SH3 0x004d56a0
// FUNCTION: SH3 0x004d5530
// FUNCTION: SH3 0x004d5e70
// FUNCTION: SH3 0x004d4360
// FUNCTION: SH3 0x004d4af0
// FUNCTION: SH3 0x004d4c40 MenuStatBmpArray::`scalar deleting destructor' (/Ob2 inlines this
// out-of-line dtor and ~MenuControl into it; /OPT:REF drops the unreferenced ??1)
// (MenuStatBmpArray::~MenuStatBmpArray: behind the constructor, in front of the copy constructor)
// FUNCTION: SH3 0x004d5860
// FUNCTION: SH3 0x004d5b90
// FUNCTION: SH3 0x004d5f10
// FUNCTION: SH3 0x004d5f50
// FUNCTION: SH3 0x004d5f80
// FUNCTION: SH3 0x004d5fb0
// FUNCTION: SH3 0x004d5ff0
// FUNCTION: SH3 0x004d6030
// FUNCTION: SH3 0x004d6070
// FUNCTION: SH3 0x004d60b0
// FUNCTION: SH3 0x004d6120
// FUNCTION: SH3 0x004d6160
// FUNCTION: SH3 0x004d61a0
// FUNCTION: SH3 0x004d61e0
// MenuGroup::Action (0x4d6350) and MenuPage::Action (0x4d6460) are out of line, after
// UpdateMenuTooltip (the pages' MenuGroup vtable 0x520668 points here, not to own copies).
// ---------------------------------------------------------------------------

// (g_MenuInputFree: menubase.h)
// (g_MenuHover_m5 and the other globals: menuruntime.h)

// .data of this TU (0x53d238..), in name-hash order
char g_MenuStateDigits[5] = "0123";     // suffixes of the per-state bitmaps
float g_MenuTipEnd = 7.5f;              // tool tip: hidden after (s)
float g_MenuTipDelay = 0.5f;            // shown after (s)
float g_MenuTipFade = 0.2f;             // fade in/out time (s)
int g_MenuScrollSpeed = 200;

// .bss of this TU (0x566194..)
MenuControl* g_MenuTipControl_z5;
float g_MenuTipTimer_g9;
sVirtual* g_MenuEventSink;
int g_MenuLastNavKey;

// FUNCTION: SH3 0x004ccd10
// MenuControl::~MenuControl() is inline in menucontrols.h (emitted here, first).

// FUNCTION: SH3 0x004ccd30
unsigned int MenuControl::GetClassID()
{
    return MCID_CONTROL;
}

// FUNCTION: SH3 0x004ccd40
bool MenuControl::IsKindOf(unsigned int id)
{
    return id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004ccd70
void MenuControl::SetNavigation(unsigned int up, unsigned int down, unsigned int left, unsigned int right)
{
    m_nav[0] = up;
    m_nav[1] = down;
    m_nav[2] = left;
    m_nav[3] = right;
}

// FUNCTION: SH3 0x004ccda0
void MenuControl::SetLabelItems(MenuItem* left, MenuItem* right)
{
    m_label.left = left;
    m_label.right = right;
}

// FUNCTION: SH3 0x004ccdc0
void MenuControl::SetLabelFlags(unsigned char flags)
{
    m_label.flags = flags;
}

// FUNCTION: SH3 0x004ccdd0
int MenuControl::GetSound(int i)
{
    return m_sounds[i];
}

// FUNCTION: SH3 0x004ccde0
unsigned int MenuStatBmpArray::GetClassID()
{
    return MCID_STAT_BMP_ARR;
}

// FUNCTION: SH3 0x004ccdf0
unsigned int MenuStaticText::GetClassID()
{
    return MCID_STATIC_TEXT;
}

// FUNCTION: SH3 0x004cce00
unsigned int MenuScrollText::GetClassID()
{
    return MCID_SCROLL_TEXT;
}

// FUNCTION: SH3 0x004cce10
unsigned int MenuButton::GetClassID()
{
    return MCID_BUTTON;
}

// FUNCTION: SH3 0x004cce20
unsigned int MenuCheckBox::GetClassID()
{
    return MCID_CHECK_BOX;
}

// FUNCTION: SH3 0x004cce30
unsigned int MenuRadio::GetClassID()
{
    return MCID_RADIO;
}

// FUNCTION: SH3 0x004cce40
unsigned int MenuSlider::GetClassID()
{
    return MCID_SLIDER;
}

// FUNCTION: SH3 0x004cce50
unsigned int MenuEditBox::GetClassID()
{
    return MCID_EDIT_BOX;
}

// FUNCTION: SH3 0x004cce60
unsigned int MenuListBox::GetClassID()
{
    return MCID_LIST_BOX;
}

// FUNCTION: SH3 0x004cce70
unsigned int MenuHorizListBox::GetClassID()
{
    return MCID_HORIZ_LIST;
}

// FUNCTION: SH3 0x004cce80 -- 2026-11-10 second sweep: first->ID read through a reference (item 5), so it is loaded after the first store (FITTED)
void LinkMenuItemsH(int count, bool wrap, ...)
{
    if (count < 2)
        return;
    va_list ap;
    va_start(ap, wrap);
    MenuControl* first = va_arg(ap, MenuControl*);
    MenuControl* prev = first;
    MenuControl* cur = 0;
    for (int i = 1; i < count; i++) {
        cur = va_arg(ap, MenuControl*);
        prev->m_nav[3] = cur->ID[0];
        cur->m_nav[2] = prev->ID[0];
        prev = cur;
    }
    if (wrap) {
        first->m_nav[2] = cur->ID[0];
        MenuControl*& f = first; cur->m_nav[3] = f->ID[0];
    }
}

// FUNCTION: SH3 0x004ccee0 -- 2026-11-10 second sweep: first->ID read through a reference (item 5), as LinkMenuItemsH (FITTED)
void LinkMenuItemsV(int count, bool wrap, ...)
{
    if (count < 2)
        return;
    va_list ap;
    va_start(ap, wrap);
    MenuControl* first = va_arg(ap, MenuControl*);
    MenuControl* prev = first;
    MenuControl* cur = 0;
    for (int i = 1; i < count; i++) {
        cur = va_arg(ap, MenuControl*);
        if (cur) {
            prev->m_nav[1] = cur->ID[0];
            cur->m_nav[0] = prev->ID[0];
            prev = cur;
        }
    }
    if (wrap && cur) {
        first->m_nav[0] = cur->ID[0];
        MenuControl*& f = first; cur->m_nav[1] = f->ID[0];
    }
}

// ------------------------------------------------------------ bitmap drawing
// DrawMenuBitmap() draws one material in one of six layouts; the helpers below are
// named after what they draw (names are reconstructions).

// Mode 4: a frame - the four corners at their size, the edges and the centre stretched
// from 2-texel slices of the middle of the bitmap.
// FUNCTION: SH3 0x004ccf50
void DrawBitmapNineSlice(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                         float r, float g, float b, float a, float* uv)
{
    float u0 = 0, v0 = 0;
    if (!mat || !mat->textures[0] || a == 0)
        return;
    float tw, th;
    if (uv) {
        u0 = uv[0];
        v0 = uv[1];
        tw = (float)mat->textures[0]->width * uv[2];
        th = (float)mat->textures[0]->height * uv[3];
    } else {
        tw = (float)mat->textures[0]->width;
        th = (float)mat->textures[0]->height;
    }
    float cw = tw * 0.5f - 1.0f;
    float ch = 0.5f * th - 1.0f;
    float du = 1.0f / tw;
    float uC = cw * du;
    float uM = du + du;
    float dv = 1.0f / th;
    float vC = ch * dv;
    float vM = dv + dv;
    if (uv) {
        uC = uC * tw / (float)mat->textures[0]->width;
        uM = uM * tw / (float)mat->textures[0]->width;
        vC = vC * th / (float)mat->textures[0]->height;
        vM = vM * th / (float)mat->textures[0]->height;
    }
    tw = w - tw + 2.0f;         // from here on: the stretched width and height (no redundant parentheses: they change cl's order)
    th = h - th + 2.0f;
    cam->BeginDrawPrimitive(mat, 4, false);
    cam->DrawBitmap(x, y, cw, ch, -1.0f, r, g, b, a, u0, v0, uC, vC);
    float u1 = uC + u0;
    float x1 = cw + x;
    cam->DrawBitmap(x1, y, tw, ch, -1.0f, r, g, b, a, u1, v0, uM, vC);
    float u2 = uM + uC + u0;
    float x2 = x + w - cw;
    cam->DrawBitmap(x2, y, cw, ch, -1.0f, r, g, b, a, u2, v0, uC, vC);
    float v1 = vC + v0;
    float y1 = y - ch;
    cam->DrawBitmap(x, y1, cw, th, -1.0f, r, g, b, a, u0, v1, uC, vM);
    cam->DrawBitmap(x1, y1, tw, th, -1.0f, r, g, b, a, u1, v1, uM, vM);
    cam->DrawBitmap(x2, y1, cw, th, -1.0f, r, g, b, a, u2, v1, uC, vM);
    float v2 = vM + vC + v0;
    float y2 = y - h + ch;
    cam->DrawBitmap(x, y2, cw, ch, -1.0f, r, g, b, a, u0, v2, uC, vC);
    cam->DrawBitmap(x1, y2, tw, ch, -1.0f, r, g, b, a, u1, v2, uM, vC);
    cam->DrawBitmap(x2, y2, cw, ch, -1.0f, r, g, b, a, u2, v2, uC, vC);
    cam->EndDrawPrimitive();
}

// FUNCTION: SH3 0x004cd350
void DrawBitmapStretched(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                         float r, float g, float b, float a, float* uv)
{
    if (a != 0) {
        cam->BeginDrawPrimitive(mat, 4, false);
        if (uv)
            cam->DrawBitmap(x, y, w, h, -1.0f, r, g, b, a, uv[0], uv[1],
                            w / (float)mat->textures[0]->width, h / (float)mat->textures[0]->height);
        else
            cam->DrawBitmap(x, y, w, h, -1.0f, r, g, b, a, 0, 0,
                            w / (float)mat->textures[0]->width, h / (float)mat->textures[0]->height);
        cam->EndDrawPrimitive();
    }
}

// Mode 1: the bitmap at its natural size (scaled by the UV rectangle), centred in the box.
// FUNCTION: SH3 0x004cd420
void DrawBitmapCentered(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                        float r, float g, float b, float a, float* uv)
{
    if (a != 0) {
        cam->BeginDrawPrimitive(mat, 4, false);
        float mx, my;
        if (uv) {
            mx = w - (float)mat->textures[0]->width * uv[2];
            if (mx < 0)
                mx = 0;
            my = h - (float)mat->textures[0]->height * uv[3];
            if (my < 0)
                my = 0;
            cam->DrawBitmap(mx * 0.5f + x, y - my * 0.5f, w - mx, h - my, -1.0f, r, g, b, a,
                            uv[0], uv[1], uv[2], uv[3]);
        } else {
            mx = w - (float)mat->textures[0]->width;
            if (mx < 0)
                mx = 0;
            my = h - (float)mat->textures[0]->height;
            if (my < 0)
                my = 0;
            cam->DrawBitmap(mx * 0.5f + x, y - my * 0.5f, w - mx, h - my, -1.0f, r, g, b, a,
                            0, 0, 1.0f, 1.0f);
        }
        cam->EndDrawPrimitive();
    }
}

// Mode 2: the UV rectangle stretched over the box.
// FUNCTION: SH3 0x004cd560
void DrawBitmapUV(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                  float r, float g, float b, float a, float* uv)
{
    if (a != 0) {
        cam->BeginDrawPrimitive(mat, 4, false);
        if (uv)
            cam->DrawBitmap(x, y, w, h, -1.0f, r, g, b, a, uv[0], uv[1], uv[2], uv[3]);
        else
            cam->DrawBitmap(x, y, w, h, -1.0f, r, g, b, a, 0, 0, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
    }
}

// Mode 3: a horizontal bar - both halves of the bitmap as end caps, a 2-texel slice of
// its middle stretched between them (the bitmap's own height is used).
// FUNCTION: SH3 0x004cd620
void DrawBitmapThreeSlice(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                          float r, float g, float b, float a, float* uv)
{
    float u0 = 0, v0 = 0, v1 = 1.0f;
    if (!mat || !mat->textures[0] || a == 0)
        return;
    float tw, th;
    if (uv) {
        u0 = uv[0];
        v0 = uv[1];
        v1 = uv[3];
        tw = (float)mat->textures[0]->width * uv[2];
        th = (float)mat->textures[0]->height * uv[3];
    } else {
        tw = (float)mat->textures[0]->width;
        th = (float)mat->textures[0]->height;
    }
    float cap = tw * 0.5f - 1.0f;
    float du = 1.0f / tw;
    float uMid = cap * du;
    float uEnd = du + du;
    if (uv) {
        uMid += uv[0];
        uEnd += uv[0];
    }
    cam->BeginDrawPrimitive(mat, 4, false);
    cam->DrawBitmap(x, y, cap, th, -1.0f, r, g, b, a, u0, v0, uMid, v1);
    cam->DrawBitmap(cap + x, y, w - tw + 2.0f, th, -1.0f, r, g, b, a, uMid, v0, uEnd, v1);  // no redundant parentheses (they change cl's order)
    cam->DrawBitmap(x + w - cap, y, cap, th, -1.0f, r, g, b, a, uEnd + uMid - u0, v0, uMid, v1);
    cam->EndDrawPrimitive();
}

// One vertex of DrawPrimitive's quad (Kernel's sPoint: position, colour, UV, unused).
struct MenuVertex {
    float x, y, z;
    float r, g, b, a;
    float u, v;
    float unused[6];
};

// Opening animation (animTime runs 0 -> animLen): the frame first grows in width at the
// bitmap's own height (40%), stays (20%), then grows in height (40%).
// FUNCTION: SH3 0x004cd810
void DrawBitmapOpening(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                       float r, float g, float b, float a, float len, float t)
{
    if (!mat || !mat->textures[0] || a == 0)
        return;
    if (len == 0 || t > len) {
        DrawBitmapNineSlice(cam, mat, x, y, w, h, r, g, b, a, 0);
        return;
    }
    if (t >= 0 && t < len * 0.4) {
        float tw = (float)mat->textures[0]->width;
        float cw = (w - tw) * t / (len * 0.4f) + tw;
        float th = (float)mat->textures[0]->height;
        DrawBitmapNineSlice(cam, mat, (w - cw) * 0.5f + x, (th - h) * 0.5f + y, cw, th, r, g, b, a, 0);
    }
    if (t >= len * 0.4 && len * 0.6f > t) {
        float th = (float)mat->textures[0]->height;
        DrawBitmapNineSlice(cam, mat, x, (th - h) * 0.5f + y, w, th, r, g, b, a, 0);
    }
    if (t >= len * 0.6 && t < len) {
        float th = (float)mat->textures[0]->height;
        float ch = (h - th) * ((t - len * 0.6f) / (len * 0.4f)) + th;
        DrawBitmapNineSlice(cam, mat, x, (ch - h) * 0.5f + y, w, ch, r, g, b, a, 0);
    }
}

// Mode 5: the box rotated by `angle` around its centre.
// FUNCTION: SH3 0x004cda70
void DrawBitmapRotated(sCamera* cam, sMaterial* mat, float x, float y, float w, float h,
                       float r, float g, float b, float a, float angle, float* uv)
{
    if (a == 0)
        return;
    float u0 = 0, v0 = 0, du = w, dv = h;
    if (uv) {
        u0 = uv[0];
        v0 = uv[1];
        du = uv[2];
        dv = uv[3];
    }
    float s = fastsin(angle);
    float c = fastcos(angle);
    float hw = w * 0.5f;            // half width,
    float hh = h * 0.5f;            // half height,
    float cx = hw + x;              // centre x
    float cy = y - hh;              // and centre y (new locals: the parameters are not reused)
    float wc = hw * c;
    float xl = cx - wc;
    float hs = s * hh;              // hh * c and hw * s are written at each use (cl's common
                                    // subexpressions), without parentheses: a parenthesized float sum is narrowed
    MenuVertex p[4] = {
        { hs + xl, hh * c + hw * s + cy, 0, r, g, b, a, u0, v0 },
        { hs + wc + cx, hh * c + cy - hw * s, 0, r, g, b, a, du + u0, v0 },
        { wc + cx - hs, cy - hh * c - hw * s, 0, r, g, b, a, du + u0, dv + v0 },
        { xl - hs, cy - hh * c + hw * s, 0, r, g, b, a, u0, dv + v0 },
    };
    sPoint* pts[4] = { (sPoint*)&p[0], (sPoint*)&p[1], (sPoint*)&p[2], (sPoint*)&p[3] };
    cam->BeginDrawPrimitive(mat, 4, false);
    cam->DrawPrimitive(pts, true);
    cam->EndDrawPrimitive();
}

// FUNCTION: SH3 0x004cde20
void DrawMenuBitmap(sCamera* cam, sMaterial* mat, unsigned int mode, float x, float y, float w, float h,
                    float r, float g, float b, float a, float animLen, float animTime, float* uv, float angle)
{
    if (!mat || !mat->textures[0] || a == 0)
        return;
    if (animLen != 0) {
        DrawBitmapOpening(cam, mat, x, y, w, h, r, g, b, a, animLen, animTime);
        return;
    }
    if ((mode == 3 || mode == 4) && h - (float)mat->textures[0]->height * uv[3] < 0)
        mode = 0;
    switch (mode) {
    case 0: DrawBitmapStretched(cam, mat, x, y, w, h, r, g, b, a, uv); return;
    case 1: DrawBitmapCentered(cam, mat, x, y, w, h, r, g, b, a, uv); return;
    case 2: DrawBitmapUV(cam, mat, x, y, w, h, r, g, b, a, uv); return;
    case 3: DrawBitmapThreeSlice(cam, mat, x, y, w, h, r, g, b, a, uv); return;
    case 4: DrawBitmapNineSlice(cam, mat, x, y, w, h, r, g, b, a, uv); return;
    case 5: DrawBitmapRotated(cam, mat, x, y, w, h, r, g, b, a, angle, uv); return;
    }
}

int RandomInt(int range);           // 0x417f30, sh3.exe utilities

// Draws `text` "decrypting": each letter shifted by a random amount that is re-rolled
// every third call, until the frame count in byte 0 of *state runs out.
// (*state: byte 0 frames left, byte 1 shift, byte 2 phase.)
// FUNCTION: SH3 0x004ce060
void DrawScrambledText(sCamera* cam, char* text, MenuFontMetrics* font, float x, float y, float w,
                       float h, int format, unsigned int color, unsigned int* state)
{
    unsigned char buf[52];
    if (*state > 0 && font && text) {
        int left = *state & 0xff;
        int shift = ((unsigned char*)state)[1];
        int phase = ((unsigned char*)state)[2];
        if (phase == 0) {
            shift = RandomInt(0x19);
            phase = 1;
            left--;
        } else if (++phase > 2) {
            phase = 0;
            left--;
        }
        int len = strlen(text); STAB_DO(if (len > 51) len = 51)   // UI-10a: buf[52] (dead code in sh3.exe)
        int i;
        for (i = 0; i < len; i++) {
            // The letter is kept in the buffer all the way (no local for it): with a
            // `ch` local the loop has other blocks and `text` loses ebp to `left`.
            buf[i] = tolower(text[i]);
            if (buf[i] >= 'a' && buf[i] <= 'z') {
                buf[i] += shift;
                if (buf[i] > 'z')
                    buf[i] -= 0x19;
                if (buf[i] < 'a' || buf[i] > 'z')
                    buf[i] = shift;
            } else
                buf[i] = shift;
        }
        buf[i] = 0;
        font->DrawText(cam, x, y, w, h, (char*)buf, format, color, 1.0f, 1.0f, 0, 0, 0, 0);
        if (left < 0)
            *state = 0;
        else
            *state = ((phase << 8) + shift << 8) + left;
    }
}

// FUNCTION: SH3 0x004ce1c0
float MenuLabel::GetTipAlpha()
{
    if (!text || !left || g_MenuTipTimer_g9 <= g_MenuTipDelay || g_MenuTipTimer_g9 >= g_MenuTipEnd)
        return 0;
    double s = (double)g_MenuTipFade + g_MenuTipDelay; if (g_MenuTipTimer_g9 < s)   // A3-G2-22: the fade-in ran 0.71..1 (timer / (delay + fade)); fixed: 0..1 over the fade time, as the fade-out.  (The sum is a double, which holds 0.2f + 0.5f exactly: 1.4b 0x4ce1f6 keeps it in st0 for the compare and the division; a float temporary rounded it, F-EXE-01)
        return STAB_FIX(FixToolTipFadeIn) && g_MenuTipFade > 0.0f ? (g_MenuTipTimer_g9 - g_MenuTipDelay) / g_MenuTipFade : g_MenuTipTimer_g9 / s;
    if (g_MenuTipEnd - g_MenuTipFade < g_MenuTipTimer_g9)
        return (g_MenuTipEnd - g_MenuTipTimer_g9) / g_MenuTipFade;
    return 1.0f;
}

// FUNCTION: SH3 0x004ce260
float MenuLabel::GetWidth()
{
    if (left && left->m_font && text)
        return (float)FontOf(left)->GetTextWidth(text, 1.0f) + 8.0f;
    return 1.0f;
}

// FUNCTION: SH3 0x004ce2a0
unsigned int MenuControl::GetNavTarget(int key, MenuControl* c)
{
    switch (key) {
    case VK_UP:
        return c->m_nav[0];
    case VK_DOWN:
        return c->m_nav[1];
    case VK_LEFT:
        return c->m_nav[2];
    case VK_RIGHT:
        return c->m_nav[3];
    }
    return 0;
}

// FUNCTION: SH3 0x004ce300
void MenuControl::SetSounds(int a, int b, int c, int d)
{
    m_sounds[0] = a;
    m_sounds[1] = b;
    m_sounds[2] = c;
    m_sounds[3] = d;
}

// FUNCTION: SH3 0x004ce330
void MenuControl::RemapText(char** from)
{
    MenuText::RemapText(from);
    if (m_label.text) {
        for (int i = 0; i < g_MenuStrings.m_count; i++) {
            if (m_label.text == from[i]) {
                m_label.text = g_MenuStrings.m_strings[i];
                return;
            }
        }
    }
}

// FUNCTION: SH3 0x004ce380
void MenuControl::Navigate()
{
    bool done = false;
    unsigned int id = GetNavTarget(g_MenuLastNavKey, this); STAB_DO(for (int n = 0; n < 64; n++) { MenuItem* t = (MenuItem*)((sRuntimeInstance*)m_parent->m_children)->FindByID(id, 0, 0); if (!t || t == g_MenuFocus_p3) return; if (t->m_state == 1) { if (g_MenuFocus_p3->IsKindOf(MCID_BUTTON)) ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1; if (g_MenuFocus_p3->IsKindOf(MCID_CHECK_BOX)) ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1; if (g_MenuFocus_p3->IsKindOf(MCID_RADIO)) ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1; MenuItem::SetFocus(t, true); return; } if (!t->IsKindOf(MCID_CONTROL)) return; switch (g_MenuLastNavKey) { case VK_UP: id = ((MenuControl*)t)->m_nav[0]; break; case VK_DOWN: id = ((MenuControl*)t)->m_nav[1]; break; case VK_LEFT: id = ((MenuControl*)t)->m_nav[2]; break; case VK_RIGHT: id = ((MenuControl*)t)->m_nav[3]; break; default: id = 0; break; } } return)   // UI-35: the fixed walk is bounded and reads m_nav only from controls
    do {
        MenuItem* t = (MenuItem*)((sRuntimeInstance*)m_parent->m_children)->FindByID(id, 0, 0);
        if (!t || t == g_MenuFocus_p3)
            return;
        if (t->m_state == 1) {
            if (g_MenuFocus_p3->IsKindOf(MCID_BUTTON))
                ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1;
            if (g_MenuFocus_p3->IsKindOf(MCID_CHECK_BOX))
                ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1;
            if (g_MenuFocus_p3->IsKindOf(MCID_RADIO))
                ((MenuControl*)g_MenuFocus_p3)->m_focusable = 1;
            MenuItem::SetFocus(t, true);
            done = true;
        }
        switch (g_MenuLastNavKey) {
        case VK_UP:    id = ((MenuControl*)t)->m_nav[0]; break;
        case VK_DOWN:  id = ((MenuControl*)t)->m_nav[1]; break;
        case VK_LEFT:  id = ((MenuControl*)t)->m_nav[2]; break;
        case VK_RIGHT: id = ((MenuControl*)t)->m_nav[3]; break;
        default:       id = 0; break;
        }
    } while (!done);
}

// FUNCTION: SH3 0x004ce490
void MenuControl::Action(float dt)
{
    if (g_MenuFocus_p3 == this) {
        if (g_MenuInput.m_pressed[VK_UP] && m_nav[0]) {
            g_MenuInput.ClearPressed(VK_UP);
            g_MenuLastNavKey = VK_UP;
            Navigate();
        }
        if (g_MenuInput.m_pressed[VK_DOWN] && m_nav[1]) {
            g_MenuInput.ClearPressed(VK_DOWN);
            g_MenuLastNavKey = VK_DOWN;
            Navigate();
        }
        if (g_MenuInput.m_pressed[VK_LEFT] && m_nav[2]) {
            g_MenuInput.ClearPressed(VK_LEFT);
            g_MenuLastNavKey = VK_LEFT;
            Navigate();
        }
        if (g_MenuInput.m_pressed[VK_RIGHT] && m_nav[3]) {
            g_MenuInput.ClearPressed(VK_RIGHT);
            g_MenuLastNavKey = VK_RIGHT;
            Navigate();
        }
    }
    if (g_MenuInputFree && g_MenuInput.IsMouseOverActive(this))
        g_MenuHover_m5 = this;
    MenuItem::Action(dt);
}

// FUNCTION: SH3 0x004ce590
void MenuControl::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (m_state)
        MenuItem::Draw(cam);
}

// Positions the tool tip at (x, y), kept inside the viewport; the label's right item is
// the tip's background, centred around the text.
// FUNCTION: SH3 0x004d4400
void MenuLabel::Place(float x, float y)
{   MC_L1();  // FITTED: empty late inline (emission order, see line 17)
    if (!left || !(flags & 1))
        return;
    float w = GetWidth();
    float h = left && left->m_font ? (float)FontOf(left)->m_height + 4.0f : 1.0f;
    int vw, vh;
    MOD_UI_VIEWPORT(vw, vh);   // GetViewport (modernization build: the UI layout size)
    if (w + x > (float)vw)
        x = ((float)vw - w) - 1.0f;
    if (h + y > (float)vh)
        y = ((float)vh - h) - 1.0f;
    if (right) {
        float d = right->m_x - left->m_x;
        right->MoveTo(x, y, d + d + w, h, 0);
        x = d + x;
        right->m_alpha = 0;
    }
    left->MoveTo(x, y, w, h, 0);
    left->m_alpha = 0;
}

// FUNCTION: SH3 0x004d4540
void MenuLabel::Layout()
{   MC_L1();  // FITTED: empty late inline (emission order, see line 17)
    float w, h;
    if (left && FontOf(left) && text)
        w = (float)FontOf(left)->GetTextWidth(text, 1.0f) + 8.0f;
    else
        w = 1.0f;
    if (left && FontOf(left))
        h = (float)FontOf(left)->m_height + 4.0f;
    else
        h = 1.0f;
    float dx = 0;
    if (left && text && *text) {
        left->m_w = w;
        left->m_h = h;
        if (right)
            dx = right->m_x - left->m_x;
    }
    if (right && text && *text) {
        right->m_w = dx + dx + w;
        right->m_h = h;
    }
}

// FUNCTION: SH3 0x004d4630
MenuControl::MenuControl(MenuItem* parent, const char* name, unsigned int id)
        : MenuItem(parent, name ? name : g_MenuTypeNames[1], id)
{   MC_L1();  // FITTED: empty late inline (emission order, see line 17)
    m_nav[3] = 0;
    m_nav[2] = 0;
    m_nav[1] = 0;
    m_nav[0] = 0;
    g_MenuLastNavKey = 0;
    m_sounds[0] = -1;
    m_sounds[1] = -1;
    m_sounds[2] = -1;
    m_sounds[3] = -1;
    m_focusable = 1;
}

// FUNCTION: SH3 0x004d46e0
MenuControl::MenuControl(MenuControl& src, MenuItem* parent)
    : MenuItem(src, parent), m_label(src.m_label)
{   MC_L1();  // FITTED: empty late inline (emission order, see line 17)
    m_nav[3] = 0;
    m_nav[2] = 0;
    m_nav[1] = 0;
    m_nav[0] = 0;
    m_focusable = src.m_focusable;
    SetSounds(src.m_sounds[0], src.m_sounds[1], src.m_sounds[2], src.m_sounds[3]);
}

// ================================================================ MenuGroup

// FUNCTION: SH3 0x004d47a0
MenuGroup::MenuGroup(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : g_MenuTypeNames[2], id)
{
    m_defaultFocus = 0;
}
void MenuGroup::OnClose() {}    // out of line (menucontrols.h); ICF-folded to 0x4c4d80
// FUNCTION: SH3 0x004d4810
void MenuGroup::ResetAlpha()
{
    if (m_defaultFocus)
        SetFocus((MenuItem*)((sRuntimeInstance*)m_children)->FindByID(m_defaultFocus, 0, 0), true);
    m_alpha = 1.0f;
    g_MenuInput.ShowMenuCursor(1);
    bool inside = IsMouseInside();
    m_state = 1;
    for (int i = 0; i < 2; i++) {
        if (m_scroll[i].range != 0) {
            m_scroll[i].mode = inside ? 0 : 2;
            m_scroll[i].pos = inside ? 0 : m_scroll[i].range;
        }
    }
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->ResetAlpha();
}

// Slides the group's contents in while the mouse is outside it and back out when it
// enters (each axis with a non-zero range).
// FUNCTION: SH3 0x004d48f0 (fableS17, codegen-recipes item 206: `mode = 1' stands once behind the switch, cases 0 and 3 `break' to it (sh3.exe's block right behind case 3's test and the `je' into it from case 0); the position goes through a reference, so its store in the tail of case 3 is ordered against the `mode' store behind it and c2's late cross-jump does not share it with case 0's)
void MenuGroup::UpdateScroll(float dt)
{
    MenuScroll* s = m_scroll;
    float* coord = &m_x;
    for (int i = 2; i != 0; i--, coord++, s++) {
        if (s->range == 0)
            continue;
        float& pos = s->pos;
        *coord = s->origin + pos;
        bool inside = g_MenuInput.ShowMenuCursor(-1) && IsMouseInside() ? true : false;
        switch (s->mode) {
        case 0:
            if (!inside) break;         // to `mode = 1' behind the switch
            pos = 0;
            continue;
        case 2:
            if (inside)
                s->mode = 3;
            else
                pos = s->range;
            continue;
        case 1:
            if (inside)
                s->mode = 3;
            else {
                pos = (float)((s->range < 0 ? -1 : 1) * g_MenuScrollSpeed) * dt + pos;
                if (fabs(pos) >= fabs(s->range)) {
                    pos = s->range;
                    s->mode = 2;
                }
            }
            continue;
        case 3:
            if (!inside) break;
            {
                float dir = s->range >= 0 ? 1.0f : -1.0f;
                pos = pos - (float)g_MenuScrollSpeed * dir * dt;
                if (pos * dir <= 0) {
                    pos = 0;
                    s->mode = 0;
                }
            }
            continue;
        default: continue;
        }
        s->mode = 1;                    // the mouse left an open (0) or opening (3) group: close it
    }
}

// FUNCTION: SH3 0x004d4a70
MenuPage::MenuPage(MenuItem* parent, const char* name, unsigned int id)
    : MenuGroup(parent, name ? name : g_MenuTypeNames[3], id)
{
    m_flags = 1;
    m_104 = true;
    m_state = 0;
    m_prevPage = 0;
    m_escPage = 0;
    m_delay = 0;
    m_closeOnFadeOut = false;
    m_data = 0;
}

// FUNCTION: SH3 0x004d4b50
void MenuPage::ResetAlpha()
{
    m_delay = 0;
    m_prevPage = 0;
    MenuGroup::ResetAlpha();
}

// FUNCTION: SH3 0x004ce5c0 -- 2026-11-10 sweep: the two scroll records copied by a loop
MenuGroup::MenuGroup(MenuGroup& src, MenuItem* parent)
    : MenuItem(src, parent)
{
    m_defaultFocus = 0;
    for (int k = 0; k < 2; k++)
        m_scroll[k] = src.m_scroll[k];
}

// FUNCTION: SH3 0x004ce660 -- 2026-11-10 sweep: origins stored by a loop of two
void MenuGroup::SaveScrollOrigin()
{
    for (int k = 0; k < 2; k++)
        m_scroll[k].origin = (&m_x)[k];   // FITTED: loop of two (recipes item 37)
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        if (c->IsKindOf(MCID_GROUP))
            ((MenuGroup*)c)->SaveScrollOrigin();
}

// FUNCTION: SH3 0x004ce6a0
void MenuGroup::Refresh()
{
    m_state = 0;
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->Refresh();
}

// FUNCTION: SH3 0x004ce6d0
void MenuGroup::Draw(void* cam)
{
    if (m_state)
        MenuItem::Draw(cam);
}

// FUNCTION: SH3 0x004ce6f0
bool MenuGroup::IsFocusInside()
{
    if (!g_MenuFocus_p3)
        return false;
    return this == g_MenuFocus_p3->m_parent;
}

// FUNCTION: SH3 0x004ce710
bool MenuGroup::IsMouseInside()
{
    if (m_state != 1)
        return false;
    float x, y;
    GetAbsPos(&x, &y);
    float sx = x - m_scroll[0].pos + m_scroll[0].range;
    float sx2 = sx + m_w;
    float sy = y - m_scroll[1].pos + m_scroll[1].range;
    float sy2 = sy - m_h;
    float mx = (float)g_MenuInput.m_mouseX;
    float my = (float)g_MenuInput.m_mouseY;
    return (mx >= x && x + m_w >= mx && my <= y && y - m_h <= my)
        || (mx >= sx && mx <= sx2 && my <= sy && my >= sy2);
}

// FUNCTION: SH3 0x004ce820
int MenuGroup::PostEvent(int type, int code, unsigned int id)
{
    if (g_MenuEventSink)
        return g_MenuEventSink->Message(type, code, id);
    return 0;
}

// Control notification -> game event code (PostEvent(1, code, item ID)): 0xaaaa0003 pressed 1,
// 0xaaaa0006 slider 2, 0xaabb0007 / 0xaabb0008 / MM_MOVE_DONE 3, show anim / move start 4, hide anim 5,
// 0xaabb000b 6, 0xaabb000c 7, focus 0xaaaa0002 8, edit box 9/10/11, arrow keys 0xc..0x13,
// check box / radio / list selection 0x16 (0x17 when p2 != 0).  (Names of the codes not known.)
// FUNCTION: SH3 0x004ce840
int MenuGroup::Message(int msg, unsigned int a, unsigned int b)
{
    switch (msg) {
    case 0xaaaa0003:
        PostEvent(1, 1, a);
        break;
    case 0xaaaa0005:
    case 0xaaaa0007:
        PostEvent(1, (b != 0) + 0x16, a);
        break;
    case 0xaaaa000e:
        PostEvent(1, 0x16, a);
        break;
    case 0xaaaa0006:
        PostEvent(1, 2, a);
        break;
    case 0xaaaa0002:
        PostEvent(1, 8, a);
        break;
    case 0xaaaa0008:
    case 0xaaaa000b:
        PostEvent(1, 9, a);
        break;
    case 0xaaaa0009:
    case 0xaaaa000c:
        PostEvent(1, 10, a);
        break;
    case 0xaaaa000a:
    case 0xaaaa000d:
        PostEvent(1, 11, a);
        break;
    case 0xaaaa0019: {
        unsigned int id = g_MenuFocus_p3 ? g_MenuFocus_p3->ID[0] : 0;
        switch (a) {
        case VK_UP:
            PostEvent(1, b + 0xc, id);
            break;
        case VK_DOWN:
            PostEvent(1, b + 0xe, id);
            break;
        case VK_LEFT:
            PostEvent(1, b + 0x10, id);
            break;
        case VK_RIGHT:
            PostEvent(1, b + 0x12, id);
            break;
        }
        break;
    }
    case 0xaaaa001c:
        MenuGroup::OnClose();
        break;
    case MM_SHOW_ANIM:
        g_MenuInput.ShowMenuCursor(0);
        PostEvent(1, 4, a);
        break;
    case 0xaabb0007:
        if (m_defaultFocus) {
            MenuItem* f = (MenuItem*)((sRuntimeInstance*)m_children)->FindByID(m_defaultFocus, 0, 0);
            if (f)
                MenuItem::SetFocus(f, true);
            if (b)
                g_MenuInput.ShowMenuCursor(1);
        }
        PostEvent(1, 3, a);
        break;
    case 0xaabb0008:
    case 0xaabb000a:
        PostEvent(1, 3, a);
        break;
    case MM_MOVE_STARTED:
        PostEvent(1, 4, a);
        break;
    case MM_HIDE_ANIM:
        g_MenuInput.ShowMenuCursor(0);
        PostEvent(1, 5, a);
        break;
    case 0xaabb000b:
        PostEvent(1, 6, a);
        break;
    case 0xaabb000c:
        PostEvent(1, 7, a);
        break;
    }
    if (m_parent)
        return m_parent->Message(msg, a, b);
    return 0;
}

// ================================================================= MenuPage

// FUNCTION: SH3 0x004cea80
MenuPage::MenuPage(MenuPage& src, MenuItem* parent)
    : MenuGroup(src, parent)
{
    m_state = src.m_state;
    m_prevPage = 0;
    m_escPage = 0;
    m_delay = 0;
    m_closeOnFadeOut = false;
    m_data = 0;
    m_flags = src.m_flags;
    m_104 = src.m_104;
}

// FUNCTION: SH3 0x004ceb00
MenuPage::~MenuPage()
{
    EngFree(m_data);
}

// FUNCTION: SH3 0x004ceb50
void MenuPage::Refresh()
{
    g_MenuInput.RestoreModal();
    m_state = 0;
    for (MenuItem* c = m_children; c; c = (MenuItem*)c->next)
        c->Refresh();
}

// FUNCTION: SH3 0x004ceb80
void MenuPage::Open(unsigned int prevPage, float delay)
{
    g_MenuFocus_p3 = 0;
    m_prevPage = prevPage;
    if (STAB_SEL(prevPage && ((sRuntimeInstance*)m_parent->m_children)->FindByID(prevPage, 0, 0), prevPage))   // UI-35: a missing previous page
        ((MenuPage*)((sRuntimeInstance*)m_parent->m_children)->FindByID(prevPage, 0, 0))->m_delay = delay;
    Refresh();
    m_state = 1;
}

// FUNCTION: SH3 0x004cebd0
bool MenuPage::IsActive()
{
    return m_state == 1;
}

// FUNCTION: SH3 0x004cebe0
void MenuPage::Back()
{
    m_state = 0;
    if (m_prevPage) {
        MenuPage* p = (MenuPage*)((sRuntimeInstance*)m_parent->m_children)->FindByID(m_prevPage, 0, 0);
        STAB_RET(!p) if (p->m_delay == 0)   // UI-35
            p->ResetAlpha();
        else
            p->m_state = 1;
    }
}

// FUNCTION: SH3 0x004cec30
void MenuPage::OnOpen()
{
    if (!(m_flags & 2))
        ReleaseTextures();
}

// ============================================================ MenuStaticBmp

// FUNCTION: SH3 0x004cec40
MenuStaticBmp::MenuStaticBmp(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : g_MenuTypeNames[6], id)
{
    m_frame = 2;
    m_animTime = 0;
    m_animLen = 0;
    m_scale = 1.0f;
}

// FUNCTION: SH3 0x004cecb0
MenuStaticBmp::MenuStaticBmp(MenuStaticBmp& src, MenuItem* parent)
    : MenuItem(src, parent)
{
    m_frame = src.m_frame;
    m_animTime = 0;
    m_animLen = 0;
    m_scale = 1.0f;
}

// FUNCTION: SH3 0x004ced00
void MenuStaticBmp::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (!m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    DrawMenuBitmap((sCamera*)cam, *m_mats, m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1], m_tint[2],
                   m_scale * m_tint[3] * m_alpha, m_animLen, m_animTime, (float*)m_uv, 0);
    MenuItem::Draw(cam);
}

// FUNCTION: SH3 0x004cedb0
void MenuStaticBmp::Action(float dt)
{
    if (m_animLen != 0)
        m_animTime += dt;
    if (m_animTime > m_animLen) {
        m_animLen = 0;
        m_animTime = 0;
        m_parent->Message(0xaabb000c, ID[0], 0);
    }
    MenuItem::Action(dt);
}

// ========================================================= MenuStatBmpArray

// FUNCTION: SH3 0x004cee20
bool MenuStatBmpArray::IsKindOf(unsigned int id)
{
    return id == MCID_STAT_BMP_ARR || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004cee60
void MenuStatBmpArray::SetDragMoves(bool b)
{
    m_dragMoves = b;
}

// FUNCTION: SH3 0x004cee70
void MenuControl::SetBitmapChecked(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                                   unsigned int color, float u0, float v0, float u1, float v1)
{
    if (i < m_count)
        SetBitmap(i, file, texFlags, texFormat, color, u0, v0, u1, v1);
}

// FUNCTION: SH3 0x004ceeb0
void MenuStatBmpArray::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (!m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    float a = m_tint[3] * m_alpha;
    if (m_current >= 0 && m_current < m_count && m_mats[m_current])
        DrawMenuBitmap((sCamera*)cam, m_mats[m_current], m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1],
                       m_tint[2], a, 0, 0, m_uv[m_current], m_angle);
    if (m_barFill > 0) {
        float uv[4];
        if (m_barVertical) {
            uv[2] = m_uv[m_barFrame][2] * m_barFill;
            uv[0] = m_uv[m_barFrame][0];
            uv[1] = m_uv[m_barFrame][1];
            uv[3] = m_uv[m_barFrame][3];
            DrawMenuBitmap((sCamera*)cam, m_mats[m_barFrame], m_frame, x, y, m_w * m_barFill, m_h,
                           m_tint[0], m_tint[1], m_tint[2], a, 0, 0, uv, m_angle);
        } else {
            float v = m_uv[m_barFrame][3] * m_barFill;
            uv[0] = m_uv[m_barFrame][0];
            uv[1] = m_uv[m_barFrame][1] + m_uv[m_barFrame][3] - v;
            uv[2] = m_uv[m_barFrame][2]; uv[3] = v;
            float h = m_barFill * m_h;
            DrawMenuBitmap((sCamera*)cam, m_mats[m_barFrame], m_frame, x, y - m_h + h, m_w, h,
                           m_tint[0], m_tint[1], m_tint[2], a, 0, 0, uv, m_angle);
        }
    }
    if (!(m_alpha < 1e-5f) && m_state)
        MenuItem::Draw(cam);
}

// FUNCTION: SH3 0x004cf0b0
void MenuStatBmpArray::Action(float dt)
{
    if (m_state == 0) {
        MenuControl::Action(dt);
        return;
    }
    if (m_hotKey && g_MenuInput.m_pressed[m_hotKey] && (g_MenuFocus_p3 == this || !m_anyFocus)) {
        g_MenuInput.ClearPressed(m_hotKey);
        for (MenuStatBmpArray* o = (MenuStatBmpArray*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_STAT_BMP_ARR, 0);
             o; o = (MenuStatBmpArray*)((sRuntimeInstance*)o->next)->FindByID(0, MCID_STAT_BMP_ARR, 0))
            if (o != this && o->m_current && o->m_focusable && o->m_group == m_group)
                o->m_current = 0;
        m_parent->Message(0xaaaa0003, ID[0], 0);
    }
    if (m_hotKey && g_MenuInput.m_released[m_hotKey] && (g_MenuFocus_p3 == this || !m_anyFocus)) {
        g_MenuInput.ClearReleased(m_hotKey);
        if (!m_noCycle)
            m_current = (m_current + 1) % m_count;
        m_parent->Message(0xaaaa0004, ID[0], 0);
    }
    if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this) && m_wheel
        && *(float*)((char*)sInput::Input + 0x41c) != 0)
        m_parent->Message(0xaaaa0023, ID[0], 0);
    if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this)) {
        if (g_MenuFocus_p3 == this)
            m_parent->Message(0xaaaa0002, ID[0], 0);
        if (g_MenuInput.m_events & MIE_LCLICK) {
            if (g_MenuFocus_p3 != this)
                goto done;
            for (MenuStatBmpArray* o = (MenuStatBmpArray*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_STAT_BMP_ARR, 0);
                 o; o = (MenuStatBmpArray*)((sRuntimeInstance*)o->next)->FindByID(0, MCID_STAT_BMP_ARR, 0))
                if (o != this && o->m_current && o->m_focusable && o->m_group == m_group && !m_noCycle)
                    o->m_current = 0;
            m_dragX = (float)g_MenuInput.m_mouseX - m_x;
            m_dragY = (float)g_MenuInput.m_mouseY - m_y;
            m_parent->Message(0xaaaa0003, ID[0], 0);
            g_MenuInput.SetModal(this);
            g_MenuInputCaptured_g3 = true;
        }
    }
    if (g_MenuFocus_p3 == this) {
        if (g_MenuInput.HasEvent(4)) {
            m_parent->Message(0xaaaa001f, ID[0], 0);
            g_MenuInputCaptured_g3 = true;
        }
        if (g_MenuFocus_p3 == this) {
            if (m_draggable && g_MenuInput.m_dragging && g_MenuInput.m_modal == this) {
                if (!m_noCycle)
                    m_current = 1;
                m_parent->Message(0xaaaa001e, ID[0], 0);
                if (m_dragMoves)
                    MoveTo((float)g_MenuInput.m_mouseX - m_dragX, (float)g_MenuInput.m_mouseY - m_dragY, m_w, m_h, 0);
                g_MenuInputCaptured_g3 = true;
            }
            if (g_MenuFocus_p3 == this && g_MenuInput.HasEvent(3) && g_MenuInput.m_modal == this) {
                g_MenuInput.RestoreModal();
                if (!m_noCycle)
                    m_current = (m_current + 1) % m_count;
                g_MenuInput.UpdateMouse();
                if (m_draggable) {
                    m_parent->Message(0xaaaa001d, ID[0], 0);
                    m_dragX = 0;
                    m_dragY = 0;
                }
                if (g_MenuInput.IsMouseOver(this))
                    CP_STATBMP_RELEASED(ID[0]) m_parent->Message(0xaaaa0004, ID[0], 0);   // (community-patch build: gwx.stopwatch_activation)
                g_MenuInputCaptured_g3 = true;   // one tail: sh3.exe falls through to the final MenuControl::Action
            }
        }
    }
done:
    MenuControl::Action(dt);
}

// =========================================================== MenuStaticText

// FUNCTION: SH3 0x004cf480
MenuStaticText::MenuStaticText(MenuItem* parent, const char* name, unsigned int id)
    : MenuItem(parent, name ? name : g_MenuTypeNames[5], id)
{
    ColorToQuat(0xff, *(Quat*)m_tint, false);
}

// FUNCTION: SH3 0x004cf4d0
bool MenuStaticText::IsKindOf(unsigned int id)
{
    return id == MCID_STATIC_TEXT || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004cf500
int MenuStaticText::GetFont()
{
    return QuatToColor(*(Quat*)m_tint);
}

// FUNCTION: SH3 0x004cf510
void MenuStaticText::SetFont(int color)
{
    ColorToQuat(color, *(Quat*)m_tint, true);
}

// FUNCTION: SH3 0x004cf530
void MenuStaticText::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (!m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    if (m_font && m_text && *m_text)
        ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, x, y, m_w, m_h, m_text,
                                             (unsigned short)m_format, QuatToColor(*(Quat*)m_tint),
                                             1.0f, 1.0f, 0, 0, 0, 0);
    MenuItem::Draw(cam);
}

// =========================================================== MenuScrollText

// FUNCTION: SH3 0x004cf5f0
void MenuScrollText::SetArrowBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1)
{
    if (i < 4) {
























































































        m_arrowMats[i] = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture(file, MOD_UI_TEXFLAGS(texFlags), texFormat, 0), 0); // __LINE__ 1389 (menubase_ctl_cpad.txt)
        m_arrowUV[i][0] = u0; m_arrowUV[i][1] = v0; m_arrowUV[i][2] = u1; m_arrowUV[i][3] = v1;
    }
}

// FUNCTION: SH3 0x004cf6b0
void MenuScrollText::SetBarBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1)
{
    if (i < 4) {

        m_barMats[i] = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture(file, MOD_UI_TEXFLAGS(texFlags), texFormat, 0), 0); // __LINE__ 1399 (menubase_ctl_cpad.txt)
        m_barUV[i][0] = u0; m_barUV[i][1] = v0; m_barUV[i][2] = u1; m_barUV[i][3] = v1;
    }
}

// FUNCTION: SH3 0x004cf770
void MenuScrollText::SetBarBitmaps(char* file, unsigned int texFlags, unsigned int texFormat)
{
    char name[MAX_PATH];
    for (int i = 0; i < 4; i++) {
        strcpy(name, file);
        char* dot = strchr(name, '.');
        if (dot) {
            dot[0] = g_MenuStateDigits[i];
            dot[1] = 0;
            strcat(name, ".tga");
            SetBarBitmap(i, name, texFlags, texFormat, 0, 0, 1.0f, 1.0f);
        }
    }
}

inline bool MenuLClicked() { return (g_MenuInput.m_events & MIE_LCLICK) != 0; }
inline bool MenuLReleased() { return (g_MenuInput.m_events >> 3 & 1) != 0; }

// Presses the button: releases every other pressed button of the same parent and
// notifies the parent.
__forceinline void MenuButton::Press()
{
    for (MenuButton* b = (MenuButton*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_BUTTON, 0); b;
         b = (MenuButton*)((sRuntimeInstance*)b->next)->FindByID(0, MCID_BUTTON, 0))
        if (b != this && b->m_focusable == 3 && b->m_state == 1)
            b->m_focusable = 1;
    if (m_focusable != 3)
        m_focusable = 3;
    m_parent->Message(0xaaaa0003, ID[0], 0);
}

// FUNCTION: SH3 0x004cf830
void MenuScrollText::Draw(void* camera)
{
    sCamera* cam = (sCamera*)camera;
    float aw, ah;           // size of the scroll arrows
    if (m_barMats[0] && m_barMats[0]->textures[0]) {
        aw = (float)m_barMats[0]->textures[0]->width;
        ah = (float)m_barMats[0]->textures[0]->height;
    } else {
        aw = 0;
        ah = 0;
    }
    if (m_124) {
        aw = 0;
        ah = 0;
    }
    if (m_alpha < 1e-5f || !m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    float a = m_tint[3] * m_alpha;
    int st = m_focusable;
    DrawMenuBitmap(cam, m_arrowMats[st], m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1], m_tint[2], a,
                   m_138 * 0.8f, m_134, m_arrowUV[st], 0);
    MenuFontMetrics* font = (MenuFontMetrics*)m_font;
    if (font) {
        if (m_138 == 0) {
            if (!m_114)
                font->DrawText(cam, (float)m_lineSpacing + x, y - (float)m_lineSpacing,
                                                     (m_w - aw) - (float)m_lineSpacing,
                                                     m_h - (float)(m_lineSpacing * 2), m_text,
                                                     (unsigned short)m_format, m_sounds[m_focusable],
                                                     1.0f, 1.0f, 0, &m_textLine, &m_numLines, m_firstLine);
            else    // no scroll arrows
                font->DrawText(cam, (float)m_lineSpacing + x, y - (float)m_lineSpacing,
                                                     m_w - (float)m_lineSpacing,
                                                     m_h - (float)(m_lineSpacing * 2), m_text,
                                                     (unsigned short)m_format, m_sounds[m_focusable],
                                                     1.0f, 1.0f, 0, &m_textLine, &m_numLines, m_firstLine);
        } else if (m_font && m_138 * 0.8f < m_134 && m_134 < m_138) {
            // the text fades in during the last 20% of the opening animation
            unsigned int color = m_sounds[m_focusable];
            float f = (m_134 - m_138 * 0.8f) / (m_138 * 0.19999999f);   // sh3.exe stores 0x3e4ccccc (not 0.2f = 0x3e4ccccd)
            ((MenuFontMetrics*)m_font)->DrawText(cam, (float)m_lineSpacing + x, y - (float)m_lineSpacing,
                                                 (m_w - aw) - (float)m_lineSpacing,
                                                 m_h - (float)(m_lineSpacing * 2), m_text,
                                                 (unsigned short)m_format,
                                                 (color & 0xffffff00) + (int)((float)(color & 0xff) * f),
                                                 1.0f, 1.0f, 0, &m_textLine, &m_numLines, m_firstLine);
        }
    }
    if (m_138 == 0 && !m_114 && !m_124) {
        if (m_firstLine < m_textLine - m_numLines) {
            if (m_131)
                cam->BeginDrawPrimitive(m_barMats[3], 4, false);   // down arrow, pressed
            else
                cam->BeginDrawPrimitive(m_barMats[2], 4, false);
            cam->DrawBitmap(x + m_w - aw, y - m_h + ah, aw, ah, -1.0f, m_tint[0], m_tint[1], m_tint[2], a,
                            0, 0, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
        }
        if (m_firstLine > 0) {
            if (m_130)
                cam->BeginDrawPrimitive(m_barMats[1], 4, false);   // up arrow, pressed
            else
                cam->BeginDrawPrimitive(m_barMats[0], 4, false);
            cam->DrawBitmap(x + m_w - aw, y, aw, ah, -1.0f, m_tint[0], m_tint[1], m_tint[2], a,
                            0, 0, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
        }
    }
    MenuItem::Draw(cam);
}

// FUNCTION: SH3 0x004cfcb0
void MenuScrollText::Action(float dt)
{
    if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1)
        m_focusable = 1;
    if (m_138 != 0)
        m_134 += dt;
    if (m_134 > m_138) {
        m_138 = 0;
        m_134 = 0;
        m_parent->Message(0xaabb000c, ID[0], 0);
    }
    // auto-scroll: one line every 2 seconds, back to the top after 5 steps
    m_118 += dt;
    if (m_114 && m_118 >= 2.0f) {
        m_131 = true;
        if (m_firstLine < m_textLine - m_numLines)
            m_firstLine++;
        if (++m_11c == 5) {
            m_firstLine = 0;
            m_11c = 0;
        }
        m_118 = 0;
    }
    if (g_MenuFocus_p3 == this) {
        if (m_focusable == 1)
            m_focusable = 2;
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this)) {
            float aw, ah;
            int hit = 0;    // 1: up arrow, 2: down arrow
            if (m_barMats[0] && m_barMats[0]->textures[0]) {
                aw = (float)m_barMats[0]->textures[0]->width;
                ah = (float)m_barMats[0]->textures[0]->height;
            } else {
                aw = 0;
                ah = 0;
            }
            float x, y;
            GetAbsPos(&x, &y);
            if (aw != 0 || ah != 0) {
                float left = x + m_w - aw;
                float bottom = y - m_h + ah;
                float right = x + m_w;
                if ((float)g_MenuInput.m_mouseX >= left && (float)g_MenuInput.m_mouseX <= right
                    && (float)g_MenuInput.m_mouseY <= bottom && (float)g_MenuInput.m_mouseY >= bottom - ah)
                    hit = 2;
                else if ((float)g_MenuInput.m_mouseX >= left && (float)g_MenuInput.m_mouseX <= right
                         && (float)g_MenuInput.m_mouseY <= y && (float)g_MenuInput.m_mouseY >= y - ah)
                    hit = 1;
            }
            if (MenuLClicked()) {
                switch (hit) {
                case 1:
                    m_130 = true;
                    if (m_firstLine > 0)
                        m_firstLine--;
                    m_parent->Message(0xaaaa0025, ID[0], 0);
                    break;
                case 2:
                    m_131 = true;
                    if (m_firstLine < m_textLine - m_numLines)
                        m_firstLine++;
                    m_parent->Message(0xaaaa0024, ID[0], 0);
                    break;
                }
                g_MenuInputCaptured_g3 = true;
            } else if (MenuLReleased()) {
                switch (hit) {
                case 1:
                    m_130 = false;
                    break;
                case 2:
                    m_131 = false;
                    break;
                }
                g_MenuInputCaptured_g3 = true;
            }
        }
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004cfff0
void MenuScrollText::Refresh()
{
    m_focusable = 2;
    m_firstLine = 0;
    m_130 = false;
    m_131 = false;
}

// FUNCTION: SH3 0x004d0010
void MenuButton::Draw(void* cam)
{
    if (m_alpha < 1e-5f || !m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    // focusable 1: normal, 2: highlighted (has the focus), 3: pressed
    if (m_focusable == 2 || m_focusable == 3) {
        if (g_MenuFocus_p3 != this && m_state == 1)
            m_focusable = 1;
    }
    if (g_MenuFocus_p3 == this && m_focusable == 1 && m_state == 1)
        m_focusable = 2;
    int frame = m_138 == -1 ? m_focusable : m_138;
    DrawMenuBitmap((sCamera*)cam, m_mats[frame], m_frame, x, y, m_w, m_h,
                   m_tint[0], m_tint[1], m_tint[2], m_tint[3] * m_alpha, 0, 0, m_uv[frame], 0);
    if (m_font && m_text) {
        int st = m_focusable;
        ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, (float)m_stateFrame[st] + x,
                                             (float)m_stateFrame2[st] + y, m_w, m_h, m_text,
                                             (unsigned short)m_format, m_sounds[st],
                                             1.0f, 1.0f, 0, 0, 0, 0);
    }
    MenuControl::Draw(cam);
}
// FUNCTION: SH3 0x004d01a0
void MenuButton::Action(float dt)
{
    if (m_state == 2 || m_state == 0) {
        MenuControl::Action(dt);
        return;
    }
    if (m_focusable == 2 || m_focusable == 3) {
        if (g_MenuFocus_p3 != this && m_state == 1)
            m_focusable = 1;
    }
    if (g_MenuFocus_p3 == this && m_focusable == 1 && m_state == 1)
        m_focusable = 2;
    // hot key
    if (m_124 && g_MenuInput.m_pressed[m_124] && g_MenuFocus_p3 == this) {
        g_MenuInput.ClearPressed(m_124);
        Press();
    }
    if (m_124 && g_MenuInput.m_released[m_124] && g_MenuFocus_p3 == this) {
        g_MenuInput.ClearReleased(m_124);
        m_focusable = 2;
        m_parent->Message(0xaaaa0004, ID[0], 0);
    }
    // mouse
    if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this)
        && MenuLClicked() && g_MenuFocus_p3 == this) {
        Press();
        g_MenuInput.SetModal(this);
        g_MenuInputCaptured_g3 = true;
    }
    if (MenuLReleased() && g_MenuInput.m_modal == this) {
        g_MenuInput.RestoreModal();
        m_focusable = 2;
        if (g_MenuInput.IsMouseOver(this))
            CP_MENU_BUTTON_RELEASED(ID[0]) m_parent->Message(0xaaaa0004, ID[0], 0);   // (community-patch build: Stiebler's request-new-grid button)
        g_MenuInputCaptured_g3 = true;
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d4b70
MenuStatBmpArray::MenuStatBmpArray(MenuItem* parent, const char* name, unsigned int id, int frames,
                                   bool draggable, int focusable, int hotKey, bool anyFocus, bool noCycle,
                                   int group, float barFill, int barFrame, bool barVertical, bool wheel)
    : MenuControl(parent, name ? name : g_MenuTypeNames[7], id), m_anyFocus(anyFocus), m_hotKey(hotKey)
{
    m_current = 0;
    m_frame = 2;
    m_focusable = focusable;
    Alloc(frames);
    m_draggable = draggable;
    m_noCycle = noCycle;
    m_group = group;
    m_dragMoves = true;
    m_barFill = barFill;
    m_barFrame = barFrame;
    m_angle = 0;
    m_barVertical = barVertical;
    m_wheel = wheel;
}
MenuStatBmpArray::~MenuStatBmpArray() { Free(); }
// FUNCTION: SH3 0x004d4ca0
MenuStatBmpArray::MenuStatBmpArray(MenuStatBmpArray& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    m_current = src.m_current;
    m_frame = src.m_frame;
    m_anyFocus = src.m_anyFocus;
    m_hotKey = src.m_hotKey;
    m_focusable = src.m_focusable;
    m_draggable = src.m_draggable;
    m_noCycle = src.m_noCycle;
    m_group = src.m_group;
    m_barFill = src.m_barFill;
    m_barFrame = src.m_barFrame;
    m_angle = src.m_angle;
    m_barVertical = src.m_barVertical;
    m_wheel = src.m_wheel;
}

// FUNCTION: SH3 0x004d4d70
MenuScrollText::MenuScrollText(MenuItem* parent, const char* name, unsigned int id)
    : MenuControl(parent, name ? name : g_MenuTypeNames[16], id)
{
    m_count = 8;
    Alloc(8);
    m_arrowMats = m_mats;
    m_barMats = m_mats + 4;
    m_arrowUV = m_uv;
    m_barUV = m_uv + 4;
    for (int i = 0; i < 4; i++) {
        m_arrowMats[i] = 0;
        m_barMats[i] = 0;
    }
    m_firstLine = 0;
    m_numLines = 0;
    m_134 = 0;
    m_138 = 0;
    m_130 = false;
    m_131 = false;
    m_114 = false;
    m_118 = 0;
    m_11c = 0;
    m_124 = false;
    m_textLine = -1;
    m_lineSpacing = 10;
    m_focusable = 1;
    m_frame = 4;
}

// FUNCTION: SH3 0x004d4e90
inline bool MenuScrollText::IsKindOf(unsigned int id)
{
    return id == MCID_SCROLL_TEXT || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d4ed0
inline void MenuScrollText::SetText(char* text)
{
    MenuText::SetText(text);
    m_textLine = -1;
}

// FUNCTION: SH3 0x004d4f30 -- 2026-11-10 second sweep: m_138 copied with the other src members, before the zero stores (search)
MenuScrollText::MenuScrollText(MenuScrollText& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    m_arrowMats = m_mats;
    m_barMats = m_mats + 4;
    m_arrowUV = m_uv;
    m_barUV = m_uv + 4;
    m_textLine = src.m_textLine;
    m_firstLine = src.m_firstLine;
    m_numLines = src.m_numLines;
    m_lineSpacing = src.m_lineSpacing;
    m_focusable = src.m_focusable;
    m_frame = src.m_frame;
    m_134 = src.m_134;
    m_138 = src.m_138;
    m_130 = false;
    m_131 = false;
    m_114 = false;
    m_118 = 0;
    m_11c = 0;
    m_124 = false;
}

// FUNCTION: SH3 0x004d5010 -- 2026-11-10 sweep: member store order found by a greedy search (FITTED)
MenuButton::MenuButton(MenuItem* parent, const char* name, unsigned int id, int focusable, int p5, int drawMode)
    : MenuControl(parent, name ? name : g_MenuTypeNames[8], id)
{
    m_count = 4;
    Alloc(4);
    for (int i = 0; i < 4; i++) {
        m_stateFrame[i] = 0;
        m_stateFrame2[i] = 0;
    }
    m_sounds[2] = -1;
    m_sounds[3] = -1;
    m_focusable = focusable;
    m_sounds[0] = 0xb0b0b0ff;
    m_sounds[1] = 0xff;
    m_124 = p5;
    m_frame = drawMode;
    m_138 = -1;
}

// FUNCTION: SH3 0x004d50e0
inline bool MenuButton::IsKindOf(unsigned int id)
{
    return id == MCID_BUTTON || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d5160
MenuButton::MenuButton(MenuButton& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    for (int i = 0; i < 4; i++) {
        m_stateFrame[i] = src.m_stateFrame[i];
        m_stateFrame2[i] = src.m_stateFrame2[i];
        m_sounds[i] = src.m_sounds[i];
    }
    m_focusable = src.m_focusable;
    m_124 = src.m_124;
    m_frame = src.m_frame;
    m_138 = src.m_138;
}

// FUNCTION: SH3 0x004d5250 -- m_frame before m_130 (FITTED order); sh3.exe stores m_frameA/B[3] after the m_sounds stores: three states in the loop, the fourth after the colours (fableB2)
MenuCheckBox::MenuCheckBox(MenuItem* parent, const char* name, unsigned int id, int focusable, bool checked,
                           int drawMode, int p7, bool p8)
    : MenuControl(parent, name ? name : g_MenuTypeNames[9], id)
{
    m_count = 8;
    Alloc(8);
    int i;
    for (i = 0; i < 3; i++) {
        m_frameA[i] = 0;
        m_frameB[i] = 0;
    }
    m_sounds[0] = 0xff; m_sounds[1] = 0xff;
    m_sounds[2] = -1; m_sounds[3] = -1;
    m_frameA[i] = 0; m_frameB[i] = 0;   // FITTED: state 3 through the loop variable (an index that is a variable in c1's IL keeps the store's ordering edges; `[3]' written out sinks to the m_104 stores)
    m_checked = checked;
    m_focusable = focusable;
    m_104 = 0;
    m_108 = 0;
    m_frame = drawMode;
    m_130 = p7;
    m_134 = p8;
}

// FUNCTION: SH3 0x004d5330
inline bool MenuCheckBox::IsKindOf(unsigned int id)
{
    return id == MCID_CHECK_BOX || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d5370
MenuCheckBox::MenuCheckBox(MenuCheckBox& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    for (int i = 0; i < 4; i++) {
        m_frameA[i] = src.m_frameA[i];
        m_frameB[i] = src.m_frameB[i];
    }
    m_sounds[0] = src.m_sounds[0];
    m_sounds[1] = src.m_sounds[1];
    m_sounds[2] = src.m_sounds[2];
    m_sounds[3] = src.m_sounds[3];
    m_checked = src.m_checked;
    m_focusable = src.m_focusable;
    m_104 = src.m_104;
    m_108 = src.m_108;
    m_frame = src.m_frame;
    m_130 = src.m_130;
    m_134 = src.m_134;
}

// FUNCTION: SH3 0x004d5480
MenuRadio::MenuRadio(MenuItem* parent, const char* name, unsigned int id, int focusable, bool checked,
                     int group, int drawMode, int p8)
    : MenuCheckBox(parent, name ? name : g_MenuTypeNames[12], id, focusable, checked, drawMode, 0, false)
{
    m_group = group;
    m_13c = p8;
}

// FUNCTION: SH3 0x004d54f0
inline bool MenuRadio::IsKindOf(unsigned int id)
{
    return id == MCID_RADIO || id == MCID_CHECK_BOX || id == MCID_CONTROL || id == MCID_ITEM
        || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d5570 -- 2026-11-10 sweep: member store order found by a permutation search (FITTED)
MenuSlider::MenuSlider(MenuItem* parent, const char* name, unsigned int id, int focusable, int p5, int p6, bool p7)
    : MenuControl(parent, name ? name : g_MenuTypeNames[10], id)
{
    m_count = 8;
    Alloc(8);
    m_knobMats = m_mats;
    m_barMats = m_mats + 4;
    m_knobUV = m_uv;
    m_barUV = m_uv + 4;
    for (int i = 0; i < 4; i++) {
        m_knobMats[i] = 0;
        m_barMats[i] = 0;
    }
    m_100 = p5;
    m_110 = 0;
    m_10c = 0;
    m_104 = p6;
    m_focusable = focusable;
    m_108 = p7;
    m_frame = 2;
}

// FUNCTION: SH3 0x004d5660
inline bool MenuSlider::IsKindOf(unsigned int id)
{
    return id == MCID_SLIDER || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d56e0
MenuSlider::MenuSlider(MenuSlider& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    m_knobMats = m_mats;
    m_barMats = m_mats + 4;
    m_knobUV = m_uv;
    m_barUV = m_uv + 4;
    m_100 = src.m_100;
    m_104 = src.m_104;
    m_focusable = src.m_focusable;
    m_108 = src.m_108;
    m_frame = src.m_frame;
    m_10c = src.m_10c;
    m_110 = src.m_110;
}

// FUNCTION: SH3 0x004d0410
void MenuCheckBox::SetTextIDEx2(int id, MenuFont* font, int format, int a, int b)
{
    MenuText::SetTextIDEx(id, font, format);
    m_104 = a;
    m_108 = b;
}

// FUNCTION: SH3 0x004d0450
void MenuCheckBox::SetStateBitmap(int state, bool checked, char* file, unsigned int texFlags,
                                  unsigned int texFormat, float u0, float v0, float u1, float v1)
{
    if (state < 4)
        SetBitmap(state * 2 + (checked ? 1 : 0), file, texFlags, texFormat, 0xfffffffe, u0, v0, u1, v1);
}

// FUNCTION: SH3 0x004d04a0
void MenuCheckBox::SetCheck(bool checked, int a, int b)
{
    m_checked = checked;
    m_104 = a;
    m_108 = b;
}

// FUNCTION: SH3 0x004d04d0 (fableS16: width and height computed per arm as in DrawMenuBitmap, the unused width's statement is what makes sh3.exe
// re-read m_mats[bmp] and m_uv; the sums without parentheses, no `box' local); m_font cast in place of the FontOf inline (item 132)
void MenuCheckBox::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (!m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    int bmp = (m_checked ? 1 : 0) + m_focusable * 2;
    MenuMaterial* mat = m_mats[bmp];
    if (!mat || !mat->textures[0])
        return;
    float bw, bh;
    if (m_uv) { bw = (float)m_mats[bmp]->textures[0]->width * m_uv[bmp][2]; bh = (float)m_mats[bmp]->textures[0]->height * m_uv[bmp][3]; }
    else { bw = (float)m_mats[bmp]->textures[0]->width; bh = (float)m_mats[bmp]->textures[0]->height; }
    float a = m_tint[3] * m_alpha;
    if (!m_108) {
        DrawMenuBitmap((sCamera*)cam, mat, m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1], m_tint[2], a,
                       0, 0, m_uv[bmp], 0);
        if (m_font && m_text)
            ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, m_frameB[m_focusable] + x, y - m_frameA[m_focusable],
                                   m_w, m_h, m_text, (unsigned short)m_format, m_sounds[m_focusable],
                                   1.0f, 1.0f, 0, 0, 0, 0);
    } else if (!m_104) {
        if (bh >= m_h)
            DrawMenuBitmap((sCamera*)cam, mat, m_frame, x + m_w - (float)m_108, y,
                           (float)m_108, m_h, m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[bmp], 0);
        else
            DrawMenuBitmap((sCamera*)cam, mat, m_frame, x + m_w - (float)m_108, y - (m_h - bh) * 0.5f,
                           (float)m_108, bh, m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[bmp], 0);
        if (m_font && m_text)
            ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, m_frameB[m_focusable] + x, y - m_frameA[m_focusable],
                                   m_w - (float)m_108 - 7.0f, m_h, m_text, (unsigned short)m_format,
                                   m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
    } else {
        if (bh >= m_h)
            DrawMenuBitmap((sCamera*)cam, mat, m_frame, x, y,
                           (float)m_108, m_h, m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[bmp], 0);
        else
            DrawMenuBitmap((sCamera*)cam, mat, m_frame, x, y - (m_h - bh) * 0.5f,
                           (float)m_108, bh, m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[bmp], 0);
        if (m_font && m_text)
            ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam,
                                   m_frameB[m_focusable] + (float)m_108 + x + 7.0f,
                                   y - m_frameA[m_focusable], m_w - (float)m_108 - 7.0f, m_h, m_text,
                                   (unsigned short)m_format, m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);

    }
    MenuControl::Draw(cam);
}

// FUNCTION: SH3 0x004d0870
void MenuCheckBox::Action(float dt)
{
    if (m_state == 2)
        m_focusable = 0;
    if (m_108 && m_state == 1 && g_MenuFocus_p3 != this && (m_focusable == 2 || m_focusable == 3))
        m_focusable = 1;
    if (g_MenuFocus_p3 == this)
        m_focusable = 2;
    if (g_MenuFocus_p3 == this) {
        if (g_MenuInput.m_released[VK_RETURN]) {
            m_checked = !m_checked;
            g_MenuInput.ClearReleased(VK_RETURN);
            if (!m_108)
                m_focusable = m_checked ? 3 : 1;
            m_parent->Message(0xaaaa0005, ID[0], m_checked);
        }
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this) && g_MenuInput.HasEvent(3)) {
            m_checked = !m_checked;
            if (!m_108 && m_checked) {
                // check boxes of the same group (m_130) behave like radio buttons
                for (MenuCheckBox* c = (MenuCheckBox*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_CHECK_BOX, 0);
                     c; c = (MenuCheckBox*)((sRuntimeInstance*)c->next)->FindByID(0, MCID_CHECK_BOX, 0)) {
                    if (c != this && c->m_checked && c->m_130 == m_130) {
                        c->m_checked = false;
                        c->m_focusable = 1;
                    }
                }
            }
            m_parent->Message(0xaaaa0005, ID[0], m_checked);
            if (!m_108)
                m_focusable = m_checked ? 3 : 1;
            g_MenuInputCaptured_g3 = true;
        }
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this) && m_134 && sInput::Input->keys[6] != 0)
            m_parent->Message(0xaaaa0023, ID[0], m_checked);
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this) && g_MenuInput.HasEvent(4)) {
            m_parent->Message(0xaaaa0021, ID[0], 0);
            g_MenuInputCaptured_g3 = true;
        }
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d0af0
void MenuRadio::Action(float dt)
{
    if (m_state == 2)
        m_focusable = 0;
    if (m_13c && m_state == 1 && g_MenuFocus_p3 != this && m_focusable == 2)
        m_focusable = 1;
    if (g_MenuFocus_p3 == this && m_focusable != 3)
        m_focusable = 2;
    if (g_MenuFocus_p3 == this) {
        if (g_MenuInput.m_released[VK_RETURN]) {
            m_checked = true;
            for (MenuRadio* r = (MenuRadio*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_RADIO, 0);
                 r; r = (MenuRadio*)((sRuntimeInstance*)r->next)->FindByID(0, MCID_RADIO, 0))
                if (r != this && r->m_group == m_group)
                    r->m_checked = false;
            g_MenuInput.ClearReleased(VK_RETURN);
            m_parent->Message(0xaaaa0007, ID[0], 1);
        }
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this) && g_MenuInput.HasEvent(3)) {
            m_checked = true;
            m_focusable = 3;
            for (MenuRadio* r = (MenuRadio*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_RADIO, 0);
                 r; r = (MenuRadio*)((sRuntimeInstance*)r->next)->FindByID(0, MCID_RADIO, 0)) {
                if (r != this && r->m_group == m_group) {
                    r->m_checked = false;
                    r->m_focusable = 1;
                }
            }
            m_parent->Message(0xaaaa0007, ID[0], 1);
            g_MenuInputCaptured_g3 = true;
        }
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d0c90
void MenuRadio::Check()
{
    m_checked = true;
    for (MenuRadio* r = (MenuRadio*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_RADIO, 0); r;
         r = (MenuRadio*)((sRuntimeInstance*)r->next)->FindByID(0, MCID_RADIO, 0))
        if (r != this && r->m_group == m_group)
            r->m_checked = false;
}

// FUNCTION: SH3 0x004d0cf0
void MenuRadio::UncheckGroup()
{
    for (MenuRadio* r = (MenuRadio*)((sRuntimeInstance*)m_parent->m_children)->FindByID(0, MCID_RADIO, 0); r;
         r = (MenuRadio*)((sRuntimeInstance*)r->next)->FindByID(0, MCID_RADIO, 0))
        if (r->m_group == m_group)
            r->m_checked = false;
}

// FUNCTION: SH3 0x004d0d40
void MenuSlider::SetKnobBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1)
{
    if (i < 4) {

















        m_knobMats[i] = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture(file, MOD_UI_TEXFLAGS(texFlags), texFormat, 0), 0); // __LINE__ 2125 (menubase_ctl_cpad.txt)
        m_knobUV[i][0] = u0; m_knobUV[i][1] = v0; m_knobUV[i][2] = u1; m_knobUV[i][3] = v1;
    }
}

// FUNCTION: SH3 0x004d0e00
void MenuSlider::SetBarBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1)
{
    if (i < 4) {



        m_barMats[i] = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, LoadTgaTexture(file, MOD_UI_TEXFLAGS(texFlags), texFormat, 0), 0); // __LINE__ 2137 (menubase_ctl_cpad.txt)
        m_barUV[i][0] = u0; m_barUV[i][1] = v0; m_barUV[i][2] = u1; m_barUV[i][3] = v1;
    }
}

// The slider's track (m_knobMats/m_knobUV, drawn over the whole item) and its knob
// (m_barMats/m_barUV, drawn at its own size at the position of the value).
// FUNCTION: SH3 0x004d0ec0
void MenuSlider::Draw(void* cam)
{
    if (m_alpha < 1e-5f)
        return;
    if (!m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    float a = m_tint[3] * m_alpha;
    DrawMenuBitmap((sCamera*)cam, m_knobMats[m_focusable], m_frame, x, y, m_w, m_h,
                   m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_knobUV[m_focusable], 0);
    if (m_barMats[m_focusable] && m_barMats[m_focusable]->textures[0]) {
        float kw = (float)m_barMats[m_focusable]->textures[0]->width;
        float kh = (float)m_barMats[m_focusable]->textures[0]->height;
        if (m_108) {
            float kx = (kw - m_w) * 0.5f + x;
            m_10c = kx;
            float ky = (m_h / (float)m_104) * m_100 + (y - m_h) + kh * 0.5f;
            m_110 = ky;
            DrawMenuBitmap((sCamera*)cam, m_barMats[m_focusable], 0, kx, ky, kw, kh,
                           m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_barUV[m_focusable], 0);
        } else {
            float kx = (m_w / (float)m_104) * m_100 + x - kw * 0.5f - (m_100 > 8 ? 8 : -8);
            m_10c = kx;
            float ky = (kh - m_h) * 0.5f + y;
            m_110 = ky;
            DrawMenuBitmap((sCamera*)cam, m_barMats[m_focusable], 0, kx, ky, kw, kh,
                           m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_barUV[m_focusable], 0);
        }
        MenuControl::Draw(cam);
    }
}

// FUNCTION: SH3 0x004d10f0
void MenuSlider::Action(float dt)
{
    float kw = 16.0f, kh = 16.0f;   // knob size when the knob has no bitmap
    if (m_state == 2)
        m_focusable = 0;
    if (m_state == 1 && g_MenuFocus_p3 != this && (m_focusable == 2 || m_focusable == 3))
        m_focusable = 1;
    if (g_MenuFocus_p3 == this)
        m_focusable = 2;
    if (g_MenuFocus_p3 == this) {
        float x, y;
        GetAbsPos(&x, &y);
        if (m_barMats[m_focusable] && m_barMats[m_focusable]->textures[0]) {
            kw = (float)m_barMats[m_focusable]->textures[0]->width;
            kh = (float)m_barMats[m_focusable]->textures[0]->height;
        }
        // the track extends by half a knob at each end
        float left = x - (m_108 ? 0.0f : kw * 0.5f);
        float top = (m_108 ? kh * 0.5f : 0.0f) + y;
        float right = (m_108 ? 0.0f : kw * 0.5f) + m_w + x;
        float pad = m_108 ? kw * 0.5f : 0.0f;
        if (m_focusable && (float)g_MenuInput.m_mouseX >= left && (float)g_MenuInput.m_mouseX <= right
            && (float)g_MenuInput.m_mouseY <= top && (float)g_MenuInput.m_mouseY >= y - m_h - pad
            && g_MenuInput.AcceptsInput(this) && g_MenuInput.HasEvent(0))
            g_MenuInput.SetModal(this);
        if (g_MenuInput.AcceptsInput(this) && g_MenuInput.m_modal == this && g_MenuInput.HasEvent(3))
            g_MenuInput.RestoreModal();
        if (m_108) {
            if (g_MenuInput.m_pressed[VK_UP]) {
                if (m_100 < m_104)
                    m_100++;
                g_MenuInput.ClearPressed(VK_UP);
                m_parent->Message(0xaaaa0006, ID[0], m_100);
            }
            if (g_MenuInput.m_pressed[VK_DOWN]) {
                if (m_100 > 0)
                    m_100--;
                g_MenuInput.ClearPressed(STAB_SEL(VK_DOWN, VK_UP));   // UI-16: the Down key it handled
                m_parent->Message(0xaaaa0006, ID[0], m_100);
            }
            if (g_MenuInput.AcceptsInput(this)
                && ((g_MenuInput.HasEvent(0) && g_MenuInput.IsMouseOver(this))
                    || (g_MenuInput.m_dragging && g_MenuInput.m_modal == this))) {
                float my = __min(__max((float)g_MenuInput.m_mouseY, y - m_h), y);
                m_100 = (int)((my - y + m_h) * ((float)m_104 / m_h) + 0.5f);
                m_parent->Message(0xaaaa0006, ID[0], m_100);
                g_MenuInputCaptured_g3 = true;
            }
        } else {
            if (g_MenuInput.m_pressed[VK_LEFT]) {
                if (m_100 > 0)
                    m_100--;
                g_MenuInput.ClearPressed(VK_LEFT);
                m_parent->Message(0xaaaa0006, ID[0], m_100);
            }
            if (g_MenuInput.m_pressed[VK_RIGHT]) {
                if (m_100 < m_104)
                    m_100++;
                g_MenuInput.ClearPressed(VK_RIGHT);
                m_parent->Message(0xaaaa0006, ID[0], m_100);
            }
            if (g_MenuInput.AcceptsInput(this)
                && ((g_MenuInput.HasEvent(0) && g_MenuInput.IsMouseOver(this))
                    || (g_MenuInput.m_dragging && g_MenuInput.m_modal == this))) {
                float mx = __min(__max((float)g_MenuInput.m_mouseX, x), x + m_w);
                m_100 = (int)(((float)m_104 / m_w) * (mx - x) + 0.5f);
                m_parent->Message(0xaaaa0006, ID[0], m_100);
                g_MenuInputCaptured_g3 = true;
            }
        }
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d5780
MenuEditBox::MenuEditBox(MenuItem* parent, const char* name, unsigned int id, int focusable, int maxLen,
                         int p6, bool p7)
    : MenuControl(parent, name ? name : g_MenuTypeNames[11], id)
{
    m_count = 4;
    Alloc(4);
    m_sounds[0] = 0xff;
    m_sounds[1] = 0xff;
    m_sounds[2] = -1;
    m_sounds[3] = -1;
    m_focusable = focusable;
    m_maxLen = maxLen;
    m_editing = false;
    m_ownsBuffer = 1;


























    m_text = (char*)EngAlloc(maxLen + 1, __FILE__, __LINE__);
    *m_text = 0;
    m_cursor = 0;
    m_100 = p6; m_110 = p7; m_111 = false;
    m_frame = 3;
}

// FUNCTION: SH3 0x004d5880 (fable2: the buffer is `new(__FILE__, __LINE__) char[m_maxLen + 1]' with the member read back; oracle adv:131)
MenuEditBox::MenuEditBox(MenuEditBox& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    m_sounds[0] = src.m_sounds[0]; m_sounds[1] = src.m_sounds[1];
    m_sounds[2] = src.m_sounds[2]; m_sounds[3] = src.m_sounds[3];
    m_focusable = src.m_focusable;
    m_maxLen = src.m_maxLen;
    // (the length is read back from the member below: the inline operator new[]'s size parameter, item 147)
    m_editing = false;
    m_ownsBuffer = 1;
    m_text = new(__FILE__, __LINE__) char[m_maxLen + 1];
    *m_text = 0;
    m_cursor = 0;
    m_100 = src.m_100;
    m_110 = src.m_110;
    m_111 = false;
    m_frame = src.m_frame;
}

// FUNCTION: SH3 0x004d1570
MenuEditBox::~MenuEditBox() {
    if (m_ownsBuffer == 1 && m_text)
        EngFree(m_text);
}
// FUNCTION: SH3 0x004d15c0
bool MenuEditBox::IsKindOf(unsigned int id) {
    return id == MCID_EDIT_BOX || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}
// FUNCTION: SH3 0x004d1600
void MenuEditBox::SetText(char* text) {
    if (text && m_text) strncpy(m_text, text, m_maxLen); STAB_DO(if (m_text && m_maxLen > 0) m_text[m_ownsBuffer == 1 ? m_maxLen : m_maxLen - 1] = 0)   // UI-08: terminated (owned: maxLen + 1 bytes)
    m_cursor = 0; m_textID = -1;
}
// FUNCTION: SH3 0x004d1640
void MenuEditBox::SetTextID(int id) {
    char* text = g_MenuStrings.GetString(id);
    if (text && m_text)
        strncpy(m_text, text, m_maxLen);
    STAB_DO(if (text && m_text && m_maxLen > 0) m_text[m_ownsBuffer == 1 ? m_maxLen : m_maxLen - 1] = 0) m_cursor = 0; m_textID = -1;   // UI-08: terminated (owned: maxLen + 1 bytes)
}
// FUNCTION: SH3 0x004d1690
void MenuEditBox::SetTextEx(char* text, MenuFont* font, int format) {
    if (text && m_text) strncpy(m_text, text, m_maxLen); STAB_DO(if (m_text && m_maxLen > 0) m_text[m_ownsBuffer == 1 ? m_maxLen : m_maxLen - 1] = 0)   // UI-08: terminated (owned: maxLen + 1 bytes)
    m_cursor = 0; m_textID = -1;
    m_font = font; m_format = format;
}
// FUNCTION: SH3 0x004d16e0
void MenuEditBox::SetTextIDEx(int id, MenuFont* font, int format) {
    char* text = g_MenuStrings.GetString(id);
    if (text && m_text)
        strncpy(m_text, text, m_maxLen);
    STAB_DO(if (text && m_text && m_maxLen > 0) m_text[m_ownsBuffer == 1 ? m_maxLen : m_maxLen - 1] = 0) m_cursor = 0; m_textID = -1;   // UI-08: terminated (owned: maxLen + 1 bytes)
    m_font = font; m_format = format;
}
// FUNCTION: SH3 0x004d1740
void MenuEditBox::SetBuffer(char* buffer, int maxLen) {
    if (buffer) {
        if (m_ownsBuffer == 1 && m_text)
            EngFree(m_text);
        m_ownsBuffer = 0;
        m_maxLen = maxLen;
        m_text = buffer;
    }
}

// FUNCTION: SH3 0x004d1790
void MenuEditBox::SetMaxLength(int maxLen)
{
    if (m_maxLen != maxLen) {

        char* buf = (char*)EngAlloc(maxLen + 1, __FILE__, __LINE__);
        strncpy(buf, m_text, (m_maxLen < maxLen ? m_maxLen : maxLen) + 1);
        buf[maxLen] = 0;
        if (m_ownsBuffer == 1 && m_text)
            EngFree(m_text);
        m_text = buf;
        m_ownsBuffer = 1;
        m_maxLen = maxLen;
    }
}

// FUNCTION: SH3 0x004d1820
void MenuEditBox::SetPartBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                                float u0, float v0, float u1, float v1)
{
    if (i < 4)
        SetBitmap(i, file, texFlags, texFormat, (unsigned int)-2, u0, v0, u1, v1);
}
void MenuButton::SetPartBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1) { if (i < 4) SetBitmap(i, file, texFlags, texFormat, (unsigned int)-2, u0, v0, u1, v1); }  // same body as MenuEditBox's: ICF-folded into 0x4d1820
// FUNCTION: SH3 0x004d1860 (caret x: no redundant parentheses around the left-associated sums)
void MenuEditBox::Draw(void* cam)      // box, text ('*' for passwords) and caret
{
    if (m_alpha < 1e-05f || !m_state)
        return;
    float x, y;
    GetAbsPos(&x, &y);
    float a = m_tint[3] * m_alpha;
    char* saved = 0;                // the real text while a password is drawn as '*'
    if (m_111 && m_text) {

        saved = (char*)EngAlloc(strlen(m_text) + 1, __FILE__, __LINE__); // __LINE__ 2402 (menubase_ctl_cpad.txt)
        strcpy(saved, m_text);
        memset(m_text, '*', strlen(m_text));
    }
    DrawMenuBitmap((sCamera*)cam, m_mats[m_focusable], m_frame, x, y, m_w, m_h,
                   m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[m_focusable], 0);
    if (m_editing) {
        if (m_font && m_text) {
            int end;
            if (!(m_format & 3))
                end = ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, x + 7.0f, y, m_w - 7.0f, m_h, m_text,
                                     (unsigned short)m_format, m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
            else
                end = ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, x, y, m_w, m_h, m_text, (unsigned short)m_format,
                                     m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
            char cur[2];
            cur[0] = m_cursor ? '_' : 0;
            cur[1] = 0;
            if (m_text[m_cursor])
                cur[0] = m_text[m_cursor];
            char* p = m_text + m_cursor;
            int rest = ((MenuFontMetrics*)m_font)->GetTextWidth(p, 1.0f);
            int curW = ((MenuFontMetrics*)m_font)->GetTextWidth(cur, 1.0f);
            int caretW = ((MenuFontMetrics*)m_font)->GetTextWidth("_", 1.0f);
            if (m_format & 1)
                ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam,
                               (m_w - (float)end) * 0.5f + ((MenuFontMetrics*)m_font)->m_charWidth / 2 + (float)end + x - rest
                                   - (caretW - curW) / 2,
                               y, m_w, m_h, "_", 4, m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
            else if (m_format & 2)
                ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, x + m_w - rest - (caretW - curW) / 2,
                               y, m_w, m_h, "_", 4, m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
            else
                ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, (float)end + x + 7.0f - rest - (caretW - curW) / 2,
                               y, m_w, m_h, "_", (unsigned short)m_format, m_sounds[m_focusable],
                               1.0f, 1.0f, 0, 0, 0, 0);
        }
    } else if (m_font && m_text)
        ((MenuFontMetrics*)m_font)->DrawText((sCamera*)cam, x + 7.0f, y, m_w - 7.0f, m_h, m_text, (unsigned short)m_format,
                       m_sounds[m_focusable], 1.0f, 1.0f, 0, 0, 0, 0);
    if (saved) {
        strcpy(m_text, saved);
        EngFree(saved);
    }
    MenuControl::Draw(cam);
}
// Enter or a click starts editing (the box becomes modal); Enter, a click or Escape ends it.
// While editing, the cursor keys move the caret and typed characters are inserted at it.
// FUNCTION: SH3 0x004d1c80
void MenuEditBox::Action(float dt)
{
    g_MenuOverControl_v4 = false;
    if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1)
        m_focusable = 1;
    if (g_MenuInput.m_modal == this) {
        if (m_editing && ((bool)(g_MenuInput.m_events >> 3 & 1))) {
            m_editing = false;
            g_MenuInput.RestoreModal();
            m_focusable = 2;
            m_parent->Message(0xaaaa0009, ID[0], 0);
        }
        g_MenuOverControl_v4 = m_editing;
        if (g_MenuInput.IsMouseOver(this) && ((bool)(g_MenuInput.m_events >> 3 & 1))
            && g_MenuInput.AcceptsInput(this) && m_editing) {
            m_editing = false;
            g_MenuInput.RestoreModal();
            m_focusable = 2;
            m_parent->Message(0xaaaa0009, ID[0], 0);
        }
        if (g_MenuInput.IsMouseOver(this) && ((bool)(g_MenuInput.m_events >> 3 & 1))
            && g_MenuInput.AcceptsInput(this))
            m_parent->Message(0xaaaa0020, ID[0], 0);
        if (m_editing && sInput::Input->keys[VK_ESCAPE] != 0.0f)   // Escape went down
            g_MenuInput.m_released[VK_ESCAPE] = !(sInput::Input->prevKeys[VK_ESCAPE] != 0.0f);
        if (m_editing) {
            if (g_MenuInput.m_released[VK_RETURN]) {
                g_MenuInput.ClearReleased(VK_RETURN);
                m_editing = false;
                g_MenuInput.RestoreModal();
                m_focusable = 2;
                m_parent->Message(0xaaaa0009, ID[0], 0);
            } else if (g_MenuInput.m_pressed[VK_LEFT]) {
                g_MenuInput.ClearPressed(VK_LEFT);
                if (m_cursor > 0)
                    m_cursor--;
            } else if (g_MenuInput.m_pressed[VK_RIGHT]) {
                g_MenuInput.ClearPressed(VK_RIGHT);
                if (m_cursor < (int)strlen(m_text))
                    m_cursor++;
            } else if (g_MenuInput.m_released[VK_DELETE]) {
                g_MenuInput.ClearReleased(VK_DELETE);
                for (int i = m_cursor; i < (int)strlen(m_text); i++)
                    m_text[i] = m_text[i + 1];
            } else if (g_MenuInput.m_released[VK_BACK]) {
                g_MenuInput.ClearReleased(VK_BACK);
                if (m_cursor > 0) {
                    for (int i = m_cursor; i <= (int)strlen(m_text); i++)
                        m_text[i - 1] = m_text[i];
                    m_cursor--;
                }
            } else if (g_MenuInput.m_released[VK_HOME]) {
                g_MenuInput.ClearPressed(VK_HOME);
                m_cursor = 0;
            } else if (g_MenuInput.m_released[VK_END]) {
                g_MenuInput.ClearPressed(VK_END);
                m_cursor = strlen(m_text);
            } else if (g_MenuInput.m_released[VK_ESCAPE]) {
                g_MenuInput.ClearReleased(VK_ESCAPE);
                m_editing = false;
                g_MenuInput.RestoreModal();
                m_focusable = 2;
                m_parent->Message(0xaaaa000a, ID[0], 0);
            } else {
                int c;
                while ((c = ((CGameInput*)sInput::Input)->GetChar()) != 0) {
                    if ((int)strlen(m_text) < m_maxLen - 1 && !strrchr("\t\x1b\r\b", c)
                        && (!m_100 || strrchr((char*)m_100, c))) {
                        for (int i = strlen(m_text); i >= m_cursor; i--)
                            m_text[i + 1] = m_text[i];
                        m_text[m_cursor] = (char)c;
                        m_cursor++;
                    }
                }
            }
        }
    } else if (g_MenuFocus_p3 == this) {
        if (m_focusable == 1)
            m_focusable = 2;
        if (!m_editing) {
            if (g_MenuInput.m_released[VK_RETURN]) {
                g_MenuInput.ClearReleased(VK_RETURN);
                m_editing = true;
            }
            if (g_MenuInput.IsMouseOver(this) && ((bool)(g_MenuInput.m_events >> 3 & 1))
                && g_MenuInput.AcceptsInput(this))
                m_editing = true;
            if (m_editing) {
                m_cursor = strlen(m_text);
                g_MenuInput.SetModal(this);
                m_focusable = 3;
                m_parent->Message(0xaaaa0008, ID[0], 0);
            }
        }
    }
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d2200
void MenuEditBox::Refresh()
{
    if (m_editing) {
        m_editing = false;
        g_MenuInput.RestoreModal();
        m_focusable = 2;
        m_parent->Message(0xaaaa000a, ID[0], 0);
    }
}

// ================================================================= MenuListBox

// FUNCTION: SH3 0x004d5960 -- 2026-11-10 second sweep: item 21 length local + m_158 store position (FITTED, search)
MenuListBox::MenuListBox(MenuItem* parent, const char* name, unsigned int id, int focusable, int maxItems,
                         int visible, int type, int itemLen, bool p9)
    : MenuControl(parent, name ? name : g_MenuTypeNames[13], id)
{
    m_count = 12;
    Alloc(12);
    m_mats0 = m_mats;
    m_mats1 = m_mats + 4;
    m_mats2 = m_mats + 8;
    int i;
    for (i = 0; i < 4; i++) {
        m_mats0[i] = 0;
        m_mats1[i] = 0;
        m_mats2[i] = 0;
    }
    m_sounds[0] = 0xff;
    m_sounds[1] = 0xff;
    m_sounds[2] = -1;
    m_sounds[3] = -1;
    m_maxItems = maxItems;
    m_visible = visible;
    m_type = type;
    m_itemLen = itemLen;












































    m_items = (char**)EngAlloc(maxItems * 4, __FILE__, __LINE__);
    for (i = 0; i < m_maxItems; i++)
        m_items[i] = 0;
    if (m_type == 1) {
        for (i = 0; i < m_maxItems; i++) {
            int n = m_itemLen;


            m_items[i] = (char*)EngAlloc(n, __FILE__, __LINE__);
            *m_items[i] = 0;
        }
    }
    m_sel = 0;
    m_114 = 0;
    m_top = 0;
    m_numItems = 0;
    m_144 = 0;
    m_148 = 0;
    m_128 = 0;
    m_159 = false;
    m_15a = false;
    m_130 = 0;
    m_12c = 0;
    m_154 = 0;
    m_focusable = focusable;
    m_158 = p9;
    m_13c = 5;
    m_140 = 3;
    m_frame = 4;
}

// FUNCTION: SH3 0x004d5bb0
MenuListBox::MenuListBox(MenuListBox& src, MenuItem* parent)
    : MenuControl(src, parent)
{
    m_mats0 = m_mats;
    m_mats1 = m_mats + 4;
    m_mats2 = m_mats + 8;
    for (int k = 0; k < 4; k++)   // a loop: the EngAlloc import load is then scheduled at the third copy
        m_sounds[k] = src.m_sounds[k];   // (written out, cl hoisted it to the vptr stores)


    m_maxItems = src.m_maxItems;
    m_visible = src.m_visible;
    m_type = src.m_type;
    m_itemLen = src.m_itemLen;




    int& mx = m_maxItems; m_items = new(__FILE__, __LINE__) char*[mx];   // FITTED reference + inline new[]:
    int i;                                                          // sh3.exe reloads this->m_maxItems for
    for (i = 0; i < m_maxItems; i++)                                // the size and its scratch registers
        m_items[i] = 0;                                             // follow the operator's extra temp (item 57)
    if (m_type == 1) {
        for (i = 0; i < m_maxItems; i++) {



            m_items[i] = new(__FILE__, __LINE__) char[m_itemLen];   // EngAlloc(m_itemLen, file, line)
            strcpy(m_items[i], src.m_items[i]);
        }
    }
    m_focusable = src.m_focusable;
    m_sel = src.m_sel;
    m_114 = src.m_114;
    m_top = src.m_top;
    m_numItems = src.m_numItems;
    m_13c = src.m_13c;
    m_140 = src.m_140;
    m_frame = src.m_frame;
    m_144 = 0;
    m_148 = src.m_148;
    m_128 = src.m_128;   // FITTED order (move-one search): m_128 before the two flags, m_154 after m_12c
    m_159 = false;
    m_15a = false;
    m_130 = src.m_130;
    m_12c = src.m_12c;
    m_154 = 0;
    m_158 = src.m_158;
}

// FUNCTION: SH3 0x004d2240
MenuListBox::~MenuListBox()
{
    int i;
    if (m_type == 1)
        for (i = 0; i < m_maxItems; i++)
            if (m_items[i])
                EngFree(m_items[i]);
    if (m_type == 2)
        for (i = 0; i < m_numItems; i++)
            if (m_items[i])
                EngFree(m_items[i]);
    EngFree(m_items);
}

// FUNCTION: SH3 0x004d2300
bool MenuListBox::IsKindOf(unsigned int id)
{
    return id == MCID_LIST_BOX || id == MCID_CONTROL || id == MCID_ITEM || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d2340
void MenuListBox::SetBackBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat)
{ if (i < 4) SetBitmap(i, file, texFlags, texFormat, 0xfffffffe, 0, 0, 1.0f, 1.0f); }

// FUNCTION: SH3 0x004d2380
void MenuListBox::SetItemBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat)
{ if (i < 4) SetBitmap(i + 4, file, texFlags, texFormat, 0xfffffffe, 0, 0, 1.0f, 1.0f); }

// FUNCTION: SH3 0x004d23c0
void MenuListBox::SetScrollBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat)
{ if (i < 4) SetBitmap(i + 8, file, texFlags, texFormat, 0xfffffffe, 0, 0, 1.0f, 1.0f); }

// FUNCTION: SH3 0x004d2400 -- the copy goes through the inline operator new[] (item 57: its temp gives the strcpy registers)
void MenuListBox::SetItem(char* text, int idx)
{
    STAB_DO(if (!text && m_type != 0) text = "") if (idx >= m_numItems)   // UI-11: a missing string
        return;
    switch (m_type) {
    case 0:
        m_items[idx] = text;
        break;
    case 1:
        strncpy(m_items[idx], text, m_itemLen); STAB_DO(if (m_itemLen > 0) m_items[idx][m_itemLen - 1] = 0)   // UI-10b
        break;
    case 2:
        EngFree(m_items[idx]);


        m_items[idx] = new(__FILE__, __LINE__) char[strlen(text) + 1];
        strcpy(m_items[idx], text);
        break;
    }
}

// FUNCTION: SH3 0x004d24d0
void MenuListBox::SetItemID(int strID, int idx) { SetItem(g_MenuStrings.GetString(strID), idx); }

// FUNCTION: SH3 0x004d2500
int MenuListBox::AddItem(char* text)
{
    STAB_DO(if (!text && m_type != 0) text = "") if (m_numItems >= m_maxItems)   // UI-11
        Grow(m_maxItems / 2);
    if (m_numItems < m_maxItems) {  // nested positive test, the -1 return after the block (item 37; sh3.exe's layout)
        switch (m_type) {
        case 0:
            m_items[m_numItems] = text;
            break;
        case 1:
            strncpy(m_items[m_numItems], text, m_itemLen); STAB_DO(if (m_itemLen > 0) m_items[m_numItems][m_itemLen - 1] = 0)   // UI-10b
            break;
        case 2:



            m_items[m_numItems] = (char*)EngAlloc(strlen(text) + 1, __FILE__, __LINE__);
            strcpy(m_items[m_numItems], text);
            break;
        }
        return ++m_numItems - 1;
    } return -1;
}
// FUNCTION: SH3 0x004d25f0
int MenuListBox::AddItemID(int strID)
{
    return AddItem(g_MenuStrings.GetString(strID));
}

// FUNCTION: SH3 0x004d2620 -- inline operator new[] for the copy, as SetItem
void MenuListBox::InsertItem(char* text, int pos)
{
    STAB_RET(pos < 0) STAB_DO(if (!text && m_type != 0) text = "") if (m_numItems >= m_maxItems)   // UI-05 / UI-11
        Grow(m_maxItems / 2);
    if (pos >= m_numItems || m_numItems >= m_maxItems)
        return;
    for (int i = STAB_SEL(m_numItems, m_numItems + 1); i > pos; i--) {   // UI-05: the first shift wrote m_items[m_numItems + 1]
        if (m_type == 0 || m_type == 2)
            m_items[i] = m_items[i - 1];
        if (m_type == 1)
            strncpy(m_items[i], m_items[i - 1], m_itemLen);
    STAB_DO(if (m_type == 1 && m_itemLen > 0) m_items[i][m_itemLen - 1] = 0) }   // UI-10b
    if (m_type == 0)
        m_items[pos] = text;
    if (m_type == 1)
        strncpy(m_items[pos], text, m_itemLen);
    STAB_DO(if (m_type == 1 && m_itemLen > 0) m_items[pos][m_itemLen - 1] = 0) if (m_type == 2) {   // UI-10b





        m_items[pos] = new(__FILE__, __LINE__) char[strlen(text) + 1];
        strcpy(m_items[pos], text);
    }
    m_numItems++;
    if (pos < m_sel)
        m_sel++;
}

// FUNCTION: SH3 0x004d2760
void MenuListBox::InsertItemID(int strID, int pos)
{
    InsertItem(g_MenuStrings.GetString(strID), pos);
}

// FUNCTION: SH3 0x004d2790
void MenuListBox::RemoveItem(int idx)
{
    if (idx >= m_numItems)
        return;
    STAB_DO(if (m_type == 2 && idx >= 0 && m_items[idx]) EngFree(m_items[idx])) for (int i = idx; i < m_numItems - 1; i++) {   // UI-11: the removed copy
        if (m_type == 0 || m_type == 2)
            m_items[i] = m_items[i + 1];
        if (m_type == 1)
            strncpy(m_items[i], m_items[i + 1], m_itemLen);
    STAB_DO(if (m_type == 1 && m_itemLen > 0) m_items[i][m_itemLen - 1] = 0) }   // UI-10b
    if (m_type == 0 || m_type == 2)
        m_items[m_numItems - 1] = 0;
    if (m_type == 1)
        *m_items[m_numItems - 1] = 0;
    m_numItems--;
    if (idx < m_sel)
        m_sel--;
}

// FUNCTION: SH3 0x004d2870
void MenuListBox::RemapText(char** from)
{
    MenuControl::RemapText(from);
    if (m_type == 0) {
        for (int i = 0; i < m_numItems; i++) {
            char* s = m_items && m_items[i] ? m_items[i] : "";
            for (int j = 0; j < g_MenuStrings.m_count; j++) {
                if (s == from[j]) {
                    SetItemID(j, i);
                    break;
                }
            }
        }
    }
}

// FUNCTION: SH3 0x004d2900 -- 2026-11-10 second sweep: item 21 locals for both EngAlloc sizes
void MenuListBox::Grow(int n)
{
    int sz = m_maxItems + n;
    STAB_RET(n <= 0)   // UI-11: no block allocated (and leaked) for no growth


    char** items = (char**)EngAlloc(sz * 4, __FILE__, __LINE__);
    if (!items || n <= 0)
        return;
    int i;
    for (i = m_maxItems; i < m_maxItems + n; i++)
        items[i] = 0;
    if (m_type == 1) {
        for (i = m_maxItems; i < m_maxItems + n; i++) {
            int len = m_itemLen;

            items[i] = (char*)EngAlloc(len, __FILE__, __LINE__);
            *items[i] = 0;
        }
    }
    for (i = 0; i < m_maxItems; i++)
        items[i] = m_items[i];
    EngFree(m_items);
    m_items = items;
    m_maxItems += n;
}

// FUNCTION: SH3 0x004d2a10
void MenuListBox::Clear()
{
    int i;
    if (m_type == 0)
        for (i = 0; i < m_maxItems; i++)
            m_items[i] = 0;
    if (m_type == 1)
        for (i = 0; i < m_maxItems; i++)
            *m_items[i] = 0;
    if (m_type == 2) {
        for (i = 0; i < m_maxItems; i++) {
            if (m_items[i])
                EngFree(m_items[i]);
            m_items[i] = 0;
        }
    }
    m_sel = 0;
    m_114 = 0;
    m_top = 0;
    m_numItems = 0;
}

// Background (per state), one bitmap and text line per visible item, and the scroll
// arrows (m_mats2: down, down pressed, up, up pressed) at the right edge.
// FUNCTION: SH3 0x004d2ae0
// (arrow materials chosen by if/else calls, arrow DrawBitmap x/y sums without parentheses; the text colour is chosen per
// selection arm like the row bitmap: the second copy of the hit test gives itemW / itemH their frame slots; m_visible is read in place)
void MenuListBox::Draw(void* camera)
{
    sCamera* cam = (sCamera*)camera;
    float arrowW, arrowH;
    if (m_mats2[0] && m_mats2[0]->textures[0]) {
        arrowW = (float)m_mats2[0]->textures[0]->width;
        arrowH = (float)m_mats2[0]->textures[0]->height;
    } else {
        arrowW = 0;
        arrowH = 0;
    }
    if (!(m_alpha < 1e-05f) && m_state) {
        float x, y;
        GetAbsPos(&x, &y);
        if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1) {
            m_focusable = 1;
            m_159 = false;
            m_15a = false;
        }
        float a = m_tint[3] * m_alpha;
        DrawMenuBitmap(cam, m_mats0[m_focusable], m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1],
                       m_tint[2], a, m_148, m_144, m_uv[m_focusable], 0);
        int border = m_13c;
        float itemW = m_w - (float)(border * 2) - arrowW;
        float itemH = (float)(int)((m_h - (float)(border * 2) - (float)((m_visible - 1) * m_140)) / (float)m_visible);
        float left = (float)border + x;
        for (int i = m_top > 0 ? m_top : 0; i < m_top + m_visible; i++) {
            if (i >= m_numItems || !m_items[i])
                break;
            float rowY = (y - (float)m_13c) - (float)(i - m_top) * itemH;
            if (i > m_top)
                rowY -= (float)(m_140 * (i - m_top));
            if (m_sel != -1) {
                if (i == m_sel)
                    DrawMenuBitmap(cam, m_mats1[m_focusable == 2], m_frame, left, rowY, itemW, itemH,
                                   m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[2], 0);
                else
                    DrawMenuBitmap(cam, m_mats1[m_focusable != 0], m_frame, left, rowY, itemW, itemH,
                                   m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[1], 0);
            } else
                DrawMenuBitmap(cam, m_mats1[m_focusable != 0], m_frame, left, rowY, itemW, itemH,
                               m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[1], 0);
            char* text;
            if (m_font && (text = m_items[i]) != 0) {
                int color;
                if (m_sel != -1) {
                    if (i == m_sel)
                        color = m_sounds[2];
                    else {
                    int c;
                    if (!m_focusable)
                        c = 0;
                    else if ((float)m_134 >= left && (float)m_134 <= left + itemW
                             && (float)m_138 >= rowY - itemH && (float)m_138 <= rowY)
                        c = 3;
                    else
                        c = 1;
                    color = m_sounds[c];
                    }
                } else {
                    int c;
                    if (!m_focusable)
                        c = 0;
                    else if ((float)m_134 >= left && (float)m_134 <= left + itemW
                             && (float)m_138 >= rowY - itemH && (float)m_138 <= rowY)
                        c = 3;
                    else
                        c = 1;
                    color = m_sounds[c];
                }
                FontOf(this)->DrawText(cam, left + 5.0f, rowY, itemW - 10.0f, itemH, text,
                                       (unsigned short)m_format, color, 1.0f, 1.0f, 0, 0, 0, 0);
            }
        }
        if (arrowW != 0 || arrowH != 0) {
            if (m_15a) cam->BeginDrawPrimitive(m_mats2[3], 4, false); else cam->BeginDrawPrimitive(m_mats2[2], 4, false);
            cam->DrawBitmap(x + m_w - arrowW, y - m_h + arrowH, arrowW, arrowH, -1.0f,
                            m_tint[0], m_tint[1], m_tint[2], a, 0, 0, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
            if (m_159) cam->BeginDrawPrimitive(m_mats2[1], 4, false); else cam->BeginDrawPrimitive(m_mats2[0], 4, false);
            cam->DrawBitmap(x + m_w - arrowW, y, arrowW, arrowH, -1.0f,
                            m_tint[0], m_tint[1], m_tint[2], a, 0, 0, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
        }
        MenuControl::Draw(cam);
    }
}

// FUNCTION: SH3 0x004d3050
void MenuListBox::SetSelection(int idx)
{
    if (idx >= m_numItems || idx < 0)
        return;
    m_sel = idx;
    if (m_top > idx)
        m_top = idx;
    if (idx >= m_top + m_visible)
        m_top = idx - m_visible + 1;
}

// Selects the first item equal to `text` (the first item if there is none).
// FUNCTION: SH3 0x004d30a0
void MenuListBox::SelectItem(char* text)
{
    for (int i = 0; i < m_numItems; i++) {
        char* item = m_items && m_items[i] ? m_items[i] : "";
        if (!strcmp(text, item)) {
            SetSelection(i);
            return;
        }
    }
    SetSelection(0);
}

// Keyboard (up/down, page up/down) and mouse (scroll arrows, item click, wheel) input;
// m_154 times a held mouse button for auto-repeat on the arrows.
// FUNCTION: SH3 0x004d3130
void MenuListBox::Action(float dt)
{
    m_154 = dt + m_154;
    if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1) {
        m_focusable = 1;
        m_159 = false;
        m_15a = false;
    }
    if (g_MenuFocus_p3 != this) {
        m_138 = 0;
        m_134 = 0;
    }
    if (m_148 != 0)
        m_144 = dt + m_144;
    if (m_144 > m_148) {
        m_148 = 0;
        m_144 = 0;
        m_parent->Message(0xaabb000c, ID[0], 0);
    }
    if (g_MenuFocus_p3 == this) {
        if (m_focusable == 1)
            m_focusable = 2;
        if (g_MenuInput.m_pressed[VK_DOWN]) {
            g_MenuInput.ClearPressed(VK_DOWN);
            m_15a = true;
            if (m_sel < m_numItems - 1) {
                m_sel++;
                if (m_sel >= m_top + m_visible)
                    m_top = m_sel - m_visible + 1;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            }
        }
        if (g_MenuInput.m_pressed[VK_UP]) {
            g_MenuInput.ClearPressed(VK_UP);
            m_159 = true;
            if (m_sel > 0) {
                m_sel--;
                if (m_top > m_sel)
                    m_top = m_sel;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            }
        }
        if (g_MenuInput.m_released[VK_LEFT])
            m_parent->Message(0xaaaa000f, ID[0], 0);
        if (g_MenuInput.m_released[VK_RIGHT])
            m_parent->Message(0xaaaa0010, ID[0], 0);
        if (g_MenuInput.m_released[VK_DOWN]) {
            g_MenuInput.ClearReleased(VK_DOWN);
            m_15a = false;
        }
        if (g_MenuInput.m_released[VK_UP]) {
            g_MenuInput.ClearReleased(VK_UP);
            m_159 = false;
        }
        if (g_MenuInput.m_released[VK_PRIOR]) {
            g_MenuInput.ClearReleased(VK_PRIOR);
            if (m_sel != m_top) {
                m_sel = m_top;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            } else {
                m_sel = m_sel - m_visible + 1;
                if (m_sel < 0)
                    m_sel = 0;
                m_top = m_sel;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            }
        }
        if (g_MenuInput.m_released[VK_NEXT]) {
            g_MenuInput.ClearReleased(VK_NEXT);
            // A3-G2-02: on an empty list this selected row -1 (m_sel = m_top = -1) and reported a selection
            // change; the consumers then read GetItem(-1) (the save page strcpy's it).  Skipped as the Down arm is.
            if (!(StabOn() && m_numItems <= 0)) {
                m_sel = m_visible + m_top - 1;
                if (m_sel > m_numItems - 1)
                    m_sel = m_numItems - 1;
                m_top = m_sel;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            }
        }
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this)) {
            int i = -1;
            int hit = 0;
            float arrowW, arrowH;
            if (m_mats2[0] && m_mats2[0]->textures[0]) {
                arrowW = (float)m_mats2[0]->textures[0]->width;
                arrowH = (float)m_mats2[0]->textures[0]->height;
            } else {
                arrowW = 0;
                arrowH = 0;
            }
            float x, y;
            GetAbsPos(&x, &y);
            if (arrowW != 0 || arrowH != 0) {
                float left = (x + m_w) - arrowW;
                float downTop = (y - m_h) + arrowH;
                float right = x + m_w;
                if ((float)g_MenuInput.m_mouseX >= left && (float)g_MenuInput.m_mouseX <= right
                    && (float)g_MenuInput.m_mouseY <= downTop && (float)g_MenuInput.m_mouseY >= downTop - arrowH)
                    hit = 2;
                else if ((float)g_MenuInput.m_mouseX >= left && (float)g_MenuInput.m_mouseX <= right
                         && (float)g_MenuInput.m_mouseY <= y && (float)g_MenuInput.m_mouseY >= y - arrowH)
                    hit = 1;
            }
            if (!hit) {
                int border = m_13c;
                float itemW = m_w - (float)(border * 2) - arrowW;
                float itemH = (float)(int)((m_h - (float)(border * 2) - (m_visible - 1) * m_140) / m_visible);
                float left = (float)border + x;
                for (i = m_top; i < m_top + m_visible; i++) {
                    if (i >= m_numItems || !m_items[i])
                        break;
                    if (i < 0)
                        continue;
                    float rowY = (y - (float)border) - (float)(i - m_top) * itemH;
                    if (i > m_top)
                        rowY -= (i - m_top) * m_140;
                    float mx = (float)g_MenuInput.m_mouseX;
                    if (mx >= left && mx <= left + itemW && (float)g_MenuInput.m_mouseY <= rowY
                        && (float)g_MenuInput.m_mouseY >= rowY - itemH) {
                        m_134 = g_MenuInput.m_mouseX;
                        m_138 = g_MenuInput.m_mouseY;
                        if (m_158 && *(float*)((char*)sInput::Input + 0x41c) != 0)
                            m_parent->Message(0xaaaa0023, ID[0], m_sel);
                        hit = 3;
                        break;
                    }
                    m_138 = 0;
                    m_134 = 0;
                }
            }
            if (g_MenuInput.HasEvent(0) || (g_MenuInput.m_lButton && m_154 > 0.1f)) {
                switch (hit) {
                case 1:
                    m_159 = true;
                    if (m_sel > 0) {
                        m_114 = m_sel;
                        m_sel--;
                        if (m_top > m_sel)
                            m_top = m_sel;
                        m_parent->Message(0xaaaa000e, ID[0], m_sel);
                    }
                    break;
                case 2:
                    m_15a = true;
                    if (m_sel < m_numItems - 1) {
                        m_114 = m_sel;
                        m_sel++;
                        if (m_sel >= m_top + m_visible)
                            m_top = m_sel - m_visible + 1;
                        m_parent->Message(0xaaaa000e, ID[0], m_sel);
                    }
                    break;
                }
                g_MenuInputCaptured_g3 = true;
                if (g_MenuInput.HasEvent(0))
                    m_154 = 0;
            } else if (g_MenuInput.HasEvent(3)) {
                switch (hit) {
                case 1:
                    m_159 = false;
                    break;
                case 2:
                    m_15a = false;
                    break;
                case 3:
                    m_114 = m_sel;
                    if (i == m_sel) {
                        m_159 = false;
                        m_15a = false;
                        m_focusable = 2;
                        m_parent->Message(0xaaaa000c, ID[0], m_sel);
                    } else {
                        m_sel = i;
                        m_parent->Message(0xaaaa000e, ID[0], i);
                    }
                    break;
                }
                g_MenuInputCaptured_g3 = true;
            }
        }
    }
    if (m_154 > 0.1f)
        m_154 = 0;
    MenuControl::Action(dt);
}

// FUNCTION: SH3 0x004d38e0
void MenuListBox::Refresh()
{
    m_sel = m_114;
    m_top = m_114;
    m_focusable = 2;
    m_parent->Message(0xaaaa000d, ID[0], 0);
}

// FUNCTION: SH3 0x004d5dc0
MenuHorizListBox::MenuHorizListBox(MenuItem* parent, const char* name, unsigned int id, int focusable,
                                   int maxItems, int type, int itemLen)
    : MenuListBox(parent, name ? name : g_MenuTypeNames[17], id, focusable, maxItems, 1, type, itemLen, false)
{
    m_15c = 1;
    m_164 = 0;
    m_160 = false;
}

// FUNCTION: SH3 0x004d5e30
inline bool MenuHorizListBox::IsKindOf(unsigned int id)
{
    return id == MCID_HORIZ_LIST || id == MCID_LIST_BOX || id == MCID_CONTROL || id == MCID_ITEM
        || sRefTarget::IsKindOf(id);
}

// FUNCTION: SH3 0x004d5eb0
MenuHorizListBox::MenuHorizListBox(MenuHorizListBox& src, MenuItem* parent)
    : MenuListBox(src, parent)
{
    m_15c = src.m_15c;
    m_164 = src.m_164;
    m_160 = src.m_160;
}

// Changes how the items are stored (0: pointers to the caller's strings, 1: buffers of
// itemLen bytes owned by the list, 2: copies allocated per item), releasing the old ones.

// FUNCTION: SH3 0x004d3920 -- sh3.exe's `cmp eax,eax' (0x4d394b) is a copy of m_type compared with m_type (FITTED t)
void MenuListBox::SetType(int type, int itemLen)
{
    int t = m_type; if (t != type || (t == 1 && itemLen > m_itemLen && m_type == t)) {
        int n;
        if (m_type == 1)
            n = m_maxItems;
        else if (m_type == 2 || m_type == 0)
            n = m_numItems;
        else
            n = 0;
        for (int i = 0; i < n; i++) {
            if (m_items[i]) {
                if (m_type == 1 || m_type == 2)
                    EngFree(m_items[i]);
                m_items[i] = 0;
            }
        }
        m_type = type;
        if (itemLen > m_itemLen)
            m_itemLen = itemLen;
        if (type == 1) {
            for (int k = 0; k < m_maxItems; k++) {
















































                m_items[k] = new(__FILE__, __LINE__) char[m_itemLen]; // __LINE__ 3338 (menubase_ctl_cpad.txt)
                *m_items[k] = 0;
            }
        }
    }
}

// Called every frame by the game with the focused control: fades its tool tip in after
// g_MenuTipDelay and out at g_MenuTipEnd.
// FUNCTION: SH3 0x004d6220
void UpdateMenuTooltip(float dt, MenuControl* focus, float x, float y)
{   MC_L2();  // FITTED: two-level late chain (emission order, see line 17)
    if (focus != g_MenuTipControl_z5) {
        if (g_MenuTipControl_z5) {
            MenuLabel* l = &g_MenuTipControl_z5->m_label;
            if (l->left) {
                l->left->SetText("");
                if (l->flags & 2)
                    l->left->m_alpha = 0;
            }
            if (l->right && (l->flags & 2))
                l->right->m_alpha = 0;
        }
        g_MenuTipTimer_g9 = 0;
        g_MenuTipControl_z5 = focus;
    }
    if (focus && focus->m_label.left && STAB_SEL(focus->m_label.text && *focus->m_label.text, *focus->m_label.text)) {   // UI-14: a NULL tip string
        MenuLabel* l = &focus->m_label;
        l->left->SetText(l->text);
        l->left->m_state = 1;
        if (l->flags & 2) {
            g_MenuTipTimer_g9 += dt;
            float a = l->GetTipAlpha();
            if (l->left->m_alpha == 0 && a != 0)
                l->Place(x, y);
            l->left->m_alpha = a;
            if (l->right) {
                l->right->m_alpha = a;
                l->right->m_state = 1;
            }
        }
    }
}

// FUNCTION: SH3 0x004d6350
void MenuGroup::Action(float dt)
{   MC_L2();  // FITTED: two-level late chain (emission order, see line 17)
    if (m_state == 1 && IsFocusInside()) {
        for (int i = 0; i < g_MenuKeyCount; i++) {
            int key = g_MenuKeys[i];
            if (g_MenuInput.m_pressed[key])
                Message(0xaaaa0019, key, 0);
            if (g_MenuInput.m_released[key])
                Message(0xaaaa0019, key, 1);
        }
        if (g_MenuInput.HasEvent(0))
            Message(0xaaaa001c, MIE_LCLICK, 0);
        if (g_MenuInput.HasEvent(1))
            Message(0xaaaa001c, MIE_RCLICK, 0);
        if (g_MenuInput.HasEvent(3))
            Message(0xaaaa001c, MIE_LRELEASE, 0);
        if (g_MenuInput.HasEvent(4))
            Message(0xaaaa001c, MIE_RRELEASE, 0);
    }
    UpdateScroll(dt);
    MenuItem::Action(dt);
}

// FUNCTION: SH3 0x004d6460
void MenuPage::Action(float dt)
{
    if (m_delay != 0) {
        m_delay -= dt;
        if (m_delay > 0)
            return;
        ResetAlpha();
    }
    if (m_state == 1) {
        bool fading;
        if (m_fadeSpeed != 0) fading = true; else fading = false;
        MenuGroup::Action(dt);
        if (fading && m_fadeSpeed == 0) {
            Message(m_alpha == 0 ? MM_FADED_OUT : MM_FADED_IN, ID[0], 0);
            if (m_closeOnFadeOut && m_alpha == 0)
                Back();
        }
        if (m_escPage && g_MenuInput.m_released[VK_ESCAPE]) {
            PostEvent(1, 0x15, ID[0]);
            g_MenuInput.ClearReleased(VK_ESCAPE);
            Open(m_escPage, 0);
        }
    }
}

// ---------------------------------------------------------------- class registry
CMenuRuntimeClass* g_MenuFirstClass_f1;
int g_MenuClassCount_t8;

// Registers a menu class, keeping the list sorted by ID (a duplicate ID is not added).
// g_MenuFirstClass_f1 is reset by the first registration: the static registry objects may be
// constructed before this TU's own statics are initialised.
// FUNCTION: SH3 0x004d6580
CMenuRuntimeClass::CMenuRuntimeClass(unsigned int id, const char* name) : sAutoList(0)
{   MC_L2();  // FITTED: two-level late chain (emission order, see line 17)
    m_id = id;
    if (name)
        strncpy(m_name, name, sizeof(m_name))[sizeof(m_name) - 1] = 0;
    else
        m_name[0] = 0;
    CMenuRuntimeClass* c;
    if (g_MenuClassCount_t8++ == 0)
        g_MenuFirstClass_f1 = c = 0;
    else
        c = g_MenuFirstClass_f1;
    sAutoList** link = (sAutoList**)&g_MenuFirstClass_f1;
    for (; c; c = (CMenuRuntimeClass*)*link) {
        if (c->m_id >= m_id) {
            if (*link && ((CMenuRuntimeClass*)*link)->m_id == id)
                return;
            break;
        }
        link = &c->next;
    }
    Link(link);
}

// FUNCTION: SH3 0x004d6620
CMenuRuntimeClass* CMenuRuntimeClass::Find(unsigned int id)
{   MC_L2();  // FITTED: two-level late chain (emission order, see line 17)
    for (CMenuRuntimeClass* c = g_MenuFirstClass_f1; c; c = (CMenuRuntimeClass*)c->next)
        if (c->m_id == id)
            return c;
    return 0;
}

// ---------------------------------------------------------------- list box drawing/input
// (placed after the ListBox code to keep the padded __LINE__ of SetType reachable)

// Left/right keys and the two arrow buttons step the selection (wrapping when m_160 is
// set); m_148/m_144 run the open animation.
// FUNCTION: SH3 0x004d3a30 (bottom written from the expression, not from top: the arrow width int temp's slot, permute.py)
void MenuHorizListBox::Action(float dt)
{
    if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1) {
        m_focusable = 1;
        m_159 = false;
        m_15a = false;
    }
    if (m_148 != 0)
        m_144 = dt + m_144;
    if (m_144 > m_148) {
        m_148 = 0;
        m_144 = 0;
        m_parent->Message(0xaabb000c, ID[0], 0);
    }
    if (g_MenuFocus_p3 == this) {
        if (m_focusable == 1)
            m_focusable = 2;
        if (g_MenuInput.m_released[VK_RETURN]) {
            g_MenuInput.ClearReleased(VK_RETURN);
            m_159 = false;
            m_15a = false;
            m_focusable = 2;
            m_parent->Message(0xaaaa000c, ID[0], m_sel);
        }
        if (g_MenuInput.m_pressed[VK_RIGHT]) {
            g_MenuInput.ClearPressed(VK_RIGHT);
            m_15a = true;
            m_114 = m_sel;
            int sel = m_sel;
            if (sel < m_numItems - 1) {
                m_sel = ++sel;
                m_parent->Message(0xaaaa000e, ID[0], sel);
            } else if (m_160 && m_numItems > 1) {
                m_sel = 0;
                m_parent->Message(0xaaaa000e, ID[0], 0);
            }
        }
        if (g_MenuInput.m_pressed[VK_LEFT]) {
            g_MenuInput.ClearPressed(VK_LEFT);
            m_159 = true;
            m_114 = m_sel;
            int sel = m_sel;
            if (sel > 0 || (m_160 && (sel = m_numItems) > 1)) {
                m_sel = --sel;
                m_parent->Message(0xaaaa000e, ID[0], sel);
            }
        }
        if (g_MenuInput.m_released[VK_RIGHT]) {
            g_MenuInput.ClearReleased(VK_RIGHT);
            m_15a = false;
        }
        if (g_MenuInput.m_released[VK_LEFT]) {
            g_MenuInput.ClearReleased(VK_LEFT);
            m_159 = false;
        }
        if (g_MenuInput.IsMouseOver(this) && g_MenuInput.AcceptsInput(this)) {
            int hit = 0;
            float arrowW, arrowH;
            sTexture* tex;
            if (m_mats2[0] && (tex = m_mats2[0]->textures[0]) != 0) {
                arrowW = (float)(m_164 ? m_164 : tex->width);
                arrowH = (float)tex->height;
            } else {
                arrowW = 0;
                arrowH = 0;
            }
            float x, y;
            GetAbsPos(&x, &y);
            if (m_15c && (arrowW != 0 || arrowH != 0)) {
                float top = y - (m_h - arrowH) * 0.5f;
                float bottom = y - (m_h - arrowH) * 0.5f - arrowH;
                float mx = (float)g_MenuInput.m_mouseX;
                float right = x + m_w;
                if (mx >= right - arrowW && mx <= right && (float)g_MenuInput.m_mouseY <= top
                    && (float)g_MenuInput.m_mouseY >= bottom)
                    hit = 2;
                else if (mx >= x && mx <= x + arrowW && (float)g_MenuInput.m_mouseY <= top
                         && (float)g_MenuInput.m_mouseY >= bottom)
                    hit = 1;
                if (g_MenuInput.HasEvent(0) || *(float*)((char*)sInput::Input + 0x41c) != 0) {
                    switch (hit) {
                    case 1: {
                        m_159 = true;
                        m_114 = m_sel;
                        int sel = m_sel;
                        if (sel > 0 || (m_160 && (sel = m_numItems) > 1)) {
                            m_sel = --sel;
                            m_parent->Message(0xaaaa000e, ID[0], sel);
                        }
                        break;
                    }
                    case 2:
                        m_15a = true;
                        m_114 = m_sel;
                        int sel = m_sel;
                        if (sel < m_numItems - 1) {
                            m_sel = ++sel;
                            m_parent->Message(0xaaaa000e, ID[0], sel);
                        } else if (m_160 && m_numItems > 1) {
                            m_sel = 0;
                            m_parent->Message(0xaaaa000e, ID[0], 0);
                        }
                        break;
                    }
                    g_MenuInputCaptured_g3 = true;
                }
                if (g_MenuInput.HasEvent(3)) {
                    switch (hit) {
                    case 1:
                        m_159 = false;
                        break;
                    case 2:
                        m_15a = false;
                        break;
                    }
                    g_MenuInputCaptured_g3 = true;
                }
            }
        }
    }
    MenuControl::Action(dt);
}

// Only the selected item, between left/right arrows (m_15c: 1 always, 2 when focused).
// FUNCTION: SH3 0x004d3eb0
void MenuHorizListBox::Draw(void* camera)
{
    sCamera* cam = (sCamera*)camera;
    float arrowW, arrowH;
    sTexture* tex;
    if (m_mats2[0] && (tex = m_mats2[0]->textures[0]) != 0) {
        arrowW = (float)(m_164 ? m_164 : tex->width);
        arrowH = (float)tex->height;
    } else {
        arrowW = 0;
        arrowH = 0;
    }
    if (!(m_alpha < 1e-05f) && m_state) {
        float x, y;
        GetAbsPos(&x, &y);
        if (m_focusable == 2 && g_MenuFocus_p3 != this && m_state == 1) {
            m_focusable = 1;
            m_159 = false;
            m_15a = false;
        }
        float a = m_tint[3] * m_alpha;
        DrawMenuBitmap(cam, m_mats0[m_focusable], m_frame, x, y, m_w, m_h, m_tint[0], m_tint[1],
                       m_tint[2], a, m_148, m_144, m_uv[m_focusable], 0);
        if (m_148 != 0) { MenuControl::Draw(cam); return; } {   // FITTED (tc2 pass): early-return copy of the tail; cl merges the two inlined MenuControl::Draw tails (item 97 rule 3)
            float w = m_w - 10.0f - arrowW * 2.0f;
            DrawMenuBitmap(cam, m_mats1[m_focusable], m_frame, x + arrowW + 5.0f, y, w, m_h,
                           m_tint[0], m_tint[1], m_tint[2], a, 0, 0, m_uv[m_focusable], 0);
            if (m_128 > 0)
                DrawScrambledText(cam, m_items[m_sel], FontOf(this), x + arrowW + 5.0f, y, w, m_h,
                                  m_format, m_sounds[m_focusable], &m_128);
            else if (m_font && m_items[m_sel])
                FontOf(this)->DrawText(cam, x + arrowW + 5.0f, y, w, m_h, m_items[m_sel],
                                       (unsigned short)m_format, m_sounds[m_focusable], 1.0f, 1.0f,
                                       0, 0, 0, 0);
            if ((m_15c == 1 || (m_15c == 2 && g_MenuFocus_p3 == this)) && m_148 == 0
                && (arrowW != 0 || arrowH != 0)) {
                if (m_15a) cam->BeginDrawPrimitive(m_mats2[3], 4, false); else cam->BeginDrawPrimitive(m_mats2[2], 4, false);
                float aw = (float)m_mats2[0]->textures[0]->width;
                cam->DrawBitmap((x + m_w) - aw, y - (m_h - arrowH) * 0.5f, aw, arrowH, -1.0f,
                                m_tint[0], m_tint[1], m_tint[2], a, 0, 0, 1.0f, 1.0f);
                cam->EndDrawPrimitive();
                if (m_159) cam->BeginDrawPrimitive(m_mats2[1], 4, false); else cam->BeginDrawPrimitive(m_mats2[0], 4, false);
                cam->DrawBitmap(x, y - (m_h - arrowH) * 0.5f, (float)m_mats2[0]->textures[0]->width,
                                arrowH, -1.0f, m_tint[0], m_tint[1], m_tint[2], a, 0, 0, 1.0f, 1.0f);
                cam->EndDrawPrimitive();
            }
        }
        MenuControl::Draw(cam);
    }
}

// Folded (ICF) with the shared empty `ret` (0x4c4d80): MenuHorizListBox's vftable slot 24 points there.
void MenuHorizListBox::Refresh()
{
}
// The default item names by class id (MCID_ITEM + n), 0x52cb58: the object's plain .rdata (sh3exe-link.md, fableL3).
extern const char g_MenuTypeNames[20][16] = {
    "Menu item", "Menu focus itm", "Menu group", "Menu page", "Menu", "Static text", "Static bmp", "Stat bmp array", "Button", "Check box",
    "Slider", "Edit box", "Radio", "List box", "Movie", "Progress bar", "Scroll text", "Horiz list box", "Text Img", "Anim Scroll",
};



































































































































































































































































































































































































































































































































// FUNCTION: SH3 0x004d4300
void MenuHorizListBox::SetSelection(int idx)
{
    if (idx < m_numItems && idx >= 0)
        m_sel = idx;
}
inline void MC_L1() {} inline void MC_L2() { MC_L2b(); } inline void MC_L2b() {}  // FITTED (emission order, see line 17)
#if _MSC_VER >= 1900   // VS2022: MenuFontMetrics::GetTextWidth gets its own definition. The VC7.1 build has none: its alias filler (recipe.json "aliases") binds the name to CFontBase::GetTextWidth (sh3.exe 0x50ec20); MenuFontMetrics is a view of MenuFont, a CFontBase at +0
class CFontBase { public: int GetTextWidth(char* text, float scale); };   // game/font.h
int MenuFontMetrics::GetTextWidth(const char* text, float scale) { return reinterpret_cast<CFontBase*>(this)->GetTextWidth(const_cast<char*>(text), scale); }
#endif
