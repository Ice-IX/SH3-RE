// GeneratorControl.h - particle generator controls (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\GeneratorControl.h").
// EngAlloc lines 27, 36 (FastGenHeightControl) and 74, 83 (FastGenSpeedControl) are attested.
#ifndef ENVSIM_GENERATORCONTROL_H
#define ENVSIM_GENERATORCONTROL_H
#include "EnvSim.h"

#define FASTGENHEIGHTCONTROL_CLASSID 0xF4E9E843
#define FASTGENSPEEDCONTROL_CLASSID  0xE4B7F4E3
#define FASTPARTICLEGENERATOR_CLASSID 0x39EEEBA5     // the controllers it drives (Particles.act)

// Stops the fast particle generators of its object while the object is below Min or above Max.
class FastGenHeightControl : public sController
{
public:
    bool  m_bInit;                  // +0x40
    float m_fMin;                   // +0x44  "Min" (0)
    float m_fMax;                   // +0x48  "Max" (1)
    bool  m_bStopped;               // +0x4C  (true)

    FastGenHeightControl(sRuntimeInstance **list) : sController(list) { m_fMin = 0; m_fMax = 1.0f; m_bInit = false; m_bStopped = true; }
    FastGenHeightControl(FastGenHeightControl &other) : sController(other)
    {
        m_fMin = other.m_fMin; m_fMax = other.m_fMax; m_bInit = false; m_bStopped = true;
    }
    virtual ~FastGenHeightControl() {}
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) FastGenHeightControl(*this); }
    virtual unsigned int GetClassID(); virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass(); virtual void Action(float dt);
};
class FastGenHeightControlClass : public CRuntimeProps
{
public:
    FastGenHeightControlClass();
    virtual unsigned int GetClassID() { return FASTGENHEIGHTCONTROL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new(__FILE__, __LINE__) FastGenHeightControl(list); }
};

// The generator parameters it scales (also saved per generator in m_pSaved).
struct FastGenParams
{
    float velocity, weight, size, opacity, life, density;
    float wind[3];
};

// Interpolates the fast particle generators' parameters between their own values (at Min speed)
// and MinParameters (at Max speed).
class FastGenSpeedControl : public sController
{
public:
    bool           m_bInit;         // +0x40
    float          m_fMin;          // +0x44  "Min"
    float          m_fMax;          // +0x48  "Max"
    int            m_nSaved;        // +0x4C
    FastGenParams *m_pSaved;        // +0x50  the generators' own parameters
    FastGenParams  m_Params;        // +0x54  "MinParameters"
    float          m_vWind2[3];     // +0x78  "LocalWind2"
    float          m_f84;           // +0x84
    float          m_f88;           // +0x88

    FastGenSpeedControl(sRuntimeInstance **list, sObject *owner);
    FastGenSpeedControl(FastGenSpeedControl &other);
    virtual ~FastGenSpeedControl() { if (m_pSaved) EngFree(m_pSaved); }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    //
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) FastGenSpeedControl(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};
class FastGenSpeedControlClass : public CRuntimeProps
{
public:
    FastGenSpeedControlClass();
    virtual unsigned int GetClassID() { return FASTGENSPEEDCONTROL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) FastGenSpeedControl(list, (sObject *)id0); }
};

// The fast particle generator (Particles.act) as these controls see it.  FITTED: the names.
struct FastGenView
{
    char  _pad[0x44];
    float life;                     // +0x44
    float density;                  // +0x48
    float velocity;                 // +0x4C
    float weight;                   // +0x50
    float size;                     // +0x54
    float _unk_0x58;
    float opacity;                  // +0x5C
    float _unk_0x60;
    float wind[3];                  // +0x64
    char  _pad_0x70[0x8D - 0x70];
    bool  stopped;                  // +0x8D
    char  _pad_0x8e[0xC0 - 0x8E];
    float dir[3];                   // +0xC0
};

#endif
