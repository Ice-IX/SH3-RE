// SEnvMgr.h - the environment manager (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\SEnvMgr.h").  EngAlloc line 341
// (EnvSimClass::CreateInstance) is attested: keep it in place.
//
// FITTED: the class names SEnvMgr (the manager, a MessageNet object) and EnvSim (its render
// controller, exported as "EnvSim"), EnvDate, and every member name.  The message names
// CNSEnvMgrMsg/CNSEnvMgrTimeMsg/CNSEnvMgrDateTimeMsg are attested (GetName strings).
#ifndef ENVSIM_SENVMGR_H
#define ENVSIM_SENVMGR_H
#include "EnvSim.h"
#include "Fog.h"
#include "Clouds.h"
#include "EnvColors.h"
#include "Flash.h"
#include "GlobalWind.h"
#include "Moon.h"
#include "Rain.h"
#include "Sky.h"
#include "Sun.h"
#include "IMessageNet.h"          // via /I ../MessageNet/: __FILE__ "../MessageNet/IMessageNet.h"

#define ENVSIM_CLASSID          0x31E14CEE
#define SENVMGR_NETTYPE         0xA93D
#define NSENVMGRMSG_NETTYPE     0xA92E
#define NSENVMGRTIMEMSG_NETTYPE 0xA92F
#define NSENVMGRDATETIMEMSG_NETTYPE 0xA930
#define PI                      3.1415925f

using MsgNet::SIDNet;
using MsgNet::CMessage;
using MsgNet::CMsgStream;
using MsgNet::IBaseObject;
using MsgNet::IMessage;
using MsgNet::IMessenger;
using MsgNet::ISaveLoad;
#include "SEnvMgrNet.h"

// the game's multiplayer session (sh3.exe IMultiplayerSession): only GetMode (slot 31) is used
struct IEnvMPSession
{
    virtual void v00(); virtual void v01(); virtual void v02(); virtual void v03(); virtual void v04(); virtual void v05(); virtual void v06(); virtual void v07(); virtual void v08(); virtual void v09(); virtual void v10();
    virtual void v11(); virtual void v12(); virtual void v13(); virtual void v14(); virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18(); virtual void v19(); virtual void v20();
    virtual void v21(); virtual void v22(); virtual void v23(); virtual void v24(); virtual void v25(); virtual void v26(); virtual void v27(); virtual void v28(); virtual void v29(); virtual void v30(); virtual int GetMode();
};

__forceinline IEnvMPSession *GetMultiplayerMaster()
{
    sRuntimeClass *cls = sRuntimeClass::GetRuntimeClass("Multiplayer.Master");
    sRuntimeInstance *inst = cls ? cls->CreateInstance(0, 0, 0) : 0;
    if (!inst)
        return 0;
    return (IEnvMPSession *)inst->Message(0xAB0220BA, 0, 0);
}

class SEnvMgr;

// The three messages SEnvMgr sends to the other machines (weather, time, date and time).
#define ENVMGR_MSG(NAME, ID)     public:         SEnvMgr *m_pMgr;            /* +0x24  set by the sender */         SIDNet   m_ID;              /* +0x28 */         static const char *GetStaticName() { return #NAME; }         static MsgNet::TObjectCreator<NAME, ID> s_creator;         static void operator delete(void *p) { EngFree(p); }         NAME(bool owned);         virtual __forceinline ~NAME() { MsgNet::GetDefaultIDManager()->ReleaseID(m_ID); }         virtual void *GetInterface(unsigned int iid, unsigned short role) { if (iid == 0xEF92D140) return static_cast<IMessage *>(this); return 0; }         virtual unsigned short GetObjectType() { return ID; }         virtual SIDNet &GetID() { return m_ID; }         virtual unsigned int GetPhysicalDest() { return 7; }         virtual void Serialize(CMsgStream *s);         virtual bool OnReceive(IMessenger *messenger);

// the constructors' registration with the default ID manager
#define ENVMGR_MSG_INIT()     MsgNet::TIDManager<IBaseObject> *mgr = MsgNet::GetDefaultIDManager();     MsgNet::GetDefaultMessenger();     unsigned char world = mgr->SetCrtWorld(0);     SIDNet id = mgr->RegisterObject(this); m_ID = id;     mgr->SetCrtWorld(world);     m_Flags = 0x104;     m_To = m_ID;

