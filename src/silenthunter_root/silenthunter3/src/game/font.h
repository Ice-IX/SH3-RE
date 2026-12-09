// font.h - bitmap fonts (font.cpp, sh3.exe 0x50d7e0-0x50ecb3).
//
// A font is a TGA texture plus a ".off" glyph table (same name, extension replaced).
// Text may contain markup in backticks: `C0xAARRGGBB` sets the colour (`C` alone
// restores the base colour), `Tn` sets a tab position in pixels.
// Part of sh3.exe (game library); used by the menus and in-game text displays.
#ifndef GAME_FONT_H
#define GAME_FONT_H

#include "../Kernel/Kernel.h"

// One glyph of the font texture (vtable 0x531e5c, size 0x18).
class CGlyph
{
public:
    CGlyph() : m_w(0), m_h(0), m_x(0), m_y(0), m_baseline(0) {}
    virtual ~CGlyph();              // inline, defined at the end of font.cpp (emission order, fableL11)

    int m_w;                    // +0x04 width in texels
    int m_h;                    // +0x08 height
    int m_x;                    // +0x0c position in the texture
    int m_y;                    // +0x10
    unsigned short m_baseline;  // +0x14 drawn this much (scaled) below the pen y
};

// Walks a string, skipping backtick markup and applying it (size 0x24).
class CTextCursor
{
public:
    char *m_str;            // +0x00
    int m_pos;              // +0x04 byte index into m_str
    int m_count;            // +0x08 visible characters passed
    int m_tab;              // +0x0c last `T` tab position (reset by Next/Prev)
    unsigned int m_color;   // +0x10 base colour
    Quat m_quat;            // +0x14 current colour

    CTextCursor(char *str, unsigned int color = 0)
    {
        m_str = str;
        m_color = color;
        Reset();
    }
    void Reset()
    {
        m_count = 0;
        m_pos = 0;
        m_tab = 0;
        ColorToQuat(m_color, m_quat, true);
    }

    char Cur() { return m_str[m_pos]; }
    int ParseTag();                 // 0x50d7e0
    char GetLength();               // 0x50d960
    CTextCursor &Next();            // 0x50dcc0
    CTextCursor &Prev();            // 0x50dd30
    char Seek(int n);               // 0x50df40
};

// Text layout flags (Render / ComputeLines).
enum
{
    FONT_CENTER    = 0x01,
    FONT_RIGHT     = 0x02,
    FONT_VCENTER   = 0x04,
    FONT_BOTTOM    = 0x08,
    FONT_WORDWRAP  = 0x10,
    FONT_ONELINE   = 0x20,
    FONT_NOCLIP    = 0x100
};

#define FONT_MAX_LINES 0x400

// vtable 0x531e60 (slot 1 = _purecall); size 0x13a4.
class CFontBase
{
public:
    CFontBase()
    {
        m_spacing = 0;
        m_lineHeight = 0;
        m_maxHeight = 0;
        for (int i = 0; i < 0xe0; i++)
            m_glyphs[i] = 0;
        m_loaded = false;
        m_texW = 0;
        m_texH = 0;
        m_material = 0;
    }
    virtual ~CFontBase();                                           // 0x50d990
    virtual void Reload(char *name) = 0;                            // [1]
    virtual int Render(sCamera *cam, float x, float y, float w, float h, char *text,
                       unsigned short flags, unsigned int color, float sx, float sy,
                       bool additive, int *lines, int *drawn, int firstLine);   // [2] 0x50e530
    virtual void DrawString(sCamera *cam, float x, float y, char *text, unsigned int color,
                            float sx, float sy, bool additive);    // [3] 0x50df90
    virtual int GetLineHeight(float scale);                         // [4] 0x50ddd0

    bool IsLoaded();                                                // 0x50d9d0
    bool LoadFont(char *name);                                      // 0x50d9e0
    int GetLinesFit(float height, float scale);                     // 0x50de00
    int GetWordWidth(char *text, float scale);                      // 0x50e1e0
    int ComputeLines(float x, float y, float w, float h, char *text, unsigned short flags,
                     float sx, float sy);                           // 0x50e280
    int GetTextWidth(char *text, float scale);                      // 0x50ec20

    CGlyph *m_glyphs[0xe0];         // +0x004 characters 0x20..0xff
    bool m_loaded;                  // +0x384
    int m_texW;                     // +0x388
    int m_texH;                     // +0x38c
    sMaterial *m_material;          // +0x390
    int m_lineHeight;               // +0x394
    short m_maxHeight;              // +0x398
    int m_spacing;                  // +0x39c
    int m_lineEnds[FONT_MAX_LINES]; // +0x3a0 cursor count of each line's last character
    int m_lineCount;                // +0x13a0
};

// vtable 0x531e74.
class CFont : public CFontBase
{
public:
    CFont(char *name);              // 0x50de60
    virtual ~CFont();               // inline, defined in font.cpp in front of the constructor
    virtual void Reload(char *name);    // 0x50dec0
};

#endif
