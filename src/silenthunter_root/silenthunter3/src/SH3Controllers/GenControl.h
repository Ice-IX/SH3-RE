// GenControl.h - "DataType" (identification user data) and the particle generator controllers
// "GenHeightControl", "GenSpeedControl", "GenInvisibleControl" (__FILE__ "e:\ubi_projects\
// silenthunter_root\silenthunter3\src\sh3controllers\GenControl.h"; EngAlloc lines 25, 33, 57, 66,
// 96, 105, 128 and 137 must stay).  GenHeightControl and GenSpeedControl share one class id in the
// original.  Names not attested except the class and property names.
#ifndef SH3CONTROLLERS_GENCONTROL_H
#define SH3CONTROLLERS_GENCONTROL_H
#include "SH3CtlCommon.h"
#define DATATYPE_CLASSID     0x3066916D
#define GENHEIGHT_CLASSID    0x30590CAA
#define GENSPEED_CLASSID     0x30590CAA   // sic: the same id as GenHeightControl
#define GENINVISIBLE_CLASSID 0x3080DE39

class DataTypeUD : public sRuntimeInstance
{
public:
    char m_Type[0x20], m_AppliesOn[0x20];   // +0x18 "type", +0x38 "applies_on"
    DataTypeUD(sRuntimeInstance **list, unsigned int id);
    DataTypeUD(DataTypeUD &other) : sRuntimeInstance(other) { memcpy(m_Type, other.m_Type, sizeof(m_Type)); memcpy(m_AppliesOn, other.m_AppliesOn, sizeof(m_AppliesOn)); }
    virtual ~DataTypeUD() {}
    virtual unsigned int GetClassID() { return DATATYPE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == DATATYPE_CLASSID || sRuntimeInstance::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) DataTypeUD(*this); }
};

class DataTypeClass : public CRuntimeProps
{
public:
    DataTypeClass();
    virtual unsigned int GetClassID() { return DATATYPE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id, unsigned int) { return new(__FILE__, __LINE__) DataTypeUD(list, id); }
};

// stops the particle generators outside [Min, Max] of the height
class GenHeightControl : public sController
{
public:
    bool  m_bStopped;               // +0x40
    float m_fMin;                   // +0x44  "Min"
    float m_fMax;                   // +0x48  "Max"

    GenHeightControl(sRuntimeInstance **list) : sController(list) { m_fMin = 0; m_fMax = 1.0f; m_bStopped = false; }
    GenHeightControl(GenHeightControl &other) : sController(other) { m_fMin = other.m_fMin; m_fMax = other.m_fMax; m_bStopped = false; }
    virtual ~GenHeightControl() {}
    virtual unsigned int GetClassID() { return GENHEIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == GENHEIGHT_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) GenHeightControl(*this); }
};

class GenHeightControlClass : public CRuntimeProps
{
public:
    GenHeightControlClass();
    virtual unsigned int GetClassID() { return GENHEIGHT_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) GenHeightControl(list); }
};

// interpolates the generators' parameters between the speed limits
class GenSpeedControl : public sController
{
public:
    bool  m_bInit;                  // +0x40
    float m_fMin;                   // +0x44  "Min"
    float m_fMax;                   // +0x48  "Max"
    char  m_Saved[0xA8];            // +0x4C  the generators' original parameters

    GenSpeedControl(sRuntimeInstance **list) : sController(list) { m_fMin = 0; m_fMax = 0.5f; m_bInit = false; ResetStab(); }
    GenSpeedControl(GenSpeedControl &other) : sController(other) { m_fMin = other.m_fMin; m_fMax = other.m_fMax; m_bInit = false; ResetStab(); }
    virtual ~GenSpeedControl() {}
    virtual unsigned int GetClassID() { return GENSPEED_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == GENSPEED_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    // COL-87: with the fixes on, Max keeps its property value (so a clone copies the unconverted Max) and the
    // range goes to m_fRange; the saved parameters are bound to the generator they were taken from
    // (m_pSavedGen[k] for record k) instead of the list position.
    bool  m_bRangeSet;              // m_fRange holds the (repeatedly reduced, as the original's m_fMax) range
    float m_fRange;
    sRuntimeInstance *m_pSavedGen[6];
    void ResetStab() { m_bRangeSet = false; m_fRange = 0; for (int k = 0; k < 6; k++) m_pSavedGen[k] = 0; }
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) GenSpeedControl(*this); }
};

class GenSpeedControlClass : public CRuntimeProps
{
public:
    GenSpeedControlClass();
    virtual unsigned int GetClassID() { return GENSPEED_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) GenSpeedControl(list); }
};

class GenInvisibleControl : public sController
{
public:
    bool m_bStopParticles;          // +0x40  "stop_particles"
    bool m_bMakeGlobal;             // +0x41  "make_global"

    GenInvisibleControl(sRuntimeInstance **list) : sController(list) { m_bStopParticles = true; m_bMakeGlobal = true; }
    GenInvisibleControl(GenInvisibleControl &other) : sController(other)
    { m_bStopParticles = other.m_bStopParticles; m_bMakeGlobal = other.m_bMakeGlobal; }
    virtual ~GenInvisibleControl() {}
    virtual unsigned int GetClassID() { return GENINVISIBLE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == GENINVISIBLE_CLASSID || sController::IsKindOf(id); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
//
//
//
//
//
    virtual sRuntimeInstance *Clone()
    { return new(__FILE__, __LINE__) GenInvisibleControl(*this); }
};

class GenInvisibleControlClass : public CRuntimeProps
{
public:
    GenInvisibleControlClass();
    virtual unsigned int GetClassID() { return GENINVISIBLE_CLASSID; }
//
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) GenInvisibleControl(list); }
};

#endif // SH3CONTROLLERS_GENCONTROL_H
