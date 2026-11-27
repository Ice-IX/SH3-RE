// ShipWakeRender.h - render controller of the ship wake mesh (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\ShipWakeRender.h").
// EngAlloc lines 26 (Clone) and 51 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_SHIPWAKERENDER_H
#define ENVSIM_SHIPWAKERENDER_H
#include "EnvSim.h"

#define SHIPWAKERENDER_CLASSID 0x393CC72A

// Draws the wake through the "ShipWakeProgram" vertex shader: four texture layers, each with a
// tiling scale and a scrolling offset (Action advances the offsets by their speeds).
class ShipWakeRender : public sRenderController
{
public:
    ShipWakeRender(sRuntimeInstance **list, sRuntimeInstance *root);
    // GC-12: the copy constructor is out of line (ShipWakeRender.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    ShipWakeRender(ShipWakeRender &other);
    virtual ~ShipWakeRender();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render);
    //
    //
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ShipWakeRender(*this); }

    float     m_fScale[4];          // +0x40  tiling of each layer (10)
    float     m_vSpeed[4][2];       // +0x50  scrolling speed of each layer
    float     m_vOffset[4][2];      // +0x70  texture offset of each layer, in [0, 1]
    sObject  *m_pTexture[4];        // +0x90  the layers' texture objects
    sRuntimeInstance *m_pRoot;      // +0xA0  the game root (class GAMEROOT_CLASSID)
    bool      m_bSkip;              // +0xA4  set by BeforeRender when the wake is not drawn
};

class ShipWakeRenderClass : public sRuntimeClass
{
public:
    ShipWakeRenderClass() : sRuntimeClass("ShipWakeRender", 0, (RuntimeCategory)1001) {}
    virtual unsigned int GetClassID() { return SHIPWAKERENDER_CLASSID; }
    //
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) ShipWakeRender(list, (sRuntimeInstance *)id0);
    }
};

#endif
