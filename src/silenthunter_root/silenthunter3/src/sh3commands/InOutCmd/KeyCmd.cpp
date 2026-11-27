#define KERNEL_DEFER_OPERATORS  // KeyCmd.cpp -- keyboard command handler.  (FITTED: the client operators below, emission order, codegen-recipes item 109)
#define INOUTCMD_CLASS_NAME_ARG  // Reconstructed; addresses refer to the vanilla 1.4b sh3.exe.  (FITTED opt-in of SH3Commands.h: KeyCmdClass takes its name from g_KeyCmdClass)
#include "KeyCmd.h"
inline void *__cdecl operator new(unsigned int size) { return EngAlloc(size, 0, 0); } inline void *__cdecl operator new[](unsigned int size) { return EngAlloc(size, 0, 0); } inline void *__cdecl operator new(unsigned int size, char const *file, int line) { KC_Late(); return EngAlloc(size, file, line); } inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); } inline void __cdecl operator delete(void *p) { EngFree(p); } inline void __cdecl operator delete[](void *p) { EngFree(p); }  // FITTED (EngOperators.h's bodies; the scalar placement new calls KC_Late)
// Referenced by SH3Commands.cpp (g_CmdModules) to link this module.
int g_KeyCmdLink;
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 8
// FUNCTION: SH3 0x0051bca0  dynamic initializer
// FUNCTION: SH3 0x0051cf40  atexit destructor
KeyCmdClass g_KeyCmdClass("KeyCmd");  // FITTED: the name from here, its literal after the TU's (sh3.exe 0x532b14)
void KeyCmd::Execute(int, int, int, int) {}  // FITTED: out of class here (emission order)
// Runtime class (DECLARE_INOUTCMD_CLASS in KeyCmd.h):
// FUNCTION: SH3 0x00516110
// KeyCmdClass::GetClassID
// FUNCTION: SH3 0x00516120
// KeyCmdClass::IsKindOf
// FUNCTION: SH3 0x00516670
// KeyCmdClass::CreateInstance

// Inline members (KeyCmd.h):
// FUNCTION: SH3 0x00516150
// KeyCmd::Execute (empty; ICF-folded with VoiceCmd::Execute)
// FUNCTION: SH3 0x00516160
// KeyCommand::SetName
// FUNCTION: SH3 0x005161e0
// KeyCmd::IsKindOf
// FUNCTION: SH3 0x005166c0
// KeyCmd::~KeyCmd
// FUNCTION: SH3 0x00516720
// KeyCmd::`scalar deleting destructor'

// FUNCTION: SH3 0x00516210
void KeyCmd::LoadConfig(CIniFile *ini)
{
    int maxKeys = ini->GetPrivateProfileIntA("Commands", "MaxKeyCommandsNb", 0); STAB_DO(if (maxKeys < 0) maxKeys = 0)   // UI-04





    delete[] m_keys;
    m_keys = new(__FILE__, __LINE__) KeyCommand[maxKeys];
    m_nbKeys = 0;

    int nbCmds = ini->GetPrivateProfileIntA("Commands", "CommandsNb", 0);
    for (int i = 0; i < nbCmds; i++) {
        char section[32];
        sprintf(section, "Cmd%d", i);
        int cmd = CMD_ID(SH3Commands::GetCommandID(ini->GetPrivateProfileStringPtr(section, "Name", "")));
        if (!cmd)
            continue;
        if (m_nbKeys + 1 == maxKeys) {
            if (WriteMessage)
                WriteMessage("Increase <MaxKeyCommandsNb> value in Commands.cfg file!");
            return;
        }
        for (char k = 0; k < MAX_KEYS_PER_COMMAND; k++) {
            char keyName[5] = { 'K', 'e', 'y', '0' + k, 0 };
            char *p = ini->GetPrivateProfileStringPtr(section, keyName, "");
            if (!p || !*p)
                break;
            int key = 0;
            if (!sscanf(p, "0x%X", &key) || !key)
                break;
            while (*p && *p++ != ',')
                ;
            unsigned char mods = 0;
            while (*p && *p++ != ',') {
                switch (p[-1]) {
                case 'C': cmd |= CMDF_CREW; break;
                case 'R': cmd |= CMDF_REPEAT; break;
                case 'c': mods |= KEYMOD_CTRL; break;
                case 's': mods |= KEYMOD_SHIFT; break;
                case 'm': mods |= KEYMOD_MOUSE; break;
                case 'n': mods |= KEYMOD_NOMOUSE; break;
                }
            }
            STAB_DO(if (m_nbKeys >= maxKeys) { if (WriteMessage) WriteMessage("Increase <MaxKeyCommandsNb> value in Commands.cfg file!"); return; }) m_keys[m_nbKeys].cmd = cmd;   // UI-04: the bound per key
            m_keys[m_nbKeys].key = (unsigned char)key;
            m_keys[m_nbKeys].mods = mods;
            m_keys[m_nbKeys].SetName(p);
            m_nbKeys++; if (0) { KeyCmd::IsKindOf/**/(0); new KeyCmd(0); }  // FITTED: dead direct references (emission order, item 109)
        }
    }
}

// FUNCTION: SH3 0x00516510
void KeyCmd::Update()
{
    sInput *input = sInput::Input;
    int shift = input->keys[SINPUT_SHIFT] != 0.0f ? KEYMOD_SHIFT : 0;
    int ctrl = input->keys[SINPUT_CTRL] != 0.0f ? KEYMOD_CTRL : 0;
    unsigned char mods = (input->IsMouseEnabled() ? KEYMOD_MOUSE : KEYMOD_NOMOUSE) | shift | ctrl;

    for (int i = 0; i < m_nbKeys; i++) {
        KeyCommand *k = &m_keys[i]; float *keys = input->keys;  // FITTED keys local: key*4 CSE'd (shl)
        if ((keys[k->key] - SINPUT_PREV(input)[k->key]) * keys[k->key] > 0.0f) {
            // just pressed
            if (k->Matches(mods))
                SH3Commands::PostCommand(k->cmd, (k->cmd & CMDF_REPEAT) ? *(int *)&input->keys[k->key] : 0, 0, 0);
        } else if (input->keys[k->key] != 0.0f) {
            // held: repeat
            if (k->Matches(mods) && (k->cmd & CMDF_REPEAT))
                SH3Commands::PostCommand(k->cmd, *(int *)&input->keys[k->key], 0, 0);
        }
    }
} inline bool KeyCommand::Matches(unsigned char m) { if (mods & 0xF0) return mods == m; if (!((mods ^ m) & 0x0F)) return true; return false; } inline void KC_Late() {} inline void KC_L2() { KC_L3(); } inline void KC_L3() {} inline void KC_M2() { KC_M3(); } inline void KC_M3() { KC_M4(); } inline void KC_M4() {} void KC_Ref() { if (0) ((KeyCmd *)0)->KeyCmd::~KeyCmd/**/(); }  // FITTED (emission order, codegen-recipes item 109): Matches (true is the je target in KeyCmd::Update); the late chains; KC_Ref, an unreferenced dead direct reference that compiles ~KeyCmd before ??_G
