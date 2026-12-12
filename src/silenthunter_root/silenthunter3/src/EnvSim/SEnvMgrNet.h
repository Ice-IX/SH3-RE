// SEnvMgrNet.h - helper types of SEnvMgr.h (EnvSim.act): the messages' stream helpers, the
// game's mission weather as EnvSim reads it and the weather state sent to the other machines.
// FITTED: the file and every name in it (split from SEnvMgr.h to keep its attested __LINE__ 341).
#ifndef ENVSIM_SENVMGRNET_H
#define ENVSIM_SENVMGRNET_H
#if _MSC_VER >= 1900   // VS2022: EnvShipList holds the real container (the mirror below is VC7.1's _Tree)
#include <map>
#endif

// Big-endian stream helpers of the messages' Serialize (out-of-line COMDATs).
class CEnvMsgStream : public CMsgStream
{
public:
    bool SerializeShort(unsigned short *v)
    {
        if (writing) {
            unsigned short x = *v;
            if (error) return false;
            if (pos + 2 > size) { error = true; return false; }
            buffer[pos] = (unsigned char)(x >> 8); buffer[pos + 1] = (unsigned char)x; pos += 2; return true;
        }
        if (error) return false;
        if (pos + 2 > size) { error = true; return false; }
        unsigned short x = *(unsigned short *)(buffer + pos);
        ((unsigned char *)v)[1] = (unsigned char)x; ((unsigned char *)v)[0] = (unsigned char)(x >> 8); pos += 2; return true;
    }
    bool SerializeByte(unsigned char *v)
    {
        if (writing) {
            unsigned char x = *v;
            if (error) return false;
            if (pos + 1 > size) { error = true; return false; }
            buffer[pos] = x; pos++; return true;
        }
        if (error) return false;
        if (pos + 1 > size) { error = true; return false; }
        *v = buffer[pos]; pos++; return true;
    }
    bool WriteInt(unsigned int v)
    {
        if (error) return false;
        if (pos + 4 > size) { error = true; return false; }
        unsigned char *p = buffer + pos;
        p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
        pos += 4; return true;
    }
    bool ReadInt(void *v)
    {
        if (error) return false;
        if (pos + 4 > size) { error = true; return false; }
        unsigned int x = *(unsigned int *)(buffer + pos);
        ((unsigned char *)v)[0] = (unsigned char)(x >> 24); ((unsigned char *)v)[1] = (unsigned char)(x >> 16);
        ((unsigned char *)v)[2] = (unsigned char)(x >> 8); ((unsigned char *)v)[3] = (unsigned char)x;
        pos += 4; return true;
    }
    void SerializeInt(int &v) { if (writing) WriteInt(v); else ReadInt(&v); }
};

// The game's weather of the mission (the scene root's +0x7E4 object, sh3.exe), as EnvSim reads it.
// The game root: sh3.exe's CGameSim (game/GameSim.h).  EnvSim holds it as an sRuntimeInstance; the cast keeps
// the plain pointer (no base adjustment), as the offset reads did.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>          // SYSTEMTIME (CGameSim::m_time)
#include "../game/GameSim.h"
#include "../SimData/SimData.h"   // CMission (CGameSim::m_mission), CUnit
#include "../game/Terrain.h"      // CTerrain (CGameSim::m_terrain), CLocation
#include "../Mission/MisUnitsConfig.h"   // CMisUnitsConfig (CGameSim::m_units)
inline CGameSim *EnvGameRoot(void *root) { return (CGameSim *)root; }

typedef float EnvVec2[2];
typedef float EnvVec3[3];
#define ENV_MISSION(f)          (EnvGameRoot(m_pRoot)->m_mission->f)   // SimData's CMission
#define ENV_OBJROOT(o)          (*(sObject **)&(o)->_unk_0xa4)         // sObject::_unk_0xa4: its hierarchy root
#define ENV_OBJCTLS(o)          ((sRuntimeInstance *)(o)->_unk_0xa0)   // sObject::_unk_0xa0: its render controllers

// The weather state the master sends with CNSEnvMgrMsg (received into SEnvMgr::m_net).
struct EnvNetWeather
{
    float m_f3d8, m_fMinWindSpeed, m_fMaxWindSpeed;     // +0x00
    int   m_nFog, m_nFogVar, m_nClouds, m_nCloudsVar, m_nPrecipitation, m_nPrecipitationVar;
    int   m_nWindHeading;           // +0x24
    float m_fWindSpeed;             // +0x28
    int   m_nWindVar, m_nWeatherHours;  // +0x2C
    float m_fWindSpeedTarget, m_fWindHeadingTarget, m_fWindSpeedNow, m_fWindHeadingNow;   // +0x34
    unsigned int m_nSeed;           // +0x44
    int   m_nTimeScale;             // +0x48 CNSEnvMgrTimeMsg
    float m_fRainTarget;            // +0x4C
    float m_vRainCam[4];            // +0x50
    float m_vRainWind[5];           // +0x60
    int   m_nCloudsChange;          // +0x74
    float m_fClouds70, m_fClouds7c; // +0x78
    int   m_nCloudsCurrent;         // +0x80
    float m_fCloudsScrollU, m_fCloudsScrollV;   // +0x84
    bool  m_bCloudsChanging;        // +0x8C
    int   m_nCloudsFrom, m_nCloudsTo;   // +0x90
    float m_fCloudsTransition, m_fCloudsWindAngle;  // +0x98
    int   m_nFogCurrent, m_nFogTarget;  // +0xA0
    float m_fFogSpeed, m_fFogBlend, m_fFogScale;    // +0xA8
    int   m_nHour, m_nMinute, m_nSecond;    // +0xB4
};

#endif