class CNSEnvMgrMsg : public CMessage
{
    ENVMGR_MSG(CNSEnvMgrMsg, NSENVMGRMSG_NETTYPE)
    float m_f3d8, m_fMinWindSpeed, m_fMaxWindSpeed;     // +0x2C  the weather state
    char  m_nFog, m_nFogVar, m_nClouds, m_nCloudsVar, m_nPrecipitation, m_nPrecipitationVar;   // +0x38
    int   m_nWindHeading;           // +0x40
    float m_fWindSpeed;             // +0x44
    char  m_nWindVar;               // +0x48
    int   m_nWeatherHours;          // +0x4C
    float m_fWindSpeedTarget, m_fWindHeadingTarget, m_fWindSpeedNow, m_fWindHeadingNow;   // +0x50
    unsigned int m_nSeed;           // +0x60
    float m_fRainTarget;            // +0x64
    float m_vRainCam[4];            // +0x68
    float m_vRainWind[5];           // +0x78
    int   m_nCloudsChange;          // +0x8C
    float m_fClouds70, m_fClouds7c; // +0x90
    int   m_nCloudsCurrent;         // +0x98
    float m_fCloudsScrollU, m_fCloudsScrollV;   // +0x9C
    bool  m_bCloudsChanging;        // +0xA4
    int   m_nCloudsFrom, m_nCloudsTo;   // +0xA8
    float m_fCloudsTransition, m_fCloudsWindAngle;  // +0xB0
    int   m_nFogCurrent, m_nFogTarget;  // +0xB8
    float m_fFogSpeed, m_fFogBlend, m_fFogScale;    // +0xC0
    int   m_nHour, m_nMinute, m_nSecond;    // +0xCC
};

class CNSEnvMgrTimeMsg : public CMessage
{
    ENVMGR_MSG(CNSEnvMgrTimeMsg, NSENVMGRTIMEMSG_NETTYPE)
    int m_nTime;                    // +0x2C
};

class CNSEnvMgrDateTimeMsg : public CMessage
{
    ENVMGR_MSG(CNSEnvMgrDateTimeMsg, NSENVMGRDATETIMEMSG_NETTYPE)
    int m_nDate;                    // +0x2C  yyyymmdd
    int m_nTime;                    // +0x30
};

// Calendar date and time of day.
struct EnvDate
{
    int m_nYear;                    // +0x00 1900
    int m_nMonth;                   // +0x04 1..12
    int m_nDay;                     // +0x08 1..
    int m_nHour;                    // +0x0C
    int m_nMinute;                  // +0x10
    int m_nSecond;                  // +0x14
    int m_nZone;                    // +0x18 time zone, hours

    EnvDate();
    bool IsLeapYear() { return m_nYear % 100 == 0 ? m_nYear % 400 == 0 : m_nYear % 4 == 0; }
    int DaysInMonth();
    void NextDay();
    void PrevDay();
    void SetTime(float seconds);
    float GetTime();
    void SetZoneFromLongitude(float lon);
    void SetZone(int zone);
    void MoveToLongitude(float lon);
    double JulianDay();
};

struct EnvStar                      // the star catalogue (.data 0x1001d0a8), 0x18 bytes
{
    float m_fRA;                    // degrees
    float m_fDec;                   // degrees
    float m_fMag;                   // visual magnitude; 0x10006de0 turns it into a brightness
    float m_vPos[3];                // on the sky dome (0x10007a00); y = -1: below the horizon
};

extern EnvStar g_Stars[500];
extern signed char g_DeltaT[190];

struct EnvSkyParams                 // "Sky", 0xc bytes
{
    float m_fSunAltitudeAngle;
    float m_fSunRelativeSize;
    int   m_nSkyTextureIndex;
};

struct EnvWaveParams                // "WavesProperties", 0x3c bytes
{
    float m_fWindSpeed;
    float m_vScale[4];              // X, Y, Z, Normal
    float m_vBumpScale[3];          // U, V, Amplitude
    float m_fFresnelCoef;
    int   m_nLargeWavesArmonics;
    float m_fLargeWavesCoef;
    float m_fSeaSpeed;
    float m_fReflIntensity;
    float m_fReflBias;
    float m_fWindCoef;
};

