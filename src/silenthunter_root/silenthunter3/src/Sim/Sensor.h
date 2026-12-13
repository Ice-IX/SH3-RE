// Sensor.h - obj_Sensor (our file name; moved from Sensor.cpp because the fight commander
// creates and reads sensors, AIFight.cpp).  re/docs/sh3sim.md.
#ifndef SIM_SENSOR_H
#define SIM_SENSOR_H
#include "SimAttached.h"
#include "../SH3Sim/CPSim.h"

#define SENSOR_CLASSID          0x1BCC4223

// A sensor mounted on a unit (an AI ship's lookout, radar, hydrophone or sonar): only its
// coverage - range, height band, bearing and elevation cones, minimum target area - and its
// sensitivity.  It registers in the unit's armament (SSimArmament::m_apSensors[Type]); the AI
// fight commander (AIFight.cpp) does the actual detection with these limits and the Sim.cfg
// detection factors (g_SimDetection, Sim.cpp).  SH3Sim.act.
// vftable 0x10038e88 (26 slots), 0xdc bytes.
class obj_Sensor : public CSimAttached
{
public:
    int   m_nType;                          // +0xAC  "Type" 0 LOOKOUT, 1 RADAR, 2 HYDROPHONE, 3 SONAR
    float m_fMinRange;                      // +0xB0  "MinRange" (m)
    float m_fMaxRange;                      // +0xB4  "MaxRange" 10000 (m)
    float m_fMinHeight;                     // +0xB8  "MinHeight" (m)
    float m_fMaxHeight;                     // +0xBC  "MaxHeight" 10000 (m)
    float m_fMinBearing;                    // +0xC0  "MinBearing" (deg in the file; after Init cos(MaxBearing))
    float m_fMaxBearing;                    // +0xC4  "MaxBearing" 180 (after Init cos(MinBearing))
    float m_fMinElevation;                  // +0xC8  "MinElevation" (deg; after Init cos(MaxElevation))
    float m_fMaxElevation;                  // +0xCC  "MaxElevation" 180 (after Init cos(MinElevation))
    float m_fMinSurface;                    // +0xD0  "MinSurface" (m2 of target area)
    float m_fSensitivity;                   // +0xD4  "Sensitivity" (0..1]; 0: Sim.cfg's
    bool  m_bD8;                            // +0xD8  true by default: switched on (sh3.exe's map arcs and radar warning test it)

    __declspec(noinline) obj_Sensor(sRuntimeInstance **list, sObject *owner);   // 0x1002fdf0 (Sensor.cpp; FITTED noinline: out of line in the original, this in edx)
    __declspec(noinline) obj_Sensor(obj_Sensor &other) : CSimAttached(other)   // FITTED noinline (this esi, other edi)
    {
        m_nType = other.m_nType;
        m_fMinRange = other.m_fMinRange;
        m_fMaxRange = other.m_fMaxRange;
        m_fMinHeight = other.m_fMinHeight;
        m_fMaxHeight = other.m_fMaxHeight;
        m_fMinBearing = other.m_fMinBearing;
        m_fMaxBearing = other.m_fMaxBearing;
        m_fMinElevation = other.m_fMinElevation;
        m_fMaxElevation = other.m_fMaxElevation;
        m_fMinSurface = other.m_fMinSurface;
        m_fSensitivity = other.m_fSensitivity;
        m_bD8 = other.m_bD8;
#ifdef SH3SIM_CP     // stiebler.shallow_water_asdic: MinSurface for the sea depth (CPSim.cpp)
        if (g_cpSim)
            CPSimAsdic(&m_fMinSurface, &other.m_fMinSurface);
#endif
    }
    virtual unsigned int GetClassID() { return SENSOR_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SENSOR_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_Sensor(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002ff30
    virtual int Init();                                                    // 0x1002ff40
};

#endif // SIM_SENSOR_H
