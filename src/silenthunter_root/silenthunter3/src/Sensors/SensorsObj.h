// SensorsObj.h -- the sensors node of a unit model (object id {0, 0xe3515253}, class 0x4dcab593) and its sensors'
// parameters, as sh3.exe's code reads them: the sensors monitoring (game/GameInfoSensor.cpp), the map's sensor
// arcs (Menu/NavMap.cpp, which has GetSensor 0x4a50f0) and the sensors controller (Sensors.cpp).  Names are ours.
#ifndef SENSORS_SENSORSOBJ_H
#define SENSORS_SENSORSOBJ_H
#include "../Kernel/Kernel.h"

struct CDetection;              // game/GameInfoSensor_decls.h

// One sensor's parameters.
struct CSensorParams {
    char _pad_00[0xb4];
    float m_range;                      // +0xb4 maximum range
    char _pad_b8[0xc0 - 0xb8];
    float m_cosMax;                     // +0xc0 the arc's edges (cosines)
    float m_cosMin;                     // +0xc4
    char _pad_c8[0xd8 - 0xc8];
    bool m_bActive;                     // +0xd8 switched on
};

struct CSensorsObj : public sObject {
    char _pad_b4[0xd8 - 0xb4];
    struct SSensorTable {
        char _pad_00[4];
        void* m_4;                      // +0x04 set when the node has its sensors (GameInfoSensor.cpp)
        char _pad_08[0xc - 0x8];
        CSensorParams* m_sensors[1];    // +0x0c by sensor type
    }* m_d8;                            // +0xd8
    char _pad_dc[0xe8 - 0xdc];
    CDetection* m_detections;           // +0xe8 list, linked through CDetection::m_next
    char _pad_ec[0xfc - 0xec];
    struct SSensorMask {
        char _pad_00[0x14];
        unsigned int m_mask;            // +0x14 sensors in use
    }* m_fc;                            // +0xfc
    CSensorParams* GetSensor(int type); // 0x4a50f0 (Menu/NavMap.cpp)
};

#endif
