// VoiceCmd.h -- voice command handler (speech recognition through
// VoiceCommand.dll, push-to-talk on numpad 0).
#ifndef SH3COMMANDS_VOICECMD_H
#define SH3COMMANDS_VOICECMD_H
#include "VoiceCmd_decls.h"

class VoiceCmd : public InOutCmd, public IVoiceCommandSink
{
public:
    enum { CLASS_ID = 0x5623becf };
    // VoiceCmd.cpp
    VoiceCmd(sRuntimeInstance **list);

    virtual ~VoiceCmd();
    INOUTCMD_ISKINDOF(VoiceCmd)
    virtual void Reset();
    virtual void Stop();
    virtual void Update();
    virtual void Execute(int cmd, intptr_t p1, intptr_t p2, intptr_t p3) {}

    virtual void OnVoiceCommand(int cmd);   // IVoiceCommandSink

    void Init();

    bool           m_enabled;   // +0x48 [SETTINGS] VoiceCommand
    IVoiceCommand *m_voice;     // +0x4C
};

DECLARE_INOUTCMD_CLASS(VoiceCmd)

#endif
