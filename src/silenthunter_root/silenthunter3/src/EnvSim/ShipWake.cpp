// ShipWake.cpp - EnvSim.act, __FILE__ .\ShipWake.cpp, 0x1000e890-0x10011019.  The runtime class is a CRuntimeProps (.bss 0x100202dc).  Action (0x1000f860, 0x1630
// bytes) builds and animates the wake mesh (reconstructed).
#include "ShipWake.h"
#include <string.h>
#include <math.h>
#include "ShipWakeRender.h"
#include "../FileManager/FileManager.h"
// The foam wake behind a ship: a strip of up to MaxWakeQuads quads.  While the ship moves (and its
// height is within MinHeight..MaxHeight) a new quad pair is emitted at the stern dummy, its two
// vertices starting at Left/RightVertex StartPosition and drifting outward; every vertex fades out
// over TotalWakeTime seconds and lies on the wave surface.  Four foam texture layers scroll at
// speeds interpolated in the "Speed" table by ship speed and cycle through LayerAnimation keys; the
// whole wake's opacity goes from 0 at MinOpacitySpeed to 1 at FullOpacitySpeed.  ShipWakeRender
// draws it.
// FUNCTION: ENVSIM 0x1000e890
ShipWakeClass::ShipWakeClass()
{
    ExportClass("ShipWake", "ShipWake Render Controller.", (RuntimeCategory)1001,
    new(__FILE__, __LINE__) CCopyProp("UseDummyForwardDirection", "bool", "If true the moving direction is the dummy Z axis, otherwise the moving direction is computed", (void *)offsetof(ShipWake, m_bUseDummyForwardDirection), 1, 
    new(__FILE__, __LINE__) CCopyProp("TotalWakeTime", "float", "The time is takes for newly generated foam to become fully transparent and dissapear", (void *)offsetof(ShipWake, m_fTotalWakeTime), 4, 
    new(__FILE__, __LINE__) CCopyProp("MaxWakeQuads", "int", "The total number of quads the ship wake is made of", (void *)offsetof(ShipWake, m_nMaxWakeQuads), 4, 
    new(__FILE__, __LINE__) CCopyProp("FollowShipDistance", "float", "The ship wake follows the ship while the generated vertices are above this distance on z axis from dummy", (void *)offsetof(ShipWake, m_fFollowShipDistance), 4, 
    new(__FILE__, __LINE__) CCopyProp("FollowShipVTextureCoordinate", "float", "V texture coordinate where ship wake vertices are out of the ship range ", (void *)offsetof(ShipWake, m_fFollowShipV), 4, 
    new(__FILE__, __LINE__) CGroupProp("StartParameters", "The parameters used when generating a new quad", 0,
    new(__FILE__, __LINE__) CGroupProp("LeftVertex", "The left vertex(viewed form above) params", 0,


    new(__FILE__, __LINE__) CCopyProp("StartPosition", "struct{float X;float Z;}", "Initial relative position", (void *)offsetof(ShipWake, m_start.left.m_vStartPosition), 8, 0), 

    new(__FILE__, __LINE__) CGroupProp("RightVertex", "The right vertex(viewed form above) params", 0,


    new(__FILE__, __LINE__) CCopyProp("StartPosition", "struct{float X;float Z;}", "Initial relative position", (void *)offsetof(ShipWake, m_start.right.m_vStartPosition), 8, 0), 0)), 


    new(__FILE__, __LINE__) CListProp("Speed", "", (void *)offsetof(ShipWake, m_pSpeeds), (void *)offsetof(ShipWake, m_nSpeeds), sizeof(ShipWakeSpeed),
    new(__FILE__, __LINE__) CGroupProp("Speed", "VertexSpeed", 0,
    new(__FILE__, __LINE__) CCopyProp("ShipSpeed", "float?=0", "", (void *)offsetof(ShipWakeSpeed, m_fShipSpeed), 4, 

    new(__FILE__, __LINE__) CCopyProp("Layer1TextureSpeed", "struct{float X;float Z;}", "", (void *)offsetof(ShipWakeSpeed, m_vLayerSpeed[0]), 8, 
    new(__FILE__, __LINE__) CCopyProp("Layer2TextureSpeed", "struct{float X;float Z;}", "", (void *)offsetof(ShipWakeSpeed, m_vLayerSpeed[1]), 8, 
    new(__FILE__, __LINE__) CCopyProp("Layer3TextureSpeed", "struct{float X;float Z;}", "", (void *)offsetof(ShipWakeSpeed, m_vLayerSpeed[2]), 8, 
    new(__FILE__, __LINE__) CCopyProp("Layer4TextureSpeed", "struct{float X;float Z;}", "", (void *)offsetof(ShipWakeSpeed, m_vLayerSpeed[3]), 8, 0))))), 0), 


    new(__FILE__, __LINE__) CStrProp("WakeTextureName", "The texture used for boat wake shape", (void *)offsetof(ShipWake, m_szWakeTexture), 0x20, 
    new(__FILE__, __LINE__) CCopyProp("Layer1TextureSize", "float", "The distance in meters covered by the layer 1 foam texture", (void *)offsetof(ShipWake, m_fLayerTextureSize), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer2TextureSize", "float", "The distance in meters covered by the layer 2 foam texture", (void *)offsetof(ShipWake, m_fLayerTextureSize[1]), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer3TextureSize", "float", "The distance in meters covered by the layer 3 foam texture", (void *)offsetof(ShipWake, m_fLayerTextureSize[2]), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer4TextureSize", "float", "The distance in meters covered by the layer 4 foam texture", (void *)offsetof(ShipWake, m_fLayerTextureSize[3]), 4, 
    new(__FILE__, __LINE__) CGroupProp("Height", "", 0,
    new(__FILE__, __LINE__) CCopyProp("MinHeight", "float", "If the object Y is under this minimum height the wake is not generated", (void *)offsetof(ShipWake, m_fMinHeight), 4, 
    new(__FILE__, __LINE__) CCopyProp("MaxHeight", "float", "If the object Y is under this minimum height the wake is not generated", (void *)offsetof(ShipWake, m_fMaxHeight), 4, 
    new(__FILE__, __LINE__) CCopyProp("FadeInSpeed", "float", "Wake trasparency goes from 0 to 1 with this speed when the wake starts showing", (void *)offsetof(ShipWake, m_fFadeInSpeed), 4, 
    new(__FILE__, __LINE__) CCopyProp("FadeOutSpeed", "float", "", (void *)offsetof(ShipWake, m_fFadeOutSpeed), 4, 0)))), 

    new(__FILE__, __LINE__) CGroupProp("GlobalTransparency", "The transparency of foam depending on ship speed", 0,
    new(__FILE__, __LINE__) CCopyProp("MinOpacitySpeed", "float", "Under this speed the foam is not visible (opacity is 0)", (void *)offsetof(ShipWake, m_fMinOpacitySpeed), 4, 
    new(__FILE__, __LINE__) CCopyProp("FullOpacitySpeed", "float", "Over this speed the foam has full opacity", (void *)offsetof(ShipWake, m_fFullOpacitySpeed), 4, 0)), 

    new(__FILE__, __LINE__) CListProp("LayerAnimation", "Texture keys", (void *)offsetof(ShipWake, m_pKeys), (void *)offsetof(ShipWake, m_nKeys), sizeof(ShipWakeKey),
    new(__FILE__, __LINE__) CStrProp("TextureName", "Texture key", (void *)offsetof(ShipWakeKey, m_szTexture), 0x14, 0), 

    new(__FILE__, __LINE__) CCopyProp("Layer1Speed", "float", "Number of texture keys per second", (void *)offsetof(ShipWake, m_fLayerSpeed), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer2Speed", "float", "Number of texture keys per second", (void *)offsetof(ShipWake, m_fLayerSpeed[1]), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer3Speed", "float", "Number of texture keys per second", (void *)offsetof(ShipWake, m_fLayerSpeed[2]), 4, 
    new(__FILE__, __LINE__) CCopyProp("Layer4Speed", "float", "Number of texture keys per second", (void *)offsetof(ShipWake, m_fLayerSpeed[3]), 4, 

    new(__FILE__, __LINE__) CCopyProp("DisplayLayer1", "bool", "Hide one layer(for debug)", (void *)offsetof(ShipWake, m_bDisplayLayer), 1, 
    new(__FILE__, __LINE__) CCopyProp("DisplayLayer2", "bool", "Hide one layer(for debug)", (void *)offsetof(ShipWake, m_bDisplayLayer[1]), 1, 
    new(__FILE__, __LINE__) CCopyProp("DisplayLayer3", "bool", "Hide one layer(for debug)", (void *)offsetof(ShipWake, m_bDisplayLayer[2]), 1, 
    new(__FILE__, __LINE__) CCopyProp("DisplayLayer4", "bool", "Hide one layer(for debug)", (void *)offsetof(ShipWake, m_bDisplayLayer[3]), 1, 0))))))))))))))))))))))));
}
ENG_ASSERT_OFFSET(ShipWake, m_start.left.m_vStartPosition, 0x5c);
ENG_ASSERT_OFFSET(ShipWake, m_start.right.m_vStartPosition, 0x6c);
ENG_ASSERT_SIZE(ShipWakeSpeed, 0x34);
ENG_ASSERT_OFFSET(ShipWakeSpeed, m_fShipSpeed, 0x0);
ENG_ASSERT_OFFSET(ShipWakeSpeed, m_vLayerSpeed, 0x14);
ENG_ASSERT_SIZE(ShipWakeKey, 0x14);
ENG_ASSERT_OFFSET(ShipWakeKey, m_szTexture, 0x0);
ENG_ASSERT_OFFSET(ShipWake, m_fMinHeight, 0xa0);
ENG_ASSERT_OFFSET(ShipWake, m_fMaxHeight, 0xa4);
ENG_ASSERT_OFFSET(ShipWake, m_fFadeInSpeed, 0xb8);
ENG_ASSERT_OFFSET(ShipWake, m_fFadeOutSpeed, 0xbc);
ENG_ASSERT_OFFSET(ShipWake, m_fMinOpacitySpeed, 0x114);
ENG_ASSERT_OFFSET(ShipWake, m_fFullOpacitySpeed, 0x118);
ENG_ASSERT_OFFSET(ShipWake, m_bUseDummyForwardDirection, 0x168);
ENG_ASSERT_OFFSET(ShipWake, m_fTotalWakeTime, 0x16c);
ENG_ASSERT_OFFSET(ShipWake, m_nMaxWakeQuads, 0x170);
ENG_ASSERT_OFFSET(ShipWake, m_fFollowShipDistance, 0x174);
ENG_ASSERT_OFFSET(ShipWake, m_fFollowShipV, 0x178);
ENG_ASSERT_OFFSET(ShipWake, m_pSpeeds, 0x11c);
ENG_ASSERT_OFFSET(ShipWake, m_nSpeeds, 0x120);
ENG_ASSERT_OFFSET(ShipWake, m_szWakeTexture, 0x7c);
ENG_ASSERT_OFFSET(ShipWake, m_fLayerTextureSize, 0x124);
ENG_ASSERT_OFFSET(ShipWake, m_pKeys, 0x134);
ENG_ASSERT_OFFSET(ShipWake, m_nKeys, 0x138);
ENG_ASSERT_OFFSET(ShipWake, m_fLayerSpeed, 0x140);
ENG_ASSERT_OFFSET(ShipWake, m_bDisplayLayer, 0x160);
ShipWakeClass g_ShipWakeClass;

