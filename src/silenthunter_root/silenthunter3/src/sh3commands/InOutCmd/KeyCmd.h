// KeyCmd.h -- keyboard command handler: key bindings read from Commands.cfg.
#ifndef SH3COMMANDS_KEYCMD_H
#define SH3COMMANDS_KEYCMD_H
#include "../SH3Commands.h"
#include "KeyCmd_decls.h"
struct KeyCommand;
class KeyCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x5622bbcd };
    KeyCmd(sRuntimeInstance **list);
    virtual ~KeyCmd();
    virtual bool IsKindOf(unsigned int classID);  // INOUTCMD_ISKINDOF(KeyCmd)
    virtual void LoadConfig(CIniFile *ini);     // reads the [Commands] key bindings
    virtual void Update();                      // polls sInput, posts bound commands
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3);
    KeyCommand *m_keys;     // +0x44 new[]'ed, MaxKeyCommandsNb entries
    int         m_nbKeys;   // +0x48
};
// One key binding (CmdN: KeyK = "0xKK,flags,...").
struct KeyCommand
{
    int            cmd;       // +0 command id + CMDF_* flags
    unsigned char  key;       // +4 sInput key index
    unsigned char  mods;      // +5 KEYMOD_*
    char          *name;      // +8 rest of the config line
    KeyCommand() { cmd = 0; mods = 0; key = 0; name = 0; }
    ~KeyCommand() { delete name; }
    void SetName(const char *s)
    {
        delete name;
        if (!s) s = "";
        else if (*s == '"') s++;
        int len = strlen(s);

        strcpy(name = new(__FILE__, __LINE__) char[len + 1], s);
        if (*name && name[len - 1] == '"')
            name[len - 1] = 0;
    }
    bool Matches(unsigned char m);  // KEYMOD_(NO)MOUSE bindings need an exact match

};
inline KeyCmd::~KeyCmd() { delete[] m_keys; }
inline bool KeyCmd::IsKindOf(unsigned int classID) { return classID == KeyCmd::CLASS_ID || classID == InOutCmd::CLASS_ID || sController::IsKindOf(classID); }
inline KeyCmd::KeyCmd(sRuntimeInstance **list) : InOutCmd(list) { m_keys = 0; m_nbKeys = 0; }
DECLARE_INOUTCMD_CLASS(KeyCmd)

#endif
