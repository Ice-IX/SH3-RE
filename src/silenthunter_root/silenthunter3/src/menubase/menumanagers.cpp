
// menumanagers.cpp -- run-time services of the menu library: input, fonts, strings.
// Reconstructed; addresses refer to the vanilla 1.4b sh3.exe (TU 0x4c9f40-0x4cafb0).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "menuruntime.h"
#include "../game/font.h"       // the fonts are font.cpp's CFont (menuruntime.h's MenuFont is the menus' view of it)
int g_MenuKeys[] = {
    VK_ESCAPE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_PRIOR, VK_NEXT, VK_RETURN, VK_DELETE,
    VK_SPACE, VK_BACK, VK_HOME, VK_END,
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q',
    'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    VK_SCROLL, VK_OEM_MINUS, VK_OEM_2, VK_OEM_PERIOD
};
int g_MenuKeyCount = sizeof(g_MenuKeys) / sizeof(g_MenuKeys[0]);
#include "../Stability/Stability.h"
// .bss 0x564d38-0x566194 (laid out in name-hash order; see menuruntime.h)
bool g_MenuInputLocked;
MenuKeyMap g_MenuKeyMap[256];
bool g_MenuOverControl_v4, g_MenuShowCursor_i4, g_MenuInputCaptured_g3;
int g_MenuUnused1_c6, g_MenuUnused2_m8;     // 0x56554c-8: never referenced in sh3.exe
void (*g_MenuPrevTexRestore_g1)(sTexture* tex, int arg);
bool g_MenuShowFrames_z0;
MenuItem* g_MenuFocus_p3;
MenuItem* g_MenuHover_m5;
// FUNCTION: SH3 0x0051b6a0
// FUNCTION: SH3 0x0051cca0
// (its dynamic initializer and the atexit destructor stub, in .text$yc/.text$yd)
CMenuInput g_MenuInput;

// FUNCTION: SH3 0x004ca980
CMenuInput::CMenuInput()
{
    g_MenuInputLocked = false;
    Init();
}

// FUNCTION: SH3 0x004ca990
CMenuInput::~CMenuInput()
{
    ReleaseCursors();
}

// FUNCTION: SH3 0x004ca9a0
void CMenuInput::Lock()
{
    g_MenuInputLocked = true;
    ClearKeys();
    m_events = 0;
    g_MenuInputCaptured_g3 = true;
    m_pressTime = 0;
    m_dragging = false;
    m_lButton = false;
    m_rButton = false;
}

