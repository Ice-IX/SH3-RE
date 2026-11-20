// WaterObject.h - the sea surface object (WaterObject.cpp, sh3.exe 0x5016f0-0x5037ef)
// and the sky controller whose out-of-line virtuals live in WaterObject.cpp.
// The scene TU embeds a CWaterObject at CGameSim +0x2a8 and constructs CSkyController.
// Part of sh3.exe (game library).  Scene positions are 10 m units.
#ifndef GAME_WATEROBJECT_H
#define GAME_WATEROBJECT_H

#include "../Kernel/Kernel.h"
#include "Sea.h"

class CGameSim;

// Sky controller (vtable 0x52d660, emitted by the scene TU; GetClassID 0x623677ab).
// Keeps the controlled sky object centred on the camera.
class CSkyController : public sRenderController
{
public:
    CGameSim *m_scene;                          // +0x40

    // The constructor is an inline of the scene TU (scene.cpp, behind CUnitInstance's constructor): scene.obj's
    // vftable order is CUnitModel, CUnitInstance, CSkyController 0x52d660, CCrewFigure, and GetClassID / IsKindOf
    // 0x4d69b0 / 0x4d69c0 follow CUnitInstance's (fableL6; re/docs/cl-emission-order.md "scene.obj").
    CSkyController(sRuntimeInstance **list, CGameSim *scene);
    //
    virtual unsigned int GetClassID() { return 0x623677ab; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x623677ab || sRenderController::IsKindOf(id); }
    virtual void Assign(void *target, bool *, bool *);                  // 0x5016f0
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);     // 0x501720
};

// Geometry of the water mesh: a plain engine sGeometry (the client's local vftable ??_SsGeometry 0x5307f8 and
// local ??_GsGeometry 0x501ea0).  Not a derived class (fableL9): both vftables hold only the engine's slots, and
// sh3.exe's import order has the two vftables' slots in front of ??0sVertexProgram / ??0sGeometry, i.e. the `new'
typedef sGeometry CWaterGeometry;   // expressions were compiled inside CWaterObject's constructor, with no
                                    // constructor of a helper class compiled in front of it (cl-emission-order.md).

// Water vertex program: a plain engine sVertexProgram (local vftable 0x530748, local ??_G 0x501ec0).
typedef sVertexProgram CWaterProgram;







#define WATER_CLASSID 0x9001aac4

// The sea surface (vtable 0x5307b0, size 0x4f4).
class CWaterObject : public sObject
{
public:
    CSeaWaves m_sea;                     // +0x0b4 wave simulation; its mesh is this object's geometry
    sCamera m_reflCamera;           // +0x150 reflection camera
    sVertexProgram *m_program;      // +0x32c
    float m_330;                    // +0x330 LOD distance factor (default 1; set by the scene)
    int m_334;                      // +0x334 tiles drawn in each direction around the camera (default 4)
    float m_338;                    // +0x338 fog start while drawing the sea, fraction of zFar (Reset: 0)
    float m_33c;                    // +0x33c fog end, fraction of zFar (Reset: 0.3)
    unsigned int m_reflColor;       // +0x340 reflection clear colour
    float m_bumpScroll[3];          // +0x344 bump texture offset (x, z; [2] see Action)
    CSeaFoam *m_foam;               // +0x350
    int m_lodStart[6];              // +0x354 index-buffer offsets of the 5 LOD levels (+end)
    float m_horizon[32][3];         // +0x36c clipped horizon polygon
    int m_horizonCount;             // +0x4ec
    bool m_updateBump;              // +0x4f0 upload the normal map / draw list every frame

    CWaterObject(sObject *parent, sRuntimeInstance **list);     // 0x501870
    virtual ~CWaterObject();                                    // 0x503370
    virtual unsigned int GetClassID() { return WATER_CLASSID; }                          // 0x501e60
    virtual bool IsKindOf(unsigned int id) { return id == WATER_CLASSID || sObject::IsKindOf(id); }                     // 0x501e70
    virtual int Message(int msg, unsigned int p1, unsigned int p2);     // 0x5020d0
    virtual void Action(float dt);                              // 0x501ee0
    virtual bool Render(sCamera *cam, Transform3D *tr, bool);   // 0x503400
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool);      // 0x501860
    virtual float GetHeight(float x, float z);                  // 0x502800 (slot 17) wave height at a scene position (nearest vertex)

    void Reset();                                   // 0x5017a0
    void SetDefaults();                             // 0x501830
    void RenderReflection(sTexture *target, sCamera *cam);      // 0x502180
    void SetupShaders(sCamera *cam);                // 0x5022c0
    void RenderTile(sCamera *cam, int x, int z, float lod);    // 0x5026d0
    void ComputeHorizon(sCamera *cam);              // 0x502930
    void RenderHorizon(sCamera *cam);               // 0x503040
};

extern bool g_bUnderwater;          // 0x5feff4 camera below the surface

#endif
