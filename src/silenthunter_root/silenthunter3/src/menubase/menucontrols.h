// menucontrols.h -- the concrete menu items: focusable controls, groups/pages and
// the standard widgets (static text/bitmap, buttons, check boxes, radio buttons,
// sliders, edit boxes, list boxes, scrolling text).
#ifndef MENUBASE_MENUCONTROLS_H
#define MENUBASE_MENUCONTROLS_H
#include "menuruntime.h"
#define MENU_NEW new(__FILE__, __LINE__)
// ---- provided by menubase.cpp (provisional declarations, see report) ----
// focus: the static MenuItem::SetFocus(MenuItem* item, bool moveMouse), 0x4cb730 (menubase.h)
extern const char g_MenuTypeNames[][16];            // "Menu item", "Menu focus itm", ...
inline CFont* FontOf(MenuItem* item) { return item->m_font; }   // the item's font (game/font.h, through menuruntime.h)

// A text label attached to a control (at MenuControl+0xec).  When it has
// items to its left/right, those are resized around the text.
struct MenuLabel {
    char* text;         // +0x00
    unsigned char flags;// +0x04
    MenuItem* left;     // +0x08
    MenuItem* right;    // +0x0c
    int strIndex;       // +0x10
    float GetWidth(); float GetTipAlpha();
    void Place(float x, float y);       // shown owner: g_MenuTipControl_z5

