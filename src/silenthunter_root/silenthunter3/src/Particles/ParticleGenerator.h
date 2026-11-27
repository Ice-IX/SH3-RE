// ParticleGenerator.h - Particles.act (__FILE__ e:\...\src\particles\ParticleGenerator.h, included
// relative to the TUs): the generator base class, the particle descriptions of the
// "ParticleGenerator" render controller and the controller itself.  See re/docs/particles.md.
// Keep line 184 (ParticleGenerator::Clone) and line 205 (ParticleGeneratorClass::CreateInstance).
#ifndef PARTICLES_PARTICLEGENERATOR_H
#define PARTICLES_PARTICLEGENERATOR_H
#include "../property/property.h"
KERNEL_API inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }  // exported by Kernel.dll; clients only inline it

#define PARTICLEGENERATORBASE_CLASSID   0xb056fa34
#define PARTICLEGENERATOR_CLASSID       0x2d4176a5

#define OFS(T, m) (&((T *)0)->m)

// Run modes of a generator (property RunMode)
enum { RUN_STOP, RUN_LOOP, RUN_INFINITY };

struct ScaleKey                     // {float LifeTime=1/*0..1*/;float Scale=1;}
{
    float LifeTime;
    float Scale;
};

// a parameter with a creation variation and a scale evolution over the particle's life
struct ParticleParam
{
    float    Value;
    float    Variation;
    ScaleKey OverLife[6];
};

struct ColorKey                     // {float LifeTime;color Color;}
{
    float        LifeTime;
    unsigned int Color;
};

// common part of the bitmap and object particle descriptions (BitmapParticles, ObjectParticles)
struct ParticleDesc
{
    int           m_Blending;           // +0x000 BLEND_ALPHA, BLEND_ADD, BLEND_MULTIPLY (bitmap particles only)
    char          m_Name[16];           // +0x004
    int           m_MaxParticles;       // +0x014 pool size cap (<= 0: only the estimate of CreateParticles)
    void         *m_pParticles;         // +0x018 particle array (m_MaxParticles elements)
    int           m_nFree;              // +0x01C first free particle (byte offset in m_pParticles, -1: none)
    int           m_nFirst;             // +0x020 first used particle (byte offset, -1: none)
    float         m_fTime;              // +0x024 time to the next creation (seconds)
    float         m_fInterval;          // +0x028 creation interval variation (random offset, seconds)
    float         m_Life[2];            // +0x02C {Life, Variation}, seconds
    ParticleParam m_Creation;           // +0x034 Rate (particles per second); OverLife over the GENERATOR's age
    ParticleParam m_Velocity;           // +0x06C engine units / second along SpeedDirection
    ParticleParam m_Weight;             // +0x0A4 "Kg": integrated as a downward acceleration (fall += w * dt)
    ParticleParam m_Spin;               // +0x0DC degrees around SpinAxis (radians once created)
    float         m_SpinAxis[3];        // +0x114
    float         m_InitialRot[3][3];   // +0x120 InitialRot (degrees) in [0]; replaced by its rotation
                                        //        matrix by the first CreateParticles
    int           m_Alignement;         // +0x144 0 LOOKATCAMERA, 1 MOTIONALIGNED, 2 WORLDALIGNED, 3 RANDOM
    float         m_Direction[3];       // +0x148 particle axis for WORLDALIGNED
    float         m_SpeedDirection[3];  // +0x154 initial velocity direction (generator space)
    float         m_RandomInterval[2];  // +0x160 {min, max} seconds between random speed kicks
    float         m_Dispersion[2];      // +0x168 {min, max} size of a kick (random direction)
    float         m_WindCoef;           // +0x170 0: not moved by the wind
    float         m_InertiaCoef;        // +0x174 share of the generator's velocity a particle inherits
    float         m_GlobalColorScale;   // +0x178 scene light: I = ((Factor + 1) * Light - 1) * Scale + 1
    float         m_GlobalColorFactor;  // +0x17C
    int           m_nParticles;         // +0x180 particles alive
    int           m_nMaxUsed;           // +0x184 peak of m_nParticles (logged at destruction when Report is set)
    bool          m_Renormalize;        // +0x188 renormalise the direction after a random kick
    bool          m_bRotate;            // +0x189 InitialRot is not null: apply m_InitialRot
    bool          m_Report;             // +0x18A
};

