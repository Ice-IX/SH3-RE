// FastParticleGenerator.cpp - Particles.act (__FILE__ .\FastParticleGenerator.cpp): the
// "FastParticleGenerator" render controller (point sprites animated by a vertex program).
// See FastParticleGenerator.h and re/docs/particles.md.  EngAlloc lines 337-408 (the property
// tree), 439, 659-682: keep them.
#include <string.h>
#include "FastParticleGenerator.h"
#include "../Stability/Stability.h"
// The vertex program: v0 position at creation, v1 colour, v2 (creation time, life, size,
// weight), v3 velocity; c4-c6 the generator's transform, c7 (fog scale, fog bias, time, size
// scale), c9-c18 the size/opacity/colour key times and slopes, c20-c31 the key colours/sizes,
// c32-c39 the velocity/weight keys, c42/c43 the wind.
char *ParticlesProgramCode =
    "vs.1.1\n"
    "dcl_position\tv0\n"
    "dcl_color0\t\tv1\n"
    "dcl_texcoord0\tv2\n"
    "dcl_texcoord1\tv3\n"
    "def c40, 0.0f, 0.0f, 0.0f, 0.0f\n"
    "def c41, 1.0f, 1.0f, 1.0f, 1.0f\n"
    "sub\t\tr0.xy, c7.zz, v2.xx\n"
    "mul\t\tr0.x, r0.x, v2.y\n"
    "sub\t\tr1, r0.xxxx, c9\n"
    "mul\t\tr1, r1, c15\n"
    "max\t\tr1, r1, c40\n"
    "min\t\tr1, r1, c41\n"
    "sub\t\tr2, r0.xxxx, c10\n"
    "mul\t\tr2, r2, c16\n"
    "max\t\tr2, r2, c40\n"
    "min\t\tr2, r2, c41\n"
    "sub\t\tr3, r0.xxxx, c11\n"
    "mul\t\tr3, r3, c17\n"
    "max\t\tr3, r3, c40\n"
    "min\t\tr3, r3, c41\n"
    "sub\t\tr4, r0.xxxx, c12\n"
    "mul\t\tr4, r4, c18\n"
    "max\t\tr4, r4, c40\n"
    "min\t\tr4, r4, c41\n"
    "mul\t\tr8, r1.zzww, c32\n"
    "mul\t\tr8.y, r8.y, r1.z \n"
    "mul\t\tr10.xy, r8.zw, r1.ww\n"
    "mul\t\tr10.y, r10.y, r1.w\n"
    "mul\t\tr10.z, c38.x, r1.w\n"
    "mul\t\tr9, r2.zzww, c33\n"
    "mul\t\tr9.y, r9.y, r2.z\n"
    "add\t\tr8.xy, r8.xy, r9.xy\n"
    "mul\t\tr11.xy, r9.zw, r2.ww\n"
    "mul\t\tr11.y, r11.y, r2.w\n"
    "add\t\tr10.xy, r10.xy, r11.xy\n"
    "mul\t\tr11.z, r10.z, c39.x\n"
    "mad\t\tr10.x, r11.z, r2.w, r10.x\n"
    "mad\t\tr10.z, c38.y, r2.w, r10.z\n"
    "mul\t\tr9, r3.zzww, c34\n"
    "mul\t\tr9.y, r9.y, r3.z\n"
    "add\t\tr8.xy, r8.xy, r9.xy\n"
    "mul\t\tr11.xy, r9.zw, r3.ww\n"
    "mul\t\tr11.y, r11.y, r3.w\n"
    "add\t\tr10.xy, r10.xy, r11.xy\n"
    "mul\t\tr11.z, r10.z, c39.y\n"
    "mad\t\tr10.x, r11.z, r3.w, r10.x\n"
    "mad\t\tr10.z, c38.z, r3.w, r10.z\n"
    "mul\t\tr9, r4.zzww, c35\n"
    "mul\t\tr9.y, r9.y, r4.z\n"
    "add\t\tr8.xy, r8.xy, r9.xy\n"
    "mul\t\tr11.xy, r9.zw, r4.ww\n"
    "mul\t\tr11.y, r11.y, r4.w\n"
    "add\t\tr10.xy, r10.xy, r11.xy\n"
    "mul\t\tr11.z, r10.z, c39.z\n"
    "mad\t\tr10.x, r11.z, r4.w, r10.x\n"
    "add\t\tr8.x, r8.x, r8.y\n"
    "add\t\tr10.x, r10.x, r10.y\n"
    "rcp\t\tr11.x, v2.y\n"
    "mul\t\tr8.x, r8.x, r11.x\n"
    "mul\t\tr10.x, r10.x, r11.x\n"
    "mul\t\tr10.x, r10.x, r11.x\n"
    "mad\t\tr6,\tc42, r0.yyyy, v0\n"
    "mad\t\tr6.xyz, r8.xxx, v3.xyz, r6.xyz\n"
    "dp4\t\tr7.x, r6, c4\n"
    "dp4\t\tr7.y, r6, c5\n"
    "dp4\t\tr7.z, r6, c6\n"
    "mov\t\tr7.w, r6.w\n"
    "mad\t\tr7,\tc43, r0.yyyy, r7\n"
    "mad\t\tr7.y, -r10.x, v2.w, r7.y\n"
    "add\t\tr1.xy, r1.xy, r2.xy\n"
    "add\t\tr1.xy, r1.xy, r3.xy\n"
    "add\t\tr1.xy, r1.xy, r4.xy\n"
    "frc\t\tr2.xy, r1.xy\n"
    "sub\t\tr1.xy, r1.xy, r2.xy\n"
    "mov\t\ta0.x, r1.x\n"
    "sub\t\tr1.x, c41.x, r2.x\n"
    "mul\t\tr3, r1.xxxx, c[a0.x + 20]\n"
    "mul\t\tr4, r2.xxxx, c[a0.x + 21]\n"
    "add\t\tr3, r3, r4\n"
    "mul\t\tr5, r3, v1\n"
    "mov\t\ta0.x, r1.y\n"
    "sub\t\tr1.y, c41.y, r2.y\n"
    "mul\t\tr3.x, r1.yyyy, c[a0.x + 26].y\n"
    "mad\t\tr4.x, r2.yyyy, c[a0.x + 27].y, r3.x\n"
    "dp4\t\toPos.x,\tc0,\tr7\n"
    "dp4\t\toPos.y,\tc1,\tr7\n"
    "dp4\t\tr0.z,\tc2,\tr7\n"
    "dp4\t\tr0.w,\tc3,\tr7\n"
    "mov\t\toPos.z,\tr0.z\n"
    "mov\t\toPos.w,\tr0.w\n"
    "mad\t\toFog, -r0.w, c7.x, c7.y\n"
    "rcp\t\tr7.z,r0.z\n"
    "mul\t\tr7.x, c7.w, r7.z\n"
    "mul\t\tr7.x, r7.x, v2.z\n"
    "mul\t\tr6.x, r7.x, r4.x\n"
    "mov\t\toPts, r6.x\n"
    "mov\t\toD0, r5\n"