    MenuLabel()
    {
        text = 0;
        right = 0;
        left = 0;
        flags = 3;
        g_MenuTipControl_z5 = 0;
        strIndex = -1;
    }
    MenuLabel(const MenuLabel& src)
    {
        text = src.text;
        right = 0;
        left = 0;
        flags = src.flags;
        g_MenuTipControl_z5 = 0;
        strIndex = src.strIndex;
    }
    void Layout();
};
// A focusable item ("Menu focus itm"): keyboard navigation to its neighbours.
class MenuControl : public MenuItem {
public:


    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuControl(*this, parent); }
    unsigned int m_nav[4];  // +0xc8  left, right, up, down neighbour IDs
    int m_focusable;        // +0xd8
    int m_sounds[4];        // +0xdc  per-state sound IDs
    MenuLabel m_label;      // +0xec
    // (last navigation key: g_MenuLastNavKey, menuruntime.h)
    MenuControl(MenuItem* parent, const char* name, unsigned int id);
    MenuControl(MenuControl& src, MenuItem* parent);
    virtual ~MenuControl() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void RemapText(char** from);
    virtual void SetNavigation(unsigned int left, unsigned int right, unsigned int up, unsigned int down);
    virtual void SetLabelString(int idx);
    virtual void SetLabelText(char* text, bool layout);
    virtual void SetLabelItems(MenuItem* left, MenuItem* right);
    virtual void SetLabelFlags(unsigned char flags);
    virtual void SetSounds(int a, int b, int c, int d);
    virtual int GetSound(int i);
    void Navigate();
    void SetBitmapChecked(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                          unsigned int color, float u0, float v0, float u1, float v1);
    unsigned int GetNavTarget(int key, MenuControl* c);
};
inline void MenuControl::SetLabelText(char* text, bool layout)
{
    m_label.strIndex = -1;
    m_label.text = text;
    if (layout)
        m_label.Layout();
}
inline void MenuControl::SetLabelString(int idx)
{
    m_label.strIndex = idx;
    m_label.text = g_MenuStrings.GetString(idx);
    m_label.Layout();
}
// A container of items with optional scrolling of its contents (0x402).
struct MenuScroll {
    int mode;           // 0 idle, 1 opening, 2 open, 3 closing
    float range;
    float origin;
    float pos;
    MenuScroll() { mode = 0; pos = 0; origin = 0; range = 0; }
};
class MenuGroup : public MenuItem {
public:
    MenuGroup(MenuItem* parent, const char* name, unsigned int id);

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuGroup(*this, parent); }
    unsigned int m_defaultFocus;    // +0xc8
    MenuScroll m_scroll[2];         // +0xcc  horizontal, vertical
    // (PostEvent() receiver: g_MenuEventSink, menuruntime.h)
    MenuGroup(MenuGroup& src, MenuItem* parent);
    virtual ~MenuGroup() {}
    virtual unsigned int GetClassID() { return MCID_GROUP; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_GROUP || id == MCID_ITEM || sRefTarget::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t a, uintptr_t b);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void SaveScrollOrigin();
    virtual int PostEvent(int type, int code, unsigned int id);
    virtual void OnOpen() {}
    virtual void OnClose();         // empty; out of line (game pages call it: ICF 0x4c4d80)
    void Close();
    bool IsFocusInside();
    bool IsMouseInside();
    void UpdateScroll(float dt);
};
// A full menu page (0x403).
class MenuPage : public MenuGroup {
public:
    MenuPage(MenuItem* parent, const char* name, unsigned int id);

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuPage(*this, parent); }
    unsigned int m_prevPage;    // +0xec
    unsigned int m_escPage;     // +0xf0
    float m_delay;              // +0xf4
    bool m_closeOnFadeOut;      // +0xf8
    void* m_data;               // +0xfc
    unsigned int m_flags;       // +0x100
    bool m_warnings;            // +0x104 menu ini "Warnings" (Game.cpp: a page of no known class warns when set)
    MenuPage(MenuPage& src, MenuItem* parent);
    virtual ~MenuPage();
    virtual unsigned int GetClassID() { return MCID_PAGE; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_PAGE || id == MCID_GROUP || id == MCID_ITEM || sRefTarget::IsKindOf(id); }
    virtual void Action(float dt);
    virtual void ResetAlpha();
    virtual void Refresh();
    virtual void OnOpen();
    virtual void Back();
    void Open(unsigned int prevPage, float delay);
    bool IsActive();
};
class MenuStaticBmp : public MenuItem {
public:
    virtual ~MenuStaticBmp() {}     // explicit: its ??_G (0x449cf0) re-stores the vptrs

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuStaticBmp(*this, parent); }
    float m_scale;      // +0xc8
    float m_animTime;   // +0xcc
    float m_animLen;    // +0xd0
    MenuStaticBmp(MenuItem* parent, const char* name, unsigned int id);
    MenuStaticBmp(MenuStaticBmp& src, MenuItem* parent);
    virtual unsigned int GetClassID() { return MCID_STATIC_BMP; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_STATIC_BMP || id == MCID_ITEM || sRefTarget::IsKindOf(id); }
    virtual void Action(float dt);
    virtual void Draw(void* cam);
};
// A focusable multi-frame bitmap (0x407): toggles/cycles its frame on click
// or hot key, can be dragged, and can draw a partial "bar" frame.
class MenuStatBmpArray : public MenuControl {
public:

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuStatBmpArray(*this, parent); }
    int m_current;                      // +0x100
    bool m_anyFocus; int m_hotKey;      // +0x104  hot key (also works without focus)
    bool m_draggable, m_noCycle;        // +0x10c
    int m_group;                        // +0x110  exclusive group
    float m_dragX, m_dragY; bool m_dragMoves;   // +0x114
    float m_barFill; int m_barFrame;    // +0x120  partial "bar" frame
    float m_angle;                      // +0x128  rotation (DrawMenuBitmap mode 5)
    bool m_barVertical, m_wheel;        // +0x12c
    MenuStatBmpArray(MenuItem* parent, const char* name, unsigned int id, int frames, bool draggable,
                     int focusable, int hotKey, bool anyFocus, bool noCycle, int group, float barFill,
                     int barFrame, bool barVertical, bool wheel);
    MenuStatBmpArray(MenuStatBmpArray& src, MenuItem* parent);
    virtual ~MenuStatBmpArray();        // menucontrols.cpp (inlined into ??_G 0x4d4c40)
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    void SetDragMoves(bool b);
};
class MenuStaticText : public MenuItem {
public:
    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuStaticText(*this, parent); }
    MenuStaticText(MenuItem* parent, const char* name, unsigned int id);
    MenuStaticText(MenuStaticText& src, MenuItem* parent) : MenuItem(src, parent) {}
    virtual ~MenuStaticText() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Draw(void* cam);
    virtual int GetFont();
    virtual void SetFont(int color);
};
// A multi-line text with scroll arrows and a scroll bar (0x410).
class MenuScrollText : public MenuControl {
public:
    void SetArrowBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                        float u0, float v0, float u1, float v1);
    void SetBarBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                      float u0, float v0, float u1, float v1);
    void SetBarBitmaps(char* file, unsigned int texFlags, unsigned int texFormat);

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuScrollText(*this, parent); }
    MenuMaterial** m_arrowMats;     // +0x100  = m_mats
    MenuMaterial** m_barMats;       // +0x104  = m_mats + 4
    int m_lineSpacing;              // +0x108
    float (*m_arrowUV)[4];          // +0x10c  = m_uv
    float (*m_barUV)[4];            // +0x110  = m_uv + 4
    bool m_autoScroll;              // +0x114  auto-scroll (a line every 2 s, back to the top after 5; no arrows)
    float m_autoScrollTimer;        // +0x118  auto-scroll timer
    int m_autoScrollSteps;          // +0x11c  auto-scroll steps since the top
    int m_firstLine;                // +0x120
    bool m_noArrows;                // +0x124  no scroll arrows
    int m_numLines;                 // +0x128
    int m_textLine;                 // +0x12c
    bool m_upPressed;               // +0x130  up arrow held
    bool m_downPressed;             // +0x131  down arrow held
    float m_openTime;               // +0x134  opening animation time
    float m_openLen;                // +0x138  opening animation length (0: none)
    MenuScrollText(MenuItem* parent, const char* name, unsigned int id);
    virtual ~MenuScrollText() {}
    MenuScrollText(MenuScrollText& src, MenuItem* parent);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void Refresh();
    virtual void SetText(char* text);
};
class MenuButton : public MenuControl {
public:
    void Press();   // presses this button, releasing the group's others
    void SetPartBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat, float u0, float v0, float u1, float v1);  // ICF 0x4d1820

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuButton(*this, parent); }
    int m_stateFrame[4];    // +0x100
    int m_stateFrame2[4];   // +0x110
    int m_unused_120;       // +0x120 no access in menubase, Menu or the pages
    int m_hotKey;           // +0x124  key (g_MenuInput) that presses the button while it has the focus (0: none)
    int m_unused_128, m_unused_12c, m_unused_130, m_unused_134;   // +0x128 no reads anywhere (CMenuCtlFactory clears +0x128)
    int m_fixedFrame;       // +0x138  bitmap frame drawn (-1: by m_focusable)
    MenuButton(MenuItem* parent, const char* name, unsigned int id, int focusable, int p5, int drawMode);
    virtual ~MenuButton() {}
    MenuButton(MenuButton& src, MenuItem* parent);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
};
class MenuCheckBox : public MenuControl {
public:
    void SetTextIDEx2(int id, CFont* font, int format, int a, int b);
    void SetStateBitmap(int state, bool checked, char* file, unsigned int texFlags, unsigned int texFormat,
                        float u0, float v0, float u1, float v1);
    void SetCheck(bool checked, int a, int b);

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuCheckBox(*this, parent); }
    bool m_checked;         // +0x100
    int m_textPosFlags;     // +0x104 menu ini "TextPosFlags": 0 the box right of the text, else left (Draw)
    int m_checkBoxWidth;    // +0x108 menu ini "CheckBoxWidth": the box's width (0: the whole control is the bitmap)
    int m_frameA[4];        // +0x10c
    int m_frameB[4];        // +0x11c
    int m_unused_12c;       // +0x12c no access in menubase, Menu or the pages
    int m_checkGroup;       // +0x130  checking one box unchecks the others of its group
    bool m_rightClickMsg;   // +0x134 a right click (key 6) over it sends 0xaaaa0023 to the parent
    MenuCheckBox(MenuItem* parent, const char* name, unsigned int id, int focusable, bool checked,
                 int drawMode, int p7, bool p8);
    MenuCheckBox(MenuCheckBox& src, MenuItem* parent);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
};
class MenuRadio : public MenuCheckBox {
public:
    void Check(); void UncheckGroup();
    MenuRadio(MenuRadio& src, MenuItem* parent) : MenuCheckBox(src, parent) { m_group = src.m_group; m_resetOnUnfocus = src.m_resetOnUnfocus; }

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuRadio(*this, parent); }
    int m_group;            // +0x138
    int m_resetOnUnfocus;   // +0x13c Action drops a highlighted (2) radio back to 1 when it loses the focus
    MenuRadio(MenuItem* parent, const char* name, unsigned int id, int focusable, bool checked,
              int group, int drawMode, int p8);
    virtual ~MenuRadio() {}

    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
};
class MenuSlider : public MenuControl {
public:
    void SetKnobBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                       float u0, float v0, float u1, float v1);
    void SetBarBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                      float u0, float v0, float u1, float v1);

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuSlider(*this, parent); }
    int m_value;            // +0x100  position (0..m_max; sent to the parent as message 0xaaaa0006)
    int m_max;              // +0x104
    bool m_vertical;        // +0x108
    float m_knobX;          // +0x10c  knob x (screen)
    float m_knobY;          // +0x110  knob y (screen)
    MenuMaterial** m_knobMats;  // +0x114 = m_mats
    MenuMaterial** m_barMats;   // +0x118 = m_mats + 4
    float (*m_knobUV)[4];       // +0x11c = m_uv
    float (*m_barUV)[4];        // +0x120 = m_uv + 4
    MenuSlider(MenuItem* parent, const char* name, unsigned int id, int focusable, int p5, int p6, bool p7);
    virtual ~MenuSlider() {}
    MenuSlider(MenuSlider& src, MenuItem* parent);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
};
class MenuEditBox : public MenuControl {
public:

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuEditBox(*this, parent); }
    intptr_t m_charset;     // +0x100  the characters accepted (a char*; 0: any)
    bool m_editing;         // +0x104
    int m_maxLen;           // +0x108
    int m_cursor;           // +0x10c
    bool m_unused_110;      // +0x110 the constructor's p7, copied by the copy constructor, cleared by four pages
                            //        (CaptainLog, CareerMain, SaveInGame, SetPlayerName); nothing reads it
    bool m_password;        // +0x111  drawn as '*'
    int m_ownsBuffer;       // +0x114
    MenuEditBox(MenuItem* parent, const char* name, unsigned int id, int focusable, int maxLen, intptr_t p6, bool p7);
    MenuEditBox(MenuEditBox& src, MenuItem* parent);
    virtual ~MenuEditBox();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void Refresh();
    virtual void SetTextIDEx(int id, CFont* font, int format);
    virtual void SetTextEx(char* text, CFont* font, int format);
    virtual void SetTextID(int id);
    virtual void SetText(char* text);
    virtual void SetBuffer(char* buffer, int maxLen);
    virtual void SetMaxLength(int maxLen);
    void SetPartBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                       float u0, float v0, float u1, float v1);
};
class MenuListBox : public MenuControl {
public:
    void SetBackBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat);
    void SetItemBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat);
    void SetScrollBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat);
    void SelectItem(char* text);
    void SetType(int type, int itemLen);
    char* GetItem(int i) { return m_items && m_items[i] ? m_items[i] : ""; }  // never inlined by the game: 0x4529c0

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuListBox(*this, parent); }
    MenuMaterial** m_mats0;     // +0x100
    MenuMaterial** m_mats1;     // +0x104
    MenuMaterial** m_mats2;     // +0x108
    char** m_items;             // +0x10c
    int m_sel;                  // +0x110
    int m_prevSel;              // +0x114  selection before the last step (Refresh restores it)
    int m_maxItems;             // +0x118
    int m_visible;              // +0x11c
    int m_top;                  // +0x120
    int m_numItems;             // +0x124
    unsigned int m_scrambleState; int m_unused_12c, m_unused_130, m_clickX, m_clickY;  // +0x128 (m_scrambleState: text scramble state; +0x12c / +0x130 cleared and copied only; m_clickX / Y: mouse position of the click on an item)
    int m_border, m_spacing; float m_animTime, m_animLen;   // +0x13c
    int m_type;                 // +0x14c  0 pointers, 1 fixed buffers, 2 allocated copies
    int m_itemLen;              // +0x150
    float m_holdTime;           // +0x154 mouse-button hold time
    bool m_rightClickMsg;       // +0x158 a right click (key 6) on an item sends 0xaaaa0023 with the selection
    bool m_prevPressed;         // +0x159  up / left arrow held
    bool m_nextPressed;         // +0x15a  down / right arrow held
    MenuListBox(MenuItem* parent, const char* name, unsigned int id, int focusable, int maxItems,
                int visible, int type, int itemLen, bool p9);
    MenuListBox(MenuListBox& src, MenuItem* parent);
    virtual ~MenuListBox();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void Refresh();
    virtual void RemapText(char** from);
    virtual void SetItemID(int strID, int idx);
    virtual void SetItem(char* text, int idx);
    virtual void InsertItemID(int strID, int pos);
    virtual void InsertItem(char* text, int pos);
    virtual int AddItemID(int strID);
    virtual int AddItem(char* text);
    virtual void RemoveItem(int idx);
    virtual void Clear();
    virtual void Grow(int n);
    virtual void SetSelection(int idx);
};
class MenuHorizListBox : public MenuListBox {
public:

