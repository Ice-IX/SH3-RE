// font.cpp - bitmap fonts with backtick colour/tab markup (sh3.exe 0x50d7e0-0x50ecb3).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "font.h"
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_TEXFLAGS(f)                  f
#endif
#include "../Stability/Stability.h"
// SIM-221 (B, FixLongOneLineText): CTextCursor::GetLength returns char, so a one-line label of 128-255 visible
// characters got a negative last index (not drawn) and longer ones length mod 256; the fix counts in an int.
// The wrap loop also stops one line earlier (the closing entry stays inside m_lineEnds) and, in a box narrower
// than one glyph, puts the glyph on the empty line instead of breaking in front of it again and again.
STAB_SWITCH(FixLongOneLineText, 1)
static int VisibleLength(const char *s)   // CTextCursor::GetLength's count, as an int
{
    int n = 0;
    bool tag = false;
    for (const char *p = s; *p; p++) {
        if (*p == '`')
            tag = !tag;
        if (!tag)
            n++;
    }
    return n;
}
#line 9
// Part of sh3.exe (game library).  Lines up to 1087 must keep their numbers (__LINE__ in LoadFont); the blank block behind GetTextWidth is that padding.
// Apply the backtick tag at m_pos (`Tn` tab, `C0x..` colour, `C` reset); returns the tag length.
// FUNCTION: SH3 0x0050d7e0
int CTextCursor::ParseTag()
{
    int i = m_pos + 1;
    char *s = m_str;
    char code = s[i++];
    if (code == 0 || code == '`')
        return 1;
    char buf[64] = {0};
    int n;
    for (n = 0; n < 63; n++, i++) {
        if (s[i] == 0 || s[i] == '`')
            break;
        buf[n] = s[i];
    }
    buf[n] = 0;
    if (s[i] == 0 || n == 63)
        return i - m_pos;
    switch (code) {
    case 'T':
        m_tab = atoi(buf);
        break;
    case 'C': {
        unsigned int color = 0;
        sscanf(buf, "0x%x", &color);
        if (color == 0) {
            ColorToQuat(m_color, m_quat, true);
        } else {
            ColorToQuat(color, m_quat, true);
            m_quat.w = (float)(m_color & 0xff) * m_quat.w * (1.0f / 255.0f);
        }
        break;
    }
    }
    return i - m_pos;
}
// Visible length: characters outside backtick tags.
// FUNCTION: SH3 0x0050d960
char CTextCursor::GetLength()
{
    int n = 0;
    bool tag = false;
    for (char *p = m_str; *p; p++) {
        if (*p == '`')
            tag = !tag;
        if (!tag)
            n++;
    }
    return n;
}

// FUNCTION: SH3 0x0050d990
CFontBase::~CFontBase()
{
    for (int i = 0; i < 0xe0; i++)
        delete m_glyphs[i];
    delete m_material;
}

// FUNCTION: SH3 0x0050d9d0
bool CFontBase::IsLoaded()
{
    return m_loaded;
}

inline void Font_L1(); inline unsigned int FtoU(float f);   // defined behind CTextCursor::Prev (fableL11: a late inline, its users are end-phase functions as in sh3.exe); Font_L1: FITTED, see ~CFont
// FUNCTION: SH3 0x0050dd90
// CGlyph::`scalar deleting destructor'

// FUNCTION: SH3 0x0050ddb0
// CFontBase::`scalar deleting destructor'

// FUNCTION: SH3 0x0050ddd0
int CFontBase::GetLineHeight(float scale)
{
    return FtoU((m_maxHeight + m_lineHeight) * scale);
}

// FUNCTION: SH3 0x0050de00
int CFontBase::GetLinesFit(float height, float scale)
{
    return FtoU(height / GetLineHeight(scale));
}

// FUNCTION: SH3 0x0050de30
// CFont::`scalar deleting destructor'