;
sVertexProgram ParticlesProgram("ParticlesProgram", (unsigned char *)ParticlesProgramCode, strlen(ParticlesProgramCode), false);
unsigned int ShipWakeColor = 0xffffffff;        // FastParticleGeneratorClass::Message(0, color)
float ParticleWhite[3] = { 1.0f, 1.0f, 1.0f };  // scene light colour at GlobalColorScale 0
// How the FastParticleGenerator works.  Unlike ParticleGenerator, the CPU does not move the
// particles: each description owns a ring of point-sprite vertices in the object's
// sPointSpriteGeometry (m_nBase .. m_nBase + MaxParticles - 1), and a particle is written once,
// at creation (Update / InitParticle): position, colour/opacity, texcoord0 (creation time,
// 1/life, size, weight) and texcoord1 (initial velocity).  ParticlesProgram then computes the
// position, size and colour at the generator time c7.z from the OverLife keys that BeforeRender
// loads as constants: at most 5 keys per parameter, analytic motion (velocity keys integrated
// once, weight keys twice: hence the d*d/2 and w*w*w/6 terms).  The ring drops its oldest
// particle once (time - created) / life >= 1, so a particle stays until every older one expired.
// m_fTime is the generator clock in seconds (starts at a random 0..5000, rebased when it passes
// 10000 to keep float precision).  ShipWakeColor (FastParticleGeneratorClass::Message 0) replaces
// the colour of generators with UseShipWakeColor; with the ship-wake flag (message 0xb858fe17)
// Action also pauses while the owner answers Message 0xe (meaning not known).
//
// The blank lines below are layout padding: they keep the property tree's __LINE__ values
// (337-408) and the EngAlloc lines up to 682 where the original had them; keep the line count.










































































































































































































