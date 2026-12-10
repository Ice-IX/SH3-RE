// Menu.h -- the menu command bindings (Menu.cpp, sh3.exe 0x4ad500-0x4ae04f), used by the menu commands
// (sh3commands/InOutCmd/MenuCmd_decls.h).  Needs menucontrols.h (MenuControl) first.
#ifndef MENU_MENU_H
#define MENU_MENU_H

class CIniFile;

#define MENU_CMD_COUNT  0x12b
#define MENU_PAGE_COUNT 0x84

struct CMenuCmdPage {
    unsigned int page;
    int param;
};

// The menu command bindings (Commands section of the menu cfg; 0x1228 bytes).
class CMenu
{
public:
    CMenu(CIniFile *ini);      // 0x4ae030
    ~CMenu();                  // 0x4ad500 (non-virtual)
    void Update();             // 0x4ad920

    void Init(CIniFile *ini);
    void SetCommandColor(int cmd, int color);
    void SetCommandsColor(int *cmds, int n, int color, int active, int activeColor);

    unsigned int m_cmdItem[MENU_CMD_COUNT];       // +0x000 menu item id of each command ("MnID")
    MenuControl *m_items[MENU_CMD_COUNT];         // +0x4ac the bound controls (found on the first Update)
    int m_goBack[MENU_CMD_COUNT];                 // +0x958 command that returns from this one ("GoBack")
    bool m_bound;                                 // +0xe04 m_items has been resolved
    CMenuCmdPage m_pages[MENU_PAGE_COUNT];        // +0xe08 page id + parameter a command opens ("Page", only commands < 0x84)
};

#endif
