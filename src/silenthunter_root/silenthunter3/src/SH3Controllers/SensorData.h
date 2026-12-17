// SensorData.h - "SensorData" (CSensorData, class 0xDF28478D): a sensor's parameters and its sweep over the bearing
// sectors (SH3Controllers.act, SensorData.cpp).  sh3.exe's sensors controller (Sensors/Sensors.cpp, CSensorsCtl::m_sensors)
// and the crew AI's weapon stations (Mission, CRadarStation: the same sensors) read it.  Member names other than the
// property names are ours.
#ifndef SH3CONTROLLERS_SENSORDATA_H
#define SH3CONTROLLERS_SENSORDATA_H
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/TRuntime.h"

class CSensorData;
typedef TRuntime<CSensorData, (int)0xDF28478D, sRenderController, CRuntimeProps> SensorDataBase;

struct SensorSector { float Min; float Max; };      // "BearingMin/Max", "ElevationMin/Max" (degrees 0..360)

class CSensorData : public SensorDataBase
{
public:
    int   m_nSensorType;            // +0x48  "SensorType" (Action makes it a mask)
    bool  m_bManned;                // +0x4C  switched on / manned (true; the crew AI sets and toggles it, the sensors
                                    //        controller sweeps and detects only while it is set)
    float m_fPreciseRange;          // +0x50  "PreciseRange"
    float m_fMaxRange;              // +0x54  "MaxRange"
    float m_fMinHeight;             // +0x58  "MinHeight"
    float m_fMaxHeight;             // +0x5C  "MaxHeight"
    float m_fMinSensorHeight;       // +0x60  "MinSensorHeight"
    float m_fMaxSensorHeight;       // +0x64  "MaxSensorHeight"
    float m_fSurface;               // +0x68  "Surface"
    float m_fRPMDetLevel;           // +0x6C  "RPMDetLevel"
    float m_fSweepPeriod;           // +0x70  "SweepPeriod"
    float m_fSweepArc;              // +0x74  "SweepArc"
    float m_fProbInsideArc;         // +0x78  "ProbInsideArc"
    bool  m_bRevolving;             // +0x7C  "Revolving"
    bool  m_bSkipSweep;             // +0x7D  "SkipSweep"
    union { int m_nHeightBits; float m_fHeight; };      // +0x80  the sensor's height above the sea (m; written by sh3.exe's sensors controller)
    float m_fAngle;                 // +0x84  the current bearing
    float m_fPrev;                  // +0x88  the bearing before the last step
    float m_fStep;                  // +0x8C  the last step
    float m_fTotalArc;              // +0x90  the sum of the bearing sectors
    union { int m_nAboveWaterBits; float m_fAboveWater; };  // +0x94  1 when the sensor is out of the water (sh3.exe's sensors controller)
    int   m_nFlags;                 // +0x98  3
    SensorSector *m_pBearing;       // +0x9C  "Bearing"
    int   m_nBearing;               // +0xA0
    SensorSector *m_pElevation;     // +0xA4  "Elevation"
    int   m_nElevation;             // +0xA8
    float m_fTarget;                // +0xAC
    int   m_nCounted;               // COL-60 (stage 2): the g_nSensors index this instance counted, -1: none

    CSensorData(sRuntimeInstance **list, sObject *owner);   // inline (SensorData.cpp)
    CSensorData(CSensorData &o);
    virtual ~CSensorData();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool b) { return true; }
    virtual void Rotate(int dir, float dt);                                 // 16
    virtual void GetSweep(float *prev, float *next, bool *full);            // 17
    virtual float GetAngle() { return m_fAngle; }                           // 18
    virtual void SetAngle(float a);                                         // 19
    virtual bool InBearing(float a);                                        // 20
    virtual void Sweep(int dir, float step);                                // 21
    virtual void RotateToTarget(float dt);                                  // 22
    virtual void UpdateObject();                                            // 23
    virtual void SetTarget(float a);                                        // 24
    virtual void SetFlags(int f);                                           // 25
};

#endif
