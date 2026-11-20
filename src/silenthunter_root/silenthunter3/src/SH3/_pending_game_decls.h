// _pending_game_decls.h -- declarations Game.cpp needs from other sh3.exe libraries whose
// headers do not build on Kernel.h yet (menubase, sh3commands) or do not exist yet.
// Every name must decorate exactly like the owning library's definition.
#pragma once

#include "../Kernel/Kernel.h"

// ---------------------------------------------------------------- sh3commands (SH3Commands.cpp)
class SH3Commands {
public: static SH3Commands* s_pSH3Commands;                 // 0x6307b8 (Mission and the pages read it as the game UI)
    static unsigned short PopContext();                     // 0x50f660
    static bool IsContextActive(const char* name);          // 0x50f690
    static bool PostCommand(int cmd, int p1, int p2, int p3);  // 0x50f780
    static void SetLanguage(int language);                  // 0x50f850
    static void NotifyContextChanged(unsigned short ctx);   // 0x50f630
    static const char* GetCommandName(int cmd); static int GetCommandID(const char* name);             // 0x50f2f0, GetCommandID 0x50f1c0
    SH3Commands(sRuntimeInstance **list); char _d[0x6dc];  // ctor 0x50fa50 (CGame::m_panel), sizeof(SH3Commands)
};
unsigned short EnterContext(const char* name);              // 0x50fa30

// ---------------------------------------------------------------- menubase
// From the menubase library's headers (found through /I ../Menubase/, which gives the
// original __FILE__ spelling "../Menubase/menuruntime.h").
#include "menuruntime.h"
#include "menucontrols.h"

// Menu notification ids.  The original enumerator names are known from the strings of
// TraceMenuMessage (#name); menubase.h calls them MM_*.  A control sends them to its parent
// chain as Message(code, controlID, value): the pages' Message functions switch on them
// (BUTTON_RELEASED = a click, BUTTON_CHECKED = a check box toggled with value = new state,
// LISTBOX_CURRENT_SELECTION_CHANGED with value = the new row, ...).  The 0xaabb00xx codes report
// fades / animations / moves of an item.  Codes the game itself defines (0xaaaa0019 / 0xaaaa0022
// key events, 0xaaaa001c, 0xaaaa001d, 0xaaaa10xx for the layout page) are not in this list.
// (sh3.exe.)
enum MenuNotification {
    FOCUS_LOST = 0xaaaa0001, FOCUS_RECEIVED, BUTTON_PRESSED, BUTTON_RELEASED, BUTTON_CHECKED,
    SLIDER_UPDATE, RADIOBUTTON_CHECKED, EDITBOX_BEGINEDIT, EDITBOX_ENDEDIT, EDITBOX_CANCELEDIT,
    LISTBOX_ENTERING_SELECTION_CYCLE, LISTBOX_SELECTION_VALIDATED, LISTBOX_SELECTION_CANCELED,
    LISTBOX_CURRENT_SELECTION_CHANGED,
    TRIGGER_SELECT = 0xaaaa0011, TRIGGER_CANCEL,
    TRIGGER_KEY_UP = 0xaaaa0015, TRIGGER_KEY_DOWN,
    START_FADE_IN = 0xaabb0001, END_FADE_IN, START_FADE_OUT, END_FADE_OUT,
    START_IN_ANIMATION_CONTROL, START_OUT_ANIMATION_CONTROL, END_ANIMATION_CONTROL,
    START_TRANSLATION = 0xaabb0009, END_TRANSLATION
};

// ---------------------------------------------------------------- game objects (other TUs)
// Found by ID in the game's object tree; only the methods called here are known.
struct CGameObj40000000 {           // id 0x40000000
    int Method40c4b0();             // 0x40c4b0
    int Method40abb0();             // 0x40abb0
    void Method40ab90();            // 0x40ab90
};
struct CGameObj01000000 {           // id 0x01000000
    int Method411190();             // 0x411190
};
struct CGameObj67000000 {           // id 0x67000000
    void Method41baa0();            // 0x41baa0
};
struct CGame100 {                   // CGame::m_100
    void Method42ef40(int a, int b);    // 0x42ef40
};
