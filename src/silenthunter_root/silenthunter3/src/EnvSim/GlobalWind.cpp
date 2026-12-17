// GlobalWind.cpp - EnvSim.act, 0x10004ae0-0x10004c93 (no __FILE__ of its own; the header is
// attested).  The runtime class is a plain sRuntimeClass (dynamic initializer 0x10014540, atexit
// 0x10014840); its GetClassID is folded (ICF) with GlobalWind::GetClassID.
#include "GlobalWind.h"
#include <math.h>
#include "../Stability/Stability.h"
#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase (WINDRECEIVER_CLASSID): m_GlobalWind

STAB_SWITCH(FixGlobalWindOnEffects, 1)

float GlobalWind::s_vWind[3];
GlobalWindClass g_GlobalWindClass;

// FUNCTION: ENVSIM 0x10004ae0
unsigned int GlobalWind::GetClassID() { return GLOBALWIND_CLASSID; }

// FUNCTION: ENVSIM 0x10004af0
bool GlobalWind::IsKindOf(unsigned int classID) { return classID == GLOBALWIND_CLASSID || sController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10004b20
sRuntimeClass *GlobalWind::GetRuntimeClass() { return &g_GlobalWindClass; }

// FUNCTION: ENVSIM 0x10004c00
// The shared wind vector (SEnvMgr::Animate calls this every tick): `heading` is where the wind
// comes from (0 = north, degrees), so the vector points to heading + 180; `speed` is SEnvMgr's
// wind speed / 15, i.e. 1.0 at the maximum wind of 15 m/s.
void GlobalWind::SetWind(float heading, float speed)
{
    float a = (heading + 180.0f) * 0.017453292f;
    s_vWind[2] = (float)cos(a);
    s_vWind[0] = (float)sin(a) * speed;
    s_vWind[1] = speed * 0.0f;
    s_vWind[2] *= speed;   // P4: re-read from memory (the stored float), as the original
}

// FUNCTION: ENVSIM 0x10004c50
// Hands the wind to every wind receiver controller on the object (flags, smoke and other effects).
void GlobalWind::Action(float dt)
{
    for (sRuntimeInstance *ctl = (sRuntimeInstance *)((sObject *)target)->renderControllers; ctl;
         ctl = (sRuntimeInstance *)ctl->next) {
        // GC-02 (B, FixGlobalWindOnEffects): every controller of the wind receiver class family (the particle
        // generators 0x2D4176A5 / 0x39EEEBA5 derive from it, m_GlobalWind at +0x70); the original compares the
        // exact class id with the base class's, which no generator has, so smoke and fire never get the wind
        if (STAB_FIX_SEL(FixGlobalWindOnEffects, ctl->IsKindOf(WINDRECEIVER_CLASSID), ctl->GetClassID() == WINDRECEIVER_CLASSID)) {
            ((ParticleGeneratorBase *)ctl)->m_GlobalWind[0] = s_vWind[0];
            ((ParticleGeneratorBase *)ctl)->m_GlobalWind[1] = s_vWind[1];
            ((ParticleGeneratorBase *)ctl)->m_GlobalWind[2] = s_vWind[2];
        }
    }
}

// In-class members:
// FUNCTION: ENVSIM 0x10004b30
// GlobalWind::Clone
// FUNCTION: ENVSIM 0x10004b70
// GlobalWindClass::CreateInstance
// FUNCTION: ENVSIM 0x10004bb0
// ??_GGlobalWindClass
// FUNCTION: ENVSIM 0x10004bd0
// ??_GGlobalWind
