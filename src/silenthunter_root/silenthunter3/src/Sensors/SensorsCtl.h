// SensorsCtl.h -- the sensors controller of a unit (Sensors.cpp, ctor 0x518670, 0x274 bytes), created by the
// scene for each unit (game/scene.cpp).  Needs Kernel.h first.
#ifndef SENSORS_SENSORSCTL_H
#define SENSORS_SENSORSCTL_H

class CUnit;
struct SSubController;
struct SUnitObject;
struct sUnitContact;
struct CSensorsObj;

// The unit's sensors controller: drives every sensor under the unit (class 0x3b180ecd).
struct CSensorsCtl : public sRenderController {
    enum { CLASS_ID = 0x3b180ecd };

    sAutoPointer m_sensors[10];     // +040 the unit's sensor controllers (collected on the first Action)
    bool m_bSensorActive[10];       // +1f8 usable this frame (in/out of the water, height window)
    char _a202[2];
    float m_fEfficiency[10];        // +204 crew efficiency of each sensor's station
    float m_fDamage[10];            // +22c the sensor's damage level, >= 0.6 disables it
    struct SSubController* m_pSub;  // +254 the own unit's controller (class 0x2dd99997)
    CUnit* m_pUnit;                 // +258 the own unit's mission record
    float m_fUnitHeading;           // +25c own unit's heading (deg), the reference of target bearings
    float m_fCrewEfficiency;        // +260 misnamed: GetObjectHeading's value, the reference angle of target elevations
    float m_fOwnMaxSpeed;               // +264 GetDieselMaxSpeed of the own unit (>= 0.001), divides the own-speed term (was m_fFatigue)
    bool m_bInitialized;            // +268
    bool m_bNoSensors;              // +269 use UpdateOmniscient (always false after init, see TU_MAP.md)
    char _a26a[2];
    int _a26c;                      // +26c
    struct SUnitObject* m_pRootUnit;// +270 the scene root (water, terrain, light, crew)

    CSensorsCtl(sRuntimeInstance** list, unsigned int id);
    virtual ~CSensorsCtl();
#ifdef SENSORSCTL_CLASS_DELETE   // Sensors.h: only the sensors TUs see the class operator delete (the scene's new keeps the global one)
    static void operator delete(void* p);   // FITTED (fableL12): defined at the end of Sensors.cpp, see there
#endif
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int a, unsigned int b);
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera* cam, Transform3D* tr, bool b);

    void UpdateSensorStates(float dt);
    void UpdateSensors(float dt);
    void UpdateOmniscient();
    void Detect(struct SSubController* obj, struct sUnitContact* contact, CUnit* target, struct CSensorsObj* holder,
                unsigned long now, float dt);
};

#endif
