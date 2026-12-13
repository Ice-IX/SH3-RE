// Flag.cpp - "Flag" and "SynchroMesh" (SH3Controllers.act, __FILE__ .\Flag.cpp).
#include "Flag.h"
// (LocalGeometry: SH3CtlCommon.h)
#include "../Stability/Stability.h"

STAB_SWITCH(FixAllFlagModels, 1)
FlagClass g_FlagClass;
SynchroMeshClass g_SynchroMeshClass;

// FUNCTION: SH3CONTROLLERS 0x10007690
sRuntimeClass *Flag::GetRuntimeClass() { return &g_FlagClass; }

// FUNCTION: SH3CONTROLLERS 0x10007760
sRuntimeClass *SynchroMesh::GetRuntimeClass() { return &g_SynchroMeshClass; }

unsigned int g_nFlagFrame = 0xFFFFFFFF;    // .data 0x1001f120: sObject::sFrame of the last flag update
sGeometry *g_pFlagGeom;                    // 0x1001f3bc: the shared flag animation (root geometry)
void VecMulAdd(float *out, float *a, float *b, float s);   // BirdCtrl.cpp
void VecLerp(float *out, float *a, float *b, float t);

// FUNCTION: SH3CONTROLLERS 0x10007a60
void Flag::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sGeometry *g = obj->geometry;
    if (pprev == (sAutoList **)&obj->controllers && !next && !obj->_unk_0xa0) {
        if (!g->_unk_0xa0) {
            if (g->source) {
                // How "Flag" works (no properties; created with the sea object as id):
                //
                // It must be the only controller of its object ("Flag controller error"
                // otherwise).  The flag's animated geometry is shared: the first time, a
                // cloned object gets a private geometry over the common source (taking over
                // its materials), a draw list is built, and the root geometry is kept in
                // g_pFlagGeom.  The shared animation is stepped once per rendered frame
                // (sObject::sFrame), with normals and draw list refreshed when it changed.
                //
                // Orientation: the flag's apparent wind is its own velocity relative to the
                // viewer object of the sea (frame-to-frame displacement / dt, smoothed with
                // factor min(dt, 1)) plus the sea's wind vector (sea +0x3E8) times the wind
                // speed (sea +0x3D0) x 0.1.  The object keeps its local Y axis and turns its
                // Z axis into that wind direction (expressed in the parent's frame).
                //
                // (These comment lines are line-number padding: the EngAlloc call below must
                // stay on line 69.)
                //
                //
                //
                //
                //
                //
                //
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
                obj->geometry = new(__FILE__, __LINE__) LocalGeometry(0);
                obj->geometry->numFaces = g->numFaces;
                obj->geometry->materials = g->materials;
                obj->geometry->numMaterials = g->numMaterials;
                obj->geometry->source = g->source;
                g->source->refcount++;
                *(Quat *)obj->geometry->center = *(Quat *)g->center;
                g->materials = 0;
                g->numMaterials = 0;
                g->DeleteMe();
                g = obj->geometry;
            }
            g->CreateDrawList(true, true, false, true);
            if (!g_pFlagGeom) {
                sGeometry *root = g;
                while (root->source)
                    root = root->source;
                root->Remove();
                root->Link((sAutoList **)&g_pFlagGeom);
            }
        }
        if (STAB_FIX(FixAllFlagModels)) {
            // COL-75 (B, FixAllFlagModels): every flag's own root geometry is registered in the g_pFlagGeom list
            // (an sAutoList chain; a freed root unlinks itself), and every registered root is stepped once per
            // frame.  The original keeps only the first root, so flags over a second, different flag model never
            // move (and a freed first root left a NULL head: the category A part below).
            sGeometry *root = g;
            while (root->source)
                root = root->source;
            sAutoList *p = (sAutoList *)g_pFlagGeom;
            while (p && p != (sAutoList *)root)
                p = p->next;
            if (!p) {
                root->Remove();
                root->Link((sAutoList **)&g_pFlagGeom);
            }
            if (g_nFlagFrame != sObject::sFrame) {
                g_nFlagFrame = sObject::sFrame;
                for (sGeometry *r = g_pFlagGeom; r; r = (sGeometry *)r->next) {
                    r->Action(dt);
                    if (r->_unk_0xa4) {
                        r->ComputeNormals(false, true, true);
                        r->UpdateDrawList(0, 0xFFFFFFFF, true);
                        r->_unk_0xa4 = 0;
                    }
                }
            }
        } else {
        STAB_DO(if (!g_pFlagGeom) { sGeometry *root = g; while (root->source) root = root->source; root->Remove(); root->Link((sAutoList **)&g_pFlagGeom); })   // COL-75: the root registered also when this flag already has a draw list (or the old root was freed)
        if (STAB_SEL(g_pFlagGeom && g_nFlagFrame != sObject::sFrame, g_nFlagFrame != sObject::sFrame)) {   // COL-75
            g_nFlagFrame = sObject::sFrame;
            g_pFlagGeom->Action(dt);
            if (g_pFlagGeom->_unk_0xa4) {
                g_pFlagGeom->ComputeNormals(false, true, true);
                g_pFlagGeom->UpdateDrawList(0, 0xFFFFFFFF, true);
                g_pFlagGeom->_unk_0xa4 = 0;
            }
        }
        }   // COL-75 (FixAllFlagModels off)
        if (m_pSea && dt != 0.0f) {
            float *vp = CtlScene(m_pSea)->m_loader->World()->world.t;
            float d[3];
            d[0] = obj->world.t[0] - vp[0];
            d[1] = obj->world.t[1] - vp[1];
            d[2] = obj->world.t[2] - vp[2];
            if (m_f44 > 9.9e7f) {
                m_f44 = d[0];
                m_f48 = d[1];
                m_f4C = d[2];
            }
            float v[3];
            v[0] = m_f44 - d[0];
            v[1] = m_f48 - d[1];
            v[2] = m_f4C - d[2];
            m_f48 = d[1];
            m_f4C = d[2];
            m_f44 = d[0];
            float inv = dt;
            *(int *)&inv = 0x7EF0D000 - *(int *)&inv;
            v[0] = inv * v[0];
            v[1] = v[1] * inv;
            v[2] = v[2] * inv;
            float k = 1.0f < dt ? 1.0f : dt;    // FITTED: a new variable in dt's slot (the else arm stores dt back)
            float *p = &m_f50;
            VecLerp(p, p, v, k);
            VecMulAdd(v, p, CtlScene(m_pSea)->m_water.m_sea.m_windDir, CtlScene(m_pSea)->m_water.m_sea.m_windSpeed * 0.1f);
            if (v[2] * v[2] + v[1] * v[1] + v[0] * v[0] > 1e-15f) {
                VectorInverseRotate(v, obj->parent->world.m, v);
                obj->local.GetColumn(d, 1);
                GetMatrix(obj->local.m, d, v, (GetMatrixMode)3);
                obj->local.flag = true;
            }
        }
    } else
        WriteMessage("Flag controller error");
}

