// ParticleGenerator.cpp - Particles.act (__FILE__ .\ParticleGenerator.cpp): the generator base
// class and the "ParticleGenerator" render controller (bitmap and object particles).
// See ParticleGenerator.h and re/docs/particles.md.  EngAlloc lines 75-218 (the property tree),
// 241, 245, 320, 435, 438: keep them.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ParticleGenerator.h"
#include "../Stability/Stability.h"
// FUNCTION: PARTICLES 0x10007f70
ParticleGeneratorBase::ParticleGeneratorBase(sRuntimeInstance **list, sObject *owner) : sRenderController(list)
{
    m_RunMode = RUN_STOP;
    m_LifeScale = 1.0f;
    m_DensityScale = 1.0f;
    m_VelocityScale = 1.0f;
    m_WeightScale = 1.0f;
    m_SizeScale = 1.0f;
    m_SpinScale = 1.0f;
    m_OpacityScale = 1.0f;
    m_LifeTime = 10.0f;
    m_bDead = false;
    m_bStopped = false;
    m_Transparent = true;
    m_NoDeleteChildren = false;
    for (int i = 2; i >= 0; i--) m_LocalWind[i] = 0; // FITTED loop form (codegen-recipes item 40): keeps the m_fDensity store after the winds
    for (int j = 2; j >= 0; j--) m_GlobalWind[j] = 0;
    m_fDensity = 1.0f;
    m_DepthBias = 0;
    m_fAge = 0;
    m_EmissionArea[0] = 0;
    m_EmissionArea[1] = 0;
    m_IsDensityModifierActive = true;
    if (owner)
        owner->Message(0xd, (unsigned int)&m_fDensity, 0);
}

// FUNCTION: PARTICLES 0x10008080
ParticleGeneratorBase::ParticleGeneratorBase(ParticleGeneratorBase &other) : sRenderController(other)
{
    m_RunMode = other.m_RunMode;
    m_LifeScale = other.m_LifeScale;
    m_DensityScale = other.m_DensityScale;
    m_VelocityScale = other.m_VelocityScale;
    m_WeightScale = other.m_WeightScale;
    m_SizeScale = other.m_SizeScale;
    m_SpinScale = other.m_SpinScale;
    m_OpacityScale = other.m_OpacityScale;
    m_LifeTime = other.m_LifeTime;
    m_bDead = false;
    m_bStopped = other.m_bStopped;
    m_Transparent = other.m_Transparent;
    m_NoDeleteChildren = other.m_NoDeleteChildren;
    m_LocalWind[0] = other.m_LocalWind[0];
    m_LocalWind[1] = other.m_LocalWind[1];
    m_LocalWind[2] = other.m_LocalWind[2];
    m_GlobalWind[0] = other.m_GlobalWind[0];
    m_GlobalWind[1] = other.m_GlobalWind[1];
    m_GlobalWind[2] = other.m_GlobalWind[2];
    m_DepthBias = other.m_DepthBias;
    m_fAge = 0;
    m_EmissionArea[0] = other.m_EmissionArea[0];
    m_EmissionArea[1] = other.m_EmissionArea[1];
    m_fDensity = other.m_fDensity;
    m_IsDensityModifierActive = other.m_IsDensityModifierActive;
}

