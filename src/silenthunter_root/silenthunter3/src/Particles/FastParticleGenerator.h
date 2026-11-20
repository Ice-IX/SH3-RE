// FastParticleGenerator.h - Particles.act (__FILE__ e:\...\src\particles\FastParticleGenerator.h,
// included relative to the TU): the "FastParticleGenerator" render controller, whose bitmap
// particles are point sprites animated by the ParticlesProgram vertex program.
// Keep line 106 (FastParticleGenerator::Clone) and line 125 (FastParticleGeneratorClass::CreateInstance).
#ifndef PARTICLES_FASTPARTICLEGENERATOR_H
#define PARTICLES_FASTPARTICLEGENERATOR_H
#include "ParticleGenerator.h"

#define FASTPARTICLEGENERATOR_CLASSID   0x39eeeba5

struct FastParticleParam            // ParticleParam with 5 keys (the vertex program's constant budget)
{
    float    Value;
    float    Variation;
    ScaleKey OverLife[5];
};

struct FastColorKey                 // {float LifeTime;color Color;float Opacity;}
{
    float        LifeTime;
    unsigned int Color;
    float        Opacity;
};

struct FastBitmapParticle           // one "BitmapParticles" description of a FastParticleGenerator
{
    int               m_Blending;       // +0x000 BLEND_ALPHA, BLEND_ADD, BLEND_MULTIPLY
    char              m_Name[16];       // +0x004
    int               m_MaxParticles;   // +0x014 size of the description's vertex ring
    float             m_fTime;          // +0x018 time to the next creation
    float             m_fInterval;      // +0x01C creation interval
    float             m_Life[2];        // +0x020 {Life, Variation}, seconds
    FastParticleParam m_Creation;       // +0x028 Rate, particles per second
    FastParticleParam m_Velocity;       // +0x058 engine units / second
    FastParticleParam m_Weight;         // +0x088 downward acceleration factor
    float             m_SpeedDirection[3]; // +0x0B8
    float             m_WindCoef;       // +0x0C4
    float             m_InertiaCoef;    // +0x0C8
    float             m_GlobalColorScale; // +0x0CC 0: white, 1: full scene light colour
    int               m_nParticles;     // +0x0D0 particles alive
    int               m_nMaxUsed;       // +0x0D4 peak of m_nParticles
    int               m_nUsed;          // +0x0D8 vertices written since the last upload (BeforeRender)
    bool              m_Report;         // +0x0DC
    int               m_nFirst;         // +0x0E0 ring buffer of vertices [m_nFirst, m_nLast)
    int               m_nLast;          // +0x0E4
    int               m_nBase;          // +0x0E8 first vertex in the geometry
    bool              m_DepthTest;      // +0x0EC
    bool              m_LocalMovement;  // +0x0ED
    sMaterial        *m_Material;       // +0x0F0
    FastParticleParam m_Size;           // +0x0F4
    FastParticleParam m_Opacity;        // +0x124
    FastColorKey      m_Color[5];       // +0x154
};

ENG_ASSERT_SIZE(FastBitmapParticle, 0x190);
ENG_ASSERT_OFFSET(FastBitmapParticle, m_Report, 0xDC);
ENG_ASSERT_OFFSET(FastBitmapParticle, m_nParticles, 0xD0);
ENG_ASSERT_OFFSET(FastBitmapParticle, m_Material, 0xF0);
ENG_ASSERT_OFFSET(FastBitmapParticle, m_Color, 0x154);

// One particle while it is created (FastParticleGenerator::Update): the vertex data of the
// ParticlesProgram point sprite.
struct FastParticle
{
    float m_fTime;              // +0x00
    float m_fRate;              // +0x04 1 / life
    float m_fSize;              // +0x08
    float m_fOpacity;           // +0x0C
    float m_fWeight;            // +0x10
    float m_fVelocity;          // +0x14
    float m_Dir[3];             // +0x18
    float m_Pos[3];             // +0x24
};

// the generator's point sprites
struct FastParticleGeometry : public sPointSpriteGeometry
{
    // implicit constructor (sPointSpriteGeometry(0)): generated at its first use in Action, with the vftable
};

class FastParticleGenerator : public ParticleGeneratorBase
{
public:
    FastBitmapParticle *m_pBitmapParticles; // +0x98
    int                 m_nBitmapParticles; // +0x9C
    float               m_SphereRadius;     // +0xA0 fixed bounding sphere (frustum test), default 2
    sObject            *m_pOwner;           // +0xA4
    float               m_WorldWind[3];     // +0xA8 as in ParticleGenerator
    float               m_LocalWindTotal[3]; // +0xB4
    float               m_Velocity[3];      // +0xC0 smoothed generator velocity, world space
    float               m_LocalVelocity[3]; // +0xCC
    float               m_LastPos[3];       // +0xD8 generator position at the previous Action
    float               m_Pos[3];           // +0xE4 interpolated position of a particle created this frame
    bool                m_bInit;            // +0xF0
    float               m_MaxParticleSize;  // +0xF4 on-screen pixels, 0: the engine default
    bool                m_UseShipWakeColor; // +0xF8 colour = ShipWakeColor instead of the scene light
    bool                m_bShipWake;        // +0xF9 message 0xb858fe17
    float               m_fTime;            // +0xFC generator clock, seconds (vertex program c7.z)

    FastParticleGenerator(sRuntimeInstance **list, sObject *owner);
    FastParticleGenerator(FastParticleGenerator &other);
    virtual ~FastParticleGenerator();
    virtual unsigned int GetClassID() { return FASTPARTICLEGENERATOR_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == FASTPARTICLEGENERATOR_CLASSID || ParticleGeneratorBase::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) FastParticleGenerator(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    void Update(FastBitmapParticle *bmp, int n, float dt);
};

ENG_ASSERT_SIZE(FastParticleGenerator, 0x100);
ENG_ASSERT_OFFSET(FastParticleGenerator, m_bInit, 0xF0);
ENG_ASSERT_OFFSET(FastParticleGenerator, m_fTime, 0xFC);
// runtime class "FastParticleGenerator" (category 1001)
class FastParticleGeneratorClass : public CRuntimeProps
{
public:
    FastParticleGeneratorClass();
    virtual unsigned int GetClassID() { return FASTPARTICLEGENERATOR_CLASSID; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1) { return new(__FILE__, __LINE__) FastParticleGenerator(list, (sObject *)id0); }
};

#endif // PARTICLES_FASTPARTICLEGENERATOR_H