// FUNCTION: ENVSIM 0x1000f310
ShipWake::ShipWake(sRuntimeInstance **list, sRuntimeInstance *root) : sRenderController(list)
{
    m_bInit = false;
    m_fTotalWakeTime = 30.0f;
    m_nMaxWakeQuads = 20;
    m_fFollowShipDistance = -2.0f;
    m_fFollowShipV = 0.25f;
    m_pVertices = 0;
    m_pObject = 0;
    m_start.left.m_fU0 = 0;
    m_start.left.m_fU1 = 0;
    m_start.left.m_vStartPosition[0] = 0;
    m_start.left.m_vStartPosition[1] = 0;
    m_start.right.m_fU0 = 1.0f;
    m_start.right.m_fU1 = 1.0f;
    m_start.right.m_vStartPosition[0] = 1.0f;
    m_start.right.m_vStartPosition[1] = 0;
    if (root && root->GetClassID() == GAMEROOT_CLASSID) {
        m_pRoot = root;
        m_pLoaderRoot = ((CGameSim *)root)->m_loader->root;
    } else {
        m_pLoaderRoot = 0;
        m_pRoot = 0;
    }
    m_fFadeInSpeed = 0.1f;
    m_fFadeOutSpeed = 0.1f;
    m_fLayerTextureSize[0] = 10.0f;
    m_fLayerTextureSize[1] = 10.0f;
    m_fLayerTextureSize[2] = 10.0f;
    m_fLayerTextureSize[3] = 10.0f;
    m_szWakeTexture[0] = 0;
    m_bEmitting = false;
    m_fMinHeight = 0;
    m_fMaxHeight = 0.3f;
    m_unused_A8 = 0.25f;
    m_bEmit = false;
    m_fOpacity = 0;
    m_bHasPos = false;
    m_fMinOpacitySpeed = 0.25f;
    m_fFullOpacitySpeed = 0.5f;
    m_pSpeeds = 0;
    m_nSpeeds = 0;
    m_pKeys = 0;
    m_nKeys = 0;
    m_pKeyTextures = 0;
    m_pWakeTexture = 0;
    for (int i = 0; i < 4; i++) {
        m_fLayerSpeed[i] = 1.0f;
        m_bDisplayLayer[i] = true;
    }
    m_bRemove = false;
    m_bStopped = false;
    m_nFollow = 0;
    m_bUseDummyForwardDirection = true;
}

