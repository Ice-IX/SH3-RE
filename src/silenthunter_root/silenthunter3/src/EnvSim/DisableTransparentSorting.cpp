// DisableTransparentSorting.cpp - EnvSim.act, 0x100022d0-0x10002444 (no __FILE__ of its own; the
// header is attested).  The runtime class is a plain sRuntimeClass (dynamic initializer
// 0x10014450, atexit 0x100147d0); its ??_G is folded (ICF) with another TU's at 0x10004bb0 and
// its GetClassID with DisableTransparentSorting::GetClassID.
#include "DisableTransparentSorting.h"
#include "../Stability/Stability.h"

DisableTransparentSortingClass g_DisableTransparentSortingClass;

// GC-12: the first Action patches the (shared) materials again, as for a new instance.
DisableTransparentSorting::DisableTransparentSorting(DisableTransparentSorting &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    m_bDone = false;
}

// FUNCTION: ENVSIM 0x100022d0
unsigned int DisableTransparentSorting::GetClassID() { return DISABLETRANSPARENTSORTING_CLASSID; }

// FUNCTION: ENVSIM 0x100022e0
bool DisableTransparentSorting::IsKindOf(unsigned int classID)
{
    return classID == DISABLETRANSPARENTSORTING_CLASSID || sRenderController::IsKindOf(classID);
}

// FUNCTION: ENVSIM 0x10002310
sRuntimeClass *DisableTransparentSorting::GetRuntimeClass() { return &g_DisableTransparentSortingClass; }

// FUNCTION: ENVSIM 0x10002320
void DisableTransparentSorting::Action(float dt)
{
    if (!m_bDone) {
        sGeometry *geom = ((sObject *)target)->geometry;
        for (int i = 0; i < geom->numMaterials; i++) {
            sMaterial *mat = geom->materials[i];
            mat->_unk_0xa4 = false;
            if (mat->textures[0])
                mat->textures[0]->_unk_0x38 &= ~1;
            if (mat->textures[1])
                mat->textures[1]->_unk_0x38 &= ~1;
        }
        m_bDone = true;
    }
}

// FUNCTION: ENVSIM 0x10002380
bool DisableTransparentSorting::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    return true;
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x100023a0
// DisableTransparentSorting::Clone
// FUNCTION: ENVSIM 0x100023e0
// DisableTransparentSortingClass::CreateInstance
// FUNCTION: ENVSIM 0x10002420
// ??_GDisableTransparentSorting

// The original's vftable 0x10015a30 slot 16 is 0x10004e00 (SetBlendFunction(0, 0): ICF-folded with
// Moon::AfterRender, whose annotation it carries): the blend function BeforeRender sets is reset after the
// object is drawn.  eosA 2026-11-25 (datacmp): ours had no override, so the slot was Kernel's empty
// sRenderController::AfterRender and the (7, 8) blend function stayed set for whatever was drawn next.
void DisableTransparentSorting::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
}
