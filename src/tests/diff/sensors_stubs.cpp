// sensors_stubs.cpp - the sh3.exe functions that Sensors/Sensors.cpp calls, for the sensor-detection test
// (STAGE3A_WORKPLAN "6.3b results", item 3).  Compiled with Sensors.cpp's own sh3.exe settings by each compiler.
//
// Two kinds:
//  * copies of the real bodies of the small leaf functions whose float results feed the detection decision
//    (their TUs - Menu/RadioReports.cpp, Mission/CrewAI.cpp, Mission/MissionGenerator.cpp, Mission/UnitUtils.cpp,
//    Menu/NavMap.cpp - pull in most of the game): AddAngles, CEarthCoords::AngleTo, BearingTo, ElevationTo,
//    IsAngleBetween, IsAngleOutside, Clamp, GetTargetClassGroup, IsUntrackedType, GetSpeedKnots, GetDieselMaxSpeed,
//    GetObjectHeading, each with its source noted.  The bodies are the sources' token for token;
//  * stand-ins that record or script: RandomFloat (the roll: scripted, see sensors_fakes.h), SecondsBetween,
//    CContactsManager::FindContact / UpdateContact (records every report), cmdr_AIFight::GetSensor (the target's
//    radar for the radar-warning test), cp::hooks::HydrophoneSensorActive / SensorNightFog (the community
//    patch's defaults: true / unchanged), StabOn / StabSwitchRead (the stage-2 switches at their defaults),
//    the globals g_pSim, g_StartDate, g_pContactsMgr, g_gaugeRecord2.
#include <float.h>
#include <string.h>
#include "Sensors.h"
#include "../CommunityPatches/CPHsieSensors.h"
#include "sensors_fakes.h"

SnsState g_sns;
void SnsReset()
{
    g_sns.nCalls = 0;
    g_sns.nUpd = 0;
}

// ---------------------------------------------------------------- copies of the real bodies
// Mission/MissionGenerator.cpp (0x4bc400)
float AddAngles(float a, float b)
{
    float r = a + b;
    while (r > 360.0f)
        r -= 360.0f;
    while (r < 0.0f)
        r += 360.0f;
    return r;
}

// Menu/RadioReports.cpp (0x4909c0)
float CEarthCoords::AngleTo(CEarthCoords& to)
{
    float a = (float)atan2(to.m_dX - m_dX, to.m_dZ - m_dZ) * 57.295776f;
    if (a < 0.0f)
        a += 360.0f;
    return a;
}

// Menu/RadioReports.cpp (0x490a10)
float BearingTo(CEarthCoords* from, float heading, CEarthCoords* to)
{
    return AddAngles(from->AngleTo(*to), -heading);
}

// Menu/RadioReports.cpp (0x490860)
bool IsAngleOutside(float a, float from, float to)
{
    return a >= from && a <= to;
}

// Menu/RadioReports.cpp (0x490890; inline there, its COMDAT is the out-of-line copy Sensors.cpp calls)
bool IsAngleBetween(float a, float from, float to)
{
    float x = a;
    float hi = to;
    if (to < from) {
        hi = to + 360.0f;
        if (a <= to)
            x = a + 360.0f;
    }
    return x >= from && x <= hi;
}