// CMenuInput (g_MenuInput) is the menus' view of the keyboard and mouse, rebuilt every frame by
// Update from sInput's key table (index 1 = left mouse button, 2 = right button):
//  * the keys of g_MenuKeys only: m_pressed[vk] is true on the frame a key goes down and then
//    again every 0.25 s while it is held (auto-repeat), m_released[vk] on the frame it goes up;
//  * mouse clicks and releases as MIE_* bits in m_events; a drag starts once the cursor moved
//    more than 4 pixels in x or 3 in y with the left button held (m_dragX/m_dragY);
//  * Lock() freezes all of it for the current frame (fading/moving items call it every frame);
//  * a modal item (SetModal) restricts input to itself and its direct children.
// The menu cursors are DATA/Menu/MouseCurs/Mouse.cfg's [Cursor N] entries (Name = one of the
// EMC_* names below, XO/YO = hot spot), each drawn from DATA/Menu/MouseCurs/<Name>.tga.
// (The blank lines in this file are line-number padding for the EngAlloc calls.)
//
// FUNCTION: SH3 0x004caa00 -- name scan is a counted loop with `if (!p) break;` first (sh3.exe tests p at its top); the outer loop is `for (c = 0; c < count; c++)` with `c + 1` at the sprintf (the region pass then reloads c at the latch compare, as sh3.exe)
void CMenuInput::LoadCursors()
{
    char names[] = "EMC_Default,EMC_Pencil,EMC_Line,EMC_Square,EMC_Compass,EMC_Course,EMC_Eraser,"
                   "EMC_Highlight,EMC_Drag,EMC_Protractor,EMC_PencilExt,EMC_LineExt,EMC_SquareExt,"
                   "EMC_CompassExt,EMC_CourseExt,EMC_ProtractorExt";
    char section[32];
    char name[32];
    char msg[64];
    char file[256];     // sh3.exe's frame: file is the top object, 0x100 bytes (0x2a0..0x3a0)
    CIniFile ini("DATA/Menu/MouseCurs/Mouse.cfg", false);
    int count = ini.GetPrivateProfileIntA("Mouse", "Cursors", 0);
    if (count > MENU_MAX_CURSORS)
        count = MENU_MAX_CURSORS;
    for (int c = 0; c < count; c++) {
        // the section number is c + 1 at the call (sh3.exe: c reloaded at the latch compare)
        sprintf(section, "Cursor %d", c + 1);
        char* cfgName = ini.GetPrivateProfileStringPtr(section, "Name", "");
        char* p = names;
        int i;
        for (i = 0; i < MENU_MAX_CURSORS; i++) { if (!p) break;
            if (sscanf(p, "EMC_%[^, ]s", name))
                p += strlen(name) + 4;
            while (*p == ' ' || *p == ',')
                p++;
            if (!strcmpi(cfgName, name))
                break;
        }
        if (i == MENU_MAX_CURSORS || !p) {
            sprintf(msg, STAB_SEL("Cursor %.6s (in mouse.cfg file) has no correspondant in code!", "Cursor %s (in mouse.cfg file) has no correspondant in code!"), cfgName);   // UI-06: msg[64]
            WriteMessage(msg);
        } else {
            sprintf(file, STAB_SEL("DATA/Menu/MouseCurs/%.231s.tga", "DATA/Menu/MouseCurs/%s.tga"), cfgName);   // UI-06: file[256]
            sTexture* tex = LoadTgaTexture(file, 0x29, 5, 0);
            m_cursor[i] = new(__FILE__, __LINE__) MenuMaterial(0xffffffff, 0, 0.0f, 0.0f, 0.0f, 1, tex, 0); // @line 106
            m_hotspot[i][0] = ini.GetPrivateProfileIntA(section, "XO", 0);
            m_hotspot[i][1] = ini.GetPrivateProfileIntA(section, "YO", 0);
        }
    }
    SetCursor(0);
}

// STUB: SH3 0x004cac30 (DIFF, 155 of 179 instructions; fableB6: m_prev written per arm = g_MenuInputLocked read once per iteration and 0.25f in edi as in sh3.exe; left: one colourer order, sh3.exe pops i before keys and keys before the 1.0f constant (ours keys -43, 1.0f -41, i -48), so keys fails, is reloaded per iteration into edx and i takes ebp)
void CMenuInput::Update(float dt)
{
    float* keys = sInput::Input->keys;
    if (m_curCursor == -1)
        LoadCursors();
    ClearKeys();
    for (int i = 0; i < g_MenuKeyCount; i++) {
        int k = g_MenuKeys[i]; float* kk = *(float* volatile*)&keys;   // FITTED: length device: keys read from its frame slot once per iteration (sh3.exe: push ecx slot, 707 bytes)
        if (kk[g_MenuKeyMap[k].input] != 0) {
            if (g_MenuInputLocked)
                continue;
            if (m_repeat[k] == 0.25f)
                m_pressed[k] = true;
            else
                m_pressed[k] = false;
            if (m_repeat[k] > 0) {
                m_repeat[k] -= dt;
                m_released[k] = false;
            } else {
                m_repeat[k] = 0.25f;
                m_released[k] = false;
            }
            m_prev[k] = kk[g_MenuKeyMap[k].input];
        } else {
            if (g_MenuInputLocked && m_prev[k] == 0)
                continue;
            if (m_prev[k] != 0)
                m_released[k] = true;
            m_repeat[k] = 0.25f;
            m_pressed[k] = false;
            m_prev[k] = kk[g_MenuKeyMap[k].input];
        }
    }
    if (!g_MenuInputLocked) {
        m_events = 0;
        UpdateMouse();
        g_MenuInputCaptured_g3 = false;
        if (keys[1] == 1.0f && !m_lButton && !m_rButton && !m_lButton) {   // FITTED redundant term (codegen-recipes item 81: /Ob2 site estimate)
            ClearKeys();
            StartLeftClick();
        }
        if (keys[1] == 0 && m_lButton == true) {
            ClearKeys();
            m_pressTime = 0;
            m_events |= MIE_LRELEASE;
            m_lButton = false;
        }
        if (keys[2] == 1.0f && !m_rButton && !m_lButton && !m_rButton) {   // FITTED redundant term (item 81)
            ClearKeys();
            m_events |= MIE_RCLICK;
            m_rButton = true;
        }
        if (keys[2] == 0 && m_rButton == true) {
            ClearKeys();
            m_events |= MIE_RRELEASE;
            m_rButton = false;
        }
        if (keys[1] == 1.0f && m_lButton == true) {
            ClearKeys();
            if (m_pressTime < 0.2)
                m_pressTime += dt;
        }
        if (!g_MenuShowCursor_i4)
            return;
    }
    g_MenuInputLocked = false;
}
// FUNCTION: SH3 0x004c9f40
void CMenuInput::Init()
{
    for (int i = 0; i < 256; i++) {
        m_pressed[i] = false;
        m_released[i] = false;
        m_repeat[i] = 0.25f;
        m_prev[i] = 0;
    }
    m_curCursor = -1;
    for (int j = 0; j < MENU_MAX_CURSORS; j++) {
        m_cursor[j] = 0;
        m_hotspot[j][1] = 0;
        m_hotspot[j][0] = 0;
    }
    m_mouseX = 0;
    m_mouseY = 0;
    m_lButton = false;
    m_rButton = false;
    m_dragging = false;
    m_dragY = 0;
    m_dragX = 0;
    m_pressY = 0;
    m_pressX = 0;
    m_events = 0;
    m_pressTime = 0;
    m_af0 = 0;
    m_af4 = 0;
    m_prevModal = 0;
    m_modal = 0;
    for (int k = 0; k < 256; k++) {
        g_MenuKeyMap[k].unused = 0;
        g_MenuKeyMap[k].input = k;
    }
}