// The "ParticleGenerator" property tree: the parameters the controller's saved data can set
// (names, types, defaults and help texts as the editor shows them).  Generated from the binary (re/tools/pt_props.py / pt_gen.py): one `new` per line, so
// that each EngAlloc line number matches the original (lines 75-218 must not move).
// FUNCTION: PARTICLES 0x100046c0
ParticleGeneratorClass::ParticleGeneratorClass()
{
    ExportClass("ParticleGenerator", "ParticleGenerator Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("IsDensityModifierActive", "bool?=1", "Density modifier(game menu) is active or not", OFS(ParticleGenerator, m_IsDensityModifierActive), 1,
        new(__FILE__, __LINE__) CCopyProp("EmissionArea", "struct{float Radius;float SolidAngle/*In degrees*/;}", "Emission area(circular) radius and solid angle. Direction is along generator's Y axix (up)", OFS(ParticleGenerator, m_EmissionArea), 8,
        new(__FILE__, __LINE__) CCopyProp("LifeTime", "float", "Life time for the generator, in seconds. The generator is destroyed when all particles are destroyed.", OFS(ParticleGenerator, m_LifeTime), 4,
        new(__FILE__, __LINE__) CCopyProp("NoDeleteChildren", "bool", "No delete children when destroy the owner object.", OFS(ParticleGenerator, m_NoDeleteChildren), 1,
        new(__FILE__, __LINE__) CCopyProp("RunMode", "enum{RUN_STOP,RUN_LOOP,RUN_INFINITY}", "Run mode for the generator.", OFS(ParticleGenerator, m_RunMode), 4,
        new(__FILE__, __LINE__) CCopyProp("Transparent", "bool", "Use transparency sorting", OFS(ParticleGenerator, m_Transparent), 1,
        new(__FILE__, __LINE__) CCopyProp("DepthBias", "float", "Depth bias for transparency sorting", OFS(ParticleGenerator, m_DepthBias), 4,
        new(__FILE__, __LINE__) CGroupProp("Wind", "Wind speed, local and global", 0,
        new(__FILE__, __LINE__) CCopyProp("LocalWind", "struct{float x=0;float y=0;float z=0;}", "Wind speed in generator's space", OFS(ParticleGenerator, m_LocalWind), 12,
        new(__FILE__, __LINE__) CCopyProp("GlobalWind", "struct{float x=0;float y=0;float z=0;}", "Wind speed in global space", OFS(ParticleGenerator, m_GlobalWind), 12, NULL)),

        new(__FILE__, __LINE__) CGroupProp("GlobalScale", "Global scale coefficients for all subparticles", 0,
        new(__FILE__, __LINE__) CCopyProp("LifeScale", "float", "Particle life scale", OFS(ParticleGenerator, m_LifeScale), 4,
        new(__FILE__, __LINE__) CCopyProp("DensityScale", "float", "Global density (number) scale", OFS(ParticleGenerator, m_DensityScale), 4,
        new(__FILE__, __LINE__) CCopyProp("VelocityScale", "float", "Global velocity scale", OFS(ParticleGenerator, m_VelocityScale), 4,
        new(__FILE__, __LINE__) CCopyProp("WeightScale", "float", "Global weight scale", OFS(ParticleGenerator, m_WeightScale), 4,
        new(__FILE__, __LINE__) CCopyProp("SizeScale", "float", "Global size scale", OFS(ParticleGenerator, m_SizeScale), 4,
        new(__FILE__, __LINE__) CCopyProp("SpinScale", "float", "Global spin scale", OFS(ParticleGenerator, m_SpinScale), 4, NULL)))))),

        new(__FILE__, __LINE__) CListProp("BitmapParticles", "List with bitmap particles", OFS(ParticleGenerator, m_pBitmapParticles), OFS(ParticleGenerator, m_nBitmapParticles), sizeof(BitmapParticle),
        new(__FILE__, __LINE__) CGroupProp(NULL, NULL, 0,
        new(__FILE__, __LINE__) CCopyProp("Name", "string", "Particle name (max 15 chars)", OFS(BitmapParticle, m_Name), 16,
        new(__FILE__, __LINE__) CCopyProp("Report", "bool", "Report the maximum number of particles used.", OFS(BitmapParticle, m_Report), 1,
        new(__FILE__, __LINE__) CCopyProp("Blending", "enum{BLEND_ALPHA, BLEND_ADD, BLEND_MULTIPLY}", "Blending mode", OFS(BitmapParticle, m_Blending), 4,
        new(__FILE__, __LINE__) CCopyProp("DepthWrite", "bool", "Enable depth buffer write", OFS(BitmapParticle, m_DepthWrite), 1,
        new(__FILE__, __LINE__) CCopyProp("DepthTest", "bool?=1", "Enable depth buffer test", OFS(BitmapParticle, m_DepthTest), 1,
        new(__FILE__, __LINE__) CCopyProp("Alignement", "enum{LOOKATCAMERA, MOTIONALIGNED, WORLDALIGNED, RANDOM}", "Alignement mode", OFS(BitmapParticle, m_Alignement), 4,
        new(__FILE__, __LINE__) CCopyProp("Direction", "struct{float x=0;float y=1;float z=0;}", "particle's -Z axis direction for WORLD aligned particles. For MOTION aligned, -Z is speed aligned", OFS(BitmapParticle, m_Direction), 12,
        new(__FILE__, __LINE__) CCopyProp("RefPoint", "struct{float x=0.5; float y=0.5;}", "Bitmap Refrerrence Point. (0,0)=down left", OFS(BitmapParticle, m_RefPoint), 8,
        new(__FILE__, __LINE__) CCopyProp("LocalMovement", "bool?=1", "Particle movement: true = generator's space, false = in global space", OFS(BitmapParticle, m_LocalMovement), 1,
        new(__FILE__, __LINE__) CGroupProp("SequenceParameters", "Parameters for bitmap sequences", 0,
        new(__FILE__, __LINE__) CCopyProp("Run", "enum{RUN_LOOP, RUN_REFLECT, RUN_STOP}", "Run mode", OFS(BitmapParticle, m_Run), 4,
        new(__FILE__, __LINE__) CCopyProp("StartFrame", "int", "Start frame", OFS(BitmapParticle, m_StartFrame), 4,
        new(__FILE__, __LINE__) CCopyProp("Forward", "bool?=1", "Initial play direction", OFS(BitmapParticle, m_Forward), 1,
        new(__FILE__, __LINE__) CCopyProp("Frames", "int?=1", "Total number of frames in bitmap", OFS(BitmapParticle, m_Frames), 4,
        new(__FILE__, __LINE__) CCopyProp("XTiles", "int?=1", "Horrizontal tiles", OFS(BitmapParticle, m_XTiles), 4,
        new(__FILE__, __LINE__) CCopyProp("YTiles", "int?=1", "Verticla tiles", OFS(BitmapParticle, m_YTiles), 4,
        new(__FILE__, __LINE__) CCopyProp("FPS", "float?=10", "Frames per second", OFS(BitmapParticle, m_FPS), 4, NULL))))))),

        new(__FILE__, __LINE__) CInstanceProp("Material", "material", "Particle material.", OFS(BitmapParticle, m_Material), (sRuntimeInstance **)&sMaterial::globallist, NULL, NULL,
        new(__FILE__, __LINE__) CCopyProp("MaxParticles", "int?=100", "Maximum number of particles", OFS(BitmapParticle, m_MaxParticles), 4,
        new(__FILE__, __LINE__) CCopyProp("Life", "struct{float Life=2/*Particle's medium life, in seconds*/;float Variation=0/*In seconds*/;}", "Particle life parameters", OFS(BitmapParticle, m_Life), 8,
        new(__FILE__, __LINE__) CGroupProp("Creation", "Particle creation parameters", 0,
        new(__FILE__, __LINE__) CCopyProp("Rate", "float?=10", "Particles per second (PPS)", OFS(BitmapParticle, m_Creation.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float?=0", "Generation interval variation (+/-random percent from current rate) (0..1)", OFS(BitmapParticle, m_Creation.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Rate evolution over GENERATOR's life (linear interpolation)", OFS(BitmapParticle, m_Creation.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Size scale over generator's life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Size", "Parameters for particle size", 0,
        new(__FILE__, __LINE__) CCopyProp("AspectRatio", "float?=1", "y/x", OFS(BitmapParticle, m_AspectRatio), 4,
        new(__FILE__, __LINE__) CCopyProp("Size", "float?=0.05", "Initial x size, in engine units", OFS(BitmapParticle, m_Size.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Creation size variation", OFS(BitmapParticle, m_Size.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Size evolution over life (linear interpolation)", OFS(BitmapParticle, m_Size.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Size scale over life", 0, 8, NULL), NULL)))),


        new(__FILE__, __LINE__) CGroupProp("Velocity", "Parameters for particle velocity", 0,
        new(__FILE__, __LINE__) CCopyProp("SpeedDirection", "struct{float vx=0;float vy=1;float vz=0;}", "Initial velocity direction", OFS(BitmapParticle, m_SpeedDirection), 12,
        new(__FILE__, __LINE__) CCopyProp("Velocity", "float?=0.5", "Initial velocity, in engine units/second", OFS(BitmapParticle, m_Velocity.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial velocity variation", OFS(BitmapParticle, m_Velocity.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Velocity evolution over life (linear interpolation)", OFS(BitmapParticle, m_Velocity.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Velocity scale over life", 0, 8, NULL), NULL)))),


        new(__FILE__, __LINE__) CGroupProp("Weight", "Parameters for particle weight", 0,
        new(__FILE__, __LINE__) CCopyProp("Weight", "float", "Initial medium weight, in Kg", OFS(BitmapParticle, m_Weight.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial weight variation, in Kg", OFS(BitmapParticle, m_Weight.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Weight evolution over life (linear interpolation)", OFS(BitmapParticle, m_Weight.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Weight scale over life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Opacity", "Opacity parameters", 0,
        new(__FILE__, __LINE__) CCopyProp("Opacity", "float?=1", "Particle initial opacity (0..1)", OFS(BitmapParticle, m_Opacity.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial opacity variation(0..1)", OFS(BitmapParticle, m_Opacity.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Opacity evolution over life (linear interpolation)", OFS(BitmapParticle, m_Opacity.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Opacity scale factor*/;}", "Opacity scale over life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Spin", "Spin parameters (rotation around Z axis)", 0,
        new(__FILE__, __LINE__) CCopyProp("InitialRot", "struct{float rotX=0;float rotY=0;float rotZ=0;}", "Initial rotation, in degrees (not used by LOOKAT)", OFS(BitmapParticle, m_InitialRot), 12,
        new(__FILE__, __LINE__) CCopyProp("SpinAxis", "struct{float x=0;float y=0;float z=1;}", "Spin initial axix", OFS(BitmapParticle, m_SpinAxis), 12,
        new(__FILE__, __LINE__) CCopyProp("SpinAngle", "float", "Particle initial spin (deg) around spin axis", OFS(BitmapParticle, m_Spin.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial spin variation(deg)", OFS(BitmapParticle, m_Spin.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Spin evolution over life (linear interpolation)", OFS(BitmapParticle, m_Spin.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Spin scale factor*/;}", "Spin scale over life", 0, 8, NULL), NULL))))),


        new(__FILE__, __LINE__) CArrayProp("Color", "Color evolution over life", OFS(BitmapParticle, m_Color), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;color Color=4294967295/*Particle color*/;}", "Particle color", 0, 8, NULL),

        new(__FILE__, __LINE__) CGroupProp("RandomMotion", "Parameters for speed randomization", 0,
        new(__FILE__, __LINE__) CCopyProp("RandomInterval", "struct{float min=0;float max=0;}", "Random time interval between speed changes", OFS(BitmapParticle, m_RandomInterval), 8,
        new(__FILE__, __LINE__) CCopyProp("Dispersion", "struct{float min=0;float max=0;}", "Perturbation speed dispersion (direction is random)", OFS(BitmapParticle, m_Dispersion), 8,
        new(__FILE__, __LINE__) CCopyProp("Renormalize", "bool", "Renormalize speed after perturbation", OFS(BitmapParticle, m_Renormalize), 1, NULL))),

        new(__FILE__, __LINE__) CCopyProp("WindCoef", "float?=1", "Wind coefficient (0=not affected by wind)", OFS(BitmapParticle, m_WindCoef), 4,
        new(__FILE__, __LINE__) CCopyProp("InertiaCoef", "float?=0", "Coefficient of particle's speed inherited from generator", OFS(BitmapParticle, m_InertiaCoef), 4,
        new(__FILE__, __LINE__) CCopyProp("GlobalColorScale", "float?=1", "Scene light scale for particle color( I = ((<Factor>+1)*Light-1)*<Scale>+1 )", OFS(BitmapParticle, m_GlobalColorScale), 4,
        new(__FILE__, __LINE__) CCopyProp("GlobalColorFactor", "float?=0", "Scene light factor for particle color( I = ((<Factor>+1)*Light-1)*<Scale>+1 )", OFS(BitmapParticle, m_GlobalColorFactor), 4, NULL))))))))))))))))))))))))), NULL),


        new(__FILE__, __LINE__) CListProp("ObjectParticles", "List with object particles", OFS(ParticleGenerator, m_pObjectParticles), OFS(ParticleGenerator, m_nObjectParticles), sizeof(ObjectParticle),
        new(__FILE__, __LINE__) CGroupProp(NULL, NULL, 0,
        new(__FILE__, __LINE__) CCopyProp("Name", "string", "Particle name (max 15 chars)", OFS(ObjectParticle, m_Name), 16,
        new(__FILE__, __LINE__) CCopyProp("Report", "bool", "Report the maximum number of particles used.", OFS(ObjectParticle, m_Report), 1,
        new(__FILE__, __LINE__) CInstanceProp("Object", "object", "3D object referrence", OFS(ObjectParticle, m_Object), (sRuntimeInstance **)&sObject::globallist, NULL, NULL,
        new(__FILE__, __LINE__) CCopyProp("Alignement", "enum{MOTIONALIGNED=1, WORLDALIGNED, RANDOM}", "Alignement mode", OFS(ObjectParticle, m_Alignement), 4,
        new(__FILE__, __LINE__) CCopyProp("Direction", "struct{float x=0;float y=1;float z=0;}", "particle's Z axis direction for WORLD aligned particles. For MOTION aligned, Z is speed aligned", OFS(ObjectParticle, m_Direction), 12,
        new(__FILE__, __LINE__) CCopyProp("MaxParticles", "int?=10", "Maximum number of particles", OFS(ObjectParticle, m_MaxParticles), 4,
        new(__FILE__, __LINE__) CCopyProp("Life", "struct{float Life=2/*Particle's medium life, in seconds*/;float Variation=0/*In seconds*/;}", "Particle life parameters", OFS(ObjectParticle, m_Life), 8,
        new(__FILE__, __LINE__) CGroupProp("Creation", "Particle creation parameters", 0,
        new(__FILE__, __LINE__) CCopyProp("Rate", "float?=10", "Particles per second (PPS)", OFS(ObjectParticle, m_Creation.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float?=0", "Generation interval variation (+/-random percent from current rate) (0..1)", OFS(ObjectParticle, m_Creation.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Rate evolution over GENERATOR's life (linear interpolation)", OFS(ObjectParticle, m_Creation.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Size scale over generator's life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Velocity", "Parameters for particle velocity", 0,
        new(__FILE__, __LINE__) CCopyProp("SpeedDirection", "struct{float vx=0;float vy=1;float vz=0;}", "Initial velocity direction", OFS(ObjectParticle, m_SpeedDirection), 12,
        new(__FILE__, __LINE__) CCopyProp("Velocity", "float?=0.5", "Initial velocity, in engine units/second", OFS(ObjectParticle, m_Velocity.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial velocity variation", OFS(ObjectParticle, m_Velocity.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Velocity evolution over life (linear interpolation)", OFS(ObjectParticle, m_Velocity.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Velocity scale over life", 0, 8, NULL), NULL)))),


        new(__FILE__, __LINE__) CGroupProp("Weight", "Parameters for particle weight", 0,
        new(__FILE__, __LINE__) CCopyProp("Weight", "float", "Initial medium weight, in Kg", OFS(ObjectParticle, m_Weight.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial weight variation, in Kg", OFS(ObjectParticle, m_Weight.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Weight evolution over life (linear interpolation)", OFS(ObjectParticle, m_Weight.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Weight scale over life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Spin", "Spin parameters (rotation around Z axis)", 0,
        new(__FILE__, __LINE__) CCopyProp("InitialRot", "struct{float rotX=0;float rotY=0;float rotZ=0;}", "Initial rotation, in degrees", OFS(ObjectParticle, m_InitialRot), 12,
        new(__FILE__, __LINE__) CCopyProp("SpinAxis", "struct{float x=0;float y=0;float z=1;}", "Spin axix", OFS(ObjectParticle, m_SpinAxis), 12,
        new(__FILE__, __LINE__) CCopyProp("SpinAngle", "float", "Particle initial spin (deg) around spin axis", OFS(ObjectParticle, m_Spin.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial spin variation(deg)", OFS(ObjectParticle, m_Spin.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Spin evolution over life (linear interpolation)", OFS(ObjectParticle, m_Spin.OverLife), 6, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Spin scale factor*/;}", "Spin scale over life", 0, 8, NULL), NULL))))),


        new(__FILE__, __LINE__) CCopyProp("WindCoef", "float?=1", "Wind coefficient (0=not affected by wind)", OFS(ObjectParticle, m_WindCoef), 4,
        new(__FILE__, __LINE__) CCopyProp("InertiaCoef", "float?=0", "Coefficient of particle's speed inherited from generator", OFS(ObjectParticle, m_InertiaCoef), 4, NULL))))))))))))), NULL), NULL))))))))))));
}
ParticleGeneratorClass ParticleGeneratorRuntimeClass; static inline int FtoB(float f) { f += 8388608.0f; return *(int *)&f & 0x7fffff; }
// FUNCTION: PARTICLES 0x10008160
ParticleGenerator::ParticleGenerator(sRuntimeInstance **list, sObject *owner) : ParticleGeneratorBase(list, owner)
{
    m_pBitmapParticles = NULL;
    m_nBitmapParticles = 0;
    m_pObjectParticles = NULL;
    m_nObjectParticles = 0;
    m_bInit = false;
    m_pOwner = owner;
    for (int i = 2; i >= 0; i--) m_WorldWind[i] = 0; // FITTED loop form (codegen-recipes item 40): places the vptr store after m_pOwner
    for (int j = 2; j >= 0; j--) m_Velocity[j] = 0;
    m_bHidden = false;
    m_bStabRotBitmap = m_bStabRotObject = false;   // COL-88
}

// FUNCTION: PARTICLES 0x100081f0
ParticleGenerator::ParticleGenerator(ParticleGenerator &other) : ParticleGeneratorBase(other)
{
    int i;


    m_pBitmapParticles = new(__FILE__, __LINE__) BitmapParticle[other.m_nBitmapParticles]; // array new (operator new(size, file, line) inlined), both arrays: the return temp gives the first memcpy's `mov eax, ecx`
    memcpy(m_pBitmapParticles, other.m_pBitmapParticles, other.m_nBitmapParticles * sizeof(BitmapParticle));
    m_nBitmapParticles = other.m_nBitmapParticles;
    for (i = 0; i < m_nBitmapParticles; i++) { m_pBitmapParticles[i].m_pParticles = NULL; m_pBitmapParticles[i].m_fRefMax = 0; }
    m_pObjectParticles = new(__FILE__, __LINE__) ObjectParticle[other.m_nObjectParticles];
    memcpy(m_pObjectParticles, other.m_pObjectParticles, other.m_nObjectParticles * sizeof(ObjectParticle));
    m_nObjectParticles = other.m_nObjectParticles;
    for (i = 0; i < m_nObjectParticles; i++)
        m_pObjectParticles[i].m_pParticles = NULL;
    m_bInit = false;
    m_bStabRotBitmap = other.m_bStabRotBitmap;     // COL-88: the copied descriptions keep their converted matrix
    m_bStabRotObject = other.m_bStabRotObject;
    m_Velocity[0] = other.m_Velocity[0];
    m_Velocity[1] = other.m_Velocity[1];
    m_Velocity[2] = other.m_Velocity[2];
    for (i = 2; i >= 0; i--) m_WorldWind[i] = 0; // FITTED loop form (as in the ctor): places the pop edi after the zeros
    m_pOwner = other.m_pOwner;
    m_bHidden = false;
}
// Particle pool elements.  A pool is one EngAlloc block of fixed-size elements linked by byte
// offsets (Particle::next): a free list (m_nFree) and a live list (m_nFirst).
struct BitmapParticleData : public Particle // an element of BitmapParticle::m_pParticles
{
    float       size;                   // +0x0C
    float       opacity;                // +0x10
    float       weight;                 // +0x14
    float       velocity;               // +0x18
    float       dir[3];                 // +0x1C
    float       spin;                   // +0x28
    Transform3D xf;                     // +0x2C rotation, position
    float       fall;                   // +0x60
    float       color[3];               // +0x64
    float       alpha;                  // +0x70
    float       uv[4][2];               // +0x74
    float       randTime;               // +0x94
    float       timer;                  // +0x98
    float       corner[4][3];           // +0x9C
    int         frame;                  // +0xCC
    int         frameDir;               // +0xD0
    float       frameTime;              // +0xD4
};

struct ObjectParticleData : public Particle // an element of ObjectParticle::m_pParticles
{
    float       _unk_0x0c[2];           // +0x0C
    float       weight;                 // +0x14
    float       velocity;               // +0x18
    float       dir[3];                 // +0x1C
    float       spin;                   // +0x28
    float       _unk_0x2c[13];          // +0x2C
    float       fall;                   // +0x60
    sObject    *obj;                    // +0x64 the clone (an sAutoList head)
};

static inline float Dot(float (&a)[3], float (&b)[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float s_fInvDt;                  // 1 / dt of the last Action
float OverLife(float t, ParticleParam &p);
inline float Random(float a, float b);
// FUNCTION: PARTICLES 0x10008380
void ParticleGenerator::CreateParticles(ParticleDesc *descs, int n, float dt, ParticleUpdate update, int size, int descSize)
{
    int k;
    bool rotDone = size == sizeof(BitmapParticleData) ? m_bStabRotBitmap : m_bStabRotObject;   // COL-88: on entry
    for (k = 0; k < n; k++) {
        ParticleDesc *d = (ParticleDesc *)((char *)descs + k * descSize);
        float rate;
        int i, prev;
        if (!m_bInit) {
            float m, x;
            int count;
            if (d->m_pParticles)
                EngFree(d->m_pParticles);
            m = 0;
            for (i = 0; i < 6; i++)
                if (m < d->m_Creation.OverLife[i].Scale)
                    m = d->m_Creation.OverLife[i].Scale;
            x = d->m_Life[0] * d->m_Creation.Value * m_DensityScale * m_LifeScale * m;
            if (m_IsDensityModifierActive)
                x *= m_fDensity;
            count = FtoB(x + 5.0f);     // (COL-69: outside 0..2^23 FtoB gives another count in 0..2^23-1, no fault; a count of 0 is caught at the allocation below)
            if (d->m_MaxParticles > 0 && d->m_MaxParticles < count)
                count = d->m_MaxParticles;
            d->m_pParticles = EngAlloc(count * size, __FILE__, __LINE__); STAB_DO(if (!d->m_pParticles) { m_bStopped = true; count = 1; d->m_pParticles = EngAlloc(size, __FILE__, __LINE__); })   // COL-69: a failed pool: one element, generator stopped
            d->m_nFree = 0; d->m_nFirst = -1;
            STAB_DO(if (!d->m_pParticles) { d->m_nFree = -1; count = 0; })     // A2-CPK-16: the one-element fallback failed too: no pool, no free element
            for (i = 0; i < count; i++)
                *(int *)((char *)d->m_pParticles + i * size) = (i + 1) * size;
            if (STAB_SEL(count > 0, true))     // A2-CPK-16
                *(int *)((char *)d->m_pParticles + (i - 1) * size) = -1;
            if (d->m_Creation.Variation > 1.0f)
                d->m_Creation.Variation = 1.0f;
            else if (d->m_Creation.Variation < 0)
                d->m_Creation.Variation = 0;
            d->m_fTime = 0; d->m_fInterval = 0;
            if (size == sizeof(BitmapParticleData)) {
                BitmapParticle *b = (BitmapParticle *)d;
                if (b->m_XTiles <= 0)
                    b->m_XTiles = 1;
                if (b->m_YTiles <= 0)
                    b->m_YTiles = 1;
                b->m_TileSize[0] = 1.0f / b->m_XTiles; b->m_TileSize[1] = 1.0f / b->m_YTiles;
            }
            Normalize(d->m_SpinAxis, d->m_SpinAxis);
            if (!(StabOn() && rotDone)) {     // COL-88: a clone's descriptions hold the matrix already (m_bRotate copied with them)
                d->m_bRotate = Dot(d->m_InitialRot[0], d->m_InitialRot[0]) > 3.0f; Transform3D t;
                t.SetRotation(d->m_InitialRot[0][0] * 0.017453292f, d->m_InitialRot[0][1] * 0.017453292f, d->m_InitialRot[0][2] * 0.017453292f, (AxisMode)0);
                memcpy(d->m_InitialRot, t.m, sizeof(t.m));
                (size == sizeof(BitmapParticleData) ? m_bStabRotBitmap : m_bStabRotObject) = true;
            }
            d->m_nMaxUsed = 0; d->m_nParticles = 0;
        }
        if (!m_bStopped && !m_bHidden)
            rate = OverLife(m_fAge, d->m_Creation) * m_DensityScale * d->m_Creation.Value;
        else
            rate = 0;
        if (m_IsDensityModifierActive)
            rate *= m_fDensity;
        if (rate > 1e-5f) {
            rate = 1.0f / rate;
            if (d->m_fTime > rate) {
                d->m_fTime = rate; d->m_fInterval = Random(-d->m_Creation.Variation, d->m_Creation.Variation) * rate;
            }
        } else
            d->m_fTime = 1e18f;
        for (i = d->m_nFirst; i >= 0; ) {
            Particle *p = (Particle *)((char *)d->m_pParticles + i); int next = p->next;
            if ((p->age += dt * p->invLife) >= 1.0f) {
                if (i == d->m_nFirst)
                    d->m_nFirst = next;
                else
                    *(int *)((char *)d->m_pParticles + prev) = next;
                p->next = d->m_nFree; d->m_nFree = i; d->m_nParticles--;
            } else {
                prev = i; m_bDead = true;
            }
            update(p, d, this, dt); i = next;
        }
        d->m_fTime -= dt;
        while (d->m_fTime < d->m_fInterval) {
            float f = d->m_fInterval - d->m_fTime; float s = 1.0f - s_fInvDt * f; float *pos = ((sObject *)target)->world.t;
            m_Pos[0] = (pos[0] - m_LastPos[0]) * s + m_LastPos[0]; m_Pos[1] = (pos[1] - m_LastPos[1]) * s + m_LastPos[1];
            m_Pos[2] = (pos[2] - m_LastPos[2]) * s + m_LastPos[2]; d->m_fTime += rate - d->m_fInterval;
            d->m_fInterval = Random(-d->m_Creation.Variation, d->m_Creation.Variation) * rate;
            if (d->m_nFree >= 0) {
                Particle *p = (Particle *)((char *)d->m_pParticles + d->m_nFree); p->age = 0;
                p->invLife = 1.0f / ((Random(-d->m_Life[1], d->m_Life[1]) + d->m_Life[0]) * m_LifeScale);
                update(p, d, this, f); m_bDead = true;
                if (p->age < 1.0f) {
                    i = d->m_nFree; d->m_nFree = p->next; p->next = d->m_nFirst; d->m_nFirst = i;
                    if (++d->m_nParticles > d->m_nMaxUsed)
                        d->m_nMaxUsed++;
                }
            }
        }
    }
}
// CreateParticles (above), for each of n descriptions: on the first call it sizes the pool to
// Life * Rate * DensityScale * LifeScale * max(Creation.OverLife) (* density modifier) + 5,
// capped by MaxParticles, and turns InitialRot (degrees) into a matrix.  Every call ages the
// live particles (age += dt / life; freed at 1), then emits at Rate * OverLife(generator age)
// per second with a random interval variation; a new particle starts at the generator position
// interpolated inside the frame (m_Pos) and gets its first update for the time left.  Action
// (below): wind, smoothed velocity, setup, emission, bounds, generator life (RunMode), removal.
inline void MatVec(float (&out)[3], float (&m)[3][3], float (&v)[3]);
static void UpdateBitmapParticle(BitmapParticleData *p, BitmapParticle *d, ParticleGenerator *g, float dt);
static void UpdateObjectParticle(ObjectParticleData *p, ObjectParticle *d, ParticleGenerator *g, float dt);
struct BBox { float min[3], max[3]; };
inline void VecAdd(float (&o)[3], float (&a)[3], float (&b)[3]) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; }
inline void VecBlend(float (&a)[3], float (&b)[3], float k) { a[0] += (b[0] - a[0]) * k; a[1] += (b[1] - a[1]) * k; a[2] += (b[2] - a[2]) * k; } inline float Len2P4(float (&v)[3]) { float s = v[2] * v[2] + v[0] * v[0]; s += v[1] * v[1]; return s; }   // P4: the original's (z^2 + x^2) + y^2 in the updaters' MOTIONALIGNED test (x87)

// FUNCTION: PARTICLES 0x10008960
void ParticleGenerator::Action(float dt)
{
    static sMaterial TransparentMaterial(0, 0, 0, 0, 0, 0, 0, 0); static sMaterial OpaqueMaterial(0xff, 0, 0, 0, 0, 0, 0, 0);
    sObject *obj = (sObject *)target; float v[3]; float k;
    if (!obj->visible)
        return;
    if (!(m_bHidden = STAB_SEL(m_pOwner && m_pOwner->Message(0xc, 0, 0) != 0, m_pOwner->Message(0xc, 0, 0) != 0)) || m_bDead) {   // COL-68: no owner = not hidden
        if (!(obj->_unk_0xb1 & 4))
            obj->UpdateMatrix(0);
        m_bDead = false;
        if (dt == 0)
            dt = 1e-5f;
        s_fInvDt = 1.0f / dt; MatVec(m_WorldWind, obj->world.m, m_LocalWind); VecAdd(m_WorldWind, m_WorldWind, m_GlobalWind);
        VectorInverseRotate(m_LocalWindTotal, obj->world.m, m_GlobalWind); VecAdd(m_LocalWindTotal, m_LocalWindTotal, m_LocalWind);
        if (!m_bInit) {
            sObject *&sector = *(sObject **)&obj->_unk_0xa4;
            for (sector = obj; sector->parent && !sector->IsKindOf(9); sector = sector->parent)
                ;
            m_LastPos[0] = obj->world.t[0]; m_LastPos[1] = obj->world.t[1]; m_LastPos[2] = obj->world.t[2];
        }
        v[0] = obj->world.t[0] - m_LastPos[0]; v[1] = obj->world.t[1] - m_LastPos[1]; v[2] = obj->world.t[2] - m_LastPos[2];
        k = dt > 0 ? s_fInvDt : 1.0f; v[0] *= k; v[1] *= k; v[2] *= k;
        k = dt * 10.0f;
        if (1.5f < k)
            k = 1.5f;
        VecBlend(m_Velocity, v, k); VectorInverseRotate(m_LocalVelocity, obj->world.m, m_Velocity);
        if (!m_bInit) {
            if (!TransparentMaterial.refcount)
                TransparentMaterial.refcount = 1;
            if (!OpaqueMaterial.refcount)
                OpaqueMaterial.refcount = 1;
            m_fAge = 0;
            if (!obj->geometry) {
                sGeometry *g = new(__FILE__, __LINE__) ParticleGeometry;
                obj->geometry = g; g->refcount++;
                obj->geometry->numMaterials = 1;
                obj->geometry->materials = (sMaterial **)EngAlloc(sizeof(sMaterial *), __FILE__, __LINE__);
                obj->geometry->materials[0] = m_Transparent ? &TransparentMaterial : &OpaqueMaterial;
                obj->geometry->materials[0]->refcount++;
            }
            *(float *)&obj->_unk_0xa8 = m_DepthBias;
            obj->_unk_0xb1 |= 8;
            *(BBox *)m_BBox = *(BBox *)obj->geometry->bboxMin;
        }
        if (!(obj->_unk_0xae & 0x80)) {
            *(BBox *)obj->geometry->bboxMin = *(BBox *)m_BBox;
            obj->_unk_0xae &= 0x7f;
        }
        CreateParticles(m_pBitmapParticles, m_nBitmapParticles, dt, (ParticleUpdate)UpdateBitmapParticle, sizeof(BitmapParticleData), sizeof(BitmapParticle));
        CreateParticles(m_pObjectParticles, m_nObjectParticles, dt, (ParticleUpdate)UpdateObjectParticle, sizeof(ObjectParticleData), sizeof(ObjectParticle));
        m_LastPos[0] = obj->world.t[0];
        m_LastPos[1] = obj->world.t[1];
        m_LastPos[2] = obj->world.t[2];
        sGeometry *g = obj->geometry;
        g->center[0] = (g->bboxMax[0] - g->bboxMin[0]) * 0.5f + g->bboxMin[0];
        g->center[1] = (g->bboxMax[1] - g->bboxMin[1]) * 0.5f + g->bboxMin[1];
        g->center[2] = (g->bboxMax[2] - g->bboxMin[2]) * 0.5f + g->bboxMin[2];
        g = obj->geometry;
        float dx = g->bboxMax[0] - g->center[0];
        float dy = g->bboxMax[1] - g->center[1];
        float dz = g->bboxMax[2] - g->center[2];
        g->radius = (float)sqrt(dx * dx + dy * dy + dz * dz);
        m_bInit = true;
    }
    if (m_LifeTime <= 1e-5f)
        m_LifeTime = 1e-5f;
    m_fAge += dt / m_LifeTime;
    if (m_fAge >= 1.0f)
        switch (m_RunMode) {
        case RUN_STOP: m_bStopped = true; break;
        case RUN_LOOP: m_fAge = 0; break;
        case RUN_INFINITY: m_fAge = 1.0f; break;
        }
    if (m_fAge > 1.0f && !m_bDead) {
        obj = (sObject *)target;
        if (STAB_SEL(m_NoDeleteChildren && obj->parent, m_NoDeleteChildren))   // COL-68
            for (sObject *c = obj->child; c; c = c->sibling)
                c->ChangeParent(obj->parent, true);
        STAB_DO(if (obj->parent) obj->parent->RemoveChild(obj, true, true); else obj->_unk_0xae |= 0x18) STAB_ORIG(obj->parent->RemoveChild(obj, true, true))   // COL-68: a parentless generator: the deferred delete flags
    }
}

// Frees the pools and removes the live object-particle clones.  A description with Report set
// logs its peak particle count through WriteMessage (only the last report line survives; the
// object-particle branch reads the bitmap list's name and count, as the original does).
// FUNCTION: PARTICLES 0x10006680
ParticleGenerator::~ParticleGenerator()
{
    char report[256];
    int i, j, next;
    report[0] = 0;
    sObject *obj = (sObject *)target;
    DeleteBindings();
    for (i = 0; i < m_nBitmapParticles; i++) {
        if (m_bInit && m_pBitmapParticles[i].m_Report)
            { STAB_DO(sprintf(report, "Generator:%.150s, Particle:%.16s, MaxParticles:%d", obj->name ? obj->name : "?", m_pBitmapParticles[i].m_Name, m_pBitmapParticles[i].m_nMaxUsed)) STAB_ORIG(sprintf(report, "Generator:%s, Particle:%s, MaxParticles:%d", obj->name ? obj->name : "?", m_pBitmapParticles[i].m_Name, m_pBitmapParticles[i].m_nMaxUsed)) }   // COL-66: bounded names
            // (COL-66: the statement is on the line above)
        EngFree(m_pBitmapParticles[i].m_pParticles);
    }
    for (i = 0; i < m_nObjectParticles; i++) {
        if (m_bInit && m_pObjectParticles[i].m_Report)
            { STAB_DO(sprintf(report, "Generator:%.150s, Particle:%.16s, MaxParticles:%d", obj->name ? obj->name : "?", m_pObjectParticles[i].m_Name, m_pObjectParticles[i].m_nMaxUsed)) STAB_ORIG(sprintf(report, "Generator:%s, Particle:%s, MaxParticles:%d", obj->name ? obj->name : "?", m_pBitmapParticles[i].m_Name, m_pBitmapParticles[i].m_nMaxUsed)) }   // COL-66: bounded names; the object description, not bitmap [i]
            // (COL-66: the statement is on the line above)
        if (m_pObjectParticles[i].m_pParticles)
            for (j = m_pObjectParticles[i].m_nFirst; j >= 0; j = next) {
                ObjectParticleData *p = (ObjectParticleData *)((char *)m_pObjectParticles[i].m_pParticles + j);
                next = p->next;
                if (p->obj) {
                    if (p->obj->parent)
                        p->obj->parent->RemoveChild(p->obj, true, true);
                    if (p->obj)
                        p->obj->Remove();
                }
            }
        EngFree(m_pObjectParticles[i].m_pParticles);
    }
    EngFree(m_pBitmapParticles);
    EngFree(m_pObjectParticles);
    if (report[0] && WriteMessage)
        WriteMessage(report);
}

// Property data is accepted only before the first Action (the pools are sized from it).
// FUNCTION: PARTICLES 0x100068c0
int ParticleGenerator::Load(char *data, int size)
{
    if (m_bInit)
        return 0;
    return sRuntimeInstance::Load(data, size);
}

// FUNCTION: PARTICLES 0x100068e0
sRuntimeClass *ParticleGenerator::GetRuntimeClass()
{
    return &ParticleGeneratorRuntimeClass;
}

// out = m * v (same code as FastParticleGenerator.cpp's; ICF keeps that copy, 0x10002070)
inline void MatVec(float (&out)[3], float (&m)[3][3], float (&v)[3])
{
    float x = m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2];
    float y = m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2];
    float z = m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

// a random value in [a, b) (ICF: FastParticleGenerator.cpp's copy 0x100020d0 is kept)
inline float Random(float a, float b)
{
    if (a >= b)
        return b;
    return a + (b - a) * (Random32() * (1.0 / 4294967296.0));
}

static ScaleKey DefaultKey = { 1e-10f, 1.0f };
static ColorKey DefaultColor = { 1e-10f, 0xffffffff };

// the scale of p at t (0..1) from its OverLife keys (linear interpolation)
// FUNCTION: PARTICLES 0x100068f0
float OverLife(float t, ParticleParam &p)
{
    unsigned int i;
    ScaleKey *k;
    if (p.OverLife[0].LifeTime >= 1.0f)
        return p.OverLife[0].Scale;
    for (i = 0; i < 6; i++)
        if (!(t > p.OverLife[i].LifeTime))
            break;
    if (i == 6)
        return p.OverLife[5].Scale;
    k = i ? &p.OverLife[i - 1] : &DefaultKey;
    float s = k->Scale;
    return s + (t - k->LifeTime) / (p.OverLife[i].LifeTime - k->LifeTime) * (p.OverLife[i].Scale - s);
}

// the colour at t (0..1) from n colour keys (linear interpolation)
// FUNCTION: PARTICLES 0x10006960
void ColorOverLife(float t, ColorKey *keys, int n, float (&out)[3])
{
    int i;
    ColorKey *k;
    float a[3], b[3], f;
    if (keys[0].LifeTime >= 1.0f) {
        ColorToVector(keys[0].Color, out, true);
        return;
    }
    for (i = 0; i < n; i++)
        if (!(t > keys[i].LifeTime))
            break;
    if (i == n) {
        ColorToVector(keys[i - 1].Color, out, true);
        return;
    }
    k = i ? &keys[i - 1] : &DefaultColor;
    f = (t - k->LifeTime) / (keys[i].LifeTime - k->LifeTime);
    ColorToVector(k->Color, a, true);
    ColorToVector(keys[i].Color, b, true);
    out[0] = (b[0] - a[0]) * f + a[0];
    out[1] = (b[1] - a[1]) * f + a[1];
    out[2] = (b[2] - a[2]) * f + a[2];
}

// One bitmap particle.  At creation (age 0): random size/opacity/weight/velocity/spin around
// the description's values (times the generator's global scales), a start point on the emission
// circle (random angle, radius Random(0,1) * EmissionArea.Radius) and a direction tilted from
// SpeedDirection by up to SolidAngle degrees, the alignment matrix and the sequence state.
// Every frame: colour and opacity from the OverLife keys (premultiplied when blending is
// additive/multiplicative), velocity = dir * speed + wind * WindCoef + generator velocity *
// InertiaCoef - accumulated fall (weight integrated over time), random direction kicks every
// RandomInterval, the four corners (size, aspect, spin quaternion, InitialRot), the generator's
// bounding box grown to include the particle, and the bitmap sequence frame (FPS * LifeScale).
// FUNCTION: PARTICLES 0x10006cb0
static void UpdateBitmapParticle(BitmapParticleData *p, BitmapParticle *d, ParticleGenerator *g, float dt)
{
    float col[3], v[3], pos[3], c[4][3], M[3][3];
    Quat q;
    if (p->age == 0.0f) {
        if ((p->age += dt * p->invLife) >= 1.0f)
            return;
        Transform3D t;
        if (d->m_LocalMovement)
            t.Init(true, true);
        else {
            memcpy(t.m, ((sObject *)g->target)->world.m, sizeof(t.m));
            t.t[0] = g->m_Pos[0];
            t.t[1] = g->m_Pos[1];
            t.t[2] = g->m_Pos[2];
        }
        p->size = (Random(-d->m_Size.Variation, d->m_Size.Variation) + d->m_Size.Value) * g->m_SizeScale;
        p->opacity = (Random(-d->m_Opacity.Variation, d->m_Opacity.Variation) + d->m_Opacity.Value) * g->m_OpacityScale;
        MatVec(p->dir, t.m, d->m_SpeedDirection);
        t.Rotate(1, Random(0, 6.283185f), 1);
        t.GetColumn(col, 0);
        double r = Random(0, 1.0f);   // double: kept on the x87 stack and popped (codegen-recipes item 32)
        float rr = (float)r * g->m_EmissionArea[0];   // FITTED cast: the original's `fld st(0) / fmul m32`
        p->xf.t[0] = col[0] * rr + t.t[0];
        p->xf.t[1] = col[1] * rr + t.t[1];
        p->xf.t[2] = col[2] * rr + t.t[2];
        float a = g->m_EmissionArea[1] * 0.017453292f * r;
        float cs = fastcos(a);
        p->dir[0] *= cs;
        p->dir[1] *= cs;
        p->dir[2] *= cs;
        double sn = fastsin(a);   // double (codegen-recipes item 32)
        p->dir[0] += col[0] * sn;
        p->dir[1] += col[1] * sn;
        p->dir[2] += col[2] * sn;
        switch (d->m_Alignement) {
        case 1:
            memcpy(p->xf.m, ((sObject *)g->target)->world.m, sizeof(p->xf.m));
            break;
        case 2:
            Normalize(pos, d->m_Direction);
            GetNormalVector(col, pos);
            GetMatrix(p->xf.m, pos, col, (GetMatrixMode)4);
            break;
        case 3:
            p->xf.SetRotation(Random(0, 6.283185f), Random(0, 6.283185f), Random(0, 6.283185f), (AxisMode)0);
            break;
        }
        p->weight = (Random(-d->m_Weight.Variation, d->m_Weight.Variation) + d->m_Weight.Value) * g->m_WeightScale;
        p->velocity = (Random(-d->m_Velocity.Variation, d->m_Velocity.Variation) + d->m_Velocity.Value) * g->m_VelocityScale;
        p->uv[0][0] = p->uv[0][1] = 0;
        p->uv[1][0] = 1;
        p->uv[1][1] = 0;
        p->uv[2][0] = p->uv[2][1] = 1;
        p->uv[3][0] = 0;
        p->uv[3][1] = 1;
        p->frameDir = d->m_Forward ? 1 : -1;
        p->frame = d->m_StartFrame - p->frameDir;
        p->frameTime = 1.0f;
        p->spin = g->m_SpinScale * (0.017453292f * (Random(-d->m_Spin.Variation, d->m_Spin.Variation) + d->m_Spin.Value));   // P4: the original's product order (x87 24-bit)
        p->timer = 0;
        p->randTime = Random(d->m_RandomInterval[0], d->m_RandomInterval[1]);
        p->fall = 0;
        if (d->m_fRefMax == 0.0f) {
            d->m_fRefMax = d->m_RefPoint[0] > 1.0f - d->m_RefPoint[0] ? d->m_RefPoint[0] : 1.0f - d->m_RefPoint[0];
            d->m_fRefMax = d->m_fRefMax > d->m_RefPoint[1] ? d->m_fRefMax : d->m_RefPoint[1];
            d->m_fRefMax = d->m_fRefMax > 1.0f - d->m_RefPoint[1] ? d->m_fRefMax : 1.0f - d->m_RefPoint[1];
        }
    }
    if (p->age < 1.0f) {
        ColorOverLife(p->age, d->m_Color, 6, p->color);
        float al = p->alpha = OverLife(p->age, d->m_Opacity) * p->opacity;
        if (d->m_Blending) {
            p->color[0] *= al;
            p->color[1] *= al;
            p->color[2] *= al;
        }
        float vs = OverLife(p->age, d->m_Velocity) * p->velocity;
        v[0] = p->dir[0] * vs;
        v[1] = p->dir[1] * vs;
        v[2] = p->dir[2] * vs;
        float fall = OverLife(p->age, d->m_Weight) * p->weight * dt + p->fall;
        p->fall = fall;
        float wc = d->m_WindCoef;
        float ic;
        if (d->m_LocalMovement) {
            ic = d->m_InertiaCoef;   // P4: the double partial sums stay unrounded on the x87 stack, as in the original
            double a0 = v[0] + wc * g->m_LocalWindTotal[0];
            v[1] += wc * g->m_LocalWindTotal[1];
            v[2] += wc * g->m_LocalWindTotal[2];
            a0 += ic * g->m_LocalVelocity[0];
            double b1 = v[1] + ic * g->m_LocalVelocity[1];
            v[2] += ic * g->m_LocalVelocity[2];
            float *up = ((sObject *)g->target)->world.m[1];
            ic = -fall;
            v[0] = ic * up[0] + a0;
            v[1] = ic * up[1] + b1;
            v[2] += ic * up[2];
        } else {
            ic = d->m_InertiaCoef;
            double a0 = v[0] + wc * g->m_WorldWind[0];
            v[1] += wc * g->m_WorldWind[1];
            v[2] += wc * g->m_WorldWind[2];
            v[0] = ic * g->m_Velocity[0] + a0;
            volatile float v1 = v[1]; v[1] = v1 + ic * g->m_Velocity[1] - fall;   // P4: (v + ic * vel) - fall with v rounded to float, the original's order
            v[2] += ic * g->m_Velocity[2];
        }
        p->xf.t[0] += v[0] * dt;
        p->xf.t[1] += v[1] * dt;
        p->xf.t[2] += v[2] * dt;
        if ((p->timer += dt) > p->randTime) {
            p->timer = 0;
            p->randTime = Random(d->m_RandomInterval[0], d->m_RandomInterval[1]);
            float s = Random(d->m_Dispersion[0], d->m_Dispersion[1]) * g->m_VelocityScale;
            float rz = Random(-s, s);
            float ry = Random(-s, s);
            volatile float rx = Random(-s, s);   // FUNC device (P4): the original rounds rx to float in memory before the add
            p->dir[0] += rx;
            p->dir[1] += ry;
            p->dir[2] += rz;
            if (d->m_Renormalize)
                FastNormalize(p->dir, p->dir);
        }
        float sz = OverLife(p->age, d->m_Size) * p->size;
        p->corner[0][0] = sz;
        p->corner[0][1] = sz * d->m_AspectRatio;
        p->corner[0][2] = -(OverLife(p->age, d->m_Spin) * p->spin);
        if (d->m_Alignement) {
            float rx = sz * d->m_RefPoint[0];
            q.x = d->m_SpinAxis[0];
            q.y = d->m_SpinAxis[1];
            q.z = d->m_SpinAxis[2];
            q.w = p->corner[0][2];
            float ry = d->m_RefPoint[1] * p->corner[0][1];
            c[0][0] = -rx;
            c[0][1] = p->corner[0][1] - ry;
            c[0][2] = 0;
            c[1][0] = sz - rx;
            c[1][1] = p->corner[0][1] - ry;
            c[1][2] = 0;
            c[2][0] = sz - rx;
            c[2][1] = -ry;
            c[2][2] = 0;
            c[3][0] = -rx;
            c[3][1] = -ry;
            c[3][2] = 0;
            VersorAngleToQuat(q, q);
            QuatToMatrix(q, M);
            if (d->m_bRotate)
                MatrixProduct(M, M, d->m_InitialRot);
            for (int j = 0; j < 4; j++) {
                float x = M[0][0] * c[j][0] + M[0][1] * c[j][1] + M[0][2] * c[j][2];
                float y = M[1][0] * c[j][0] + M[1][1] * c[j][1] + M[1][2] * c[j][2];
                float z = M[2][0] * c[j][0] + M[2][1] * c[j][1] + M[2][2] * c[j][2];
                p->corner[j][2] = z;
                p->corner[j][0] = x;
                p->corner[j][1] = y;
            }
            if (d->m_Alignement == 1 && Len2P4(v) > 1e-5f) {
                v[0] *= -1.0f;
                v[1] *= -1.0f;
                v[2] *= -1.0f;
                p->xf.GetColumn(col, 0);
                GetMatrix(p->xf.m, v, col, (GetMatrixMode)4);
            }
        }
        float r = (p->corner[0][0] > p->corner[0][1] ? p->corner[0][0] : p->corner[0][1]) * d->m_fRefMax;
        float *bb = ((sObject *)g->target)->geometry->bboxMin;
        if (d->m_LocalMovement) {
            pos[0] = p->xf.t[0];
            pos[1] = p->xf.t[1];
            pos[2] = p->xf.t[2];
        } else
            VectorInverseTransform(pos, ((sObject *)g->target)->world, p->xf.t);
        if (pos[0] - r < bb[0])
            bb[0] = pos[0] - r;
        if (pos[1] - r < bb[1])
            bb[1] = pos[1] - r;
        if (pos[2] - r < bb[2])
            bb[2] = pos[2] - r;
        if (pos[0] + r > bb[3])
            bb[3] = pos[0] + r;
        if (pos[1] + r > bb[4])
            bb[4] = pos[1] + r;
        if (pos[2] + r > bb[5])
            bb[5] = pos[2] + r;
        if (d->m_Frames > 1 && p->frameDir) {
            p->frameTime += d->m_FPS * g->m_LifeScale * dt;
            while (p->frameTime >= 1.0f) {
                if (!p->frame && p->frameDir < 0 || p->frame == d->m_Frames - 1 && p->frameDir > 0) {
                    switch (d->m_Run) {
                    case 0:
                        p->frame = d->m_Frames - p->frame - p->frameDir - 1;
                        break;
                    case 1:
                        p->frameDir = -p->frameDir;
                        break;
                    case 2:
                        p->frameDir = 0;
                        break;
                    }
                }
                p->frameTime -= 1.0f;
                p->frame += p->frameDir;
                if (p->frameTime < 1.0f) {
                    p->uv[0][0] = p->uv[3][0] = p->frame % d->m_XTiles * d->m_TileSize[0];
                    p->uv[0][1] = p->uv[1][1] = p->frame / d->m_XTiles * d->m_TileSize[1];
                    p->uv[1][0] = p->uv[2][0] = p->uv[0][0] + d->m_TileSize[0];
                    p->uv[2][1] = p->uv[3][1] = d->m_TileSize[1] + p->uv[0][1];
                }
            }
        }
    }
}

// One object particle: at creation a clone of the description's object hierarchy, parented to
// the generator's sector object (found by Action), placed and aimed like a bitmap particle; every
// frame it moves in world space (wind, inertia, fall) and spins; at the end of its life the
// clone is unlinked and removed.
// FUNCTION: PARTICLES 0x100079a0
static void UpdateObjectParticle(ObjectParticleData *p, ObjectParticle *d, ParticleGenerator *g, float dt)
{
    sObject *o;
    if (!d->m_Object)
        p->obj = NULL;
    else if (p->age == 0.0f) {
        p->obj = NULL;
        if ((p->age += dt * p->invLife) >= 1.0f)
            return;
        Transform3D t = ((sObject *)g->target)->world;
        o = (sObject *)d->m_Object->Clone();
        o->_unk_0xb1 |= 4;
        o->RecCloneSubHierarchy(d->m_Object);
        o->Link((sAutoList **)&p->obj);
        p->obj->ChangeParent((sObject *)((sObject *)g->target)->_unk_0xa4, false);
        MatVec(p->dir, t.m, d->m_SpeedDirection);
        t.Rotate(1, Random(0, 6.283185f), 1);
        t.GetColumn(t.t, 0);
        double r = Random(0, 1.0f);   // double: kept on the x87 stack and popped (codegen-recipes item 32)
        float rr = (float)r * g->m_EmissionArea[0];   // FITTED cast: the original's `fld st(0) / fmul m32`
        float *pos = p->obj->local.t;
        pos[0] = t.t[0] * rr + g->m_Pos[0];
        pos[1] = t.t[1] * rr + g->m_Pos[1];
        pos[2] = t.t[2] * rr + g->m_Pos[2];
        p->obj->world.flag = true;
        float a = g->m_EmissionArea[1] * 0.017453292f * r;
        float cs = fastcos(a);
        p->dir[0] *= cs;
        p->dir[1] *= cs;
        p->dir[2] *= cs;
        double sn = fastsin(a);   // double (codegen-recipes item 32)
        p->dir[0] += t.t[0] * sn;
        p->dir[1] += t.t[1] * sn;
        p->dir[2] += t.t[2] * sn;
        switch (d->m_Alignement) {
        case 1:
            ((sObject *)g->target)->world.GetColumn(p->obj->local.m[0], 2);
            ((sObject *)g->target)->world.GetColumn(p->obj->local.m[1], 0);
            ((sObject *)g->target)->world.GetColumn(p->obj->local.m[2], 1);
            MatrixTranspose(p->obj->local.m);
            break;
        case 2:
            Normalize(t.t, d->m_Direction);
            GetNormalVector(t.m[0], t.t);
            GetMatrix(p->obj->local.m, t.t, t.m[0], (GetMatrixMode)4);
            break;
        case 3:
            p->obj->local.SetRotation(Random(0, 6.283185f), Random(0, 6.283185f), Random(0, 6.283185f), (AxisMode)0);
            break;
        }
        p->weight = (Random(-d->m_Weight.Variation, d->m_Weight.Variation) + d->m_Weight.Value) * g->m_WeightScale;
        p->velocity = (Random(-d->m_Velocity.Variation, d->m_Velocity.Variation) + d->m_Velocity.Value) * g->m_VelocityScale;
        p->spin = g->m_SpinScale * (0.017453292f * (Random(-d->m_Spin.Variation, d->m_Spin.Variation) + d->m_Spin.Value));   // P4: the original's product order (x87 24-bit)
        p->fall = 0;
    }
    o = p->obj;
    if (!o) {
        p->age = 1.0f;
        return;
    }
    if (p->age < 1.0f) {
        float v[3], col[3], M[3][3];
        Quat q;
        float vs = OverLife(p->age, d->m_Velocity) * p->velocity;
        float wc = d->m_WindCoef;
        float ic = d->m_InertiaCoef;
        double a0 = p->dir[0] * vs; volatile float v1 = p->dir[1] * vs, v2 = p->dir[2] * vs;   // P4: the
        a0 += wc * g->m_WorldWind[0]; double b1 = wc * g->m_WorldWind[1] + v1;   // original's roundings (v1, v2
        v[2] = wc * g->m_WorldWind[2] + v2;                                      // in memory); partial sums stay
        v[0] = ic * g->m_Velocity[0] + a0;                                         // unrounded (x87)
        v[1] = ic * g->m_Velocity[1] + b1;
        v[2] += ic * g->m_Velocity[2];
        v[1] -= p->fall += OverLife(p->age, d->m_Weight) * p->weight * dt;
        o->local.t[0] += v[0] * dt;
        o->local.t[1] += v[1] * dt;
        o->local.t[2] += v[2] * dt;
        q.x = d->m_SpinAxis[0];
        q.y = d->m_SpinAxis[1];
        q.z = d->m_SpinAxis[2];
        q.w = OverLife(p->age, d->m_Spin) * p->spin;
        VersorAngleToQuat(q, q);
        QuatToMatrix(q, M);
        if (d->m_bRotate)
            MatrixProduct(M, M, d->m_InitialRot);
        MatrixProduct(p->obj->world.m, M, p->obj->local.m);
        p->obj->world.t[0] = p->obj->local.t[0];
        p->obj->world.t[1] = p->obj->local.t[1];
        p->obj->world.t[2] = p->obj->local.t[2];
        if (d->m_Alignement == 1 && Len2P4(v) > 1e-5f) {
            v[0] *= -1.0f;
            v[1] *= -1.0f;
            v[2] *= -1.0f;
            p->obj->local.GetColumn(col, 0);
            GetMatrix(p->obj->local.m, v, col, (GetMatrixMode)4);
        }
        p->obj->world.flag = true;
    } else {
        if (o->parent)
            o->parent->RemoveChild(o, true, true);
        if (p->obj)
            p->obj->Remove();
    }
}

// FUNCTION: PARTICLES 0x10006ac0
void ParticleGenerator::Reset()
{
    sController::Reset();
    m_fAge = 0;
}

inline void VecSub(float (&a)[3], float (&b)[3]) { a[0] -= b[0]; a[1] -= b[1]; a[2] -= b[2]; }
inline void VecCopy(float (&a)[3], float (&b)[3]) { a[0] = b[0]; a[1] = b[1]; a[2] = b[2]; }

// Messages: 1000 returns the number of live bitmap particles; 1001 ends the generator (age 1,
// RUN_STOP); 0x4a342cbd shifts every world-space particle by the vector at p2 (subtracted),
// used when the world origin moves (presumably the engine's origin re-centring; uncertain).
// FUNCTION: PARTICLES 0x10006ae0
int ParticleGenerator::Message(int msg, unsigned int p1, unsigned int p2)
{
    int i, j, n;
    if (msg == 1000) {
        n = 0;
        for (i = 0; i < m_nBitmapParticles; i++)
            n += m_pBitmapParticles[i].m_nParticles;
        return n;
    }
    if (msg == 1001) {
        m_fAge = 1.0f;
        m_RunMode = RUN_STOP;
        return 0;
    }
    if (msg == 0x4a342cbd) {
        float *d = (float *)p2;
        VecSub(m_LastPos, *(float (*)[3])d);
        for (i = 0; i < m_nBitmapParticles; i++) {
            BitmapParticle *b = &m_pBitmapParticles[i];
            if (b->m_pParticles && !b->m_LocalMovement)
                for (j = b->m_nFirst; j >= 0; ) {
                    BitmapParticleData *p = (BitmapParticleData *)((char *)b->m_pParticles + j);
                    p->xf.t[0] -= d[0];
                    j = p->next;
                    p->xf.t[1] -= d[1];
                    p->xf.t[2] -= d[2];
                }
        }
        for (i = 0; i < m_nObjectParticles; i++) {
            ObjectParticle *o = &m_pObjectParticles[i];
            if (o->m_pParticles)
                for (j = o->m_nFirst; j >= 0; ) {
                    ObjectParticleData *p = (ObjectParticleData *)((char *)o->m_pParticles + j);
                    j = p->next;
                    sObject *ob = p->obj;
                    if (ob) {
                        ob->local.t[0] -= d[0];
                        ob->local.t[1] -= d[1];
                        ob->local.t[2] -= d[2];
                        VecCopy(p->obj->world.t, p->obj->local.t);
                        p->obj->world.flag = true;
                    }
                }
        }
    }
    return 0;
}

// the camera's lights (Kernel.h's sCamera/sLight views lack them)
#define CAMERA_LIGHTS(cam)      ((sLight **)((char *)(cam) + 0x10c))
#define CAMERA_NUMLIGHTS(cam)   (*(int *)((char *)(cam) + 0x15c))
#define LIGHT_COLOR(l)          (*(float (*)[3])((char *)(l) + 0xc0))

inline void VecScaleAdd(float (&o)[3], float (&a)[3], float k, float (&b)[3]) { o[0] = a[0] * k + b[0]; o[1] = a[1] * k + b[1]; o[2] = a[2] * k + b[2]; } inline void VecScaleAddD(float (&o)[3], float (&a)[3], double k, float (&b)[3]) { o[0] = (float)(a[0] * k) + b[0]; o[1] = (float)(a[1] * k) + b[1]; o[2] = (float)(a[2] * k) + b[2]; }
inline void VecScale(float (&a)[3], float k) { a[0] *= k; a[1] *= k; a[2] *= k; }
inline void Transform(float *out, Transform3D &t, float *v)
{
    float x = t.m[0][0] * v[0] + t.m[0][1] * v[1] + t.m[0][2] * v[2] + t.t[0];
    float y = t.m[1][0] * v[0] + t.m[1][1] * v[1] + t.m[1][2] * v[2] + t.t[1];
    float z = t.m[2][0] * v[0] + t.m[2][1] * v[1] + t.m[2][2] * v[2] + t.t[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}
inline void TransformW(float *out, Transform3D &t, float *v) { float x = t.m[0][0] * v[0] + t.m[0][1] * v[1] + t.m[0][2] * v[2] + t.t[0]; float y = t.m[1][0] * v[0] + t.m[1][2] * v[2]; y += t.m[1][1] * v[1]; y += t.t[1]; float z = t.m[2][0] * v[0] + t.m[2][2] * v[2]; z += t.m[2][1] * v[1]; z += t.t[2]; out[2] = z; out[0] = x; out[1] = y; } inline void TransformS(float *out, Transform3D &t, float *v) { float x = t.m[0][0] * v[0] + t.m[0][1] * v[1]; x += t.m[0][2] * v[2]; x += t.t[0]; float y = t.m[1][0] * v[0] + t.m[1][1] * v[1]; y += t.t[1]; y += t.m[1][2] * v[2]; float z = t.m[2][0] * v[0] + t.m[2][1] * v[1]; z += t.m[2][2] * v[2]; z += t.t[2]; out[2] = z; out[0] = x; out[1] = y; } inline void TransformC(float *out, Transform3D &t, float *v) { float x = t.m[0][2] * v[2] + t.m[0][1] * v[1]; x += t.m[0][0] * v[0]; x += t.t[0]; float y = t.m[1][2] * v[2] + t.m[1][1] * v[1]; y += t.m[1][0] * v[0]; y += t.t[1]; float z = t.m[2][0] * v[0] + t.m[2][1] * v[1]; z += t.m[2][2] * v[2]; z += t.t[2]; out[2] = z; out[0] = x; out[1] = y; }   // P4: TransformW / S / C: the original's row associations at the world, spin and corner sites (x87; split statements fix the order)
// Draws the bitmap particles as quads with sCamera::DrawPrimitive (object particles are scene
// objects and draw themselves).  The ambient term is the sum of the camera's light colours of
// classes 0xd/0xe (white without lights), mixed by GlobalColorFactor/Scale; LOOKATCAMERA quads are
// built in camera space (with the Z spin), the others from the particle's corner vectors.
// FUNCTION: PARTICLES 0x10008f40
bool ParticleGenerator::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    static sMaterial DefaultMaterial(0xfffffffe, 0, 0, 0, 0, 0, 0, 0);
    static sPoint Points[4];
    static sPoint *PointList[4] = { &Points[0], &Points[1], &Points[2], &Points[3] };
    static float One[3] = { 1.0f, 1.0f, 1.0f };
    Transform3D t;
    float color[3];
    float amb[3];
    int i, j;
    if (!render || !m_bDead)
        return false;
    ((sObject *)target)->_unk_0xae |= 0x80;
    if (!CAMERA_NUMLIGHTS(cam)) {
        amb[0] = 1.0f;
        amb[1] = 1.0f;
        amb[2] = 1.0f;
    } else {
        amb[0] = amb[1] = amb[2] = 0;
        for (i = 0; i < CAMERA_NUMLIGHTS(cam); i++)
            if (CAMERA_LIGHTS(cam)[i]->GetClassID() == 0xd || CAMERA_LIGHTS(cam)[i]->GetClassID() == 0xe)
                VecAdd(amb, amb, LIGHT_COLOR(CAMERA_LIGHTS(cam)[i]));
    }
    for (i = 0; i < m_nBitmapParticles; i++) {
        BitmapParticle *b = &m_pBitmapParticles[i];
        if (!b->m_pParticles)
            continue;
        VecScaleAddD(color, amb, -1.0f - b->m_GlobalColorFactor, One);   // FITTED (cps): double scale (kept and popped, codegen-recipes item 32), products narrowed
        VecScaleAdd(color, color, -b->m_GlobalColorScale, One);
        if (b->m_Blending == 0)
            sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        else {
            VecScale(color, sCamera::fGlobalTransparencyFactor);
            if (b->m_Blending == 1)
                sCamera::SetBlendFunction((BlendFunc)2, (BlendFunc)2);
            else
                sCamera::SetBlendFunction((BlendFunc)5, (BlendFunc)1);
        }
        sCamera::EnableDepthWrite(b->m_DepthWrite);
        sCamera::EnableDepthTest(b->m_DepthTest);
        cam->BeginDrawPrimitive(b->m_Material ? b->m_Material : &DefaultMaterial, 4, false);
        for (j = b->m_nFirst; j >= 0; ) {
            BitmapParticleData *p = (BitmapParticleData *)((char *)b->m_pParticles + j);
            j = p->next;
            if (b->m_LocalMovement)
                TransformW(t.t, ((sObject *)target)->world, p->xf.t);
            else
                VecCopy(t.t, p->xf.t);
            VectorInverseTransform(t.t, cam->world, t.t);
            if (t.t[2] + ((sObject *)target)->geometry->radius > cam->zNear) {
                if (b->m_Alignement == 0) {
                    volatile float sx = b->m_RefPoint[0] * p->corner[0][0];   // P4: the original rounds sx / sy
                    volatile float sy = b->m_RefPoint[1] * p->corner[0][1];   // to float in memory (x87)
                    float l = -sx, top = p->corner[0][1] - sy, r = p->corner[0][0] - sx, bottom = -sy;
                    float c[4][3] = { { l, top, 0 }, { r, top, 0 }, { r, bottom, 0 }, { l, bottom, 0 } };
                    if (fabs(p->corner[0][2]) > 1e-4f) {
                        t.Init(true, false);
                        t.m[0][0] = fastcos(p->corner[0][2]);
                        t.m[0][1] = fastsin(p->corner[0][2]);
                        t.m[1][0] = -t.m[0][1];
                        t.m[1][1] = t.m[0][0];
                        TransformS(&Points[0].x, t, c[0]);
                        TransformS(&Points[1].x, t, c[1]);
                        TransformS(&Points[2].x, t, c[2]);
                        TransformS(&Points[3].x, t, c[3]);
                    } else {
                        Points[0].x = t.t[0] + c[0][0];
                        Points[0].y = t.t[1] + c[0][1];
                        Points[0].z = t.t[2];
                        Points[1].x = t.t[0] + c[1][0];
                        Points[1].y = t.t[1] + c[1][1];
                        Points[1].z = t.t[2];
                        Points[2].x = t.t[0] + c[2][0];
                        Points[2].y = t.t[1] + c[2][1];
                        Points[2].z = t.t[2];
                        Points[3].x = t.t[0] + c[3][0];
                        Points[3].y = t.t[1] + c[3][1];
                        Points[3].z = t.t[2];
                    }
                } else {
                    if (b->m_LocalMovement)
                        MatrixProduct(t.m, p->xf.m, tr->m);
                    else
                        MatrixProductWithTranspose(t.m, p->xf.m, cam->world.m);
                    TransformC(&Points[0].x, t, p->corner[0]);
                    TransformC(&Points[1].x, t, p->corner[1]);
                    TransformC(&Points[2].x, t, p->corner[2]);
                    TransformC(&Points[3].x, t, p->corner[3]);
                }
                for (int k = 0; k < 4; k++) {
                    Points[k].r = color[0] * p->color[0];
                    Points[k].g = color[1] * p->color[1];
                    Points[k].b = color[2] * p->color[2];
                    Points[k].a = p->alpha * sCamera::fGlobalTransparencyFactor;
                    Points[k].u = p->uv[k][0];
                    Points[k].v = p->uv[k][1];
                }
                cam->DrawPrimitive(PointList, false);
            }
        }
        cam->EndDrawPrimitive();
    }
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::EnableDepthTest(true);
    sCamera::EnableDepthWrite(true);
    return true;
}

// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: PARTICLES 0x10006880
//   ParticleGenerator::GetClassID (in-class; ICF folds ParticleGeneratorClass::GetClassID)
// FUNCTION: PARTICLES 0x10006890
//   ParticleGenerator::IsKindOf (in-class)
// FUNCTION: PARTICLES 0x10008020
//   ParticleGeneratorBase::GetClassID (in-class)
// FUNCTION: PARTICLES 0x10008030
//   ParticleGeneratorBase::IsKindOf (in-class)
// FUNCTION: PARTICLES 0x100099b0
//   ParticleGenerator::Clone (in-class, ParticleGenerator.h line 184)
// FUNCTION: PARTICLES 0x100099e0
//   ParticleGeneratorClass::CreateInstance (in-class, ParticleGenerator.h line 205)
// FUNCTION: PARTICLES 0x100081d0
//   ParticleGenerator scalar deleting destructor
// FUNCTION: PARTICLES 0x10009ea0
//   dynamic initializer of the ParticleGeneratorClass global ($E1)
// FUNCTION: PARTICLES 0x10009f30
//   atexit thunk