// Mission/CrewAI.cpp (0x4c0700)
float Clamp(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// Mission/CrewAI.cpp (0x4c0730)
float ElevationTo(CEarthCoords* from, float pitch, CEarthCoords* to)
{
    double dx = to->m_dX - from->m_dX;
    double dz = to->m_dZ - from->m_dZ;
    double dy = to->m_fY - from->m_fY;
    float a = (float)atan2(dy, sqrt(dz * dz + dx * dx)) * 57.295776f;
    if (a < 0.0f)
        a += 360.0f;
    return AddAngles(a, -pitch);
}

// Menu/NavMap.cpp (0x4a5050, 0x4a5080)
bool IsUntrackedType(long cls)
{
    if (cls == 105 || cls == 203 || cls == 306 || cls == 408)
        return true;
    return false;
}
int GetTargetClassGroup(int cls)
{
    if (cls >= 100 && cls <= 104)
        return 1;
    if (cls >= 0 && cls <= 13)
        return 0;
    if (cls >= 300 && cls <= 306)
        return 3;
    if (cls >= 200 && cls <= 203)
        return 2;
    if (cls >= 400 && cls <= 408)
        return 4;
    return IsUntrackedType(cls) ? 6 : 5;
}

// Mission/UnitUtils.cpp's views and functions (0x4b7f40, 0x4b7f90, 0x4b7fb0)
struct SUnitSim {
    char _a[0x2a8];
    float m_fSpeedMs;           // +2a8
    char _f[0x318 - 0x2ac];
    float m_f318;               // +318
    char _h[0x324 - 0x31c];
    int m_n324;                 // +324
};
struct SObjXf {
    char _a[0x6c];
    Transform3D m_xf;           // +6c
};
struct SObj2c {
    char _a[0x2c];
    struct SObjXf* m_pObj;      // +2c
};
float GetObjectHeading(struct sController* p)   // Mission/Logging.cpp; the test's layout SObj2c
{
    SObj2c* u = (SObj2c*)p;
    if (!u)
        return 0.0f;
    float dir[3];
    u->m_pObj->m_xf.GetColumn(dir, 2);
    return (3.1415925f - (float)atan2(dir[1], -dir[2])) * 57.295784f;
}
float GetSpeedKnots(class unit_Ship* p)   // Mission/UnitUtils.cpp; the test's layout SUnitSim
{
    SUnitSim* u = (SUnitSim*)p;
    if (!u)
        return 0.0f;
    return u->m_fSpeedMs * 1.94175f;
}
float GetDieselMaxSpeed(class unit_Ship* p)   // Mission/UnitUtils.cpp (was GetValue318)
{
    SUnitSim* u = (SUnitSim*)p;
    if (u && u->m_n324)
        return u->m_n324 * u->m_f318;
    return 0.0f;
}

// ---------------------------------------------------------------- stand-ins
float RandomFloat(float lo, float hi)
{
    int k = g_sns.nCalls++;
    if (k < 8) {
        g_sns.lo[k] = lo;
        g_sns.hi[k] = hi;
    }
    if (g_sns.mode == 0) {
        if (k == g_sns.searchK)
            return g_sns.searchR;
        unsigned inf = 0x7f800000u;
        float f;
        memcpy(&f, &inf, 4);
        return f;
    }
    return k < 8 ? g_sns.rolls[k] : 2.0f;
}

unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to)
{
    (void)from; (void)to;
    return g_sns.now;
}

class CGameSim;
CGameSim* g_pSim;
struct _SYSTEMTIME g_StartDate;
float g_gaugeRecord2[0x2c];
struct sUnitContact;
class CTypeID;
struct CContactsManager {
    sUnitContact* FindContact(class CTypeID* unit);
    sUnitContact* UpdateContact(class CTypeID* unit, unsigned long time, CEarthCoords* pos, float* dir, float speed,
                                float range, unsigned int flags, int type, int side, int groupSize);
};
static char s_contactsMgr[16];
CContactsManager* g_pContactsMgr = (CContactsManager*)s_contactsMgr;
sUnitContact* CContactsManager::FindContact(class CTypeID* unit)
{
    (void)unit;
    return (sUnitContact*)g_sns.contact;
}
sUnitContact* CContactsManager::UpdateContact(class CTypeID* unit, unsigned long time, CEarthCoords* pos, float* dir,
                                              float speed, float range, unsigned int flags, int type, int side,
                                              int groupSize)
{
    (void)unit; (void)pos;
    if (g_sns.nUpd < 4) {
        SnsUpdate& u = g_sns.upd[g_sns.nUpd];
        u.time = time;
        u.dirx = dir[0];
        u.dirz = dir[2];
        u.a = speed;
        u.b = range;
        u.flags = flags;
        u.type = type;
        u.side = side;
        u.group = groupSize;
    }
    g_sns.nUpd++;
    return 0;
}

// the target's sensors node (sh3.exe 0x4a50f0): the test's holder keeps the radar's on flag at +0xb0
struct CSensorParams {
    char _a[0xd8];
    bool m_bOn;
};
class obj_Sensor;
class cmdr_AIFight {   // SH3Sim's (Sim/AICmdr.h)
public:
    obj_Sensor* GetSensor(int type);
};
static CSensorParams s_radarOn, s_radarOff;
obj_Sensor* cmdr_AIFight::GetSensor(int type)
{
    if (type != 1)
        return 0;
    s_radarOn.m_bOn = true;
    s_radarOff.m_bOn = false;
    return (obj_Sensor*)(*((char*)this + 0xb0) ? &s_radarOn : &s_radarOff);
}

namespace cp { namespace hooks {
bool HydrophoneSensorActive(int i) { (void)i; return true; }
float SensorNightFog(float fogEnd) { return fogEnd; }
} }

extern "C" int __cdecl StabOn(void) { return 1; }
extern "C" int __cdecl StabSwitchRead(const char* name, int def) { (void)name; return def != 0; }

// StabOn() became a read of g_stabEnabled (Stability.h, the float-faithful form, 2026-11-29): [Stability] on, as
// StabOn above, so the switches start at their defaults (Stability.cpp defines these in sh3.exe)
extern "C" volatile int g_stabEnabled = 1;
extern "C" int __cdecl StabEnabledRead(void) { return 1; }
