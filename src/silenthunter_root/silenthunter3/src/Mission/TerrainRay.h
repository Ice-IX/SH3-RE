// TerrainRay.h -- the ray test against the terrain: the object at CGameSim +0x818 (STerrainProbe, slot 15) and
// its ray (Kernel's sRayTracingParams, which the client headers only declare).  Used by the crew AI's line of
// sight (MisFight_views.h) and the sensors (Sensors.cpp).
#ifndef MISSION_TERRAINRAY_H
#define MISSION_TERRAINRAY_H

struct STerrainRay {                // Kernel sRayTracingParams (0x28 bytes)
    void* m_pFilter;                // +00 (left unset by its users)
    float m_org[3];                 // +04
    float m_dir[3];                 // +10
    float m_tmin;                   // +1c
    float m_tmax;                   // +20
    void* m_pHit;                   // +24 (left unset)
};

struct STerrainProbe {
    virtual void _v00(); virtual void _v04(); virtual void _v08(); virtual void _v0c();
    virtual void _v10(); virtual void _v14(); virtual void _v18(); virtual void _v1c();
    virtual void _v20(); virtual void _v24(); virtual void _v28(); virtual void _v2c();
    virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual int Intersect(float* from, float len, STerrainRay* ray);   // +3c
};

#endif
