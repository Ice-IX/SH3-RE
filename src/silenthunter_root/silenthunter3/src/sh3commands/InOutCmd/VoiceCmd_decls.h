// VoiceCmd_decls.h -- declarations VoiceCmd.cpp needs beyond ../SH3Commands.h.
#ifndef SH3COMMANDS_VOICECMD_DECLS_H
#define SH3COMMANDS_VOICECMD_DECLS_H

#include <windows.h>
#include "../SH3Commands.h"

// ------------------------------------------------------- VoiceCommand.dll
// Receives the recognized commands.
class IVoiceCommandSink
{
public:
    IVoiceCommandSink() {}   // FITTED (emission order): no implicit ctor generated after ~VoiceCmd's first user (VoiceCmd.cpp)
    virtual void OnVoiceCommand(int cmd) = 0;
};

// Speech recognizer object created by VoiceCommand.dll's CreateObjectImp().
class IVoiceCommand
{
public:
    virtual ~IVoiceCommand() = 0;
    virtual void vf01() = 0;
    virtual void AddCommand(int cmd, const char *phrase) = 0;   // +0x08
    virtual void Start() = 0;                                   // +0x0C
    virtual void SetSink(IVoiceCommandSink *sink) = 0;          // +0x10
    virtual void Enable(bool listen) = 0;                       // +0x14
    virtual void Process() = 0;                                 // +0x18
};

typedef IVoiceCommand *(*CreateObjectImpFn)(int version);

// ------------------------------------------------------------- sh3.exe
extern CIniFile g_MainCfg;                                   // 0x544698 (SH3/Main.cpp)

#endif
