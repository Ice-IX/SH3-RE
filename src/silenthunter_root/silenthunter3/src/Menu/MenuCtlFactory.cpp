// MenuCtlFactory.cpp -- sh3.exe 0x4960b0-0x49736f (TU boundaries: Menu/TU_MAP.md).
// The CreateMenu* factories used by the pages: a menubase control created with the game's
// standard bitmaps ('DATA/Menu/Data/...'), font and colours.  Names and parameter types
// follow the pages' declarations (SH3/Pages/PagesC_ext.h, PagesD_ext.h, ...); the names of
// the factories only the barracks page uses are invented.
#include <stdio.h>
#include "../Kernel/Kernel.h"
#include "menucontrols.h"     // ../Menubase/ via /I
static const float s_btnStep = 1.2f; static const char s_editCharset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZzyxwvutsrqponmlkjihgfedcba0123456789 &+-=_().,;:'\"!?/%%" "\xb0@\xc4\xd6\xdc\xc0\xc1\xc2\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xc7\xe4\xf6\xfc\xe0\xe1" "\xe2\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xe7\xdf";   // FITTED names: the TU's plain .rdata head 0x526eb0 (1.2f, both ButtonColumn/Row steps) and 0x526eb8 (the edit box charset)
extern CMenuFontList* g_pMenuFonts;                     // 0x544998 (Game.cpp)

// Conventions of the factories below: fonts are indices into the game's menu font list; colours are
// 0xRRGGBBAA.  The control member menucontrols.h calls m_sounds[4] is used by the menubase draw code
// as the text colour of each control state (MenuControl::m_focusable is the state index), so the
// values stored there are colours (e.g. 0xdd5800ff orange, 0x8b8989ff grey, -1 white, 0xff black).

#define TEXT_TINT(item, color) ColorToQuat(color, *(Quat*)(item)->m_tint, true)