// FUNCTION: PARTICLES 0x10001000
FastParticleGeneratorClass::FastParticleGeneratorClass()
{
    ExportClass("FastParticleGenerator", "FastParticleGenerator Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("IsDensityModifierActive", "bool?=1", "Density modifier(game menu) is active or not", OFS(FastParticleGenerator, m_IsDensityModifierActive), 1,
        new(__FILE__, __LINE__) CCopyProp("SphereRadius", "float", "Generator's bounding sphere radius (approx), for frustum test", OFS(FastParticleGenerator, m_SphereRadius), 4,
        new(__FILE__, __LINE__) CCopyProp("EmissionArea", "struct{float Radius;float SolidAngle/*In degrees*/;}", "Emission area(circular) radius and solid angle. Direction is along generator's Y axix (up)", OFS(FastParticleGenerator, m_EmissionArea), 8,
        new(__FILE__, __LINE__) CCopyProp("LifeTime", "float", "Life time for the generator, in seconds. The generator is destroyed when all particles are destroyed.", OFS(FastParticleGenerator, m_LifeTime), 4,
        new(__FILE__, __LINE__) CCopyProp("NoDeleteChildren", "bool", "No delete children when destroy the owner object.", OFS(FastParticleGenerator, m_NoDeleteChildren), 1,
        new(__FILE__, __LINE__) CCopyProp("RunMode", "enum{RUN_STOP,RUN_LOOP,RUN_INFINITY}", "Run mode for the generator.", OFS(FastParticleGenerator, m_RunMode), 4,
        new(__FILE__, __LINE__) CCopyProp("Transparent", "bool", "Use transparency sorting", OFS(FastParticleGenerator, m_Transparent), 1,
        new(__FILE__, __LINE__) CCopyProp("DepthBias", "float", "Depth bias for transparency sorting", OFS(FastParticleGenerator, m_DepthBias), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxParticleSize", "float", "The maximum oncreen particle size in pixels. If 0 the default max size is used", OFS(FastParticleGenerator, m_MaxParticleSize), 4,
        new(__FILE__, __LINE__) CCopyProp("UseShipWakeColor", "bool?=0", "The scene ambient color is the ship wake color instead of the one computed from lights", OFS(FastParticleGenerator, m_UseShipWakeColor), 1,
        new(__FILE__, __LINE__) CGroupProp("Wind", "Wind speed, local and global", 0,
        new(__FILE__, __LINE__) CCopyProp("LocalWind", "struct{float x=0;float y=0;float z=0;}", "Wind speed in generator's space", OFS(FastParticleGenerator, m_LocalWind), 12,
        new(__FILE__, __LINE__) CCopyProp("GlobalWind", "struct{float x=0;float y=0;float z=0;}", "Wind speed in global space", OFS(FastParticleGenerator, m_GlobalWind), 12, NULL)),

        new(__FILE__, __LINE__) CGroupProp("GlobalScale", "Global scale coefficients for all subparticles", 0,
        new(__FILE__, __LINE__) CCopyProp("LifeScale", "float", "Particle life scale", OFS(FastParticleGenerator, m_LifeScale), 4,
        new(__FILE__, __LINE__) CCopyProp("DensityScale", "float", "Global density (number) scale", OFS(FastParticleGenerator, m_DensityScale), 4,
        new(__FILE__, __LINE__) CCopyProp("VelocityScale", "float", "Global velocity scale", OFS(FastParticleGenerator, m_VelocityScale), 4,
        new(__FILE__, __LINE__) CCopyProp("WeightScale", "float", "Global weight scale", OFS(FastParticleGenerator, m_WeightScale), 4,
        new(__FILE__, __LINE__) CCopyProp("SizeScale", "float", "Global size scale", OFS(FastParticleGenerator, m_SizeScale), 4,
        new(__FILE__, __LINE__) CCopyProp("OpacityScale", "float", "Global opacity scale", OFS(FastParticleGenerator, m_OpacityScale), 4, NULL)))))),

        new(__FILE__, __LINE__) CListProp("BitmapParticles", "List with bitmap particles", OFS(FastParticleGenerator, m_pBitmapParticles), OFS(FastParticleGenerator, m_nBitmapParticles), sizeof(FastBitmapParticle),
        new(__FILE__, __LINE__) CGroupProp(NULL, NULL, 0,
        new(__FILE__, __LINE__) CCopyProp("Name", "string", "Particle name (max 15 chars)", OFS(FastBitmapParticle, m_Name), 16,
        new(__FILE__, __LINE__) CCopyProp("Report", "bool", "Report the maximum number of particles used.", OFS(FastBitmapParticle, m_Report), 1,
        new(__FILE__, __LINE__) CCopyProp("Blending", "enum{BLEND_ALPHA, BLEND_ADD, BLEND_MULTIPLY}", "Blending mode", OFS(FastBitmapParticle, m_Blending), 4,

        new(__FILE__, __LINE__) CCopyProp("DepthTest", "bool?=1", "Enable depth buffer test", OFS(FastBitmapParticle, m_DepthTest), 1,
        new(__FILE__, __LINE__) CCopyProp("LocalMovement", "bool", "Particle movement: true = generator's space, false = in global space", OFS(FastBitmapParticle, m_LocalMovement), 1,
        new(__FILE__, __LINE__) CInstanceProp("Material", "material", "Particle material.", OFS(FastBitmapParticle, m_Material), (sRuntimeInstance **)&sMaterial::globallist, NULL, NULL,
        new(__FILE__, __LINE__) CCopyProp("MaxParticles", "int?=100", "Maximum number of particles", OFS(FastBitmapParticle, m_MaxParticles), 4,
        new(__FILE__, __LINE__) CCopyProp("Life", "struct{float Life=2/*Particle's medium life, in seconds*/;float Variation=0/*In seconds*/;}", "Particle life parameters", OFS(FastBitmapParticle, m_Life), 8,
        new(__FILE__, __LINE__) CGroupProp("Creation", "Particle creation parameters", 0,
        new(__FILE__, __LINE__) CCopyProp("Rate", "float?=10", "Particles per second (PPS)", OFS(FastBitmapParticle, m_Creation.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float?=0", "Generation interval variation (+/-random percent from current rate) (0..1)", OFS(FastBitmapParticle, m_Creation.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Rate evolution over GENERATOR's life (linear interpolation)", OFS(FastBitmapParticle, m_Creation.OverLife), 5, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Size scale over generator's life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Size", "Parameters for particle size", 0,
        new(__FILE__, __LINE__) CCopyProp("Size", "float?=0.05", "Initial x size, in engine units", OFS(FastBitmapParticle, m_Size.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Creation size variation", OFS(FastBitmapParticle, m_Size.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Size evolution over life (linear interpolation)", OFS(FastBitmapParticle, m_Size.OverLife), 5, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Size scale over life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Velocity", "Parameters for particle velocity", 0,
        new(__FILE__, __LINE__) CCopyProp("SpeedDirection", "struct{float vx=0;float vy=1;float vz=0;}", "Initial velocity direction", OFS(FastBitmapParticle, m_SpeedDirection), 12,
        new(__FILE__, __LINE__) CCopyProp("Velocity", "float?=0.5", "Initial velocity, in engine units/second", OFS(FastBitmapParticle, m_Velocity.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial velocity variation", OFS(FastBitmapParticle, m_Velocity.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Velocity evolution over life (linear interpolation)", OFS(FastBitmapParticle, m_Velocity.OverLife), 5, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Velocity scale over life", 0, 8, NULL), NULL)))),


        new(__FILE__, __LINE__) CGroupProp("Weight", "Parameters for particle weight", 0,
        new(__FILE__, __LINE__) CCopyProp("Weight", "float", "Initial medium weight, in Kg", OFS(FastBitmapParticle, m_Weight.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial weight variation, in Kg", OFS(FastBitmapParticle, m_Weight.Variation), 4,
        new(__FILE__, __LINE__) CArrayProp("OverLife", "Weight evolution over life (linear interpolation)", OFS(FastBitmapParticle, m_Weight.OverLife), 5, 0x8,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;float Scale=1/*Size scale factor*/;}", "Weight scale over life", 0, 8, NULL), NULL))),


        new(__FILE__, __LINE__) CGroupProp("Opacity", "Opacity parameters", 0,
        new(__FILE__, __LINE__) CCopyProp("Opacity", "float?=1", "Particle initial opacity (0..1)", OFS(FastBitmapParticle, m_Opacity.Value), 4,
        new(__FILE__, __LINE__) CCopyProp("Variation", "float", "Initial opacity variation(0..1)", OFS(FastBitmapParticle, m_Opacity.Variation), 4, NULL)),

        new(__FILE__, __LINE__) CArrayProp("Color", "Color evolution over life", OFS(FastBitmapParticle, m_Color), 5, 0xc,
        new(__FILE__, __LINE__) CCopyProp("", "struct{float LifeTime=1/*0..1*/;color Color=4294967295/*Particle color*/;float Opacity=1/*0..1*/;}", "Particle color", 0, 12, NULL),

        new(__FILE__, __LINE__) CCopyProp("WindCoef", "float?=1", "Wind coefficient (0=not affected by wind)", OFS(FastBitmapParticle, m_WindCoef), 4,
        new(__FILE__, __LINE__) CCopyProp("InertiaCoef", "float?=0", "Coefficient of particle's speed inherited from generator", OFS(FastBitmapParticle, m_InertiaCoef), 4,
        new(__FILE__, __LINE__) CCopyProp("GlobalColorScale", "float?=1", "Scene light scale factor for particle color", OFS(FastBitmapParticle, m_GlobalColorScale), 4, NULL))))))))))))))))), NULL), NULL))))))))))))));
}
FastParticleGeneratorClass FastParticleGeneratorRuntimeClass;

// FUNCTION: PARTICLES 0x10003720
FastParticleGenerator::FastParticleGenerator(sRuntimeInstance **list, sObject *owner) : ParticleGeneratorBase(list, owner)
{
    m_pBitmapParticles = NULL;
    m_nBitmapParticles = 0;
    m_bInit = false;
    m_pOwner = owner;
    m_SphereRadius = 2.0f;
    for (int i = 2; i >= 0; i--) m_WorldWind[i] = 0; // FITTED loop form (codegen-recipes item 40): vptr store after m_SphereRadius
    for (int j = 2; j >= 0; j--) m_Velocity[j] = 0;
    m_UseShipWakeColor = false;
    m_bShipWake = false;
    m_MaxParticleSize = 0;
    m_fTime = 0;
}
// The copy constructor (Clone) duplicates the descriptions only; the vertex ring, the geometry
// and the clock are rebuilt by the first Action (m_bInit false), which Load also forces.
// Update (below), per description: the first call assigns each description its vertex range;
// then it drops expired particles from the ring tail and emits new ones at Rate * OverLife(age)
// (* density modifier) per second, each placed at the generator position interpolated inside
// the frame and written straight into the vertex/texcoord arrays (m_nUsed: vertices to upload).
// Action (further below): wind, smoothed generator velocity, the point-sprite geometry on the
// first call (MaxParticleSize caps the on-screen size in pixels, never above 256), the
// generator life (RunMode) and the removal of a finished generator.
// FUNCTION: PARTICLES 0x100037d0
FastParticleGenerator::FastParticleGenerator(FastParticleGenerator &other) : ParticleGeneratorBase(other)
{
    m_pBitmapParticles = new(__FILE__, __LINE__) FastBitmapParticle[other.m_nBitmapParticles]; // array new (operator new(size, file, line) inlined): its return temp gives the memcpy's `mov eax, ecx`
    memcpy(m_pBitmapParticles, other.m_pBitmapParticles, other.m_nBitmapParticles * sizeof(FastBitmapParticle));
    m_nBitmapParticles = other.m_nBitmapParticles;
    m_bInit = false;
    m_SphereRadius = other.m_SphereRadius;
    m_Velocity[0] = other.m_Velocity[0];
    m_Velocity[1] = other.m_Velocity[1];
    m_Velocity[2] = other.m_Velocity[2];
    for (int i = 2; i >= 0; i--) m_WorldWind[i] = 0; // FITTED loop form (as in the ctor): keeps the m_Velocity[2] store before the zeros
    m_pOwner = other.m_pOwner;
    m_UseShipWakeColor = other.m_UseShipWakeColor;
    m_bShipWake = other.m_bShipWake;
    m_MaxParticleSize = other.m_MaxParticleSize;
    m_fTime = other.m_fTime;
}
// FUNCTION: PARTICLES 0x10002010
int FastParticleGeneratorClass::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (!msg)
        ShipWakeColor = p1;
    return 0;
}
// FUNCTION: PARTICLES 0x10002030
int FastParticleGenerator::Load(char *data, int size)
{
    int r = sRuntimeInstance::Load(data, size);
    m_bInit = false;
    m_fTime = 0;
    return r;
}
// FUNCTION: PARTICLES 0x10002060
sRuntimeClass *FastParticleGenerator::GetRuntimeClass()
{
    return &FastParticleGeneratorRuntimeClass;
}
// FUNCTION: PARTICLES 0x100038d0
FastParticleGenerator::~FastParticleGenerator()
{
    char report[256];
    report[0] = 0;
    DeleteBindings();
    EngFree(m_pBitmapParticles);
    if (report[0] && WriteMessage)
        WriteMessage(report);
}

static ScaleKey DefaultKey = { 1e-10f, 1.0f };
static float InvDt;                             // 1 / dt of the last FastParticleGenerator::Action
#define TWOPI   6.283185f   // the original's (double)6.283185f = 0x40c90fda (literal_scan; docs/particles.md)
#define DEG2RAD 0.017453292f
inline void MatVec(float (&out)[3], float (&m)[3][3], float (&v)[3]);
inline float Random(float a, float b); inline void VecScale(float (&o)[3], float (&a)[3], float s);
inline float OverLife(float t, FastParticleParam &p);
void InitParticle(FastParticle *p, FastBitmapParticle *b, FastParticleGenerator *g, float dt);

// COL-59 (stability fix): the scratch slot for a ring index in front of the arrays (MaxParticles <= 0; the Random32
// draws of such a spawn stay, so the shared random stream is that of 1.4b)
static float s_col59Vtx[3], s_col59Tc[2][4];
static unsigned int s_col59Color;

// FUNCTION: PARTICLES 0x10003930
void FastParticleGenerator::Update(FastBitmapParticle *bmp, int n, float dt)
{
    int base = 0;
    for (int i = 0; i < n; i++) {
        FastBitmapParticle *b = bmp++;
        float rate;
        if (!m_bInit) {
            int m = b->m_MaxParticles;
            if (m <= 0)
                m = 1;
            b->m_nBase = base;
            base += m;
            if (b->m_Creation.Variation > 1.0f)
                b->m_Creation.Variation = 1.0f;
            else if (b->m_Creation.Variation < 0.0f)
                b->m_Creation.Variation = 0;
            b->m_fTime = 0;
            b->m_fInterval = 0;
            b->m_nMaxUsed = 0;
            b->m_nParticles = 0;
            b->m_nUsed = 0;
            b->m_nFirst = 0;
            b->m_nLast = 0;
            if (b->m_Material && !b->m_Material->_unk_0xa4)
                b->m_Material->_unk_0xa4 = true;
        }
        if (m_bStopped)
            rate = 0;
        else
            rate = OverLife(m_fAge, b->m_Creation) * m_DensityScale * b->m_Creation.Value;
        if (m_IsDensityModifierActive)
            rate *= m_fDensity;
        if (rate > 1e-5f) {
            rate = 1.0f / rate;
            if (b->m_fTime > rate) {
                b->m_fTime = rate;
                b->m_fInterval = Random(-b->m_Creation.Variation, b->m_Creation.Variation) * rate;
            }
        } else
            b->m_fTime = 1e8f;
        sGeometry *geo = ((sObject *)target)->geometry;
        float (*tc)[4] = (float (*)[4])geo->texCoords;
        if (!strcmp(b->m_Name, "btf"))
            i = i;
        while (b->m_nParticles > 0) {
            int last = b->m_nLast;
            if (--last < 0)
                last = b->m_MaxParticles - 1;
            float *lt = STAB_SEL(b->m_nBase + last < 0 ? s_col59Tc[0] : tc[b->m_nBase + last], tc[b->m_nBase + last]);   // COL-59: the slot written below
            if ((m_fTime - lt[0]) * lt[1] < 1.0f) {
                m_bDead = true;
                break;
            }
            b->m_nLast = last;
            b->m_nParticles--;
        }
        b->m_nUsed = b->m_nUsed < b->m_nParticles ? b->m_nUsed : b->m_nParticles;
        b->m_fTime -= dt;
        while (b->m_fTime < b->m_fInterval) {
            float r = b->m_fInterval - b->m_fTime;
            float f = 1.0f - InvDt * r;
            float *pos = ((sObject *)target)->world.t;
            m_Pos[0] = (pos[0] - m_LastPos[0]) * f + m_LastPos[0];
            m_Pos[1] = (pos[1] - m_LastPos[1]) * f + m_LastPos[1];
            m_Pos[2] = (pos[2] - m_LastPos[2]) * f + m_LastPos[2];
            b->m_fTime += rate - b->m_fInterval;
            b->m_fInterval = Random(-b->m_Creation.Variation, b->m_Creation.Variation) * rate;
            int first = b->m_nFirst;
            if (b->m_nLast == first && b->m_nParticles)
                continue;
            if (--first < 0)
                first = b->m_MaxParticles - 1;
            FastParticle p;
            p.m_fTime = 0;
            p.m_fRate = 1.0f / ((Random(-b->m_Life[1], b->m_Life[1]) + b->m_Life[0]) * m_LifeScale);
            InitParticle(&p, b, this, r);
            if (p.m_fTime < 1.0f) {
                b->m_nUsed++;
                b->m_nFirst = first;
                int k = b->m_nBase + first, k2 = b->m_nBase + geo->numVertices + first;     // COL-59: < 0 only for MaxParticles <= 0 (the ring index -1 or below);
                float *v = STAB_SEL(k < 0 ? s_col59Vtx : geo->vertices[k], geo->vertices[k]);   // such a slot in front of the arrays goes to a scratch slot
                float *t0 = STAB_SEL(k < 0 ? s_col59Tc[0] : tc[k], tc[k]), *t1 = STAB_SEL(k2 < 0 ? s_col59Tc[1] : tc[k2], tc[k2]);   // (in the arrays: as the original)
                v[0] = p.m_Pos[0];
                v[1] = p.m_Pos[1];
                v[2] = p.m_Pos[2];
                Quat c;
                c.x = p.m_fOpacity;
                c.y = 1.0f;
                c.z = 1.0f;
                c.w = 1.0f;
                if (b->m_Blending)
                    c.y = c.z = c.w = p.m_fOpacity;
                *STAB_SEL(k < 0 ? &s_col59Color : &((unsigned int *)geo->_unk_0x64)[k], &((unsigned int *)geo->_unk_0x64)[k]) = QuatToColor(c);
                t0[0] = dt + m_fTime - r;
                t0[1] = p.m_fRate;
                t0[2] = p.m_fSize;
                t0[3] = p.m_fWeight;
                t1[0] = p.m_fVelocity * p.m_Dir[0];
                t1[1] = p.m_Dir[1] * p.m_fVelocity;
                t1[2] = p.m_Dir[2] * p.m_fVelocity;
                if (++b->m_nParticles > b->m_nMaxUsed)
                    b->m_nMaxUsed++;
            }
        }
    }
}

inline void VecLerp(float (&a)[3], float (&b)[3], float t)
{
    a[0] = (b[0] - a[0]) * t + a[0];
    a[1] = (b[1] - a[1]) * t + a[1];
    a[2] = (b[2] - a[2]) * t + a[2];
}

inline void VecAdd(float (&o)[3], float (&a)[3], float (&b)[3])
{
    o[0] = a[0] + b[0];
    o[1] = a[1] + b[1];
    o[2] = a[2] + b[2];
}

// FUNCTION: PARTICLES 0x10003eb0
void FastParticleGenerator::Action(float dt)
{
    static sMaterial s_Mat(0, 0, 0, 0, 0, 0, NULL, NULL);
    static sMaterial s_MatOpaque(0xff, 0, 0, 0, 0, 0, NULL, NULL);
    sObject *obj = (sObject *)target;
    int i, j;
    if (!obj->visible)
        return;
    if (STAB_SEL(!(m_pOwner && m_pOwner->Message(0xc, 0, 0)) && !(m_bShipWake && m_pOwner && m_pOwner->Message(0xe, 0, 0)), !m_pOwner->Message(0xc, 0, 0) && !(m_bShipWake && m_pOwner->Message(0xe, 0, 0)))) {   // COL-68: no owner = not hidden
        if (!(obj->_unk_0xb1 & 4))
            obj->UpdateMatrix(0);
        m_bDead = false;
        if (dt == 0.0f)
            dt = 1e-5f;
        InvDt = 1.0f / dt;
        MatVec(m_WorldWind, obj->world.m, m_LocalWind);
        VecAdd(m_WorldWind, m_WorldWind, m_GlobalWind);
        VectorInverseRotate(m_LocalWindTotal, obj->world.m, m_GlobalWind);
        VecAdd(m_LocalWindTotal, m_LocalWindTotal, m_LocalWind);
        if (!m_bInit) {
            m_LastPos[0] = obj->world.t[0];
            m_LastPos[1] = obj->world.t[1];
            m_LastPos[2] = obj->world.t[2];
        }
        float d[3];
        d[0] = obj->world.t[0] - m_LastPos[0];
        d[1] = obj->world.t[1] - m_LastPos[1];
        d[2] = obj->world.t[2] - m_LastPos[2];
        VecScale(d, d, dt > 0.0f ? InvDt : 1.0f);
        float s = dt * 10.0f;
        if (1.5f < s)
            s = 1.5f;
        VecLerp(m_Velocity, d, s);
        VectorInverseRotate(m_LocalVelocity, obj->world.m, m_Velocity);
        if (!m_bInit) {
            if (!s_Mat.refcount)
                s_Mat.refcount = 1;
            if (!s_MatOpaque.refcount)
                s_MatOpaque.refcount = 1;
            m_fTime = Random(0, 5000.0f);
            if (obj->geometry)
                obj->geometry->DeleteMe();



            FastParticleGeometry *geo = new(__FILE__, __LINE__) FastParticleGeometry;
            obj->geometry = geo;
            geo->refcount++;
            geo->numMaterials = 1;

            geo->materials = (sMaterial **)EngAlloc(sizeof(sMaterial *), __FILE__, __LINE__);
            geo->materials[0] = m_Transparent ? &s_Mat : &s_MatOpaque;
            geo->materials[0]->refcount++;
            int n = 0;
            for (i = 0; i < m_nBitmapParticles; i++)
                n += m_pBitmapParticles[i].m_MaxParticles > 0 ? m_pBitmapParticles[i].m_MaxParticles : 1;
            geo->numTexCoords = 2 * n;
            geo->_pad_0xa7[0] = 4;




            geo->texCoords = EngAlloc(geo->numTexCoords * 16, __FILE__, __LINE__);
            geo->_unk_0xa5 |= 4;
            geo->numVertices = n;


            geo->vertices = (float (*)[3])EngAlloc(n * 12, __FILE__, __LINE__);
            geo->_unk_0x64 = new(__FILE__, __LINE__) int[geo->numVertices]; // array new (inlined operator new; element type FITTED): the return temp moves the next scratch registers as in the original
            geo->sizeScale = 0;
            { float &mx = sPointSpriteGeometry::fMaxPointSize; if (m_MaxParticleSize > 0)
                geo->maxSize = m_MaxParticleSize > mx ? mx : m_MaxParticleSize;
            else
                geo->maxSize = mx; } // FITTED reference local: the original loads the import pointer once, before the test (both arms use it)
            geo->maxSize = geo->maxSize < 256.0f ? geo->maxSize : 256.0f;
            geo->_unk_0xac[3] = 1.0f;
            geo->CreateDrawList(true, false, false, true);
            geo->center[0] = 0;
            geo->center[1] = 0;
            geo->center[2] = 0;
            geo->radius = m_SphereRadius;
            geo->bboxMin[0] = -m_SphereRadius;
            geo->bboxMin[1] = -m_SphereRadius;
            geo->bboxMin[2] = -m_SphereRadius;
            geo->bboxMax[0] = m_SphereRadius;
            geo->bboxMax[1] = m_SphereRadius;
            geo->bboxMax[2] = m_SphereRadius;
            obj->_unk_0xa8 = *(int *)&m_DepthBias;
        }
        Update(m_pBitmapParticles, m_nBitmapParticles, dt);
        m_LastPos[0] = obj->world.t[0];
        m_LastPos[1] = obj->world.t[1];
        m_LastPos[2] = obj->world.t[2];
        if (!m_bInit) {
            m_bInit = true;
            m_fAge = 0;
        }
    }
    if (m_LifeTime <= 1e-5f)
        m_LifeTime = 1e-5f;
    m_fAge += dt / m_LifeTime;
    if (m_fAge >= 1.0f) {
        switch (m_RunMode) {
        case RUN_STOP:
            m_bStopped = true;
            break;
        case RUN_LOOP:
            m_fAge = 0;
            break;
        case RUN_INFINITY:
            m_fAge = 1.0f;
            break;
        }
    }
    if (m_fAge > 1.0f && !m_bDead) {
        sObject *o = (sObject *)target;
        if (STAB_SEL(m_NoDeleteChildren && o->parent, m_NoDeleteChildren))   // COL-68
            for (sObject *c = o->child; c; c = c->sibling)
                c->ChangeParent(o->parent, true);
        STAB_DO(if (o->parent) o->parent->RemoveChild(o, true, true); else o->_unk_0xae |= 0x18) STAB_ORIG(o->parent->RemoveChild(o, true, true))   // COL-68: a parentless generator: the deferred delete flags
    }
    m_fTime += dt;
    if (m_fTime > 10000.0f) {
        sGeometry *geo = ((sObject *)target)->geometry;
        if (geo) {
            float (*tc)[4] = (float (*)[4])geo->texCoords;
            for (i = 0; i < m_nBitmapParticles; i++) {
                FastBitmapParticle *b = &m_pBitmapParticles[i];
                if (b->m_nParticles) {
                    b->m_nUsed = b->m_nParticles;
                    if (b->m_nFirst < b->m_nLast) {
                        for (j = 0; j < b->m_nLast - b->m_nFirst; j++)
                            tc[b->m_nFirst + j + b->m_nBase][0] -= m_fTime;
                    } else {
                        if (b->m_MaxParticles - b->m_nFirst)
                            for (j = 0; j < b->m_MaxParticles - b->m_nFirst; j++)
                                tc[b->m_nFirst + j + b->m_nBase][0] -= m_fTime;
                        if (b->m_nLast)
                            for (j = 0; j < b->m_nLast; j++)
                                tc[b->m_nBase + j][0] -= m_fTime;
                    }
                }
            }
        }
        m_fTime = 0;
    }
}

void FastParticleGenerator::Reset()
{
    sController::Reset();
    m_fAge = 0;
}

// out = m * v
// FUNCTION: PARTICLES 0x10002070
inline void MatVec(float (&out)[3], float (&m)[3][3], float (&v)[3])
{
    float x = m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2];
    float y = m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2];
    float z = m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

// a random value in [a, b)
// FUNCTION: PARTICLES 0x100020d0
inline float Random(float a, float b)
{
    if (a >= b)
        return b;
    return a + (b - a) * (Random32() * (1.0 / 4294967296.0));
}

// the camera members the generator reads (not named in Kernel.h's client view)
struct sCameraView
{
    char     _pad_0x00[0xC8];
    int      viewportTop;           // +0xC8
    int      _pad_0xcc;
    int      viewportBottom;        // +0xD0
    char     _pad_0xd4[0xF0 - 0xD4];
    float    proj[4];               // +0xF0 x, y, z scale, z offset
    char     _pad_0x100[0x10C - 0x100];
    sObject *lights[20];            // +0x10C
    int      nLights;               // +0x15C
};
struct sLightView
{
    char     _pad_0x00[0xC0];
    float    lit[3];                // +0xC0 colour * intensity
};

inline void VecAdd(float (&a)[3], float (&b)[3])
{
    a[0] += b[0];
    a[1] += b[1];
    a[2] += b[2];
}

inline void VecSub(float (&o)[3], float (&a)[3], float (&b)[3])
{
    o[0] = a[0] - b[0];
    o[1] = a[1] - b[1];
    o[2] = a[2] - b[2];
}

inline void VecScale(float (&o)[3], float (&a)[3], float s)
{
    o[0] = a[0] * s;
    o[1] = a[1] * s;
    o[2] = a[2] * s;
}

inline void VecMad(float (&o)[3], float (&a)[3], float s, float (&b)[3])
{
    o[0] = a[0] * s + b[0];
    o[1] = a[1] * s + b[1];
    o[2] = a[2] * s + b[2];
}

inline void VecScale2(float (&o)[3], float s, float (&a)[3])
{
    o[0] = s * a[0];
    o[1] = s * a[1];
    o[2] = s * a[2];
}

#define V3(x) (*(float (*)[3])(x))

// Renders the bitmap particles with ParticlesProgram: c0-c3 the view projection, c4-c6 the
// generator transform, c7 fog/time/size, c9-c18 the key times/slopes, c20-c30 the key colours and
// sizes, c32-c39 velocity and weight, c42/c43 the wind.
// FUNCTION: PARTICLES 0x10002120
bool FastParticleGenerator::BeforeRender(sCamera *cam, Transform3D *tr, bool draw)
{
    Transform3D unused;
    float c[44][4]; STAB_DO(memset(c, 0, sizeof(c)))   // COL-98: the unwritten rows (25, 31, ...) are uploaded too
    sCameraView *cv;
    sObject *obj;
    sMaterial *mat;
    int saved;
    float amb[3];
    float col[3];
    float d, r;
    int l;
    int i, j;
    FastBitmapParticle *b;

    if (STAB_SEL(!draw || (m_pOwner && m_pOwner->Message(0xc, 0, 0)), !draw || m_pOwner->Message(0xc, 0, 0)))   // COL-68
        return false;
    cv = (sCameraView *)cam;
    if (!cv->nLights) {
        amb[0] = 1.0f;
        amb[1] = 1.0f;
        amb[2] = 1.0f;
    } else {
        amb[0] = amb[1] = amb[2] = 0;
        for (l = 0; l < cv->nLights; l++)
            if (cv->lights[l]->GetClassID() == 0xd || cv->lights[l]->GetClassID() == 0xe)
                VecAdd(amb, ((sLightView *)cv->lights[l])->lit);
    }
    ParticlesProgram.Enable();
    if (ParticlesProgram.errorText) {
        cam->WriteText(10, 300, -1, ParticlesProgram.errorText, -1, -1);
        return true;
    }
    obj = (sObject *)target;
    mat = obj->geometry->materials[0];
    saved = obj->_unk_0xa0;
    Transform3D inv;
    obj->_unk_0xa0 = 0;
    cam->world.Inverse(inv);
    VecScale(V3(c[0]), inv.m[0], cv->proj[0]);
    c[0][3] = inv.t[0] * cv->proj[0];
    VecScale(V3(c[1]), inv.m[1], cv->proj[1]);
    c[1][3] = inv.t[1] * cv->proj[1];
    VecScale(V3(c[2]), inv.m[2], cv->proj[2]);
    c[2][3] = inv.t[2] * cv->proj[2] + cv->proj[3];
    c[3][0] = inv.m[2][0];
    c[3][1] = inv.m[2][1];
    c[3][2] = inv.m[2][2];
    c[3][3] = inv.t[2];
    c[7][0] = 1.0f / (sCamera::fogZmax - sCamera::fogZmin);
    c[7][1] = c[7][0] * sCamera::fogZmax;
    c[7][2] = m_fTime;
    c[7][3] = (float)(cv->viewportBottom - cv->viewportTop) * cv->proj[0] * 0.35411894f;
    for (i = 0; i < m_nBitmapParticles; i++) {
        b = &m_pBitmapParticles[i];
        if (b->m_nParticles) {
        VecSub(col, amb, ParticleWhite);
        VecMad(col, col, b->m_GlobalColorScale, ParticleWhite);
        if (m_UseShipWakeColor)
            ColorToVector(ShipWakeColor, col, true);
        if (!b->m_Blending)
            sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        else {
            VecScale(col, col, sCamera::fGlobalTransparencyFactor);
            if (b->m_Blending == 1)
                sCamera::SetBlendFunction((BlendFunc)2, (BlendFunc)2);
            else
                sCamera::SetBlendFunction((BlendFunc)5, (BlendFunc)1);
        }
        sCamera::EnableDepthTest(b->m_DepthTest);
        if (b->m_LocalMovement) {
            c[4][0] = obj->world.m[0][0];
            c[4][1] = obj->world.m[0][1];
            c[4][2] = obj->world.m[0][2];
            c[4][3] = obj->world.t[0];
            c[5][0] = obj->world.m[1][0];
            c[5][1] = obj->world.m[1][1];
            c[5][2] = obj->world.m[1][2];
            c[5][3] = obj->world.t[1];
            c[6][0] = obj->world.m[2][0];
            c[6][1] = obj->world.m[2][1];
            c[6][2] = obj->world.m[2][2];
            c[6][3] = obj->world.t[2];
        } else {
            c[4][0] = 1.0f;
            c[4][1] = 0;
            c[4][2] = 0;
            c[4][3] = 0;
            c[5][0] = 0;
            c[5][1] = 1.0f;
            c[5][2] = 0;
            c[5][3] = 0;
            c[6][0] = 0;
            c[6][1] = 0;
            c[6][2] = 1.0f;
            c[6][3] = 0;
        }
        // colour and opacity keys: c9.x times, c15.x 1/durations, c20-c24 colours
        if (b->m_Color[0].LifeTime >= 1.0f) {
            for (j = 0; j < 5; j++) {
                ColorToVector(b->m_Color[0].Color, *(float (*)[3])c[20 + j], true);
                c[20 + j][3] = sCamera::fGlobalTransparencyFactor * b->m_Color[0].Opacity;
                c[9 + j][0] = 1.0f;
                c[20 + j][0] *= col[0];
                c[20 + j][1] *= col[1];
                c[20 + j][2] *= col[2];
                if (j < 4)
                    c[15 + j][0] = 0;
            }
        } else {
            for (j = 0; j < 5; j++) {
                ColorToVector(b->m_Color[j].Color, *(float (*)[3])c[20 + j], true);
                c[20 + j][3] = sCamera::fGlobalTransparencyFactor * b->m_Color[j].Opacity;
                c[20 + j][0] *= col[0];
                c[20 + j][1] *= col[1];
                c[20 + j][2] *= col[2];
                c[9 + j][0] = b->m_Color[j].LifeTime;
                if (j < 4) {
                    r = 0;
                    d = b->m_Color[j + 1].LifeTime - b->m_Color[j].LifeTime;
                    if (d > 0)
                        r = 1.0f / d;
                    c[15 + j][0] = r;
                }
            }
        }
        // size keys: c9.y, c15.y, c26-c30.y
        if (b->m_Size.OverLife[0].LifeTime >= 1.0f) {
            for (j = 0; j < 5; j++) {
                c[26 + j][1] = b->m_Size.OverLife[0].Scale;
                c[9 + j][1] = 1.0f;
                if (j < 4)
                    c[15 + j][1] = 0;
            }
        } else {
#define SIZEKEY(k) \
            c[26 + k][1] = b->m_Size.OverLife[k].Scale; \
            c[9 + k][1] = b->m_Size.OverLife[k].LifeTime; \
            r = 0; \
            d = b->m_Size.OverLife[k + 1].LifeTime - b->m_Size.OverLife[k].LifeTime; \
            if (d > 0) \
                r = 1.0f / d; \
            c[15 + k][1] = r;
            SIZEKEY(0)
            SIZEKEY(1)
            SIZEKEY(2)
            SIZEKEY(3)
            c[30][1] = b->m_Size.OverLife[4].Scale;
            c[13][1] = b->m_Size.OverLife[4].LifeTime;
        }
        // velocity keys: c9.z, c15.z, c32-c35.xy
        if (b->m_Velocity.OverLife[0].LifeTime >= 1.0f) {
            for (j = 0; j < 5; j++) {
                c[9 + j][2] = j * 0.25f;
                if (j < 4) {
                    c[15 + j][2] = 4.0f;
                    c[32 + j][0] = b->m_Velocity.OverLife[0].Scale * 0.25f;
                    c[32 + j][1] = 0;
                }
            }
        } else {
#define VELKEY(k) \
            c[9 + k][2] = b->m_Velocity.OverLife[k].LifeTime; \
            r = 0; \
            d = b->m_Velocity.OverLife[k + 1].LifeTime - b->m_Velocity.OverLife[k].LifeTime; \
            if (d > 0) \
                r = 1.0f / d; \
            c[15 + k][2] = r; \
            c[32 + k][0] = d * b->m_Velocity.OverLife[k].Scale; \
            c[32 + k][1] = ((b->m_Velocity.OverLife[k + 1].Scale - b->m_Velocity.OverLife[k].Scale) * r) * d * d * 0.5f;
            VELKEY(0)
            VELKEY(1)
            VELKEY(2)
            VELKEY(3)
            c[13][2] = b->m_Velocity.OverLife[4].LifeTime;
        }
        // weight keys: c9.w, c15.w, c32-c35.zw, c38, c39
        if (b->m_Weight.OverLife[0].LifeTime >= 1.0f) {
            for (j = 0; j < 5; j++) {
                c[9 + j][3] = j * 0.25f;
                if (j < 4) {
                    c[15 + j][3] = 4.0f;
                    c[32 + j][2] = b->m_Weight.OverLife[0].Scale * 0.03125f;
                    c[32 + j][3] = 0;
                    if (j < 3) {
                        c[38][j] = b->m_Weight.OverLife[0].Scale * 0.25f;
                        c[39][j] = 0.25f;
                    }
                }
            }
        } else {
            float w;
#define WEIGHTKEY(k, Z) \
            c[9 + k][3] = b->m_Weight.OverLife[k].LifeTime; \
            w = b->m_Weight.OverLife[k + 1].LifeTime - b->m_Weight.OverLife[k].LifeTime; \
            r = 0; \
            if (w > 0) \
                r = 1.0f / w; \
            c[15 + k][3] = r; \
            c[32 + k][2] = Z; \
            c[32 + k][3] = ((b->m_Weight.OverLife[k + 1].Scale - b->m_Weight.OverLife[k].Scale) * r) * w * w * w * (1.0f / 6.0f);
            WEIGHTKEY(0, w * w * b->m_Weight.OverLife[0].Scale * 0.5f)
            c[38][0] = w * b->m_Weight.OverLife[0].Scale;
            c[39][0] = b->m_Weight.OverLife[2].LifeTime - b->m_Weight.OverLife[1].LifeTime;
            WEIGHTKEY(1, (w * b->m_Weight.OverLife[1].Scale) * w * 0.5f)
            c[38][1] = w * b->m_Weight.OverLife[1].Scale;
            c[39][1] = b->m_Weight.OverLife[3].LifeTime - b->m_Weight.OverLife[2].LifeTime;
            WEIGHTKEY(2, (w * b->m_Weight.OverLife[2].Scale) * w * 0.5f)
            c[38][2] = w * b->m_Weight.OverLife[2].Scale;
            c[39][2] = b->m_Weight.OverLife[4].LifeTime - b->m_Weight.OverLife[3].LifeTime;
            WEIGHTKEY(3, (w * b->m_Weight.OverLife[3].Scale) * w * 0.5f)
            c[13][3] = b->m_Weight.OverLife[4].LifeTime;
        }
        c[42][3] = 0;
        VecScale2(V3(c[42]), b->m_WindCoef, m_LocalWind);
        c[43][3] = 0;
        VecScale2(V3(c[43]), b->m_WindCoef, m_GlobalWind);
        sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 44, c);
        if (b->m_Material)
            obj->geometry->materials[0] = b->m_Material;
        else
            obj->geometry->materials[0] = mat;
        // upload the vertices created since the last frame
        if (b->m_nUsed > 0 && b->m_nParticles > 0) {
            if (b->m_nUsed > b->m_nParticles)
                b->m_nUsed = b->m_nParticles;
            if (b->m_nFirst + b->m_nUsed <= b->m_MaxParticles)
                obj->geometry->UpdateDrawList(b->m_nBase + b->m_nFirst, b->m_nUsed, false);
            else {
                if (b->m_MaxParticles > b->m_nFirst)
                    obj->geometry->UpdateDrawList(b->m_nBase + b->m_nFirst, b->m_MaxParticles - b->m_nFirst, false);
                if (b->m_nUsed - b->m_MaxParticles + b->m_nFirst > 0)
                    obj->geometry->UpdateDrawList(b->m_nBase, b->m_nUsed - b->m_MaxParticles + b->m_nFirst, false);
            }
            b->m_nUsed = 0;
        }
        if (b->m_nFirst < b->m_nLast) {
            obj->geometry->SetDrawListRange(0, b->m_nBase + b->m_nFirst, b->m_nLast - b->m_nFirst);
            cam->LowRender(obj, 0);
        } else {
            if (b->m_MaxParticles - b->m_nFirst) {
                obj->geometry->SetDrawListRange(0, b->m_nBase + b->m_nFirst, b->m_MaxParticles - b->m_nFirst);
                cam->LowRender(obj, 0);
            }
            if (b->m_nLast) {
                obj->geometry->SetDrawListRange(0, b->m_nBase, b->m_nLast);
                cam->LowRender(obj, 0);
            }
        }
        }
    }
    obj->_unk_0xa0 = saved;
    obj->geometry->materials[0] = mat;
    if (!ParticlesProgram.errorText)
        sVertexProgram::Disable();
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::EnableDepthTest(true);
    return false;
}

// the scale of p at t (0..1) from its OverLife keys (linear interpolation)
// FUNCTION: PARTICLES 0x10002fe0
inline float OverLife(float t, FastParticleParam &p)
{
    unsigned int i;
    ScaleKey *k;
    if (p.OverLife[0].LifeTime >= 1.0f)
        return p.OverLife[0].Scale;
    for (i = 0; i < 5; i++)
        if (!(t > p.OverLife[i].LifeTime))
            break;
    if (i == 5)
        return p.OverLife[4].Scale;
    k = i ? &p.OverLife[i - 1] : &DefaultKey;
    float s = k->Scale;
    return s + (t - k->LifeTime) / (p.OverLife[i].LifeTime - k->LifeTime) * (p.OverLife[i].Scale - s);
}

// initialises the particle p created dt seconds ago: random size/opacity/weight/velocity around
// the description's values (times the global scales), a start point on the emission circle and a
// direction tilted from SpeedDirection by up to SolidAngle degrees (as UpdateBitmapParticle)
// FUNCTION: PARTICLES 0x10003050
void InitParticle(FastParticle *p, FastBitmapParticle *b, FastParticleGenerator *g, float dt)
{
    p->m_fTime += dt * p->m_fRate;
    if (p->m_fTime >= 1.0f)
        return;
    Transform3D t;
    if (b->m_LocalMovement)
        t.Init(true, true);
    else {
        memcpy(t.m, ((sObject *)g->target)->world.m, sizeof(t.m));
        t.t[0] = g->m_Pos[0];
        t.t[1] = g->m_Pos[1];
        t.t[2] = g->m_Pos[2];
    }
    p->m_fSize = (Random(-b->m_Size.Variation, b->m_Size.Variation) + b->m_Size.Value) * g->m_SizeScale;
    p->m_fOpacity = (Random(-b->m_Opacity.Variation, b->m_Opacity.Variation) + b->m_Opacity.Value) * g->m_OpacityScale;
    float *dir = p->m_Dir;
    MatVec(p->m_Dir, t.m, b->m_SpeedDirection);
    if (g->m_EmissionArea[0] == 0 && g->m_EmissionArea[1] == 0) {
        p->m_Pos[0] = t.t[0];
        p->m_Pos[1] = t.t[1];
        p->m_Pos[2] = t.t[2];
    } else {
        float v[3];
        t.Rotate(1, TWOPI * (Random32() * (1.0 / 4294967296.0)), 1);
        t.GetColumn(v, 0);
        float r = (float)(Random32() * (1.0 / 4294967296.0));
        float rr = r * g->m_EmissionArea[0];
        p->m_Pos[0] = v[0] * rr + t.t[0];
        p->m_Pos[1] = v[1] * rr + t.t[1];
        p->m_Pos[2] = v[2] * rr + t.t[2];
        float a = r * (g->m_EmissionArea[1] * DEG2RAD);
        float c = fastcos(a);
        dir[0] *= c;
        dir[1] *= c;
        dir[2] *= c;
        double s = fastsin(a);   // double: kept on the x87 stack and popped (codegen-recipes item 32)
        dir[0] += v[0] * s;
        dir[1] += v[1] * s;
        dir[2] += v[2] * s;
    }
    p->m_fWeight = (Random(-b->m_Weight.Variation, b->m_Weight.Variation) + b->m_Weight.Value) * g->m_WeightScale;
    p->m_fVelocity = (Random(-b->m_Velocity.Variation, b->m_Velocity.Variation) + b->m_Velocity.Value) * g->m_VelocityScale;
}

// Messages: 1000 live particle count, 1001 end the generator, 0x4a342cbd shift the world-space
// vertices by -p2[0..2] (as ParticleGenerator::Message), 0xb858fe17 the ship-wake flag.
// FUNCTION: PARTICLES 0x100033d0
int FastParticleGenerator::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 1000) {
        int n = 0;
        for (int i = 0; i < m_nBitmapParticles; i++)
            n += m_pBitmapParticles[i].m_nParticles;
        return n;
    } else if (msg == 1001) { // FITTED form: one else-if chain, one final return (the original's push edi before the 1001 test)
        m_fAge = 1.0f;
        m_RunMode = RUN_STOP;
    } else if (msg == 0x4a342cbd) {
        sGeometry *g = ((sObject *)target)->geometry;
        if (g) {
            float *d = (float *)p2;
            int i, j;
            m_LastPos[0] -= d[0];
            m_LastPos[1] -= d[1];
            m_LastPos[2] -= d[2];
            for (i = 0; i < m_nBitmapParticles; i++) {
                FastBitmapParticle *b = &m_pBitmapParticles[i];
                if (b->m_nParticles && !b->m_LocalMovement) {
                    if (b->m_nFirst < b->m_nLast) {
                        for (j = 0; j < b->m_nLast - b->m_nFirst; j++) {
                            float *v = g->vertices[b->m_nFirst + j + b->m_nBase];
                            v[0] -= d[0];
                            v[1] -= d[1];
                            v[2] -= d[2];
                        }
                        g->UpdateDrawList(b->m_nBase + b->m_nFirst, b->m_nLast - b->m_nFirst, true);
                    } else {
                        if (b->m_MaxParticles - b->m_nFirst) {
                            for (j = 0; j < b->m_MaxParticles - b->m_nFirst; j++) {
                                float *v = g->vertices[b->m_nFirst + j + b->m_nBase];
                                v[0] -= d[0];
                                v[1] -= d[1];
                                v[2] -= d[2];
                            }
                            g->UpdateDrawList(b->m_nBase + b->m_nFirst, b->m_MaxParticles - b->m_nFirst, true);
                        }
                        if (b->m_nLast) {
                            for (j = 0; j < b->m_nLast; j++) {
                                float *v = g->vertices[b->m_nBase + j];
                                v[0] -= d[0];
                                v[1] -= d[1];
                                v[2] -= d[2];
                            }
                            g->UpdateDrawList(b->m_nBase, b->m_nLast, true);
                        }
                    }
                }
            }
        }
    } else if (msg == 0xb858fe17)
        m_bShipWake = p1 != 0;   // ship-wake flag (see the overview at the top of the file)
    return 0;
}

// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }

// header and compiler-generated functions
// FUNCTION: PARTICLES 0x10002000
//   FastParticleGeneratorClass::GetClassID (folded with FastParticleGenerator::GetClassID)
// FUNCTION: PARTICLES 0x100037a0
//   FastParticleGenerator::IsKindOf
// FUNCTION: PARTICLES 0x10004630
//   FastParticleGenerator::Clone
// FUNCTION: PARTICLES 0x10004660
//   FastParticleGeneratorClass::CreateInstance
// FUNCTION: PARTICLES 0x100046a0
//   FastParticleGenerator scalar deleting destructor
// FUNCTION: PARTICLES 0x10009e80
//   dynamic initializer of the FastParticleGeneratorClass global ($E4)
// FUNCTION: PARTICLES 0x10009ef0
//   atexit thunk
