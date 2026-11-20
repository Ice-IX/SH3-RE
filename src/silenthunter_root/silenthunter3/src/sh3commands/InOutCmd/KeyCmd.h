// KeyCmd.h -- keyboard command handler: key bindings read from Commands.cfg.
#ifndef SH3COMMANDS_KEYCMD_H
#define SH3COMMANDS_KEYCMD_H
#include "../SH3Commands.h"
#include "KeyCmd_decls.h"
struct KeyCommand; inline void KC_Late(); inline void KC_L2(); inline void KC_L3(); inline void KC_M2(); inline void KC_M3(); inline void KC_M4(); void *__cdecl operator new[](unsigned int, char const *, int); void *__cdecl operator new(unsigned int, char const *, int); void __cdecl operator delete(void *); void __cdecl operator delete[](void *);  // FITTED (emission order, codegen-recipes item 109): empty late inlines defined on the last line of KeyCmd.cpp; the client operators (KERNEL_DEFER_OPERATORS) defined there
class KeyCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x5622bbcd };
    KeyCmd(sRuntimeInstance **list);            // defined after ~KeyCmd (FITTED, emission order)
    virtual ~KeyCmd();
    virtual bool IsKindOf(unsigned int classID);  // INOUTCMD_ISKINDOF(KeyCmd), defined after ~KeyCmd (FITTED)
    virtual void LoadConfig(CIniFile *ini);     // reads the [Commands] key bindings
    virtual void Update();                      // polls sInput, posts bound commands
    virtual void Execute(int cmd, int p1, int p2, int p3);  // defined after g_KeyCmdClass (FITTED)  static void operator delete(void *p) { EngFree(p); KC_L2(); }  // FITTED: the global one's body, ??_G late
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
    bool Matches(unsigned char m);  // KEYMOD_(NO)MOUSE bindings need an exact match; defined after KeyCmd::Update
                                    // (FITTED, emission order: codegen-recipes item 109)




};
inline KeyCmd::~KeyCmd() { delete[] m_keys; KC_M2(); }
inline bool KeyCmd::IsKindOf(unsigned int classID) { KC_Late(); return classID == KeyCmd::CLASS_ID || classID == InOutCmd::CLASS_ID || sController::IsKindOf(classID); }
inline KeyCmd::KeyCmd(sRuntimeInstance **list) : InOutCmd(list) { m_keys = 0; m_nbKeys = 0; KC_Late(); }
DECLARE_INOUTCMD_CLASS(KeyCmd)

#endif