inline CFont::~CFont() { Font_L1(); }   // (font.h declares it; fableL11)  FITTED (emission order, no code; fableL13): sh3.exe has ??_GCFont 0x50de30 in front of the deferred constructor, i.e. an earlier compiled user of the vftable stood here in the end phase. The destructor is that user when it is compiled on its own (the dead direct reference in Reload) and deferred (the empty late inline Font_L1); its COMDAT and Font_L1's are unreferenced.
// FUNCTION: SH3 0x0050de60
CFont::CFont(char *name)
{
    m_loaded = LoadFont(name);
}
// Drop glyphs and material and load the font `name` again.
// FUNCTION: SH3 0x0050dec0
void CFont::Reload(char *name)
{ if (0) this->CFont::~CFont();   // FITTED (no code): see ~CFont
    for (int i = 0; i < 0xe0; ++i) {
        if (m_glyphs[i]) {
            delete m_glyphs[i];
            m_glyphs[i] = 0;
        } else
            m_glyphs[i] = 0;
    }
    m_maxHeight = 0;
    m_spacing = 0;
    m_lineHeight = 0;
    delete m_material;
    m_material = 0;
    m_texW = 0;
    m_texH = 0;
    m_loaded = LoadFont(name);
}
// Move to the n-th visible character (from the start); returns it.
// FUNCTION: SH3 0x0050df40
char CTextCursor::Seek(int n)
{
    if (n >= 0) {
        Reset();
        while (n) {
            Next();
            n--;
        }
    }
    return Cur();
}
// One line of text at (x, y) (y is the baseline; screen y grows upwards here), glyphs scaled by sx / sy, no wrapping.
// FUNCTION: SH3 0x0050df90
void CFontBase::DrawString(sCamera *cam, float x, float y, char *text, unsigned int color,
                           float sx, float sy, bool additive)
{
    if (!m_loaded)
        return;
    sx = (float)fabs(sx);
    sy = (float)fabs(sy);
    x = (float)FtoU(x);
    y = (float)FtoU(y);
    if (additive)
        sCamera::SetBlendFunction((BlendFunc)4, (BlendFunc)1);
    cam->BeginDrawPrimitive(m_material, 4, false);
    float invW = 1.0f / m_texW;
    float invH = 1.0f / m_texH;
    float cx = x;
    CTextCursor c(text, color);
    char ch;
    while ((ch = c.Cur()) != 0) {
        int idx = (unsigned char)ch - 0x20;
        if (idx >= 0 && idx < 0xe0 && m_glyphs[idx]) {
            CGlyph *g = m_glyphs[idx];
            float u0 = g->m_x * invW;
            float v0 = g->m_y * invH;
            float u1 = g->m_w * invW;
            float v1 = g->m_h * invH;
            if (c.m_tab)
                cx = c.m_tab + x;
            cam->DrawBitmap(cx, y - m_glyphs[idx]->m_baseline * sy, m_glyphs[idx]->m_w * sx,
                            m_glyphs[idx]->m_h * sy, -1.0f, c.m_quat.x, c.m_quat.y, c.m_quat.z,
                            c.m_quat.w, u0, v0, u1, v1);
            cx += m_glyphs[idx]->m_w * sx + m_spacing;
        }
        c.Next();
    }
    cam->EndDrawPrimitive();
    if (additive)
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
}
// Width in pixels up to the next space, newline or comma.
// FUNCTION: SH3 0x0050e1e0
int CFontBase::GetWordWidth(char *text, float scale)
{
    CTextCursor c(text);
    int w = 0;
    char ch;
    while ((ch = c.Cur()) != 0 && ch != ' ' && ch != '\n' && ch != ',') {
        int idx = (unsigned char)ch - 0x20;
        if (idx >= 0 && idx < 0xe0 && m_glyphs[idx])
            w += FtoU(m_glyphs[idx]->m_w * scale + m_spacing);
        c.Next();
    }
    return w;
}
// Break `text` into lines for a w-wide box (m_lineEnds: visible index of each line's last character): newlines, then char- or word-wrap.
// FUNCTION: SH3 0x0050e280
int CFontBase::ComputeLines(float x, float y, float w, float h, char *text, unsigned short flags,
                            float sx, float sy)
{
    if (!m_loaded || !text)
        return 0;
    sx = fabsf(sx);
    m_lineCount = 0;
    CTextCursor c(text);
    if (flags & FONT_ONELINE) {
        int &n = m_lineCount;
        n = 1;
        m_lineEnds[0] = STAB_FIX(FixLongOneLineText) ? VisibleLength(text) - 1 : c.GetLength() - 1;   // SIM-221
        return m_lineCount;
    }
    bool fixLines = STAB_FIX(FixLongOneLineText);   // SIM-221
    float cx = x;
    char prev = 0;
    char ch;
    while ((ch = c.Cur()) != 0) {
        int idx = (unsigned char)ch - 0x20;
        if (m_lineCount > FONT_MAX_LINES - (fixLines ? 2 : 1))   // SIM-221: room for the closing entry below
            break;
        if (idx >= 0 && idx <= 0xe0) {
            if (m_glyphs[idx]) {
                float gw = m_glyphs[idx]->m_w * sx;
                float right = x + w;
                if (gw + cx > right && !(flags & FONT_WORDWRAP)) {
                    if ((flags & FONT_NOCLIP) || (fixLines && cx == x)) {   // SIM-221: a glyph wider than the box stays on its empty line
                        cx += m_spacing + gw;
                    } else {
                        m_lineEnds[m_lineCount] = c.m_count - 1;
                        m_lineCount++;
                        cx = x;
                        c.Prev();
                    }
                } else {
                    float ww = (float)GetWordWidth(&c.m_str[c.m_pos], sx);
                    if (!(ww < right - cx) && !(ww > w)) {
                        if ((flags & FONT_WORDWRAP) && !(flags & FONT_NOCLIP) &&
                            (prev == ' ' || prev == '\n' || prev == ',')) {
                            m_lineEnds[m_lineCount] = c.m_count - 1;
                            m_lineCount++;
                            cx = x;
                            c.Prev();
                        } else {
                            cx += m_glyphs[idx]->m_w * sx + m_spacing;
                        }
                    } else {
                        cx += m_glyphs[idx]->m_w * sx + m_spacing;
                    }
                }
            }
        } else if (ch == '\n') {
            m_lineEnds[m_lineCount] = c.m_count - 1;
            m_lineCount++;
            cx = x;
        } else {
            c.Next();
            continue;
        }
        prev = ch;
        c.Next();
    }
    m_lineEnds[m_lineCount] = c.m_count - 1;
    m_lineCount++;
    return m_lineCount;
}
// Draw wrapped text in the box (x, y, w, h) from line firstLine on, aligned by the FONT_ flags; returns the first line's width.
// FUNCTION: SH3 0x0050e530
int CFontBase::Render(sCamera *cam, float x, float y, float w, float h, char *text,
                      unsigned int flags, unsigned int color, float sx, float sy, bool additive,
                      int *lines, int *drawn, int firstLine)
{
    float invW = 1.0f / m_texW;
    float invH = 1.0f / m_texH;
    if (!m_loaded || !text)
        return 0;
    sx = (float)fabs(sx);
    sy = (float)fabs(sy);
    ComputeLines(x, y, w, h, text, flags, sx, sy);
    if (lines)
        *lines = m_lineCount;
    if (additive)
        sCamera::SetBlendFunction((BlendFunc)4, (BlendFunc)1);
    cam->BeginDrawPrimitive(m_material, 4, false);
    float cy = y;
    if (flags & FONT_VCENTER) {
        float th = (float)(m_maxHeight + m_lineHeight) * m_lineCount * sy;
        if (m_lineCount == 1)
            th -= m_lineHeight * sy;
        if (th > h)
            cy = y;
        else
            cy = y - (float)FtoU((h - th) * 0.5f);
    }
    if (flags & FONT_BOTTOM) {
        float th = (float)(m_maxHeight + m_lineHeight) * m_lineCount * sy;
        if (th > h)
            cy = y;
        else
            cy = y - (h - th);
    }
    int start = firstLine ? m_lineEnds[firstLine - 1] + 1 : 0;
    CTextCursor c(text, color);
    int line;
    line = firstLine;
    while (line < m_lineCount) {
        if (!(cy - (float)FtoU(m_maxHeight * sy) >= y - h))   // logic fix (sw13): sh3.exe 0x50e783 test ah,1/jne breaks on NaN too
            break;
        float cx = x;
        int width = 0;
        int i;
        char ch;
        for (i = start, ch = c.Seek(start); i <= m_lineEnds[line]; i++, ch = c.Next().Cur()) {
            int idx = (unsigned char)ch - 0x20;
            if (idx >= 0 && idx <= 0xe0 && m_glyphs[idx])
                width += FtoU(m_glyphs[idx]->m_w * sx + m_spacing);
        }
        width -= m_spacing;
        if (flags & FONT_CENTER) {
            if ((float)width > w)
                cx = x;
            else
                cx = (float)FtoU((w - width) * 0.5f) + x;
        } else if (flags & FONT_RIGHT) {
            if ((float)width > w)
                cx = x;
            else
                cx = (w - width) + x;
        }
        i = start;
        if (start >= 0) {
            c.Reset();
            for (int n = start; n; n--)
                c.Next();
        }
        for (ch = c.Cur(); i <= m_lineEnds[line]; i++, ch = c.Next().Cur()) {
            int idx = (unsigned char)ch - 0x20;
            if (idx >= 0 && idx <= 0xe0 && m_glyphs[idx]) {
                if (!(flags & FONT_NOCLIP) &&
                    !((float)FtoU(m_glyphs[idx]->m_w * sx) + __min(m_spacing, 0) + cx <= x + w)) {   // logic fix (sw13): 0x50e971 test ah,41h/jp clips on NaN too
                    cx = x + w;
                } else {
                    float u0 = m_glyphs[idx]->m_x * invW;
                    float v0 = m_glyphs[idx]->m_y * invH;
                    float u1 = m_glyphs[idx]->m_w * invW;
                    float v1 = m_glyphs[idx]->m_h * invH;
                    if (c.m_tab)
                        cx = c.m_tab + x;
                    cam->DrawBitmap(cx, cy - m_glyphs[idx]->m_baseline * sy, m_glyphs[idx]->m_w * sx,
                                    m_glyphs[idx]->m_h * sy, -1.0f, c.m_quat.x, c.m_quat.y,
                                    c.m_quat.z, c.m_quat.w, u0, v0, u1, v1);
                    cx = (float)FtoU(m_glyphs[idx]->m_w * sx + m_spacing) + cx;
                }
            }
        }
        start = i;
        line++;
        cy -= (float)FtoU((m_lineHeight + m_maxHeight) * sy);
    }
    if (drawn)
        *drawn = line - firstLine;
    cam->EndDrawPrimitive();
    if (additive)
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    int i;
    float first = (float)(i = 0);
    c.Reset();
    char ch = c.Cur();
    for (; i <= m_lineEnds[0]; i++, ch = c.Next().Cur()) {
        int idx = (unsigned char)ch - 0x20;
        if (idx >= 0 && idx <= 0xe0 && m_glyphs[idx])
            first = (float)FtoU(m_glyphs[idx]->m_w * sx + m_spacing) + first;
    }
    return FtoU(first);
}
// Width of the whole string in pixels (markup skipped).
// FUNCTION: SH3 0x0050ec20
int CFontBase::GetTextWidth(char *text, float scale)
{
    int w = 0;
    CTextCursor c(text);
    char ch;
    while ((ch = c.Cur()) != 0) {
        int idx = (unsigned char)ch - 0x20;
        if (idx >= 0 && idx <= 0xe0 && m_glyphs[idx])
            w += FtoU(m_glyphs[idx]->m_w * scale + m_spacing);
        c.Next();
    }
    return w;
}































































































































































































































































































































































































































































































































































































































