// "SynchroMesh" (no properties): for objects cloned many times with the same animated mesh
// (e.g. crowds, identical animated parts).  Every clone shares the draw list of the root
// geometry and one SynchroData sub-object on it; the shared animation is stepped once per
// rendered frame, whichever clone runs first, so all clones move in step and the mesh is
// animated only once.
// (Padding for the EngAlloc calls on lines 150 and 168.)
// FUNCTION: SH3CONTROLLERS 0x10007770
void SynchroMesh::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sGeometry *g = obj->geometry;
    if (!m_pData) {
        if (g->source) {
            obj->geometry = new(__FILE__, __LINE__) LocalGeometry(0);
            obj->geometry->numFaces = g->numFaces; obj->geometry->materials = g->materials;
            obj->geometry->numMaterials = g->numMaterials; obj->geometry->source = g->source;
            obj->geometry->refcount++; g->source->refcount++;
            *(Quat *)obj->geometry->center = *(Quat *)g->center;
            g->materials = 0;
            g->numMaterials = 0;
            g->DeleteMe();
            g = obj->geometry;
        }
        sGeometry *root = g;
        while (root->source)
            root = root->source;
        if (!root->_unk_0xa0)
            root->CreateDrawList(true, true, false, true);
        g->_unk_0xa0 = root->_unk_0xa0;
        m_pData = (SynchroData *)root->subObjects->FindByID(0, SYNCHRODATA_CLASSID, 0);
        if (!m_pData)
            m_pData = new(__FILE__, __LINE__) SynchroData(&root->subObjects, root);
    }
    if (m_pData && m_pData->m_nFrame != sObject::sFrame) {
        m_pData->m_nFrame = sObject::sFrame;
        m_pData->m_pObj->Action(dt);
        if (m_pData->m_pObj->_unk_0xa4) {
            m_pData->m_pObj->ComputeNormals(false, true, true);
            m_pData->m_pObj->UpdateDrawList(0, 0xFFFFFFFF, true);
            m_pData->m_pObj->_unk_0xa4 = 0;
        }
    }
}

// out = a + (b - a) * t (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x10007940
void VecLerp(float *out, float *a, float *b, float t)
{
    out[0] = (b[0] - a[0]) * t + a[0];
    out[1] = (b[1] - a[1]) * t + a[1];
    out[2] = (b[2] - a[2]) * t + a[2];
}

// FUNCTION: SH3CONTROLLERS 0x100079d0
Flag::Flag(sRuntimeInstance **list, unsigned int id) : sController(list)
{
    sRuntimeInstance *sea = (sRuntimeInstance *)id;
    m_pSea = sea && sea->GetClassID() == GAMEROOT_CLASSID ? sea : 0;
    m_f48 = 0;
    m_f4C = 0;
    m_f44 = 1.0e8f;
    float *v = &m_f50; v[2] = 0;     // FITTED pointer-local zeros (store order, rsw pass)
    v[1] = 0;
    v[0] = 0;
}


// Header (Flag.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10007610
// SynchroData::GetClassID
// FUNCTION: SH3CONTROLLERS 0x10007620
// SynchroData::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10007650
// Flag::GetClassID (folded with FlagClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10007660
// Flag::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100076a0
// SynchroMeshClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x100076e0
// SynchroMesh::GetClassID (folded with SynchroMeshClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100076f0
// SynchroMesh::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10007720
// SynchroMesh::Clone
// FUNCTION: SH3CONTROLLERS 0x10007980
// SynchroData::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x100079a0
// SynchroMesh::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10007a30
// Flag::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10007dc0
// Flag::Clone
// FUNCTION: SH3CONTROLLERS 0x10007e20
// FlagClass::CreateInstance