// The environment state: date and time, sun/moon/star positions, weather, wind, waves and fog
// (the property offsets of "EnvSim" are this object's + 0x40).
class SEnvMgr : public ISaveLoad, public IBaseObject
{
public:
    SEnvMgr(sCamera *cam, sRuntimeInstance *root);
    ~SEnvMgr();
    // ISaveLoad
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);
    virtual bool Init(sObject *obj, int time, int date, float lon, float lat);
    virtual void SetWeather(int fog, int clouds, int precipitation, int windHeading, float windSpeed);
    virtual void GetWeather(int *fog, int *clouds, int *precipitation, int *windHeading, float *windSpeed);
    // IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role)
    {
        if (iid == 0xDC4D7B64)
            return static_cast<ISaveLoad *>(this);
        return 0;
    }
    virtual unsigned short GetObjectType() { return SENVMGR_NETTYPE; }
    virtual SIDNet &GetID() { return m_ID; }
    virtual bool HandleMessage(IBaseObject *sender) { return false; }

    void GetFogRange(int clouds, int *min, int *max);
    bool UpdateTime(float dt);
    bool UpdateSun();
    void UpdateMoonPhase();
    bool UpdateSky();
    void UpdateWaves(float dt);
    void FillWeatherMsg(double x, double z, unsigned int seed);
    void RandomWeather(double lon, double lat, unsigned int seed);
    void SetTime(float dt, int scale);
    bool UpdateMoon();
    void Update();
    void Animate(float dt);

    float    m_fTime;               // +0x008 seconds of the day (GMT)
    EnvDate  m_date;                // +0x00C GMT
    EnvDate  m_localDate;           // +0x028
    EnvDate  m_startDate;           // +0x044
    bool     m_bUseControllersWeatherData;  // +0x060
    sCamera *m_pCamera;             // +0x064
    float    m_fX, m_fZ;            // +0x068 start position (m)
    float    m_fLongitude;          // +0x070 radians
    float    m_fLatitude;           // +0x074
    float    m_fUpdateTime;         // +0x078
    float    m_fLastUpdate;         // +0x07C
    float    m_fSunAltitude;        // +0x080 radians
    float    m_fSunAzimuth;         // +0x084
    float    m_vSunPos[3];          // +0x088
    float    _unk_0x94[3];
    float    m_fMoonAltitude;       // +0x0A0
    float    m_fMoonAzimuth;        // +0x0A4
    float    m_vMoonPos[3];         // +0x0A8
    float    _unk_0xb4[3];
    float    m_fDayFraction;        // +0x0C0
    float    m_fSunRadius;          // +0x0C4
    float    m_fMoonRadius;         // +0x0C8
    float    m_fStarsRadius;        // +0x0CC
    float    m_fSunAltitudeAngleScale;  // +0x0D0
    float    m_fSunReflectAngle;    // +0x0D4
    float    m_fMaxUnderwaterSunLightAngle; // +0x0D8
    sObject *m_pSunObj;             // +0x0DC "Sun"
    sObject *m_pMoonObj;            // +0x0E0 "Moon"
    float    m_fSunLight;           // +0x0E4
    int      m_nMoonSide;           // +0x0E8 -1, 0, 1
    float    m_fOverHorizon;        // +0x0EC
    float    m_fUnderHorizon;       // +0x0F0
    float    m_fLightOverHorizon;   // +0x0F4
    float    m_fSunHaloStartFade;   // +0x0F8
    float    m_fSunHaloEndFade;     // +0x0FC
    float    m_fSunHaloReflectionStartFade; // +0x100
    float    m_fSunHaloReflectionFade;  // +0x104
    EnvSkyParams m_sky[13];         // +0x108
    EnvWaveParams m_waves[4];       // +0x1A4
    bool     m_bFoamUseSlope;       // +0x294
    float    m_fFoamIncreaseSpeed;  // +0x298
    float    m_fFoamDecreaseSpeed;  // +0x29C
    float    m_fFoamIncreaseAngleMin;   // +0x2A0
    float    m_fFoamIncreaseAngleMax;   // +0x2A4
    float    m_fFoamTextureScale;   // +0x2A8
    float    m_fFoamMaskTextureScale;   // +0x2AC
    float    m_fFoamAnimationSpeed; // +0x2B0
    float    m_fFoamWindSpeed;      // +0x2B4
    FogTable m_fog;                 // +0x2B8 "Fog", "FogDistances"
    Sky     *m_pSky;                // +0x37C
    Sun     *m_pSun;                // +0x380
    Moon    *m_pMoon;               // +0x384
    Clouds  *m_pClouds;             // +0x388
    Flash   *m_pFlash;              // +0x38C
    Rain    *m_pRain;               // +0x390
    sRuntimeInstance *m_pRoot;      // +0x394 the game root (class GAMEROOT_CLASSID)
    sRuntimeInstance *m_p398;       // +0x398 class 0x2C913C15
    EnvColors *m_pColors;           // +0x39C
    sObject *m_pAmbientLight;       // +0x3A0
    sObject *m_pSunLight;           // +0x3A4 "SunLight"
    sObject *m_pSunReflection;      // +0x3A8 "SunReflection"
    sRuntimeClass *m_pFastGenClass; // +0x3AC "FastParticleGenerator"
    float    m_fWindHeadingChangeSpeed; // +0x3B0
    float    m_fWindSpeedChangeSpeed;   // +0x3B4
    float    m_fWeatherTimer;       // +0x3B8
    int      m_nFogType;            // +0x3BC
    int      m_nCloudsType;         // +0x3C0
    int      m_nPrecipitation;      // +0x3C4
    float    m_fStartWindHeading;   // +0x3C8 the current wind
    float    m_fStartWindSpeed;     // +0x3CC
    float    m_fEndWindHeading;     // +0x3D0 the target wind
    float    m_fEndWindSpeed;       // +0x3D4
    float    m_f3d8;                // +0x3D8
    float    m_fMinWindSpeed;       // +0x3DC
    float    m_fMaxWindSpeed;       // +0x3E0
    float    m_fSeason;             // +0x3E4
    double   m_dLon, m_dLat;        // +0x3E8
    float    m_fGenTimer;           // +0x3F8
    bool     m_bGenActive;          // +0x3FC
    CNSEnvMgrMsg *m_pMsg;           // +0x400
    CNSEnvMgrTimeMsg *m_pTimeMsg;   // +0x404
    CNSEnvMgrDateTimeMsg *m_pDateTimeMsg;   // +0x408
    class EnvSim *m_pOwner;         // +0x40C
    EnvNetWeather m_net;            // +0x410 CNSEnvMgrMsg (m_nTimeScale: CNSEnvMgrTimeMsg)
    int      m_nNetDate;            // +0x4D0 CNSEnvMgrDateTimeMsg
    int      m_nNetDateTime;        // +0x4D4
    bool     m_bNetWeather;         // +0x4D8
    bool     m_bNetTime;            // +0x4D9
    bool     m_bNetDateTime;        // +0x4DA
    bool     m_bMaster;             // +0x4DB ConfigObject
    bool     m_bMPMode3;            // +0x4DC
    double   m_dShipsX, m_dShipsZ;  // +0x4E0
    int      m_nShips;              // +0x4F0
    SIDNet   m_ID;                  // +0x4F4
};

// The render controller ("EnvSim"): runs the manager and draws the debug info.
class EnvSim : public sRenderController
{
public:
    EnvSim(sRuntimeInstance **list, sRuntimeInstance *root);
    virtual ~EnvSim() {}
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render) {}

    SEnvMgr  m_mgr;                 // +0x040
    bool     m_bShowInfo;           // +0x538 "ShowInfo"
    bool     m_bInit;               // +0x539
    int      m_nTimeScale;          // +0x53C
};

class EnvSimClass : public CRuntimeProps
{
public:
    EnvSimClass();
    virtual unsigned int GetClassID() { return ENVSIM_CLASSID; }
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) EnvSim(list, (sRuntimeInstance *)id0); }
};

#endif
