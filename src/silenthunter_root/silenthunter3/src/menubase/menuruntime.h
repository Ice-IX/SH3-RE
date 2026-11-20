// menuruntime.h -- run-time services shared by all menus.  Other projects include it
// as "../Menubase/menuruntime.h" (/I ../Menubase/); see the end of the class list.
#ifndef MENUBASE_MENURUNTIME_H
#define MENUBASE_MENURUNTIME_H
#include "menubase.h"

// Registry of menu classes: one static TMenuRuntimeClass<T> per menu class (Game.cpp
// has ~85), sorted by ID, which creates the menu object on demand.
class CMenuRuntimeClass : public sAutoList {
public:
    char m_name[64];            // +0x0c
    unsigned int m_id;          // +0x4c
    // registry list: g_MenuFirstClass_f1 / g_MenuClassCount_t8 (see the end of
    // this file; the registry functions are in menucontrols.cpp)
    CMenuRuntimeClass(unsigned int id, const char* name);
    virtual ~CMenuRuntimeClass() {}
    virtual MenuItem* Create(MenuItem* parent, const char* name) = 0;
    static CMenuRuntimeClass* Find(unsigned int id);
};
// (Create's `new` must stay on line 24: sh3.exe embeds that __LINE__.)
template <class T> class TMenuRuntimeClass : public CMenuRuntimeClass {
public:
    TMenuRuntimeClass(unsigned int id, const char* name) : CMenuRuntimeClass(id, name) {}
    virtual MenuItem* Create(MenuItem* parent, const char* name) { return new(__FILE__, __LINE__) T(parent, name ? name : m_name); } // @line 24
};

// The other run-time services, implemented in menumanagers.cpp:
//   CMenuInput     mouse cursor, mouse buttons and keyboard state as seen by the menus;
//   CMenuFontList  the fonts used by menu texts;
//   CMenuStrings   the localised DATA/Menu/<lang>_menu.txt string table.

#define MENU_MAX_CURSORS 16

// Event flags in CMenuInput::m_events.
enum MenuInputEvent {
    MIE_LCLICK   = 0x01,
    MIE_RCLICK   = 0x02,
    MIE_LRELEASE = 0x08,
    MIE_RRELEASE = 0x10
};

// Virtual-key -> sInput key state index.
struct MenuKeyMap {
    int input;
    int unused;
};

extern int g_MenuKeys[];        // the virtual keys the menus look at
extern int g_MenuKeyCount;

class CMenuInput {
public:
    bool m_pressed[256];                // +0x000  went down this frame (with auto-repeat)
    bool m_released[256];               // +0x100  went up this frame
    float m_prev[256];                  // +0x200  key state last frame
    float m_repeat[256];                // +0x600  auto-repeat countdown
    MenuMaterial* m_cursor[MENU_MAX_CURSORS];   // +0xa00
    int m_hotspot[MENU_MAX_CURSORS][2]; // +0xa40
    int m_curCursor;                    // +0xac0
    int m_mouseX, m_mouseY;             // +0xac4
    bool m_lButton;                     // +0xacc
    bool m_rButton;                     // +0xacd
    bool m_dragging;                    // +0xace
    int m_dragX, m_dragY;               // +0xad0
    int m_pressX, m_pressY;             // +0xad8
    unsigned int m_events;              // +0xae0
    MenuItem* m_modal;                  // +0xae4
    MenuItem* m_prevModal;              // +0xae8
    float m_pressTime;                  // +0xaec
    int m_af0, m_af4;                   // +0xaf0
    bool HasEvent(int bit) { return (m_events >> bit) & 1; }   // bit n of m_events
    bool IsDragging() { return m_dragging; }    // read only through this accessor in the pages' OnDrag (/Yu order)
    // (state shared by all CMenuInput users: the g_MenuInput* globals at the end)

    __declspec(noinline) CMenuInput();   // never inlined into g_MenuInput's initializer
    __declspec(noinline) ~CMenuInput();

    void Init();
    void ReleaseCursors();
    bool ShowMenuCursor(int show);
    bool IsSystemCursorVisible();
    bool ShowSystemCursor(bool show);
    void StartLeftClick();
    void UpdateMouse();
    void DrawCursor(sCamera* cam);
    bool IsMouseOver(MenuItem* item);
    bool AcceptsInput(MenuItem* item);
    bool IsMouseOverActive(MenuItem* item);
    void SetCursor(int cursor);
    void SetModal(MenuItem* item);
    void RestoreModal();
    void ClearPressed(int key);
    void ClearReleased(int key);
    void ClearKeys();
    void Lock();
    void LoadCursors();
    void Update(float dt);
};

