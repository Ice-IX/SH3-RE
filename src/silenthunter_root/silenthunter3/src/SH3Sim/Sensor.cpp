// Sensor.cpp - obj_Sensor, a sensor (lookout, radar, hydrophone, sonar) and its coverage
// (our file name; the runtime class name "obj_Sensor", its description, the property names
// and the type enum are attested).  TU 37 of the map in re/docs/sh3sim.md:
// 0x1002fab0-0x1003002f.  Its inline members (GetClassID, IsKindOf, Clone, CreateInstance) lie
// in TU 31's class-definition block in the original (0x1002e2f0-0x1002e39f); our link emits
// them here.  Member names are ours.
#include "Sensor.h"
#include "AICmdr.h"
#include <math.h>
#include "../property/property.h"
#include "../Stability/Stability.h"
class obj_SensorClass : public CRuntimeProps
{
public:
    __declspec(noinline) obj_SensorClass();    // 0x1002fab0 (this on the stack)
    virtual unsigned int GetClassID() { return SENSOR_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Sensor(list, (sObject *)id0);
    }
};

static obj_SensorClass s_SensorClass;

// FUNCTION: SH3SIM 0x1002e2f0 obj_Sensor::GetClassID
// FUNCTION: SH3SIM 0x1002e300 obj_Sensor::IsKindOf
// FUNCTION: SH3SIM 0x1002e340 obj_Sensor::Clone
// FUNCTION: SH3SIM 0x1002e370 obj_SensorClass::CreateInstance
// FUNCTION: SH3SIM 0x1002fe80 ??0obj_Sensor@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x1002fdf0 ??0obj_Sensor@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
obj_Sensor::obj_Sensor(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
{
    m_nType = 0;
    m_fMinRange = 0;
    m_fMaxRange = 10000.0f;
    m_fMinHeight = 0;
    m_fMaxHeight = 10000.0f;
    m_fMinBearing = 0;
    m_fMaxBearing = 180.0f;
    m_fMinElevation = 0;
    m_fMaxElevation = 180.0f;
    m_fMinSurface = 0;
    m_fSensitivity = 0;
    m_bD8 = true;
}

// FUNCTION: SH3SIM 0x1002fab0
obj_SensorClass::obj_SensorClass()
{
    ExportClass("obj_Sensor", "obj_Sensor Controller.", (RuntimeCategory)1000,
        new CCopyProp("Type", "enum{LOOKOUT, RADAR, HYDROPHONE, SONAR}", "The type of the sensor.", (void *)offsetof(obj_Sensor, m_nType), 4,
        new CCopyProp("MinRange", "float", "The min range of the sensor [m].", (void *)offsetof(obj_Sensor, m_fMinRange), 4,
        new CCopyProp("MaxRange", "float", "The max range of the sensor [m].", (void *)offsetof(obj_Sensor, m_fMaxRange), 4,
        new CCopyProp("MinHeight", "float", "The min height of the sensor [m].", (void *)offsetof(obj_Sensor, m_fMinHeight), 4,
        new CCopyProp("MaxHeight", "float", "The max height of the sensor [m].", (void *)offsetof(obj_Sensor, m_fMaxHeight), 4,
        new CCopyProp("MinBearing", "float", "The min bearing of the sensor [deg].", (void *)offsetof(obj_Sensor, m_fMinBearing), 4,
        new CCopyProp("MaxBearing", "float", "The max bearing of the sensor [deg].", (void *)offsetof(obj_Sensor, m_fMaxBearing), 4,
        new CCopyProp("MinElevation", "float", "The min elevation of the sensor [deg].", (void *)offsetof(obj_Sensor, m_fMinElevation), 4,
        new CCopyProp("MaxElevation", "float", "The max elevation of the sensor [deg].", (void *)offsetof(obj_Sensor, m_fMaxElevation), 4,
        new CCopyProp("MinSurface", "float", "The min surface of the detected object [m2].", (void *)offsetof(obj_Sensor, m_fMinSurface), 4,
        new CCopyProp("Sensitivity", "float", "(0..1]. At (Sensitivity * MaxRange) distance we have a double detection time. If 0, then the value from sim.cfg file is taken.", (void *)offsetof(obj_Sensor, m_fSensitivity), 4, 0))))))))))));
}
ENG_ASSERT_OFFSET(obj_Sensor, m_nType, 0xac);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMinRange, 0xb0);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMaxRange, 0xb4);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMinHeight, 0xb8);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMaxHeight, 0xbc);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMinBearing, 0xc0);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMaxBearing, 0xc4);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMinElevation, 0xc8);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMaxElevation, 0xcc);
ENG_ASSERT_OFFSET(obj_Sensor, m_fMinSurface, 0xd0);
ENG_ASSERT_OFFSET(obj_Sensor, m_fSensitivity, 0xd4);

// FUNCTION: SH3SIM 0x1002ff30
sRuntimeClass *obj_Sensor::GetRuntimeClass()
{
    return &s_SensorClass;
}

// Register in the unit's armament (SIMMSG_IID_178, by type); the bearing and elevation limits
// become cosines (swapped: cos falls), the sensitivity is clamped to [0, 1].
// (So the detection code can test an angle by comparing the cosine of the angle to the target
// against the two stored values; the sensor itself never runs: running = false.)
// FUNCTION: SH3SIM 0x1002ff40
int obj_Sensor::Init()
{
    if (CSimAttached::Init())
        return 1;
    SSimArmament *a = (SSimArmament *)FindController(0, SIMCONTROLLER_CLASSID, 0xBEFC9973);
    if (!a)
        return 1;
    STAB_RETV((unsigned)m_nType > 3, 1) a->m_apSensors[m_nType] = this;   // SIM-10: sensor type outside 0..3
    m_ppSelf = (CSimAttached **)&a->m_apSensors[m_nType];
    if (m_ppSelf)
        *m_ppSelf = this;
    float t = m_fMinBearing;
    m_fMinBearing = (float)cos(m_fMaxBearing * 0.017453292f);
    m_fMaxBearing = (float)cos(t * 0.017453292f);
    t = m_fMinElevation;
    m_fMinElevation = (float)cos(m_fMaxElevation * 0.017453292f);
    m_fMaxElevation = (float)cos(t * 0.017453292f);
    m_fSensitivity = SimClamp(m_fSensitivity, 0.0f, 1.0f);
    running = false;
    return 0;
}