struct BitmapParticle : public ParticleDesc
{
    int           m_Run;                // +0x18C bitmap sequence: 0 RUN_LOOP, 1 RUN_REFLECT, 2 RUN_STOP
    float         m_RefPoint[2];        // +0x190 pivot in the bitmap, (0,0) = bottom left, (1,1) = top right
    float         m_fRefMax;            // +0x198 largest distance of the reference point to a border
    int           m_StartFrame;         // +0x19C
    int           m_Frames;             // +0x1A0 frames of the sequence, laid out in XTiles x YTiles tiles
    int           m_XTiles;             // +0x1A4
    int           m_YTiles;             // +0x1A8
    float         m_FPS;                // +0x1AC sequence frames per second (scaled by LifeScale)
    bool          m_Forward;            // +0x1B0 initial play direction
    bool          m_DepthWrite;         // +0x1B1
    bool          m_DepthTest;          // +0x1B2
    bool          m_LocalMovement;      // +0x1B3
    sMaterial    *m_Material;           // +0x1B4
    float         m_AspectRatio;        // +0x1B8 height / width
    ParticleParam m_Size;               // +0x1BC width in engine units
    ParticleParam m_Opacity;            // +0x1F4 0..1
    ColorKey      m_Color[6];           // +0x22C colour over the particle's life
    float         m_TileSize[2];        // +0x25C 1/XTiles, 1/YTiles
};

// the geometry of a generator's object (bounding box only, the particles are drawn by BeforeRender)
struct ParticleGeometry : public sGeometry
{
    // implicit constructor (sGeometry(0)): generated at its first use in Action, with the vftable
};

struct ObjectParticle : public ParticleDesc
{
    sObject      *m_Object;             // +0x18C template object; each particle is a clone of its hierarchy
};

ENG_ASSERT_SIZE(ParticleDesc, 0x18C);
ENG_ASSERT_OFFSET(ParticleDesc, m_Spin, 0xDC);
ENG_ASSERT_OFFSET(ParticleDesc, m_nParticles, 0x180);
ENG_ASSERT_OFFSET(ParticleDesc, m_Report, 0x18A);
ENG_ASSERT_SIZE(BitmapParticle, 0x264);
ENG_ASSERT_OFFSET(BitmapParticle, m_Material, 0x1B4);
ENG_ASSERT_OFFSET(BitmapParticle, m_Color, 0x22C);
ENG_ASSERT_SIZE(ObjectParticle, 0x190);

// The generator: run mode, life, global scales, wind and emission area shared by the
// FastParticleGenerator and the ParticleGenerator.
class ParticleGeneratorBase : public sRenderController
{
public:
    int    m_RunMode;               // +0x40 RUN_STOP / RUN_LOOP / RUN_INFINITY: what happens when m_fAge reaches 1
    float  m_LifeScale;             // +0x44 global scales applied to every particle description
    float  m_DensityScale;          // +0x48
    float  m_VelocityScale;         // +0x4C
    float  m_WeightScale;           // +0x50
    float  m_SizeScale;             // +0x54
    float  m_SpinScale;             // +0x58
    float  m_OpacityScale;          // +0x5C
    float  m_LifeTime;              // +0x60 generator life, seconds
    float  m_LocalWind[3];          // +0x64 wind in generator space, units / second
    float  m_GlobalWind[3];         // +0x70 wind in world space, units / second
    float  m_DepthBias;             // +0x7C transparency sorting bias (copied to the object)
    float  m_fAge;                  // +0x80 0..1 over LifeTime
    float  m_EmissionArea[2];       // +0x84 {Radius, SolidAngle}
    bool   m_bDead;                 // +0x8C despite the name: set while particles are alive (the object is removed when it stays false)
    bool   m_bStopped;              // +0x8D RUN_STOP reached: no more emission
    bool   m_Transparent;           // +0x8E
    bool   m_NoDeleteChildren;      // +0x8F
    float  m_fDensity;              // +0x90 density modifier (game menu), set by the owner
    bool   m_IsDensityModifierActive; // +0x94

