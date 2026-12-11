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
struct EnvMissionInfo
{
    char _pad[0x275C];
    int   m_nFog;                   // +0x275C 0..3
    int   m_nFogVar;                // +0x2760
    int   m_nClouds;                // +0x2764 0..2
    int   m_nCloudsVar;             // +0x2768
    int   m_nPrecipitation;         // +0x276C
    int   m_nPrecipitationVar;      // +0x2770
    int   m_nWindHeading;           // +0x2774 degrees
    float m_fWindSpeed;             // +0x2778
    int   m_nWindVar;               // +0x277C
    int   m_nWeatherHours;          // +0x2780 the weather changes every n hours
    int   _unk_0x2784;
    int   m_nHour, m_nMinute;       // +0x2788 the mission's start time
    int   m_nYear, m_nMonth, m_nDay;    // +0x2790
};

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
inline CGameSim *EnvGameRoot(void *root) { return (CGameSim *)root; }

// Offsets into objects of other images still read by offset (its camera and ships; FITTED device)
typedef float EnvVec2[2];
typedef float EnvVec3[3];
#define ENV_AT(type, p, off)    (*(type *)((char *)(p) + (off)))
#define ENV_MISSION(f)          (ENV_AT(EnvMissionInfo *, m_pRoot, 0x7E4)->f)
#define ENV_FOAM(type, off)     ENV_AT(type, ENV_AT(char *, m_pRoot, 0x5F8), off)    // the sea foam parameters
#define ENV_OBJROOT(o)          ENV_AT(sObject *, o, 0xA0 + 4)      // sObject::_unk_0xa4: its hierarchy root
#define ENV_OBJCTLS(o)          ENV_AT(sRuntimeInstance *, o, 0xA0) // sObject::_unk_0xa0: its render controllers

// The game root's sea surface (+0x35C): slot 0 rebuilds the large waves
struct IEnvWaveSurface { virtual void Rebuild(); };

// Particles.act's "FastParticleGenerator" runtime class: slot 3 sets the particle colour
struct IEnvFastGenClass { virtual void v0(); virtual void v1(); virtual void v2(); virtual void SetColor(int a, unsigned int color, int b); };

// The game root's ship list (+0x79C): a vector of ships and a multimap (VC7.1 std::multimap
// layout) from the ship's key to its records
struct EnvShipNode
{
    EnvShipNode *m_pLeft, *m_pParent, *m_pRight;    // +0x00
    int    m_nKey;                  // +0x0C
    void  *m_pValue;                // +0x10
    char   m_nColor;                // +0x14
    bool   m_bIsNil;                // +0x15
};
struct EnvShipMap
{
    struct iterator
    {
        EnvShipNode *m_pNode;
        iterator &operator++()
        {
            if (!m_pNode->m_bIsNil) {
                EnvShipNode *p = m_pNode->m_pRight;
                if (!p->m_bIsNil) {
                    while (!p->m_pLeft->m_bIsNil)
                        p = p->m_pLeft;
                    m_pNode = p;
                } else {
                    while (!(p = m_pNode->m_pParent)->m_bIsNil && m_pNode == p->m_pRight)
                        m_pNode = p;
                    m_pNode = p;
                }
            }
            return *this;
        }
    };
    int          m_nAlloc;          // +0x00
    EnvShipNode *m_pHead;           // +0x04
    int          m_nSize;           // +0x08
    // The VC7.1 _Tree::find shape (lower_bound, then a conditional between two iterators).
    iterator end() { iterator it; it.m_pNode = m_pHead; return it; }
    EnvShipNode *Lbound(const int &key)
    {
        EnvShipNode *where = m_pHead;
        EnvShipNode *p = m_pHead->m_pParent;
        while (!p->m_bIsNil) {
            if (p->m_nKey < key)
                p = p->m_pRight;
            else {
                where = p;
                p = p->m_pLeft;
            }
        }
        return where;
    }
    iterator lower_bound(const int &key) { iterator it; it.m_pNode = Lbound(key); return it; }
    iterator find(const int &key)
    {
        iterator where = lower_bound(key);
        return where.m_pNode == end().m_pNode || key < where.m_pNode->m_nKey ? end() : where;
    }
};
struct EnvShipList
{
    char **m_pItems;                // +0x00
    int    m_nCount;                // +0x04
    int    _unk_0x08[6];
#if _MSC_VER >= 1900   // sh3.exe's CLocations (game/Locations.h) is a std::multimap<int, CLocation *> + SH3_STL_PAD
    std::multimap<int, char *> m_map; SH3_STL_PAD    // +0x20
#else
    EnvShipMap m_map;               // +0x20
#endif
};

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