// A bitmap font (font.cpp, outside this library).
class MenuFont {
public:
    MenuFont(char* name);
    virtual ~MenuFont();
    bool Load();
    char _f4[0x390 - 4];
    sMaterial* m_material;      // +0x390  the font bitmap
private:
    char _f394[0x13a4 - 0x394];
};

// Draws one bitmap of a material (menucontrols.cpp).
void DrawMenuBitmap(sCamera* cam, sMaterial* mat, unsigned int mode, float x, float y, float w, float h,
                    float r, float g, float b, float a, float animLen, float animTime, float* uv, float angle);

class CMenuFontList {
public:
    int m_max;          // +0
    int m_count;        // +4
    MenuFont** m_fonts; // +8

    CMenuFontList();
    ~CMenuFontList();
    void Alloc(int n);
    void Free();
    void Add(char* name);
    MenuFont* GetFont(int i) { return i < m_max ? m_fonts[i] : 0; }
    // Index of the font whose bitmap was loaded from `file`, or -1.  (The texture is a
    // ref-counted runtime instance; its file name is sRefTarget::name at +0x1c.)
    int FindFont(const char* file)
    {
        for (int i = 0; i < m_max; i++) {
            MenuFont* f = m_fonts[i];
            if (f && f->m_material && f->m_material->textures[0]) {
                char* name = ((sRefTarget*)f->m_material->textures[0])->name;
                if (name && !strcmpi(file, name))
                    return i;
            }
        }
        return -1;
    }
};

class CMenuStrings {
public:
    CIniFile m_ini;         // +0x004
    char** m_strings;       // +0x130
    char** m_old;           // +0x134
    int m_count;            // +0x138

    CMenuStrings();
    virtual char* GetString(int i);
    virtual char* GetComment(int i);
    virtual int FindString(char* s);
    virtual int GetMaxStrings();
    ~CMenuStrings();
    void RemapTexts(MenuItem* item);
    void Load(int lang, MenuItem* root);
};

// ---- globals.  Names carry a short suffix where needed: cl lays a TU's .bss/.data out
// in symbol-hash order, and these names reproduce sh3.exe's layout (sh3_hashchain.py).
// menumanagers.cpp, .bss 0x564d38-0x566194:
extern bool g_MenuInputLocked;              // 0x564d38  input frozen until the next Update
extern MenuKeyMap g_MenuKeyMap[256];        // 0x564d40
extern bool g_MenuOverControl_v4;           // 0x565540  a control is under the mouse
extern bool g_MenuShowCursor_i4;            // 0x565541
extern bool g_MenuInputCaptured_g3;         // 0x565542
extern void (*g_MenuPrevTexRestore_g1)(sTexture* tex, int arg);   // 0x56554c
extern bool g_MenuShowFrames_z0;            // 0x565550  draw a frame around every item
extern MenuItem* g_MenuFocus_p3;            // 0x565554  item with the keyboard focus
extern MenuItem* g_MenuHover_m5;            // 0x565558  item under the mouse
extern CMenuInput g_MenuInput;              // 0x565560
extern CMenuStrings g_MenuStrings;          // 0x566058  (menubase.cpp)
// A menu string by id.  The /Yu page originals emit the functions that read menu strings after ??_G,
// i.e. through a PCH inline like this one (PageUboat.cpp has the same helper as MenuString).
inline char* MenuStr(int id) { return g_MenuStrings.GetString(id); }
// menucontrols.cpp, .bss 0x566194-0x5661ac and .data 0x53d238-0x53d250:
extern int g_MenuLastNavKey;                // 0x566194
extern sVirtual* g_MenuEventSink;           // 0x566198  receives MenuGroup::PostEvent()
extern float g_MenuTipTimer_g9;             // 0x56619c
extern class MenuControl* g_MenuTipControl_z5;   // 0x5661a0  control whose tool tip is shown
extern CMenuRuntimeClass* g_MenuFirstClass_f1;  // 0x5661a4
extern int g_MenuClassCount_t8;             // 0x5661a8
extern int g_MenuScrollSpeed;               // 0x53d24c  pixels per second

#endif
