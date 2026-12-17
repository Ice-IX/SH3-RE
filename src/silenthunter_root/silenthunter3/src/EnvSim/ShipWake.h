// ShipWake.h - the ship wake render controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\ShipWake.h").
#ifndef ENVSIM_SHIPWAKE_H
#define ENVSIM_SHIPWAKE_H
#include "EnvSim.h"
#include "../Sim/SimScene.h"   // CGameSim: the game root

#define SHIPWAKE_CLASSID        0x38437838
#define MSG_SHIFTORIGIN         0x4A342CBD  // p1: float[3], the offset subtracted from every position

struct ShipWakeVertexParams         // "LeftVertex" / "RightVertex", 0x10 bytes
{
    float   m_fU0;                  // +0x00  the texture U of the vertex (ShipWakeVertex u0, u1)
    float   m_fU1;                  // +0x04
    float   m_vStartPosition[2];    // +0x08 "StartPosition" (X, Z)
};

struct ShipWakeStartParams         // "StartParameters", 0x20 bytes
{
    ShipWakeVertexParams left;      // "LeftVertex"
    ShipWakeVertexParams right;     // "RightVertex"
};

struct ShipWakeKey { char m_szTexture[0x14]; };    // "LayerAnimation" element, "TextureName"

struct ShipWakeSpeed                // an element of the "Speed" list, 0x34 bytes
{
    float   m_fShipSpeed;           // +0x00 "ShipSpeed"
    float   m_unused_4[4];          // +0x04  no property loads it and nothing reads it (all modules checked)
    float   m_vLayerSpeed[4][2];    // +0x14 "Layer1TextureSpeed".."Layer4TextureSpeed"
};

struct ShipWakeVertex               // 0x20 bytes
{
    float   x, z, m_unused_8[2];    // m_unused_8: zeroed when a vertex pair is emitted, nothing reads it
    float   age, u0, u1, alpha;     // +0x10; u0/u1: the texture U range
};

// Builds a strip of quads behind the ship (MaxWakeQuads, a ring buffer of 2*MaxWakeQuads+2
// vertices) and draws it with up to four animated foam layers.
class ShipWake : public sRenderController
{
public:
    ShipWake(sRuntimeInstance **list, sRuntimeInstance *root);
    ShipWake(ShipWake &other);
    virtual ~ShipWake();
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render) { return true; }

    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) ShipWake(*this); }
    int     m_nQuads;               // +0x40  vertices in use
    int     m_nFirst;               // +0x44  first vertex of the ring buffer
    float   m_fTimer;               // +0x48  time since the last emitted pair
    ShipWakeVertex *m_pVertices;    // +0x4C  2*MaxWakeQuads+2
    sObject *m_pObject;             // +0x50  the wake mesh (a child of the root's scene)
    ShipWakeStartParams m_start;    // +0x54 "StartParameters"
    bool    m_bInit;                // +0x74
    void   *m_pLoaderRoot;          // +0x78  the game root's loader root (m_loader->root)
    char    m_szWakeTexture[0x20];  // +0x7C  "WakeTextureName"
    bool    m_bEmitting;                  // +0x9C
    float   m_fMinHeight;           // +0xA0  "MinHeight"
    float   m_fMaxHeight;           // +0xA4  "MaxHeight"
    float   m_unused_A8;            // +0xA8  0.25 (ctor), copied; nothing reads it (all modules checked)
    bool    m_bEmit;                  // +0xAC
    sRuntimeInstance *m_pRoot;      // +0xB0  the game root (class GAMEROOT_CLASSID)
    float   m_fOpacity;                  // +0xB4
    float   m_fFadeInSpeed;         // +0xB8  "FadeInSpeed"
    float   m_fFadeOutSpeed;        // +0xBC  "FadeOutSpeed"
    float   m_vPos[3];              // +0xC0
    float   m_vVel[3];               // +0xCC
    bool    m_bHasPos;              // +0xD8
    Transform3D m_tr;               // +0xDC
    bool    m_bStopped;                 // +0x110
    float   m_fMinOpacitySpeed;     // +0x114 "MinOpacitySpeed"
    float   m_fFullOpacitySpeed;    // +0x118 "FullOpacitySpeed"
    ShipWakeSpeed *m_pSpeeds;       // +0x11C "Speed"
    int     m_nSpeeds;              // +0x120
    float   m_fLayerTextureSize[4]; // +0x124 "Layer1TextureSize".."Layer4TextureSize"
    ShipWakeKey *m_pKeys;           // +0x134 "LayerAnimation"
    int     m_nKeys;                // +0x138
    sRefTarget **m_pKeyTextures;    // +0x13C one texture per key
    float   m_fLayerSpeed[4];       // +0x140 "Layer1Speed".."Layer4Speed"
    float   m_fLayerFrame[4];              // +0x150
    bool    m_bDisplayLayer[4];     // +0x160 "DisplayLayer1".."DisplayLayer4"
    sRefTarget *m_pWakeTexture;     // +0x164
    bool    m_bUseDummyForwardDirection;    // +0x168
    float   m_fTotalWakeTime;       // +0x16C "TotalWakeTime"
    int     m_nMaxWakeQuads;        // +0x170 "MaxWakeQuads"
    float   m_fFollowShipDistance;  // +0x174 "FollowShipDistance"
    float   m_fFollowShipV;         // +0x178 "FollowShipVTextureCoordinate"
    int     m_nFollow;                 // +0x17C
    bool    m_bRemove;                 // +0x180
};

class ShipWakeClass : public CRuntimeProps
{
public:
    ShipWakeClass();
    virtual unsigned int GetClassID() { return SHIPWAKE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) ShipWake(list, (sRuntimeInstance *)id0); }
};

#endif
