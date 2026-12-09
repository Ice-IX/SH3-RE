// MenuCmd.h -- menu command handler: interface pages, cameras views, event cam.
#ifndef SH3COMMANDS_MENUCMD_H
#define SH3COMMANDS_MENUCMD_H
#include "../SH3Commands.h"
#include "MenuCmd_decls.h"

class MenuCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x736dc21a };
    MenuCmd(sRuntimeInstance **list);   // out of line (MenuCmd.cpp): FITTED emission order





    virtual ~MenuCmd();                  // out of line (MenuCmd.cpp): FITTED emission order
    virtual bool IsKindOf(unsigned int classID);   // out of line (MenuCmd.cpp): FITTED emission order
    virtual void Reset();
    virtual void Stop();
    virtual void LoadConfig(CIniFile *ini);
    virtual void Update();               // out of line (MenuCmd.cpp, after Stop): FITTED emission order
    virtual void Execute(int cmd, int p1, int p2, int p3)
    {
        if (!(cmd & CMDF_CREW))
            HandleCommand(cmd, p1, p2);
    }

    void ClosePage();
    void ActivateEventCam();
    void DeactivateEventCam();
    void ToggleEventCam();
    void CloseEventCam();
    void OpenPage(unsigned int id);
    int HandleCommand(int cmd, int p1, int p2);

    MenuPage     *m_page;        // +0x44 current page
    MenuPage     *m_interface;   // +0x48 page 0x21000000
    CPageEventCamera *m_eventCam;    // +0x4C page 0x23000000
    int   m_curCmd;               // +0x50 command that opened the current page
    int   m_curParam;             // +0x54
    int   m_prevCmd;              // +0x58
    int   m_prevParam;            // +0x5C
    float m_fastSpeed;            // +0x60
    float m_slowSpeed;            // +0x64
};
DECLARE_INOUTCMD_CLASS(MenuCmd)

#endif
