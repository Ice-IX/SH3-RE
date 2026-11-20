// SoundCmd.h -- sound command handler: hydrophone, sonar, gramophone and
// alarm sounds.
#ifndef SH3COMMANDS_SOUNDCMD_H
#define SH3COMMANDS_SOUNDCMD_H

#include "../SH3Commands.h"
#include "SoundCmd_decls.h"

class SoundCmd : public InOutCmd
{
public:
    enum { CLASS_ID = 0x55087ed7 };

    SoundCmd(sRuntimeInstance **list);   // out of line (SoundCmd.cpp), FITTED emission order
    virtual ~SoundCmd() {}
    INOUTCMD_ISKINDOF(SoundCmd)
    virtual void Reset();
    virtual void Stop();
    virtual void Update();               // inline below the runtime class, FITTED emission order
    virtual void Execute(int cmd, int p1, int p2, int p3);

    // Hydrophone sound: on while a sensor station is turning (listener in
    // the right state); sonar pings.
    bool IsStationActive(int station);
    void UpdateHydrophoneSound();
    void SonarPing();
    int ExecuteCmd(int cmd, float value);

    // Members (sizeof(SoundCmd) == 0x4C):
    sRuntimeInstance *m_listener;   // +0x44 (found in sCamera::camlist by Reset)
    bool m_hydrophoneOn;            // +0x48 hydrophone sound state sent last
};

DECLARE_INOUTCMD_CLASS(SoundCmd)

// FITTED (emission order, code unchanged): defined after the runtime class, so its IL follows
// CreateInstance and it is compiled in the end phase after it, as in sh3.exe.
inline void SoundCmd::Update() { UpdateHydrophoneSound(); }

#endif