// FUNCTION: SH3 0x004ca020
void CMenuInput::ReleaseCursors()
{
    for (int i = 0; i < MENU_MAX_CURSORS; i++) {
        if (m_cursor[i]) {
            delete m_cursor[i];
            m_cursor[i] = 0;
        }
    }
    m_curCursor = -1;
}

// FUNCTION: SH3 0x004ca060
bool CMenuInput::ShowMenuCursor(int show)
{
    if (show != -1)
        g_MenuShowCursor_i4 = show > 0;
    return g_MenuShowCursor_i4;
}

// FUNCTION: SH3 0x004ca080
bool CMenuInput::IsSystemCursorVisible()
{
    return sInput::Input->IsMouseEnabled();
}

// FUNCTION: SH3 0x004ca090
bool CMenuInput::ShowSystemCursor(bool show)
{
    ShowMenuCursor(!show);
    if (show != sInput::Input->IsMouseEnabled())
        sInput::Input->EnableMouse(show);
    return sInput::Input->IsMouseEnabled() ? true : false;
}

// FUNCTION: SH3 0x004ca0e0
void CMenuInput::StartLeftClick()
{
    m_pressX = m_mouseX;
    m_pressY = m_mouseY;
    m_pressTime = 0;
    m_events |= MIE_LCLICK;
    m_lButton = true;
}

// FUNCTION: SH3 0x004ca120 -- sh3.exe tests the dragging flag twice (bl, 0x4ca17c and 0x4ca198); a plain first test lets cl fold the trailing `|| dragging', `m_dragging && dragging' does not (fableB2)
void CMenuInput::UpdateMouse()
{
    sInput* in = sInput::Input;
    int y = in->mouseY;
    int x = in->mouseX;
    if (m_mouseX != x || m_mouseY != y) {
        m_mouseX = x;
        m_mouseY = y;
    }
    if (m_lButton) {
        int dx = m_mouseX - m_pressX;
        int dy = m_mouseY - m_pressY;
        bool dragging = m_dragging;
        if ((m_dragging && dragging) || abs(dx) > 4 || abs(dy) > 3 || dragging) {   // FITTED: the member-and-copy pair keeps sh3.exe's second test (0x4ca198): c2 does not fold `|| dragging' behind a two-operand test
            m_dragging = true;
            m_dragX = dx;
            m_dragY = dy;
        }
    } else if (m_dragging) {
        m_dragX = m_mouseX - m_pressX;
        m_dragging = false;   // before the m_dragY store, as sh3.exe 0x4ca1dd
        m_dragY = m_mouseY - m_pressY;
    }
}

