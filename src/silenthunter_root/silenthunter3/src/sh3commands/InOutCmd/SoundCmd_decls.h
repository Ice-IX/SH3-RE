// SoundCmd_decls.h -- engine / sh3.exe-side declarations used by SoundCmd.cpp.
// Only the members observed from sh3commands are declared; names are
// reconstructed.  Addresses are those of vanilla 1.4b.
#ifndef SH3COMMANDS_SOUNDCMD_DECLS_H
#define SH3COMMANDS_SOUNDCMD_DECLS_H

#include "../_pending_engine_decls.h"

// ============================================================== Kernel.dll
// sCamera (and its camera list, data import ?camlist@sCamera@@2PAU1@A) come
// from Kernel.h.

// ================================================================ sh3.exe
// The game: +0xD0 is the sound manager, driven through sVirtual::Message().
class CGame
{
public:
    char      _pad_0x00[0xD0];
    sVirtual *m_sound;                  // +0xD0
};
extern CGame *g_pGame;                  // 0x5449b0

// Sound manager messages (sVirtual::Message ids).
enum
{
    SNDMSG_DIVE_ALARM        = 100,
    SNDMSG_GRAMOPHONE_TOGGLE = 0x66,
    SNDMSG_GRAMOPHONE_PLAY   = 0x68,
    SNDMSG_GRAMOPHONE_STOP   = 0x69,
    SNDMSG_GRAMOPHONE_NEXT   = 0x6A,
    SNDMSG_GRAMOPHONE_PREV   = 0x6B,
    SNDMSG_GET_CHANNEL       = 0x6C,    // returns an sVirtual* (sound channel)
    SNDMSG_HYDROPHONE_OFF    = 0x6D,
    SNDMSG_HYDROPHONE_VOLUME = 0x6E,
};

// Hydrophone / sonar station of the player's submarine.
class CGunTargeting   // Mission MisUnitsConfig.h (the hydrophone commands drive it)
{
public:
    char  _pad_0x00[0x2C];
    float m_volume;                     // +0x2C

    bool IsActive();                    // 0x4bbd80
    void SetActive(bool active);        // 0x4bbd90
    void Order(float speed);            // 0x4bbe40 (MisUnits.cpp's name; the hydrophone turn rate)
    void SetElevate(float speed);       // 0x4bbe70
    int IsReloaded();                   // 0x4bc000 (MisUnits.cpp's name and type; returns 0 / 1 in eax, the callers test the low byte)
};

struct sSensorStation
{
    char  _pad_0x00[0x3C];
    bool  m_enabled;                    // +0x3C
    char  _pad_0x3d[0x77];
    float m_bearing;                    // +0xB4
    float m_targetBearing;              // +0xB8
};

struct sSensorStations
{
    char            _pad_0x000[0x4A0];
    sSensorStation *m_stations[2];      // +0x4A0
};

struct CSubTargeting
{
public:
    char         _pad_0x00[0x20];
    CGunTargeting *m_hydrophone;        // +0x20

    void *GetSelectionB();                  // 0x4b4110
};
extern CSubTargeting *g_pSubWeapon;       // 0x5546c4

struct sDepthInfo
{
    char  _pad_0x00[0x80];
    float m_alarmDepthRate;             // +0x80
};

struct sUnitContact
{
    char         _pad_0x000[0x114];
    sDepthInfo **m_depthInfo;           // +0x114
};
extern sUnitContact *g_pOwnContact;     // 0x554698

#endif