    virtual MenuItem* CloneItem(MenuItem* parent) { return MENU_NEW MenuHorizListBox(*this, parent); }
    int m_arrowMode;        // +0x15c the left / right arrows: 0 none, 1 always, 2 when focused
    bool m_wrap;            // +0x160  the arrows wrap around
    int m_arrowWidth;       // +0x164 the arrows' width (0: their texture's width)
    MenuHorizListBox(MenuItem* parent, const char* name, unsigned int id, int focusable, int maxItems,
                     int type, int itemLen);
    virtual ~MenuHorizListBox() {} virtual void Refresh();     // the empty `ret` ICF-folded at 0x4c4d80
    MenuHorizListBox(MenuHorizListBox& src, MenuItem* parent);
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    virtual void SetSelection(int idx);
};
void LinkMenuItemsV(int count, bool wrap, ...);
void UpdateMenuTooltip(float dt, MenuControl* focus, float x, float y);
void LinkMenuItemsH(int count, bool wrap, ...);
void DrawMenuBitmap(sCamera* cam, sMaterial* mat, unsigned int mode, float x, float y, float w, float h,
                    float r, float g, float b, float a, float animLen, float animTime, float* uv, float angle);

// MenuGroup::Action and MenuPage::Action are out of line (menucontrols.cpp, 0x4d6350/0x4d6460):
// the original pages emit MenuGroup's vtable without their own copies.
#endif