    ParticleGeneratorBase(sRuntimeInstance **list, sObject *owner);
    ParticleGeneratorBase(ParticleGeneratorBase &other);
    virtual unsigned int GetClassID() { return PARTICLEGENERATORBASE_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == PARTICLEGENERATORBASE_CLASSID || sRenderController::IsKindOf(classID); }
};

ENG_ASSERT_SIZE(ParticleGeneratorBase, 0x98);
ENG_ASSERT_OFFSET(ParticleGeneratorBase, m_fDensity, 0x90);

// ParticleGenerator below: runtime class "ParticleGenerator" (category 1001), CPU-simulated
// bitmap particles (sprites, BitmapParticle) and object particles (clones of an object)
struct Particle                        // head of an element of ParticleDesc::m_pParticles
{
    int   next;                         // +0x00 next particle (byte offset, -1: none)
    float age;                          // +0x04 0..1 over the particle's life
    float invLife;                      // +0x08 1 / life
}; class ParticleGenerator; typedef void (*ParticleUpdate)(Particle *p, ParticleDesc *d, ParticleGenerator *g, float dt);
// ParticleUpdate: initialises a particle created this frame (age 0) or moves a live one by dt;
// CreateParticles calls UpdateBitmapParticle or UpdateObjectParticle through it.
class ParticleGenerator : public ParticleGeneratorBase
{
public:
    BitmapParticle *m_pBitmapParticles; // +0x98
    int             m_nBitmapParticles; // +0x9C
    ObjectParticle *m_pObjectParticles; // +0xA0
    int             m_nObjectParticles; // +0xA4
    float           m_BBox[6];          // +0xA8 the object's initial bounding box {min, max}, restored before each frame
    sObject        *m_pOwner;           // +0xC0
    float           m_WorldWind[3];     // +0xC4 local + global wind in world space
    float           m_LocalWindTotal[3]; // +0xD0 the same in generator space
    float           m_Velocity[3];      // +0xDC smoothed generator velocity, world space, units / second
    float           m_LocalVelocity[3]; // +0xE8 the same in generator space
    float           m_LastPos[3];       // +0xF4 generator position at the previous Action
    float           m_Pos[3];           // +0x100 interpolated position of a particle created this frame
    bool            m_bInit;            // +0x10C pools and geometry set up (first Action done)
    bool            m_bHidden;          // +0x10D the owner answered Message 0xc: no emission
    // COL-88 (stage 2): the bitmap / object descriptions' InitialRot already holds its matrix (a clone copies the
    // converted descriptions, and must not convert them again)
    bool            m_bStabRotBitmap;
    bool            m_bStabRotObject;

    ParticleGenerator(sRuntimeInstance **list, sObject *owner);
    ParticleGenerator(ParticleGenerator &other);
    virtual ~ParticleGenerator();
    virtual unsigned int GetClassID() { return PARTICLEGENERATOR_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == PARTICLEGENERATOR_CLASSID || ParticleGeneratorBase::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ParticleGenerator(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual void Action(float dt);
    virtual void Reset();
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool); void CreateParticles(ParticleDesc *d, int n, float dt, ParticleUpdate update, int size, int descSize);
};

ENG_ASSERT_SIZE(ParticleGenerator, 0x110);
ENG_ASSERT_OFFSET(ParticleGenerator, m_pOwner, 0xC0);
ENG_ASSERT_OFFSET(ParticleGenerator, m_bInit, 0x10C);
ENG_ASSERT_OFFSET(ParticleGenerator, m_pObjectParticles, 0xA0);
ENG_ASSERT_OFFSET(ParticleGenerator, m_LastPos, 0xF4);
ENG_ASSERT_OFFSET(ParticleGenerator, m_bHidden, 0x10D);

// runtime class "ParticleGenerator" (category 1001)
class ParticleGeneratorClass : public CRuntimeProps
{
public:
    ParticleGeneratorClass();
    virtual unsigned int GetClassID() { return PARTICLEGENERATOR_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1) { return new(__FILE__, __LINE__) ParticleGenerator(list, (sObject *)id0); }
};

#endif // PARTICLES_PARTICLEGENERATOR_H