// FUNCTION: ENVSIM 0x1000f4a0
unsigned int ShipWake::GetClassID() { return SHIPWAKE_CLASSID; }

// FUNCTION: ENVSIM 0x1000f4b0
bool ShipWake::IsKindOf(unsigned int classID) { return classID == SHIPWAKE_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x1000f4e0
ShipWake::ShipWake(ShipWake &other) : sRenderController(other)
{
    m_bInit = false;
    m_fTotalWakeTime = other.m_fTotalWakeTime;
    m_nMaxWakeQuads = other.m_nMaxWakeQuads;
    m_fFollowShipDistance = other.m_fFollowShipDistance;
    m_fFollowShipV = other.m_fFollowShipV;
    m_pVertices = 0;
    m_pObject = 0;
    m_start = other.m_start;
    m_pLoaderRoot = other.m_pLoaderRoot;
    strcpy(m_szWakeTexture, other.m_szWakeTexture);
    m_bEmitting = other.m_bEmitting;
    m_fMinHeight = other.m_fMinHeight;
    m_fMaxHeight = other.m_fMaxHeight;
    m_unused_A8 = other.m_unused_A8;
    m_bEmit = other.m_bEmit;
    m_pRoot = other.m_pRoot;
    m_fOpacity = other.m_fOpacity;
    m_fFadeInSpeed = other.m_fFadeInSpeed;
    m_fFadeOutSpeed = other.m_fFadeOutSpeed;
    m_bHasPos = false;
    m_fMinOpacitySpeed = other.m_fMinOpacitySpeed;
    m_fFullOpacitySpeed = other.m_fFullOpacitySpeed;
    m_nSpeeds = other.m_nSpeeds;
    if (other.m_pSpeeds) {
        m_pSpeeds = new(__FILE__, __LINE__) ShipWakeSpeed[m_nSpeeds];
        memcpy(m_pSpeeds, other.m_pSpeeds, m_nSpeeds * sizeof(ShipWakeSpeed));
    } else
        m_pSpeeds = 0;
    m_fLayerTextureSize[0] = other.m_fLayerTextureSize[0];
    m_fLayerTextureSize[1] = other.m_fLayerTextureSize[1];
    m_fLayerTextureSize[2] = other.m_fLayerTextureSize[2];
    m_fLayerTextureSize[3] = other.m_fLayerTextureSize[3];
    m_nKeys = other.m_nKeys;
    if (m_nKeys) {
        m_pKeys = new(__FILE__, __LINE__) ShipWakeKey[m_nKeys];
        memcpy(m_pKeys, other.m_pKeys, m_nKeys * sizeof(ShipWakeKey));
    } else
        m_pKeys = 0;
    m_pKeyTextures = 0;
    m_pWakeTexture = 0;
    for (int i = 0; i < 4; i++) {
        m_fLayerSpeed[i] = other.m_fLayerSpeed[i];
        m_bDisplayLayer[i] = other.m_bDisplayLayer[i];
    }
    m_bUseDummyForwardDirection = other.m_bUseDummyForwardDirection;
    m_bRemove = other.m_bRemove;
    m_bStopped = other.m_bStopped;
    m_nFollow = other.m_nFollow;
}

// FUNCTION: ENVSIM 0x1000f790
ShipWake::~ShipWake()
{
    if (m_pVertices)
        EngFree(m_pVertices);
    if (m_pObject)
        ((CGameSim *)m_pRoot)->m_water.RemoveChild(m_pObject, false, true);
    if (m_pSpeeds)
        EngFree(m_pSpeeds);
    if (m_pKeys)
        EngFree(m_pKeys);
    if (m_pKeyTextures) {
        for (int i = 0; i < m_nKeys; i++) {
            if (m_pKeyTextures[i])
                m_pKeyTextures[i]->DeleteMe();
        }
        EngFree(m_pKeyTextures);
    }
    if (m_pWakeTexture)
        m_pWakeTexture->DeleteMe();
}

// FUNCTION: ENVSIM 0x1000f850
sRuntimeClass *ShipWake::GetRuntimeClass() { return &g_ShipWakeClass; }

// FUNCTION: ENVSIM 0x1000f860
void ShipWake::Action(float dt)
{
    if (!m_bInit) {
        // first frame: load the textures, create the wake mesh under the root's scene
        if (m_nKeys <= 0) {
            Stop();
            return;
        }
        if (!m_pRoot) {
            Stop();
            return;
        }
        char path[0x80];
        strcpy(path, "data/Misc/");
        strcat(path, m_szWakeTexture);
        sTexture *wakeTex = LoadTgaTexture(path, 0x28, 6, m_szWakeTexture);
        m_pKeyTextures = (sRefTarget **)EngAlloc(m_nKeys * sizeof(sRefTarget *), __FILE__, __LINE__);
        for (int i = 0; i < m_nKeys; i++) {
            strcpy(path, "data/Misc/");
            strcat(path, m_pKeys[i].m_szTexture);
            m_pKeyTextures[i] = LoadTgaTexture(path, 8, 6, m_pKeys[i].m_szTexture);
            if (m_pKeyTextures[i])
                m_pKeyTextures[i]->refcount++;
        }
        m_pObject = new(__FILE__, __LINE__) sObject(&((CGameSim *)m_pRoot)->m_water, new(__FILE__, __LINE__) sGeometry(0), 0);
        ShipWakeRender *render =
            new(__FILE__, __LINE__) ShipWakeRender((sRuntimeInstance **)&m_pObject->renderControllers, m_pRoot);
        render->Assign(m_pObject, 0, 0);
        render->Reset();
        render->m_fScale[0] = m_fLayerTextureSize[0];
        render->m_fScale[1] = m_fLayerTextureSize[1];
        render->m_fScale[2] = m_fLayerTextureSize[2];
        render->m_fScale[3] = m_fLayerTextureSize[3];
        if (!m_bDisplayLayer[0] || !m_bDisplayLayer[1] || !m_bDisplayLayer[2] || !m_bDisplayLayer[3]) {
            // a transparent texture for the hidden layers
            char *data = (char *)EngAlloc(16, __FILE__, __LINE__);
            memset(data, 0, 16);
            m_pWakeTexture = Tex.AddTexture("TransparentShipWake", data, (MatFlag)0x10C, (TexFormat)9, 2, 2,
                                            (DataFormat)0, (TexType)0, 1, true);
            m_pWakeTexture->refcount++;
            EngFree(data);
            ((sTexture *)m_pWakeTexture)->pixels = 0;
        } else
            m_pWakeTexture = 0;
        sGeometry *g = m_pObject->geometry;
        g->_unk_0xa5 |= 4;
        g->numVertices = 2 * m_nMaxWakeQuads + 2;
        g->numFaces = 2 * m_nMaxWakeQuads;
        g->vertices = (float (*)[3])EngAlloc(g->numVertices * 12, __FILE__, __LINE__);
        g->faceIndices = (int (*)[3])EngAlloc(g->numFaces * 12, __FILE__, __LINE__);
        g->vertexColors = EngAlloc(g->numVertices * 4, __FILE__, __LINE__);
        g->numMaterials = 1;
        g->faceFlags = (unsigned char *)EngAlloc(g->numFaces, __FILE__, __LINE__);
        memset(g->faceFlags, 0, g->numFaces);
        g->materials = (sMaterial **)EngAlloc(sizeof(sMaterial *), __FILE__, __LINE__);
        g->materials[0] = new(__FILE__, __LINE__) sMaterial(0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0);
        g->materials[0]->refcount++;
        g->materials[0]->transparent = false;
        g->materials[0]->alphaTest = true;
        g->materials[0]->textures[2] = wakeTex;
        if (wakeTex)
            wakeTex->refcount++;
        g->materials[0]->SetTexEnvFunction(2, (RGBAFunc)6, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2,
                                           (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0,
                                           (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        g->materials[0]->textures[3] = *(sTexture **)&Tex;     // the void texture
        (*(sTexture **)&Tex)->refcount++;
        g->materials[0]->SetTexEnvFunction(3, (RGBAFunc)6, (RGBASource)1, (RGBASource)3, (RGBASource)1, (RGBAOp)2,
                                           (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)2,
                                           (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        g->materials[0]->textures[0] = 0;
        g->materials[0]->SetTexEnvFunction(0, (RGBAFunc)6, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2,
                                           (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)6, (RGBASource)0,
                                           (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        g->materials[0]->textures[1] = 0;
        g->materials[0]->SetTexEnvFunction(1, (RGBAFunc)6, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2,
                                           (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)9, (RGBASource)0,
                                           (RGBASource)3, (RGBASource)0, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        g->texCoords = EngAlloc(g->numVertices * 8, __FILE__, __LINE__);
        g->tcIndex[0] = (unsigned short *)EngAlloc(g->numFaces * 6, __FILE__, __LINE__);
        memset(g->tcIndex[0], 0, g->numFaces * 6);
        for (int v = 0; v < g->numVertices; v++) {
            g->vertices[v][0] = v * 0.01f;
            g->vertices[v][1] = 0;
            g->vertices[v][2] = 0;
            ((unsigned int *)g->vertexColors)[v] = 0xFFFFFFFF;
            ((float (*)[2])g->texCoords)[v][0] = 0;
            ((float (*)[2])g->texCoords)[v][1] = 0;
        }
        for (int f = 0; f < g->numFaces; f++) {
            int b = f & ~1;
            short (*idx)[3] = (short (*)[3])g->tcIndex[0];
            g->faceIndices[f][0] = b;
            idx[f][0] = (short)b;
            if (!(f & 1)) {
                g->faceIndices[f][1] = b + 2;
                idx[f][1] = (short)g->faceIndices[f][1];
                g->faceIndices[f][2] = b + 3;
            } else {
                g->faceIndices[f][1] = b + 3;
                idx[f][1] = (short)g->faceIndices[f][1];
                g->faceIndices[f][2] = b + 1;
            }
            idx[f][2] = (short)g->faceIndices[f][2];
        }
        g->center[0] = 0;
        g->center[1] = 0;
        g->center[2] = 0;
        g->radius = 0;
        g->CreateDrawList(true, false, true, false);
        m_nQuads = 0;
        m_pVertices = (ShipWakeVertex *)EngAlloc((m_nMaxWakeQuads + 1) * 0x40, __FILE__, __LINE__);
        m_nFirst = 0;
        m_fTimer = 0;
        m_fLayerFrame[0] = 0;
        m_fLayerFrame[1] = 0;
        m_fLayerFrame[2] = 0;
        m_fLayerFrame[3] = 0;
        m_bInit = true;
    }
    sObject *obj = (sObject *)target;
    if (!(dt > 0))      // P4b: a NaN dt returns too, as the original
        return;
    // the ship's velocity, smoothed
    Transform3D *world;
    if (!m_bHasPos) {
        m_vVel[0] = 0;
        m_vVel[1] = 0;
        m_vVel[2] = 0;
        m_vPos[0] = obj->world.t[0];
        m_vPos[1] = obj->world.t[1];
        m_vPos[2] = obj->world.t[2];
        m_bHasPos = true;
        world = &obj->world;
        m_tr = obj->world;
    } else {
        world = &obj->world;
        float v[3];
        float kv = 1.0f / dt; float k = kv;      // P4b fix: 1/dt rounded to float (the original multiplies by the stored k; 53-bit)
        v[0] = (obj->world.t[0] - m_vPos[0]) * k;
        v[1] = (obj->world.t[1] - m_vPos[1]) * k;
        v[2] = k * (obj->world.t[2] - m_vPos[2]);
        m_vVel[0] = (v[0] - m_vVel[0]) * 0.05f + m_vVel[0];
        m_vVel[1] = (v[1] - m_vVel[1]) * 0.05f + m_vVel[1];
        m_vVel[2] = (v[2] - m_vVel[2]) * 0.05f + m_vVel[2];
        m_vPos[0] = obj->world.t[0];
        m_vPos[1] = obj->world.t[1];
        m_vPos[2] = obj->world.t[2];
        VectorInverseRotate(v, world->m, v);
        if (!(v[2] <= 0) && !m_pRoot->Message(12, 0, 0)) {     // P4b: NaN tests as in the original (here and below)
            if (!m_bStopped)
                m_tr = *world;
        } else {
            m_bStopped = true;
            m_fOpacity = 0;
            m_vVel[0] = 0;
            m_vVel[1] = 0;
            m_vVel[2] = 0;
        }
    }
    float lv[3];
    VectorInverseRotate(lv, world->m, m_vVel);
    float speed = 0;
    if (lv[2] > 0)
        speed = lv[2];
    float alpha = (speed - m_fMinOpacitySpeed) / (m_fFullOpacitySpeed - m_fMinOpacitySpeed);
    if (!(alpha < 1.0f))
        alpha = 1.0f;
    else if (!(alpha > 0))     // P4b: the original's form (no NaN reaches it)
        alpha = 0;
    if (m_bStopped || !(obj->world.t[1] + m_fMinHeight <= 0) || !(obj->world.t[1] + m_fMaxHeight >= 0) || !(speed > m_fMinOpacitySpeed)) {
        m_bEmitting = false;
        m_nFollow = 0;
    } else if (!m_bEmitting) {
        m_bEmitting = true;
        m_bEmit = true;
        if (m_fOpacity <= 0)
            m_fTimer = m_fTotalWakeTime / m_nMaxWakeQuads - dt;
    }
    if (speed > m_fMinOpacitySpeed && !m_bEmitting) {
        m_bStopped = false;
        m_tr = *world;
    }
    sGeometry *g = m_pObject->geometry;
    // the wake's frame: behind the ship, along its course
    float dir[3], up[3];
    if (!m_bUseDummyForwardDirection) {
        dir[0] = m_vVel[0];
        dir[1] = m_vVel[1];
        dir[2] = m_vVel[2];
    } else {
        m_tr.GetColumn(dir, 2);
        dir[1] = 0;
    }
    up[0] = 0;
    up[1] = 1.0f;
    up[2] = 0;
    Transform3D frame;
    frame.Init(true, true);
    GetMatrix(frame.m, dir, up, (GetMatrixMode)5);
    float interval;
    frame.t[0] = m_tr.t[0];
    m_fTimer += dt;
    frame.t[2] = m_tr.t[2];
    interval = m_fTotalWakeTime / m_nMaxWakeQuads;
    if (m_fTimer >= interval) {
        m_fTimer -= interval;
        if (m_bEmit) {
            // a new pair of vertices at the stern
            if ((m_nFirst -= 2) < 0)
                m_nFirst += 2 * m_nMaxWakeQuads + 2;
            ShipWakeVertex *v = &m_pVertices[m_nFirst];
            v[0].u0 = m_start.left.m_fU0;
            v[0].u1 = m_start.left.m_fU1;
            v[0].age = 0;
            v[0].alpha = alpha * m_fOpacity;
            float x = m_start.left.m_vStartPosition[0], z = m_start.left.m_vStartPosition[1];
            v[0].x = frame.m[0][1] * 0.0f + frame.m[0][0] * x + frame.m[0][2] * z + frame.t[0];
            v[0].z = frame.m[2][1] * 0.0f + frame.m[2][0] * x + frame.m[2][2] * z + frame.t[2];
            v[0].m_unused_8[0] = 0;
            v[0].m_unused_8[1] = 0;
            m_nQuads++;
            v[1].u0 = m_start.right.m_fU0;
            v[1].u1 = m_start.right.m_fU1;
            v[1].age = 0;
            v[1].alpha = alpha * m_fOpacity;
            x = m_start.right.m_vStartPosition[0];
            z = m_start.right.m_vStartPosition[1];
            v[1].x = frame.m[0][1] * 0.0f + frame.m[0][0] * x + frame.m[0][2] * z + frame.t[0];
            v[1].z = frame.m[2][1] * 0.0f + frame.m[2][0] * x + frame.m[2][2] * z + frame.t[2];
            v[1].m_unused_8[0] = 0;
            v[1].m_unused_8[1] = 0;
            if (++m_nQuads >= 2 * m_nMaxWakeQuads + 2)
                m_nQuads = 2 * m_nMaxWakeQuads + 2;
            if ((m_nFollow += 2) > m_nQuads)
                m_nFollow = m_nQuads;
            if (m_fOpacity <= 0 && !m_bEmitting)
                m_bEmit = false;
        }
    }
    // fade in while emitting, out otherwise
    if (m_bEmitting) {
        m_fOpacity += dt * m_fFadeInSpeed;
        if (m_fOpacity > 1.0f)
            m_fOpacity = 1.0f;
    } else {
        m_fOpacity -= dt * m_fFadeOutSpeed;
        if (m_fOpacity < 0)
            m_fOpacity = 0;
    }
    int n = 2 * m_nMaxWakeQuads + 2;
    for (int i = 0; i < m_nQuads; i++)
        m_pVertices[(m_nFirst + i) % (2 * m_nMaxWakeQuads + 2)].age += dt;
    if (m_nQuads > 2 && m_pVertices[(m_nFirst + m_nQuads - 2) % (2 * m_nMaxWakeQuads + 2)].age >= m_fTotalWakeTime)
        m_nQuads -= 2;
    if (m_nQuads < 3) {
        m_pObject->visible = false;
        if (m_bRemove)
            ((sObject *)target)->parent->RemoveChild((sObject *)target, true, true);
        return;
    }
    // the layers' texture animation
    ShipWakeRender *render = (ShipWakeRender *)m_pObject->renderControllers;
    for (int l = 0; l < 4; l++) {
        int a = (int)floor(m_fLayerFrame[l]);
        m_fLayerFrame[l] += dt * m_fLayerSpeed[l];
        int b = (int)floor(m_fLayerFrame[l]);
        if (a < b) {
            if (b >= m_nKeys) {
                m_fLayerFrame[l] -= (float)(b / m_nKeys * m_nKeys);
                b %= m_nKeys;
            }
            if (render->m_pTexture[l])
                render->m_pTexture[l]->DeleteMe();
            if (!m_bDisplayLayer[l]) {
                render->m_pTexture[l] = (sObject *)m_pWakeTexture;
                if (m_pWakeTexture)
                    m_pWakeTexture->refcount++;
            } else {
                render->m_pTexture[l] = (sObject *)m_pKeyTextures[b];
                if (m_pKeyTextures[b])
                    m_pKeyTextures[b]->refcount++;
            }
        }
    }
    // the vertices: texture coordinates, follow the ship near the stern, lie on the waves
    float minX = 0, maxX = 0, minZ = 0, maxZ = 0;
    for (int i = 0; i < m_nQuads; i++) {
        int idx = (m_nFirst + i) % (2 * m_nMaxWakeQuads + 2);
        ShipWakeVertex *v = &m_pVertices[idx];
        if (i == 0) {
            minX = v->x;
            maxX = v->x;
            minZ = v->z;
            maxZ = v->z;
        } else {
            if (!(minX < v->x))         // P4b: the original's tests (a NaN coordinate is taken)
                minX = v->x;
            if (!(maxX > v->x))
                maxX = v->x;
            if (!(minZ < v->z))
                minZ = v->z;
            if (!(maxZ > v->z))
                maxZ = v->z;
        }
        ((float (*)[2])g->texCoords)[i][0] = (v->u1 - v->u0) * (v->age / m_fTotalWakeTime) + v->u0;
        ((float (*)[2])g->texCoords)[i][1] = m_pVertices[idx].age / m_fTotalWakeTime;
        float x = m_pVertices[idx].x;
        float z = m_pVertices[idx].z;
        if (i < m_nFollow) {
            float p[3];
            p[0] = x;
            p[1] = 0;
            p[2] = z;
            VectorInverseTransform(p, frame, p);
            if (!(p[2] >= m_fFollowShipDistance) || !(speed > 0))     // P4b: NaNs stop the follow, as in the original
                m_nFollow = i;
            else {
                ShipWakeVertexParams &sp = idx % 2 ? m_start.right : m_start.left;
                float sx = sp.m_vStartPosition[0];
                float ta = m_pVertices[idx].age / m_fTotalWakeTime; float sz = (m_fFollowShipDistance - sp.m_vStartPosition[1]) * (ta / m_fFollowShipV) + sp.m_vStartPosition[1];   // P4b fix: age / TotalWakeTime first, as the original
                p[0] = sx; p[2] = sz;       // P4b fix: the original transforms the vector p = (sx, p[1], sz) in memory (sx, sz float-rounded)
                float *q = p;      // P4b: read back from memory (rounded), as the original's transform does
                x = frame.m[0][2] * q[2] + frame.m[0][0] * q[0] + q[1] * frame.m[0][1] + frame.t[0];     // P4b fix: the original's sum orders
                z = q[1] * frame.m[2][1] + frame.m[2][0] * q[0]; z = z + frame.m[2][2] * q[2] + frame.t[2];
                m_pVertices[idx].x = x;
                m_pVertices[idx].z = z;
            }
        }
        // the water height under the vertex (the root's 65x65 wave grid)
        CGameSim *root = (CGameSim *)m_pRoot;
        float sx = 1.0f / (root->m_water.m_sea.m_heightScale * 3.0f);    // P4b: sx first, then sz (the original's order)
        float sz = 1.0f / (root->m_water.m_sea.m_scaleZ * 3.0f); float fx = sx * x + 0.5f;
        fx = (fx - (float)floor(fx)) * 64.0f;
        float fz = sz * z + 0.5f;
        fz = (fz - (float)floor(fz)) * 64.0f;
        int ix = (int)fx;
        fx -= ix;
        int iz = (int)fz;
        fz -= iz;
        float (*grid)[3] = root->m_water.geometry->vertices;
        float *h0 = grid[iz * 65 + ix];
        float *h1 = grid[iz * 65 + ix + 65];
        g->vertices[i][1] = (((1.0f - fx) * h1[1] + fx * h1[4]) * fz +
                             (1.0f - fz) * ((1.0f - fx) * h0[1] + fx * h0[4])) * root->m_water.m_sea.m_scaleY;
        g->vertices[i][0] = x;
        g->vertices[i][2] = z;
        ((unsigned int *)g->vertexColors)[i] = (int)(v->alpha * 255.0f) << 24 | 0xFFFFFF;
    }
    g->center[1] = 0;
    g->center[0] = (maxX + minX) * 0.5f;
    g->center[2] = (maxZ + minZ) * 0.5f;
    g->radius = (float)sqrt((maxZ - minZ) * (maxZ - minZ) + (maxX - minX) * (maxX - minX)) * 0.5f;
    g->UpdateDrawList(0, 0xFFFFFFFF, true);
    g->SetDrawListRange(0, 0, m_nQuads - 2);
    m_pObject->visible = true;
    // the layers' scrolling speed, interpolated in the Speed table
    int lo = -1, hi = -1;
    float t;
    if (m_nSpeeds != 1 && m_nSpeeds - 1 > -1) {
        for (int j = 0; j < m_nSpeeds - 1; j++) {
            if (!(m_pSpeeds[j].m_fShipSpeed < speed))     // P4b: the original's test (a NaN speed stops the walk)
                break;
            lo = j;
            hi = j + 1;
        }
        if (lo > -1) {
            t = (speed - m_pSpeeds[lo].m_fShipSpeed) / (m_pSpeeds[hi].m_fShipSpeed - m_pSpeeds[lo].m_fShipSpeed);
            goto have_t;
        }
    }
    t = 0;
have_t:
    if (!m_bUseDummyForwardDirection) {
        dir[0] = m_vVel[0];
        dir[1] = m_vVel[1];
        dir[2] = m_vVel[2];
    } else {
        m_tr.GetColumn(dir, 2);
        dir[1] = 0;
    }
    up[0] = 0;
    up[1] = 1.0f;
    up[2] = 0;
    float m[3][3];
    GetMatrix(m, dir, up, (GetMatrixMode)5);
    for (int l = 0; l < 4; l++) {
        float su = 0, sv = 0;
        if (lo > -1) {
            su = (m_pSpeeds[hi].m_vLayerSpeed[l][0] - m_pSpeeds[lo].m_vLayerSpeed[l][0]) * t + m_pSpeeds[lo].m_vLayerSpeed[l][0];
            sv = (m_pSpeeds[hi].m_vLayerSpeed[l][1] - m_pSpeeds[lo].m_vLayerSpeed[l][1]) * t + m_pSpeeds[lo].m_vLayerSpeed[l][1];
        }
        render->m_vSpeed[l][0] = m[0][1] * 0.0f + m[0][0] * su + m[0][2] * sv;
        render->m_vSpeed[l][1] = m[2][1] * 0.0f + m[2][0] * su + m[2][2] * sv;
    }
}

// FUNCTION: ENVSIM 0x10010eb0
int ShipWake::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == MSG_SHIFTORIGIN && m_bInit) {
        float *v = (float *)p2;
        if (m_bHasPos) {
            m_vPos[0] -= v[0];
            m_vPos[1] -= v[1];
            m_vPos[2] -= v[2];
            m_tr.t[0] -= v[0];
            m_tr.t[1] -= v[1];
            m_tr.t[2] -= v[2];
        }
        for (int i = 0; i < m_nQuads; i++) {
            int k = (m_nFirst + i) % (m_nMaxWakeQuads * 2 + 2);
            m_pVertices[k].x -= v[0];
            m_pVertices[k].z -= v[2];
        }
        return 0;
    }
    return sRenderController::Message(msg, p1, p2);
}

// In-class members:
// FUNCTION: ENVSIM 0x10010e90
// sObject::`scalar deleting destructor' (the `new sObject` of Action)
// FUNCTION: ENVSIM 0x10010f90
// ShipWake::Clone
// FUNCTION: ENVSIM 0x10010fc0
// ShipWakeClass::CreateInstance
// FUNCTION: ENVSIM 0x10011000
// ??_GShipWake