// A check box of the barracks page (bitmap back.tga, font 5).
// FUNCTION: SH3 0x004960b0
MenuCheckBox* CreateMenuCheckBox(MenuItem* parent, unsigned id, int strIndex, int p7)
{
    MenuCheckBox* check = new MenuCheckBox(parent, 0, id, 1, false, 2, p7, false);
    check->SetStateBitmap(0, false, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(1, false, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(2, false, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(3, false, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(0, true, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(1, true, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(2, true, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetStateBitmap(3, true, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    check->SetTextIDEx2(strIndex, g_pMenuFonts->GetFont(5), 0x10, 2, 0x20);
    check->m_108 = 0;
    check->m_frameA[0] = 0;
    check->m_frameA[1] = 0;
    check->m_frameA[2] = 0;
    check->m_frameA[3] = 0;
    check->m_sounds[1] = 0xff;
    check->m_sounds[0] = 0xff;
    check->m_sounds[3] = 0xdd5800ff;
    check->m_sounds[2] = 0xaa5800ff;
    return check;
}

// A radio button whose bitmap is row `row` (of three) of DATA/Menu/Data/<file> (barracks page).
// FUNCTION: SH3 0x00496260
MenuRadio* CreateMenuRadioRow(MenuItem* parent, unsigned id, int strIndex, int group, char* file, int row)
{
    char path[256];
    MenuRadio* radio = new MenuRadio(parent, 0, id, 1, false, group, 2, 1);
    sprintf(path, "DATA/Menu/Data/%s", file);
    float v = row * 0.328125f;
    radio->SetStateBitmap(1, true, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetStateBitmap(3, true, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetStateBitmap(2, true, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetStateBitmap(1, false, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetStateBitmap(3, false, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetStateBitmap(2, false, path, 1, 9, 0.0f, v, 1.0f, 0.328125f);
    radio->SetTextIDEx2(strIndex, g_pMenuFonts->GetFont(13), 4, 0, 0);
    radio->m_frameB[0] = 4;
    radio->m_frameB[1] = 4;
    radio->m_frameB[2] = 4;
    radio->m_frameB[3] = 4;
    radio->m_frameA[0] = 2;
    radio->m_frameA[1] = 2;
    radio->m_frameA[2] = 2;
    radio->m_frameA[3] = 2;
    radio->m_sounds[2] = 0xaa5800ff;
    radio->m_sounds[3] = 0xdd5800ff;
    radio->m_sounds[1] = 0xff;
    return radio;
}

// A tab of a tabbed page: radio button with the tab11..tab14.tga bitmaps (unselected / selected).
// FUNCTION: SH3 0x00496430
MenuRadio* CreateMenuTabRadio(MenuItem* parent, unsigned id, int strIndex, int group)
{
    MenuRadio* radio = new MenuRadio(parent, 0, id, 1, false, group, 2, 1);
    radio->SetStateBitmap(1, true, "DATA/Menu/Data/tab13.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetStateBitmap(3, true, "DATA/Menu/Data/tab13.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetStateBitmap(2, true, "DATA/Menu/Data/tab14.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetStateBitmap(1, false, "DATA/Menu/Data/tab11.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetStateBitmap(3, false, "DATA/Menu/Data/tab12.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetStateBitmap(2, false, "DATA/Menu/Data/tab12.tga", 1, 5, 0.0f, 0.0f, 1.0f, 0.59375f);
    radio->SetTextIDEx2(strIndex, g_pMenuFonts->GetFont(5), 1, 1, 0);
    radio->m_sounds[2] = 0xff;
    radio->m_sounds[3] = 0xff;
    radio->m_frame = 1;
    return radio;
}

// A button with the S_unsel/S_focus/S_press<name>.tga bitmaps.
// FUNCTION: SH3 0x00496580
MenuButton* CreateMenuBitmapButton(MenuItem* parent, unsigned id, char* name)
{
    char file[256];
    MenuButton* button = new MenuButton(parent, "Button", id, 1, 0, 3);
    sprintf(file, "DATA/Menu/Data/S_unsel%s.tga", name);
    button->SetPartBitmap(0, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    button->SetPartBitmap(1, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    sprintf(file, "DATA/Menu/Data/S_focus%s.tga", name);
    button->SetPartBitmap(2, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    sprintf(file, "DATA/Menu/Data/S_press%s.tga", name);
    button->SetPartBitmap(3, file, 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    button->m_sounds[3] = -1;
    button->m_sounds[1] = -1;
    button->m_sounds[2] = -1;
    button->m_format = 5;
    button->m_sounds[0] = 0x505050ff;
    button->m_128 = 0;
    button->m_frame = 0;
    return button;
}

// The standard text button (font 3, localised string strIndex): grey, light when focused, orange
// when pressed.  CreateMenuButtonB is the same with font 0.
// FUNCTION: SH3 0x004966d0
MenuItem* CreateMenuButton(MenuItem* parent, unsigned id, int strIndex)
{
    MenuButton* button = new MenuButton(parent, 0, id, 1, 0, 3);
    button->m_font = g_pMenuFonts->GetFont(3);
    button->SetText(g_MenuStrings.GetString(strIndex));
    button->m_sounds[3] = 0xdd5800ff;
    button->m_sounds[2] = 0xdd5800ff;
    button->m_format = 4;
    button->m_sounds[1] = 0xebcf99ff;
    button->m_sounds[0] = 0x8b8989ff;
    button->m_128 = 0;
    button->m_frame = 0;
    button->m_124 = 0xd;
    return button;
}

// FUNCTION: SH3 0x00496790
MenuItem* CreateMenuButtonB(MenuItem* parent, unsigned id, int strIndex)
{
    MenuButton* button = new MenuButton(parent, 0, id, 1, 0, 3);
    button->m_font = g_pMenuFonts->GetFont(0);
    button->SetText(g_MenuStrings.GetString(strIndex));
    button->m_sounds[3] = 0xdd5800ff;
    button->m_sounds[2] = 0xdd5800ff;
    button->m_format = 4;
    button->m_sounds[1] = 0xebcf99ff;
    button->m_sounds[0] = 0x8b8989ff;
    button->m_128 = 0;
    button->m_frame = 0;
    button->m_124 = 0xd;
    return button;
}

// Static text labels: CreateMenuText* differ only in font, colour (pale yellow 0xfcf7a1, light grey
// 0xcdbeb4, orange 0xdd5800, dark brown 0x473f2e for titles), text format, and whether the text is
// given directly (char*) or as a localised string index.
// FUNCTION: SH3 0x00496850
MenuItem* CreateMenuTextC(MenuItem* parent, unsigned id, char* text)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->MenuText::SetTextEx(text, g_pMenuFonts->GetFont(4), 0);
    TEXT_TINT(item, 0xfcf7a1ff);
    return item;
}

// FUNCTION: SH3 0x004968c0
MenuItem* CreateMenuText(MenuItem* parent, unsigned id, char* text)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->MenuText::SetTextEx(text, g_pMenuFonts->GetFont(0), 0);
    TEXT_TINT(item, 0xcdbeb4ff);
    return item;
}

// FUNCTION: SH3 0x00496930
MenuItem* CreateMenuTextID(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(0), 2);
    TEXT_TINT(item, 0xcdbeb4ff);
    return item;
}

// FUNCTION: SH3 0x004969a0
MenuItem* CreateMenuTextLarge(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(3), 2);
    TEXT_TINT(item, 0xcdbeb4ff);
    return item;
}

// FUNCTION: SH3 0x00496a10
MenuItem* CreateMenuTextA(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(5), 0);
    TEXT_TINT(item, 0xfcf7a1ff);
    return item;
}

// FUNCTION: SH3 0x00496a80
MenuItem* CreateMenuTextA13(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(13), 0);
    TEXT_TINT(item, 0xfcf7a1ff);
    return item;
}

// FUNCTION: SH3 0x00496af0
MenuItem* CreateMenuTextOrange(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(0), 0);
    TEXT_TINT(item, 0xdd5800ff);
    return item;
}

// FUNCTION: SH3 0x00496b60
MenuItem* CreateMenuTextA4(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(4), 0);
    TEXT_TINT(item, 0xfcf7a1ff);
    return item;
}

// FUNCTION: SH3 0x00496bd0
MenuItem* CreateMenuTextB(MenuItem* parent, unsigned id, int strIndex)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(strIndex, g_pMenuFonts->GetFont(5), 0x20);
    TEXT_TINT(item, 0xcdbeb4ff);
    return item;
}

// FUNCTION: SH3 0x00496c40
MenuItem* CreateMenuTitle(MenuItem* parent, unsigned id, int format)
{
    MenuStaticText* item = new MenuStaticText(parent, 0, id);
    item->SetTextIDEx(format, g_pMenuFonts->GetFont(0), 0x20);
    TEXT_TINT(item, 0x473f2eff);
    return item;
}
inline void SetListBoxArrows(MenuListBox* list) { list->SetScrollBitmap(0, "DATA/Menu/Data/ar_lf.tga", 1, 0xb); list->SetScrollBitmap(1, "DATA/Menu/Data/ar_lf.tga", 1, 0xb); list->SetScrollBitmap(2, "DATA/Menu/Data/ar_rt.tga", 1, 0xb); list->SetScrollBitmap(3, "DATA/Menu/Data/ar_rt.tga", 1, 0xb); }   // FITTED: its dead call in CreateMenuEditBox emits ar_rt/ar_lf (0x527018/0x527034) before Back_1 (recipe 99)
// A one-line text entry (at most 0x14 = 20 characters from s_editCharset) on Back_1.tga.
// FUNCTION: SH3 0x00496cb0
MenuItem* CreateMenuEditBox(MenuItem* parent, unsigned id, char* text)
{
    MenuEditBox* edit = new MenuEditBox(parent, 0, id, 1, 0x14,
        (int)s_editCharset,
             // the charset: s_editCharset
             true);
    edit->SetPartBitmap(0, "DATA/Menu/Data/Back_1.tga", 1, 0xb, 0.0f, 0.0f, 1.0f, 1.0f);
    edit->SetPartBitmap(1, "DATA/Menu/Data/Back_1.tga", 1, 0xb, 0.0f, 0.0f, 1.0f, 1.0f);
    edit->SetPartBitmap(2, "DATA/Menu/Data/Back_1.tga", 1, 0xb, 0.0f, 0.0f, 1.0f, 1.0f);
    edit->SetPartBitmap(3, "DATA/Menu/Data/Back_1.tga", 1, 0xb, 0.0f, 0.0f, 1.0f, 1.0f);
    edit->m_font = g_pMenuFonts->GetFont(0);
    if (text)
        edit->SetText(text);
    edit->m_sounds[3] = 0xcdbeb4ff;
    edit->m_sounds[1] = 0xcdbeb4ff;
    edit->m_sounds[2] = 0xcdbeb4ff;
    edit->m_sounds[0] = 0xcdbeb4ff;
    edit->m_format = 5; if (0) SetListBoxArrows(0);
    return edit;
}

// The show/hide move animations of the button rows and columns (.data 0x53cca8, 0x53cce8):
// key time, then the weight of the (dx, dy) offset.
float g_MenuShowKeys[4][4] = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.120000005f, 1.0f, 0.0f, 0.0f },
    { 0.120000005f, 1.0f, 0.0f, 0.0f },
    { 0.24000001f, 1.0f, 1.0f, 0.0f },
};
float g_MenuHideKeys[4][4] = {
    { 0.0f, 1.0f, 1.0f, 0.0f },
    { 0.120000005f, 1.0f, 0.0f, 0.0f },
    { 0.120000005f, 1.0f, 0.0f, 0.0f },
    { 0.24000001f, 0.0f, 0.0f, 0.0f },
};

// Creates a column of `count` buttons (ids id, id+1, ...) into items[], sliding in from
// (dx, dy) one after the other; returns the length of the animation.
// FUNCTION: SH3 0x00496dc0
float CreateMenuButtonColumn(MenuItem* parent, int count, MenuItem** items, unsigned id, int strIndex,
                             float x, float y, float w, float dx, float dy, float delay)
{
    float step = delay * s_btnStep;
    for (int i = 0; i < count; i++) {
        items[i] = CreateMenuButton(parent, id + i, strIndex + i);
        items[i]->MoveTo(x - dx, y - dy - i * 38, w, 40.0f, 0.0f);
        if (dx != 0.0f || dy != 0.0f) {
            MenuItem* item = items[i];
            sKeyController* anim = (sKeyController*)CreateMoveController(g_MenuShowKeys, 4, dx, dy, 1.0f, 0xaabb0007);
            item->SetAnimation(0, anim, i * step);
            anim = (sKeyController*)CreateMoveController(g_MenuHideKeys, 4, dx, dy, 1.0f, 0xaabb0008);
            item->SetAnimation(1, anim, (count - 1 - i) * step);
        }
    }
    return count - step + 0.24000001f;
}

// The same as a row of CreateMenuButtonB buttons.
// FUNCTION: SH3 0x00496f30
float CreateMenuButtonRow(MenuItem* parent, int count, MenuItem** items, unsigned id, int strIndex,
                          float x, float y, float w, float dx, float dy, float delay)
{
    float step = delay * s_btnStep;
    for (int i = 0; i < count; i++) {
        items[i] = CreateMenuButtonB(parent, id + i, strIndex + i);
        items[i]->MoveTo((float)(i * w) + (x - dx), y - dy, w, 40.0f, 0.0f);
        if (dx != 0.0f || dy != 0.0f) {
            MenuItem* item = items[i];
            sKeyController* anim = (sKeyController*)CreateMoveController(g_MenuShowKeys, 4, dx, dy, 1.0f, 0xaabb0007);
            item->SetAnimation(0, anim, i * step);
            anim = (sKeyController*)CreateMoveController(g_MenuHideKeys, 4, dx, dy, 1.0f, 0xaabb0008);
            item->SetAnimation(1, anim, (count - 1 - i) * step);
        }
    }
    return count - step + 0.24000001f;
}

// A scrolling multi-line text (font 5) with scrollt.tga arrows and the scarr.tga bar.
// FUNCTION: SH3 0x004970a0
MenuItem* CreateMenuScrollText(MenuItem* parent, unsigned id, char* text)
{
    MenuScrollText* scroll = new MenuScrollText(parent, 0, id);
    scroll->SetText(text);
    scroll->m_font = g_pMenuFonts->GetFont(5);
    scroll->m_format = 0x10;
    scroll->SetArrowBitmap(1, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(2, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(0, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(3, "DATA/Menu/Data/scrollt.tga", 1, 9, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetBarBitmaps("DATA/Menu/Data/scarr.tga", 1, 9);
    return scroll;
}

// The same with back.tga arrows (barracks page).
// FUNCTION: SH3 0x00497190
MenuItem* CreateMenuScrollTextB(MenuItem* parent, unsigned id, char* text)
{
    MenuScrollText* scroll = new MenuScrollText(parent, 0, id);
    scroll->SetText(text);
    scroll->m_font = g_pMenuFonts->GetFont(5);
    scroll->m_format = 0x10;
    scroll->SetArrowBitmap(1, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(2, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(0, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetArrowBitmap(3, "DATA/Menu/Data/back.tga", 1, 5, 0.0f, 0.0f, 1.0f, 1.0f);
    scroll->SetBarBitmaps("DATA/Menu/Data/scarr.tga", 1, 9);
    return scroll;
}

// A horizontal list box (a value selector with left / right arrows) showing `lines' entries.
// FUNCTION: SH3 0x00497280
MenuListBox* CreateMenuListBox(MenuItem* parent, unsigned id, int lines)
{
    MenuHorizListBox* list = new MenuHorizListBox(parent, 0, id, 1, lines, 1, 0x40);
    list->SetScrollBitmap(0, "DATA/Menu/Data/ar_lf.tga", 1, 0xb);
    list->SetScrollBitmap(1, "DATA/Menu/Data/ar_lf.tga", 1, 0xb);
    list->SetScrollBitmap(2, "DATA/Menu/Data/ar_rt.tga", 1, 0xb);
    list->SetScrollBitmap(3, "DATA/Menu/Data/ar_rt.tga", 1, 0xb);
    list->m_font = g_pMenuFonts->GetFont(5);
    list->m_format = 0x15;
    list->m_sounds[0] = 0x505050ff;
    list->m_sounds[1] = 0xffffffff;
    list->m_sounds[2] = 0xffa000ff;
    list->m_sounds[3] = 0xff0000ff;
    list->m_frame = 3;
    list->m_15c = 1;
    list->m_160 = true;
    return list;
}