// Load the font texture (TGA) and its ".off" glyph table: int count, int spacing, int line
// height, then per glyph: char code, int x, y, w, h (texels).  Glyph 0 (space) is made from the
// width of character 0x7f, else '0', else half the widest glyph.
// FUNCTION: SH3 0x0050d9e0
bool CFontBase::LoadFont(char *name)
{
    sTexture *tex = LoadTgaTexture(name, MOD_UI_TEXFLAGS(0x21), 5, 0);   // (modernization build: bilinear when the UI is scaled)
    if (!tex)
        return false;
    m_material = new(__FILE__, __LINE__) sMaterial((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 1, tex, 0);
    if (!m_material)
        return false;
    m_texW = m_material->textures[0]->width;
    m_texH = m_material->textures[0]->height;
    char path[0x78];
    int size;
    strcpy(path, name);
    strcpy(path + strlen(path) - 3, "off");
    char *data = ReadBinaryFile(path, &size);
    if (!data)
        return false;
    char *p = data;
    int count = *(int *)p;
    p += 4;
    m_spacing = *(int *)p;
    p += 4;
    m_lineHeight = *(int *)p;
    p += 4;
    int maxW = 0;
    int maxH = 0;
    for (int i = 0; i < count; i++) {
        if (p - data > size) {
            delete data;
            return false;
        }
        unsigned char ch = *p++;
        int x = *(int *)p;
        p += 4;
        int y = *(int *)p;
        p += 4;
        int w = *(int *)p;
        p += 4;
        int h = *(int *)p;
        p += 4;
        int idx = ch - 0x20;
        if (idx >= 0 && idx < 0xe0) {
            m_glyphs[idx] = new(__FILE__, __LINE__) CGlyph;
            m_glyphs[idx]->m_x = x;
            m_glyphs[idx]->m_y = y;
            m_glyphs[idx]->m_w = w;
            m_glyphs[idx]->m_h = h;
            if (m_glyphs[idx]->m_h > m_maxHeight) m_maxHeight = (short)m_glyphs[idx]->m_h;
            if (maxW <= w) maxW = w;
            if (maxH <= h) maxH = h;
        }
    }
    delete data;
    int spaceW;
    if (m_glyphs[0x7f - 0x20])
        spaceW = m_glyphs[0x7f - 0x20]->m_w;
    else if (m_glyphs['0' - 0x20])
        spaceW = m_glyphs['0' - 0x20]->m_w;
    else
        spaceW = maxW / 2;
    m_glyphs[0] = new(__FILE__, __LINE__) CGlyph;
    m_glyphs[0]->m_x = m_texW - spaceW;
    m_glyphs[0]->m_y = m_texH - maxH;
    m_glyphs[0]->m_w = spaceW;
    m_glyphs[0]->m_h = maxH;
    return true;
}

// Step to the next visible character, applying the tags passed on the way.
// FUNCTION: SH3 0x0050dcc0
CTextCursor &CTextCursor::Next()
{
    m_tab = 0;
    if (m_pos == 0 && m_str[0] == '`')
        m_pos += ParseTag();
    while (m_str[m_pos]) {
        m_pos++;
        if (m_str[m_pos] != '`') {
            m_count++;
            break;
        }
        m_pos += ParseTag();
    }
    return *this;
}

// Step back one visible character (tags passed are parsed again).
// FUNCTION: SH3 0x0050dd30
CTextCursor &CTextCursor::Prev()
{
    m_tab = 0;
    while (m_pos > 0) {
        m_pos--;
        if (m_str[m_pos] != '`') {
            m_count--;
            break;
        }
        while (m_pos > 0 && m_str[--m_pos] != '`')
            ;
        ParseTag();
        if (m_pos > 0)
            m_pos--;
    }
    return *this;
}

inline void Font_L1() {} inline CGlyph::~CGlyph() {}   // FITTED: defined late (emission order: sh3.exe has ??_GCGlyph 0x50dd90 behind Prev, at the head of the end phase); font.h declares it
// Round a non-negative float to an integer through the 2^23 mantissa trick.
inline unsigned int FtoU(float f)   // plain inline (was static inline: a local COMDAT counts in the object's code span, fullcheck; fableL6)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}