// FUNCTION: SH3 0x004ca1f0
void CMenuInput::DrawCursor(sCamera* cam)
{
    if (g_MenuShowCursor_i4) {
        STAB_RET(m_curCursor < 0 || m_curCursor >= MENU_MAX_CURSORS || !m_cursor[m_curCursor] || !*(sTexture**)((char*)m_cursor[m_curCursor] + 0x50)) MenuMaterial* mat = m_cursor[m_curCursor];   // UI-06: no cursor or no texture
        sTexture* tex = *(sTexture**)((char*)mat + 0x50);
        DrawMenuBitmap(cam, mat, 0,
                       (float)(m_mouseX - m_hotspot[m_curCursor][0]),
                       (float)(m_hotspot[m_curCursor][1] + m_mouseY),
                       (float)*(int*)((char*)tex + 0x28), (float)*(int*)((char*)tex + 0x2c),
                       1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0);
    }
}

// FUNCTION: SH3 0x004ca290
bool CMenuInput::IsMouseOver(MenuItem* item)
{
    if (item->m_state != 1)
        return false;
    if (item->m_parent && item->m_parent->m_state != 1)
        return false;
    if (!item->IsKindOf(MCID_CONTROL))
        return false;
    if (!*(int*)((char*)item + 0xd8))
        return false;
    float x, y;
    item->GetAbsPos(&x, &y);
    if ((float)m_mouseX >= x && (float)m_mouseX <= x + item->m_w
        && (float)m_mouseY <= y && (float)m_mouseY >= y - item->m_h)
        return true;
    return false;
}

// FUNCTION: SH3 0x004ca350
bool CMenuInput::AcceptsInput(MenuItem* item)
{
    if (g_MenuInputCaptured_g3)
        return false;
    if (!m_modal || m_modal == item)
        return true;
    for (MenuItem* c = m_modal->m_children; c; c = (MenuItem*)c->next)
        if (item == c)
            return true;
    return false;
}

// FUNCTION: SH3 0x004ca390
bool CMenuInput::IsMouseOverActive(MenuItem* item)
{
    if (m_dragging || !IsMouseOver(item))
        return false;
    if (!m_modal || m_modal == item)
        return true;
    for (MenuItem* c = m_modal->m_children; c; c = (MenuItem*)c->next)
        if (item == c)
            return true;
    return false;
}

// FUNCTION: SH3 0x004ca3e0
void CMenuInput::SetCursor(int cursor)
{
    if (m_cursor[cursor])
        m_curCursor = cursor;
}

// FUNCTION: SH3 0x004ca400
void CMenuInput::SetModal(MenuItem* item)
{
    m_prevModal = m_modal;
    m_modal = item;
}

// FUNCTION: SH3 0x004ca420
void CMenuInput::RestoreModal()
{
    m_modal = m_prevModal;
    m_prevModal = 0;
}

// FUNCTION: SH3 0x004ca440
void CMenuInput::ClearPressed(int key)
{
    m_pressed[key] = false;
}

// FUNCTION: SH3 0x004ca450
void CMenuInput::ClearReleased(int key)
{
    m_released[key] = false;
}

// FUNCTION: SH3 0x004ca460
void CMenuInput::ClearKeys()
{
    for (unsigned int i = 0; i < sizeof(g_MenuKeys) / sizeof(g_MenuKeys[0]); i++) {
        int key = g_MenuKeys[i];
        m_pressed[key] = false;
        m_released[key] = false;
    }
}

// FUNCTION: SH3 0x004ca480
CMenuFontList::CMenuFontList()
{
    m_fonts = 0;
    m_max = 0;
    m_count = 0;
}

// FUNCTION: SH3 0x004caf00
CMenuFontList::~CMenuFontList()
{
    Free();
}

// CMenuFontList: the bitmap fonts the menu texts refer to by index (game/font.cpp's CFont);
// Alloc reserves the slots, Add loads one font by name (a font that fails to load leaves its
// slot empty but still takes the index).
//
// CMenuStrings (g_MenuStrings): the localised menu text table DATA/Menu/<language>_menu.txt,
// an ini file with a [STRINGS] section of numbered entries ("0", "1", ...) and MaxStrings.
// Menu items, commands and messages refer to texts by these numbers.  Load switches the
// language at run time: the new table must have the same number of entries, and every
// item's text pointer is remapped from the old table to the new one (RemapTexts).
// GetComment returns an entry's ini comment.
//
















































































































































