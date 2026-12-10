// Sensors.h -- the unit sensors render controller and the per-sensor-type parameters of
// Data/Cfg/Sensors.cfg (static-library piece C of sh3.exe, 0x518100-0x519ff2).
// Image: sh3.exe.  See docs/mechanics/sensors.md for how detection works.
#ifndef SENSORS_H
#define SENSORS_H

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "TVector.h"
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"
#include "../SimData/SimData.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"

// Sensor type flags (also the contact flags of MisContacts).
enum ESensorType {
    SENSOR_VISUAL = 0x01,
    SENSOR_RADAR = 0x02,
    SENSOR_SONAR = 0x04,
    SENSOR_HYDROPHONE = 0x08,
    SENSOR_RADAR_WARNING = 0x10,
    SENSOR_RADIO_DF = 0x20,
};

// One entry of the [SensorParameters] table (0x5439e0, 6 entries, indexed by GetSensorIndex).
// Each factor scales one multiplicative term of the detection rate in CSensorsCtl::Detect; a
// zero factor switches its term off.
struct SSensorParams {
    float m_fRangeFactor;       // +00 fall-off from the sensor's min range to its max range
    float m_fFogFactor;         // +04 fall-off beyond the clear-visibility distance
    float m_fLightFactor;       // +08 divides the target's visibility (light) value
    float m_fWavesFactor;       // +0c wave height relative to the target's visible height
    float m_fSpeedFactor;       // +10 penalty for the own unit's speed (knots)
    float m_fAspect;            // +14 penalty when the target's visible area is small for its range
    float m_fEnemySpeed;        // +18 term in the target sub's speed (knots)
    float m_fNoiseFactor;       // +1c term in the target's propeller noise vs. its noise level
    float m_fSensorHeightFactor;// +20 sensor height above the sea relative to the wave height
    float m_fTrackingModifier;  // +24 "already tracking modifier": bonus for a held contact
    float m_fDecayTime;         // +28 seconds over which that bonus fades (at least 0.001)
    bool m_bUsesCrewEfficiency; // +2c multiply by the station's crew efficiency
};

extern SSensorParams g_SensorParams[6];
extern float g_fSensorMoon;
extern float g_fSensorWaves;
int __cdecl GetSensorIndex(int type);
SSensorParams* __cdecl GetSensorParams(int type);

// Loads [SensorParameters] from Data/Cfg/Sensors.cfg into g_SensorParams.
class CSensorsConfig {
public:
    CSensorsConfig();
};

// A sensor controller found under the unit (class 0xdf28478d); only the members used here.
struct SSensor : public sController {
    sObject* m_pOwner;          // +40 (rest unknown)
    char _a44[0x48 - 0x44];
    int m_nType;                // +48 ESensorType
    bool m_bOn;                 // +4c
    char _a4d[0x60 - 0x4d];
    float m_fMinHeight;         // +60
    float m_fMaxHeight;         // +64
    char _a68[0x74 - 0x68];
    float m_fState;             // +74
    char _a78[0x80 - 0x78];
    float m_fHeight;            // +80 sensor height above the water, m
    char _a84[0x94 - 0x84];
    float m_fSubmerged;         // +94 1 when the sensor is under water
    unsigned int m_nFlags;      // +98
};

#define SENSORSCTL_CLASS_DELETE
#include "SensorsCtl.h"   // CSensorsCtl

#endif // SENSORS_H
