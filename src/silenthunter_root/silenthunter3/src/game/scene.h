// scene.h -- the simulation front end (CGameSim: world/scene loader, units, crew figures,
// render loop) of the scene TU (name guessed; sh3.exe 0x4d68f0-0x4db64f) and its helper
// classes.  Layout from the code; names are guesses.  Part of sh3.exe (game library).  Scene units: 10 m.
#ifndef GAME_SCENE_H
#define GAME_SCENE_H

#include "scene_decls.h"         // first: IMessageNet.h through /I ../MessageNet/
#include "gameinfo.h"
#include "ConfigureMan.h"
#include "WaterObject.h"
#include "Terrain.h"
#include "SunHalo.h"
#include "Env.h"
#include "GameSim.h"          // CSceneLoader, CGameSim

// Engine loader callback handed to IEngLoader::SetEngineLoader (vtable 0x52d7dc).
class CSceneEngLoader : public IEngLoader
{
public:
    CSceneLoader *m_loader;                     // +0x04

    CSceneEngLoader(CSceneLoader *loader) { m_loader = loader; }

    virtual bool Load(char *file);              // 0x4d7780
    virtual void LoadQuiet(char *file);         // 0x4d77c0
};

// A loaded unit model in the scene's unit library (vtable 0x52d608, 0x2c bytes).
class CUnitModel : public sRefTarget
{
public:
    sRefTarget *m_model;                        // +0x28

    CUnitModel(sRuntimeInstance **list) : sRefTarget(list) { m_model = 0; }
    __declspec(noinline) virtual ~CUnitModel() { if (m_model) m_model->DeleteMe(); }   // 0x4d6910: in class and not inlined: sh3.exe has ??_GCUnitModel 0x4d68f0 in front of it at the head of the object (the in-class constructor is compiled there, ??_G on demand behind it, the destructor behind ??_G; cl-emission-order.md "An in-class __declspec(noinline) dtor"); fableL6
};

// A unit instance placed in the world (vtable 0x52d634, 0x34 bytes).
class CUnitInstance : public sRefTarget
{
public:
    CUnit      *m_unit;                         // +0x28  the mission unit (CMisUnitsConfig::OnUnitRemoved when it goes)
    sVirtual   *m_extra;                        // +0x2c
    CGameSim   *m_scene;                        // +0x30

    CUnitInstance(sRuntimeInstance **list, CUnit *unit, CGameSim *scene);  // 0x4d6930
    virtual ~CUnitInstance();                   // inline, below CGameSim
    virtual unsigned int GetClassID() { return 0x7c5c6cff; }
    virtual bool IsKindOf(unsigned int id) { return id == 0x7c5c6cff || sRefTarget::IsKindOf(id); }
};

// Scene node that hides its sibling chain while m_hideSiblings is set (vtable 0x52d700).
class CSiblingSwitch : public sObject
{
public:
    bool     m_hideSiblings;                    // +0xb4
    sObject *m_savedSibling;                    // +0xb8

    // Appends itself at the end of the children of `parent`.
    // The constructors of this header's three node classes are compiled inside scene.cpp, not at
    // the class (fableL10; sh3.exe's import order, re/docs/cl-emission-order.md): scene.cpp defines
    // them as inlines between its functions.  CSceneNode's body must stay visible to the other
    // users (Terrain.cpp's EditLocations 0x50a1d0 has it inlined): SCENE_BODY keeps it in class
    // for them and declares it only for scene.cpp (FITTED form; same line count as before).
#ifdef SCENE_CPP
#define SCENE_BODY(body) ;
#else
#define SCENE_BODY(body) body
#endif
    CSiblingSwitch(sObject *parent, bool hide);
    virtual void Action(float dt);              // 0x4d6da0
};

// Plain scene node (vtable 0x52d988) and sector node (vtable 0x52dde8).
class CSceneNode : public sObject
{
public:
    CSceneNode(sObject *parent) SCENE_BODY(: sObject(parent, 0, 0) {})   // scene.cpp: inline in front of CSceneLoader::LoadFile
};
// NOTE: Kernel.h's client view has no declared ~sSectorAlignedBox: the original ??_G
// (0x4dab80) calls ~sSector directly (see ENGINE_HEADERS.md, pass 4 and pass 5).
class CSceneSector : public sSectorAlignedBox
{
public:
    CSceneSector(sObject *parent, sRuntimeInstance **list);   // __forceinline, scene.cpp (behind CSceneLoader::Answer)
};


// CUnitInstance::~CUnitInstance() is an inline of scene.cpp, defined in front of CGameSim::~CGameSim:
// sh3.exe has ??_GCUnitInstance 0x4d7810 there (with ??_GCSkyController and ??_GCCrewFigure behind it), not behind
// the constructor 0x4d6930 (fableL6).
//
// (Line count of this header kept as it was during the comment pass: the ENG_ASSERT lines name
// typedefs by __LINE__.)
//

#endif