// FUNCTION: SH3 0x004ca490
void CMenuFontList::Alloc(int n)
{
    m_fonts = (MenuFont**)EngAlloc(n * sizeof(MenuFont*), __FILE__, __LINE__); // @line 563
    for (int i = 0; i < n; i++)
        m_fonts[i] = 0;
    m_max = n;
}

// FUNCTION: SH3 0x004ca4e0
void CMenuFontList::Free()
{
    if (m_fonts) {
        for (int i = 0; i < m_max; i++)
            if (m_fonts[i]) delete m_fonts[i];
        EngFree(m_fonts);
        m_fonts = 0;
        m_count = 0; m_max = 0;
    }
}

// FUNCTION: SH3 0x004ca530
void CMenuFontList::Add(char* name)
{
    if (name && m_count < m_max) {
        m_fonts[m_count] = (MenuFont*)new(__FILE__, __LINE__) CFont(name); // @line 585
        if (m_fonts[m_count] && !((CFont*)m_fonts[m_count])->IsLoaded()) {
            if (m_fonts[m_count])
                delete m_fonts[m_count];
            m_fonts[m_count] = 0;
        }
        m_count++;
    }
}

// FUNCTION: SH3 0x004ca5c0
CMenuStrings::CMenuStrings()
{
    m_strings = 0;
    m_old = 0;
    m_count = 0;
}

// FUNCTION: SH3 0x004ca600
CMenuStrings::~CMenuStrings()
{
    if (m_strings)
        EngFree(m_strings);
    if (m_old)
        EngFree(m_old);
}

// FUNCTION: SH3 0x004ca640
void CMenuStrings::RemapTexts(MenuItem* item)
{
    item->RemapText(m_old);
    for (MenuItem* c = item->m_children; c; c = (MenuItem*)c->next)
        RemapTexts(c);
}





// FUNCTION: SH3 0x004ca680
void CMenuStrings::Load(int lang, MenuItem* root)
{
    char key[20];
    char file[260];
    sprintf(file, "DATA/Menu/%s_menu.txt", GetLanguageStr(lang));
    STAB_DO(if (m_strings) m_ini.m_pSections = 0) m_ini.Destroy();   // UI-48: a reload keeps the old strings alive (one text file per language change) for the holders RemapTexts does not reach
    if (m_strings)
        m_old = m_strings;
    m_strings = 0;
    m_ini.CreateIniData(file);
    int n = GetMaxStrings();
    if (!m_count)
        m_count = n;
    else if (m_count != n && WriteMessage)
        WriteMessage("Different number of items in _menu.txt files!!!");
    if (m_count) {
        m_strings = new(__FILE__, __LINE__) char*[m_count]; // @line 641
        memset(m_strings, 0, m_count * sizeof(char*));
        for (int i = 0; i < m_count; i++) {
            itoa(i, key, 10);
            m_strings[i] = m_ini.GetPrivateProfileStringPtr("STRINGS", key, "");
        }
    }
    if (m_old) {
        RemapTexts(root);
        EngFree(m_old);
    }
    m_old = 0;
}

// FUNCTION: SH3 0x004ca800
char* CMenuStrings::GetString(int i)
{
    if (m_strings && i >= 0 && i < m_count)
        return m_strings[i];
    return 0;
}

// FUNCTION: SH3 0x004ca830
char* CMenuStrings::GetComment(int i)
{
    char key[20];
    itoa(i, key, 10);
    return m_ini.GetPrivateProfileCommentPtr("STRINGS", key, "");
}

// FUNCTION: SH3 0x004ca870
int CMenuStrings::FindString(char* s)
{
    char key[16];
    char buf[260];
    if (!s)
        return -1;
    if (!*s)
        return 0;
    int n = GetMaxStrings();
    int i;
    for (i = 0; i < n; i++) {
        sprintf(key, "%d", i);
        m_ini.GetPrivateProfileStringA("STRINGS", key, "", buf, 260);
        if (!strcmp(buf, s))
            break;
    }
    if (i == n)
        return -1;
    return i;
}

// FUNCTION: SH3 0x004ca960
int CMenuStrings::GetMaxStrings()
{
    return m_ini.GetPrivateProfileIntA("STRINGS", "MaxStrings", 0);
}
