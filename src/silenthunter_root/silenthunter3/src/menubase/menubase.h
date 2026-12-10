// menubase.h -- the menu item hierarchy at the root of every SH3 menu.
//
// MenuItem is a Kernel sRefTarget (so it can be found by ID and animated by Kernel
// controllers) with two small interfaces mixed in:
//   * MenuText       (+0x3c) the item's text, either direct or from the localised
//                    string table (DATA/Menu/<lang>_menu.txt), with its font;
//   * MenuMaterials  (+0x28) the item's bitmaps and their texture coordinates.
// Items form a tree through sAutoList links (children list at +0x50, parent at +0x54).
#ifndef MENUBASE_MENUBASE_H
#define MENUBASE_MENUBASE_H

#include <string.h>
#include "_pending_engine_decls.h"

// (Kernel.h supplies the inline operator new(size, file, line) / delete -> EngAlloc / EngFree.)

// Remembers the file a texture was loaded from, so that it can be reloaded when the
// device loses its surfaces (see the Tex restore callback in menubase.cpp).

// menubase.cpp defines MENUBASE_CPP: it holds MenuMoveController's code, ~MenuTexName (out of line) and
// MenuMaterials::ReleaseMat itself.  FITTED form: every other includer preprocesses to the tokens it had before,
// on the same lines (two heap-tied matches of the /Yu pages move with any change of this header's token stream).
#ifdef MENUBASE_CPP
#define MENUBASE_BODY(body) ;
#define MENUBASE_OWN(decl) decl
#else
#define MENUBASE_BODY(body) body
#define MENUBASE_OWN(decl)
#endif






// FUNCTION: SH3 0x004caf10 (see menubase.cpp)
struct MenuTexName : sRuntimeInstance {
    char* fileName;     // +0x18
    MenuTexName(sRuntimeInstance** list, const char* name) : sRuntimeInstance(list)
    {
        if (name && *name) {
            char* p = (char*)EngAlloc(strlen(name) + 1, __FILE__, __LINE__); // @line 42
            strcpy(fileName = p, name);   // FITTED: the store sits in the argument (sh3.exe stores fileName after loading name)
        } else
            fileName = 0;
    }
    virtual ~MenuTexName() MENUBASE_BODY({ if (fileName) EngFree(fileName); })
    virtual bool IsKindOf(unsigned int id) { return id == 0x0aeae487 || sRuntimeInstance::IsKindOf(id); }
};

// Kernel IDs of the menu classes (GetClassID).
enum MenuClassID {
    MCID_ITEM          = 0x400,
    MCID_CONTROL       = 0x401,
    MCID_GROUP         = 0x402,
    MCID_PAGE          = 0x403,
    MCID_MENU          = 0x404,
    MCID_STATIC_TEXT   = 0x405,
    MCID_STATIC_BMP    = 0x406,
    MCID_STAT_BMP_ARR  = 0x407,
    MCID_BUTTON        = 0x408,
    MCID_CHECK_BOX     = 0x409,
    MCID_SLIDER        = 0x40a,
    MCID_EDIT_BOX      = 0x40b,
    MCID_RADIO         = 0x40c,
    MCID_LIST_BOX      = 0x40d,
    MCID_MOVIE         = 0x40e,
    MCID_PROGRESS_BAR  = 0x40f,
    MCID_SCROLL_TEXT   = 0x410,
    MCID_HORIZ_LIST    = 0x411,
    MCID_TEXT_IMG      = 0x412,
    MCID_ANIM_SCROLL   = 0x413
};

// Notifications sent to the parent through sVirtual::Message(msg, itemID, 0).
enum MenuMessage {
    MM_SHOWN        = 0xaabb0001,
    MM_FADED_IN     = 0xaabb0002,
    MM_HIDDEN       = 0xaabb0003,
    MM_FADED_OUT    = 0xaabb0004,
    MM_SHOW_ANIM    = 0xaabb0005,
    MM_HIDE_ANIM    = 0xaabb0006,
    MM_MOVE_STARTED = 0xaabb0009,
    MM_MOVE_DONE    = 0xaabb000a,
    MM_FOCUS_LOST   = 0xaaaa0001,
    MM_FOCUS_GOT    = 0xaaaa0002
};

class MenuItem;
class CMenuInput;
class CMenuStrings;
extern CMenuInput g_MenuInput;              // 0x565560 (menumanagers.cpp)
extern CMenuStrings g_MenuStrings;          // 0x566058 (menubase.cpp)
class CFont;

// Menu bitmaps are plain Kernel materials.  (The vftable stored after `new sMaterial`,
// 0x526640, is the local copy MSVC emits for a dllimport class.)
typedef sMaterial MenuMaterial;

// ----------------------------------------------------------------- MenuText
// The item's text: either a direct string or an entry of the localised string
// table (g_MenuStrings), plus the font and format used to draw it.
class MenuText {
public:
    CFont* m_font;       // +0x04
    int m_format;           // +0x08
    char* m_text;           // +0x0c
    int m_textID;           // +0x10  index in g_MenuStrings or -1

    MenuText() : m_font(0), m_format(0), m_text(0), m_textID(-1) {}
    ~MenuText() {}
    virtual void SetTextIDEx(int id, CFont* font, int format);    // [0]
    virtual void SetTextEx(char* text, CFont* font, int format);  // [1]
    virtual void SetTextID(int id);                     // [2]
    virtual void SetText(char* text);                   // [3]
    virtual void RemapText(char** oldStrings);          // [4]  after a language change
    virtual int GetFont() { return 0; }                 // [5]
    virtual void SetFont(int font) {}                   // [6]
};

// ------------------------------------------------------------ MenuMaterials
class MenuMaterials {
public:
    int m_count;            // +0x04
    MenuMaterial** m_mats;  // +0x08
    float (*m_uv)[4];       // +0x0c
    int m_frame;            // +0x10

    MenuMaterials() { m_count = 0; m_frame = 0; m_mats = 0; m_uv = 0; }
    MenuMaterials(const MenuMaterials& src);
    ~MenuMaterials() { Free(); }
    void Alloc(int n);
    void ReleaseTextures();
    void Free(); MENUBASE_OWN(void ReleaseMat(int i);)    // drops one reference of m_mats[i]
    virtual void SetBitmap(int i, char* file, unsigned int texFlags, unsigned int texFormat,
                           unsigned int color, float u0, float v0, float u1, float v1);  // [0]
    virtual void SetUV(int i, float u0, float v0, float u1, float v1);  // [1]
};

// ----------------------------------------------------------------- MenuItem
class MenuItem : public sRefTarget, public MenuMaterials, public MenuText {
public:
    MenuItem* m_children;   // +0x50  (sAutoList chain through sAutoList::next)
    MenuItem* m_parent;     // +0x54
    float m_tint[4];        // +0x58
    float m_alpha;          // +0x68
    float m_fadeSpeed;      // +0x6c
    int m_70, m_74;         // +0x70
    float m_x, m_y, m_z;    // +0x78
    float m_w, m_h;         // +0x84
    int m_state;            // +0x8c  1 = enabled
    sController* m_anim[2]; // +0x90  show / hide animations
    float m_from[3];        // +0x98  move animation
    float m_to[3];          // +0xa4
    float m_fromW, m_toW;   // +0xb0
    float m_fromH, m_toH;   // +0xb8
    float m_moveT;          // +0xc0
    float m_moveSpeed;      // +0xc4

    MenuItem(MenuItem* parent, const char* name, unsigned int id);
    MenuItem(MenuItem& src, MenuItem* parent);  // 0x4ccab0 takes (src, parent)
    virtual ~MenuItem();

    virtual unsigned int GetClassID() { return MCID_ITEM; }
    virtual bool IsKindOf(unsigned int id) { return id == MCID_ITEM || sRefTarget::IsKindOf(id); }
    virtual void Action(float dt);                                      // +0x24
    virtual MenuItem* CloneItem(MenuItem* parent) = 0;                  // +0x2c
    virtual void Draw(void* cam);                                       // +0x30
    virtual void Show(bool show, float time, bool recurse);             // +0x34
    virtual void MoveTo(float x, float y, float w, float h, float time);   // +0x38
    virtual void GetAbsPos(float* x, float* y);                         // +0x3c
    virtual bool SetParent(MenuItem* parent, bool keepPos);             // +0x40
    virtual MenuItem* CopyTo(MenuItem* parent);                         // +0x44
    virtual void DrawFrame(void* cam, unsigned int color, int a, int b);   // +0x48
    virtual CMenuInput* GetInput() { return &g_MenuInput; }             // +0x4c
    virtual CMenuStrings* GetStrings() { return &g_MenuStrings; }       // +0x50
    virtual MenuItem* FindByID(unsigned int id, MenuItem* from, bool quiet);  // +0x54
    virtual bool HitTest(float* angle, float x, float y, float radius, bool ellipse);  // +0x58
    virtual void ResetAlpha() { m_alpha = 1.0f; }                       // +0x5c
    virtual void Refresh() {}                                           // +0x60
    virtual void Reset() { for (MenuItem* c = m_children; c; c = (MenuItem*)c->next) c->Reset(); }  // +0x64
    virtual void ReleaseTextures();                                     // +0x68

    static void SetFocus(MenuItem* item, bool moveMouse);
    void SetAnimation(int which, sKeyController* anim, float delay);
};
// (MenuMoveController is defined here for menubase.cpp too; its code is there.  The line stands for an old guard.)
// Moves an item along key frames (its target is &item->m_x).
struct MenuMoveController : sVectorController {
    int m_doneMsg;          // +0x5c
    MenuMoveController(int msg) : sVectorController(0) { m_doneMsg = msg; }
    MenuItem* Item() { return (MenuItem*)((char*)target - 0x78); }
    virtual void Action(float t);
    virtual void Stop();
};
//
// Sends a message to its target after a delay (optionally repeating).
struct MenuTimerController : sController {
    float m_period;         // +0x40
    float m_left;           // +0x44
    int m_msg;              // +0x48
    bool m_loop;            // +0x4c
    MenuTimerController(sRuntimeInstance** list, float period) : sController(list)
    {
        m_period = period;
        m_left = 0;
        m_msg = 0;
        m_loop = false;
    }
    virtual void Action(float t);
    virtual void Reset();
};

inline void SetVec3(float* v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }

extern bool g_MenuInputFree;
sVectorController* CreateMoveController(float (*keys)[4], int n, float sx, float sy, float sz, int msg);

#endif
