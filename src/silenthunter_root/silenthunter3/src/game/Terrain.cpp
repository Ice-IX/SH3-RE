// Terrain.cpp (name guessed) - the terrain object: sectors, forests, locations, mine
// fields and nets.  Code 0x5081b0-0x50ad9f (sh3.exe piece A, game library).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"
#include "Terrain.h"
#include "TerUtils.h"
#include "TerrainMaps.h"
#include "Env.h"
#include "Locations_decls.h"
#include "scene.h"
#include "Terrain_decls.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#endif
#include "../Stability/Stability.h"      // (before the #line: no __LINE__ below moves)
#line 16
#include "TerHeights.h"   // the heights table: this object's plain .rdata 0x5314f0 (1024 bytes no code of it uses; fableL4)
// FUNCTION: SH3 0x00509710
// std::_Tree<...>::const_iterator::_Inc (template, ICF-shared by the three multimaps)
// FUNCTION: SH3 0x00509990
// std::_Tree<MineMap/NetMap traits>::lower_bound (template)
inline void Ter_L1(); inline void Ter_L2(); inline void Ter_L2b();  // FITTED (emission order, fableL15): empty late inlines, defined on the last line. sh3.exe's object is in place up to the CForest constructor / CLocationRef's IsKindOf 0x508f00; then the CTerrain constructor .. FindForest (they wait for the TVector members, as here), the CTerrainSector constructor (Ter_L1: one sweep late), its ??_G and CLocationRef's, the tree's _Inc, then ~CTerrain, Clear, CreateSectors (Ter_L2: two sweeps late), the tree's find and PlaceLocations .. Update. What the four functions wait for in the original is not known (a precompiled header's inlines, re/docs/cl-emission-order.md fableL7 / fableL15); the calls leave no code.
// Overview: CTerrain (CGameSim +0x79c) keeps a 7 x 7 window of 5 km terrain sectors around the
// player.  Map positions are integer metres with 120000 per degree (x east, z north); scene
// positions are 10 m units (map * 0.1).  Each sector samples the cached 1-degree tiles
// (TerUtils.cpp) into a 26 x 26 vertex mesh, gets textures and a forest from its terrain type
// (Env.cpp), and places the land locations, mine fields and nets of its grid cell.
// .data 0x541ce0: shader sources
char *g_terrainVS = "vs.1.1\ndcl_position\tv0\ndcl_normal\t\tv1\ndcl_color0\t\tv2\ndcl_color1\t\tv3\ndcl_texcoord0\tv4\ndp4\t\tr0.x,\tc0,\tv0\ndp4\t\tr0.y,\tc1,\tv0\ndp4\t\tr0.z,\tc2,\tv0\ndp4\t\tr0.w,\tc3,\tv0\nmov\t\toPos,\tr0\nmad\t\toFog,\t-r0.w, c4.x, c4.y\ndp3\t\tr1, v1, c5\nlit\t\tr1, r1\nmul\t\tr1, r1.yyyy, c6\nadd\t\tr1, r1, c7\nadd\t\toD0, r1, v2\nmad\t\tr1.w, -r0.w, c8.x, c8.y\nmul\t\tr1.w, r1.w, c8.w\nmov\t\tr1.xyz, v3.www\nmov\t\toD1, r1\nmul\t\toT0.xy, v4.xy, c4.zz\nmul\t\toT1.xy, v4.xy, c4.zz\nmul\t\toT2.xy, v4.xy, c4.zz\nmul\t\toT3.xy, v4.xy, c4.ww\nadd\t\toT3.z, v0.y, c8.z\n";
char *g_terrainPS = "ps.1.1\ntex\t\t\t\t\t\tt0\ntex\t\t\t\t\t\tt1\ntex\t\t\t\t\t\tt2\ntex\t\t\t\t\t\tt3\nlrp\t\t\t\t\t\tr0, v0.a, t1, t0\nsub\t\t\t\t\t\tr1, t2, r0\nmad\t\t\t\t\t\tr0.rgb, r1, v1, r0\nmul\t\t\t\t\t\tr0.rgb, r0, t3\nmul\t\t\t\t\t\tr0.rgb, r0, v0\n+mov\t\t\t\t\t\tr0.a, v1.a\n";
char *g_terrainReflectionPS = "ps.1.1\ntex\t\t\t\t\t\tt0\ntex\t\t\t\t\t\tt1\ntex\t\t\t\t\t\tt2\ntexkill\t\t\t\t\tt3\nlrp\t\t\t\t\t\tr0, v0.a, t1, t0\nsub\t\t\t\t\t\tr1, t2, r0\nmad\t\t\t\t\t\tr0.rgb, r1, v1, r0\nmul\t\t\t\t\t\tr0.rgb, r0, v0\n+mov\t\t\t\t\t\tr0.a, v1.a\n";
// .data 0x541cec-0x541d0b: lighting / transparency parameters (also written by Env.cpp)
float g_sunDirection[3] = { 0.0f, 1.0f, 0.0f };       // 0x541cec
float g_sunColor[3] = { 1.0f, 1.0f, 1.0f };           // 0x541cf8
float g_transparencyStart = 0.7f;                     // 0x541d04
float g_transparencyEnd = 0.9f;                       // 0x541d08
// .data 0x541d0c: vertex offsets of the two triangles of a grid cell
int g_cellTriangles[6] = { 0, 1, SECTOR_VERTS, 1, SECTOR_VERTS + 1, SECTOR_VERTS };

inline void CopyVector(float *dst, float *v)
{
    dst[0] = v[0]; dst[1] = v[1]; dst[2] = v[2];
}

inline void ScaleVector(float *dst, float *v, float s)
{
    dst[0] = s * v[0];
    dst[1] = s * v[1];
    dst[2] = s * v[2];
}

inline void SetVector(float *v, float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// .bss
sPixelShader   *g_savedPS;          // 0x62fdb8
PixelShaderMode g_savedPSMode;      // 0x62fdbc
float           g_sunDir[3];        // 0x62fdc0 ambient light colour (name kept: .bss order)
bool            g_positioning;      // 0x62fdcc building positioning debug mode

// FUNCTION: SH3 0x0051baa0
// (dynamic initializer of terrainProgram, .text$yc)
// FUNCTION: SH3 0x0051cea0
// (its atexit destructor, .text$yd)
sVertexProgram terrainProgram("TerrainProgram", (unsigned char *)g_terrainVS, strlen(g_terrainVS), false);  // 0x62fdd0
// FUNCTION: SH3 0x0051bae0
// (dynamic initializer of g_terrainShader, .text$yc)
// FUNCTION: SH3 0x0051ceb0
// (its atexit destructor, .text$yd)
sPixelShader g_terrainShader("TerrainShader", (unsigned char *)g_terrainPS, strlen(g_terrainPS), false);       // 0x62fe0c
// FUNCTION: SH3 0x0051bb20
// (dynamic initializer of g_terrainReflectionShader, .text$yc)
// FUNCTION: SH3 0x0051cec0
// (its atexit destructor, .text$yd)
sPixelShader g_terrainReflectionShader("TerrainReflectionShader", (unsigned char *)g_terrainReflectionPS, strlen(g_terrainReflectionPS), false);  // 0x62fe48
// Load a scene .dat file and then its .dsd companion (the extension of `file` is overwritten in
// place), detach the newly loaded top object from the world and return it.
// FUNCTION: SH3 0x005081b0
sObject *LoadSceneFile(char *file, CSceneLoader *loader)
{
    sObject *last = loader->World()->child;
    sObject *obj = 0;
    loader->LoadFile(file);
    memcpy(strrchr(file, '.'), ".dsd", 4);
    loader->LoadFile(file);
    if (loader->World()->child != last)
        obj = loader->World()->child;
    STAB_RETV(!obj, 0) obj->parent->RemoveChild(obj, false, false);   // SIM-202: the file loaded nothing
    return obj;
}

// Per-scene reset: forces a full window rebuild (m_curX = 10000), sets the sector grid to
// 8640 x 4320 (24 sectors of 5 km per degree), looks up the "Ambient" and "SunLight" lights and
// builds the mine field and net tables from the mission's units.
// FUNCTION: SH3 0x00508210
void CTerrain::Reset(int unused)
{
    m_curZ = m_curX = 10000;
    m_purgeTimer = 0;
    m_gridW = 8640;
    m_gridH = 4320;
    if (m_scene->m_lights)
    {
        m_ambient = utl::FindSubObjectByName(m_scene->m_lights, "Ambient");
        m_sun = utl::FindSubObjectByName(m_scene->m_lights, "SunLight");
    }
    m_mines = new CMineFields((SimUnitList *)m_scene->m_mission);
    m_nets = new CNets((SimUnitList *)m_scene->m_mission);
}

// Player position in map units (metres): the world node's offset plus the player's local
// position, both in 10 m scene units.
// FUNCTION: SH3 0x005082d0
void GetPlayerPos(CGameSim *scene, int *x, int *z)
{
    *x = (int)(scene->m_loader->World()->local.t[0] * 10.0f);
    *z = (int)(scene->m_loader->World()->local.t[2] * 10.0f);
    if (scene->m_player)
    {
        *x += (int)(scene->m_player->local.t[0] * 10.0f);
        *z += (int)(scene->m_player->local.t[2] * 10.0f);
    }
}

// Is the terrain at (x, z) (map units) at least minHeight high and flat enough: the
// differences between the four corner heights of its cell stay within slope * 200 m.
// FUNCTION: SH3 0x00508350
bool CTerrain::IsFlat(int x, int z, int minHeight, float slope)
{
    if (x > -21600000 && x < 21600000 && z > -10800000 && z < 10800000)
    {
        float h00, h10, h11, h01;
        m_tiles->GetCorners(x, z, &h00, &h10, &h11, &h01);
        if (!(minHeight > h00))
        {
            float lim = (float)(int)(slope * 200.0f);
            if (!(fabs(h00 - h10) > lim) && !(fabs(h00 - h01) > lim) && !(fabs(h00 - h11) > lim))
                return true;
        }
    }
    return false;
}

// FUNCTION: SH3 0x00508430
unsigned int CTerrainSector::GetClassID() { return 0x7fa4329a; }
// FUNCTION: SH3 0x00508440
bool CTerrainSector::IsKindOf(unsigned int id) { return id == 0x7fa4329a || sObject::IsKindOf(id); }

// FUNCTION: SH3 0x00508470 (2026-11-10 sweep: x/z initialised from the sector centre, then += the offset)
// Plants the forest of the sector's terrain type: a clone of the forest object at a random
// position (seeded by the sector cell); each tree is raised onto the terrain, or removed
// where the ground is below 6 m.  Only coastal sectors (land and sea) without locations.
void CTerrainSector::AddForestObjects()
{
    if (m_forest->m_object && !m_hasLocations && m_maxHeight >= 6.0f && m_minHeight < 0.0f)
    {
        unsigned int seed = Random32();
        RandomSeed(m_terrain->m_gridW * m_gridY + m_gridX + 2);
        sObject *forest = utl::CloneObject((sObject *)m_forest->m_object, this, 0);
        SetVector(forest->local.t, RandomFloat(-100.0f, 100.0f), 0.0f, RandomFloat(-100.0f, 100.0f));
        double x = m_originX + SECTOR_SIZE / 2; x += forest->local.t[0] * 10.0f;
        double z = m_originZ - SECTOR_SIZE / 2; z += forest->local.t[2] * 10.0f;
        forest->local.Rotate(1, -(RandomFloat(0.0f, 360.0f) * 0.017453292f), 1);
        forest->local.flag = true;
        forest->UpdateMatrix(1);
        sObject *tree = forest->child;
        while (tree)
        {
            sObject *next = tree->sibling;
            double tx = (tree->world.t[0] - forest->world.t[0]) * 10.0f + x;
            double tz = (tree->world.t[2] - forest->world.t[2]) * 10.0f + z;
            float h = m_terrain->m_tiles->GetHeight(tx, tz);
            if (h < 6.0f)
                forest->RemoveChild(tree, false, true);
            else
            {
                tree->local.t[1] += h * 0.1f;
                tree->local.flag = true;
            }
            tree = next;
        }
        RandomSeed(seed);
    }
}

// Undo Render's state: disable the terrain vertex program, restore the saved pixel shader and
// the default blend function.
// FUNCTION: SH3 0x00508660
void CTerrainSector::AfterRender(sCamera *cam, Transform3D *tr, bool)
{
    if (!terrainProgram.errorText && sVertexProgram::activeprogram == &terrainProgram)
    {
        sVertexProgram::Disable();
        sMaterial::SetGlobalPixelShader(g_savedPSMode, g_savedPS);
    }
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
}

// FUNCTION: SH3 0x005086b0
// Copies the inner (n+1)x(n+1) height samples into the vertices (10 m units) and computes
// the minimum, maximum and average height.
void CTerrainSector::UpdateHeights(int n)
{
    m_minHeight = 500000.0f;
    m_maxHeight = -500000.0f;
    m_avgHeight = 0.0f;
    int k = 0;
    for (int i = 0; i <= n; i++)
    {
        for (int j = 0; j <= n; j++)
        {
            float h = m_heights[i + 1][j + 1];
            if (h > m_maxHeight)
                m_maxHeight = h;
            if (h < m_minHeight)
                m_minHeight = h;
            m_avgHeight += h;
            geometry->vertices[k++][1] = h * 0.1f;
        }
    }
    m_avgHeight /= (float)k;
}

// FUNCTION: SH3 0x00508920 (fableX8: the normal copied element by element through CopyVector + one FITTED double local, see below; was STUB 58 B)
// Puts the forest textures on the sector material and computes per vertex the slope
// blend colours (steep ground; shore where a neighbour is under water) and the normal.
void CTerrainSector::UpdateNormals(int n)
{
    float minGradient = m_terrain->m_types->m_minGradient;
    float maxGradient = m_terrain->m_types->m_maxGradient;
    if (geometry->materials[0]->textures[0])
        geometry->materials[0]->textures[0]->DeleteMe();
    if (geometry->materials[0]->textures[1])
        geometry->materials[0]->textures[1]->DeleteMe();
    if (geometry->materials[0]->textures[2])
        geometry->materials[0]->textures[2]->DeleteMe();
    if (geometry->materials[0]->textures[3])
        geometry->materials[0]->textures[3]->DeleteMe();
    geometry->materials[0]->textures[0] = m_forest->m_tex[2];
    geometry->materials[0]->textures[1] = m_forest->m_tex[0];
    geometry->materials[0]->textures[2] = m_forest->m_tex[1];
    geometry->materials[0]->textures[3] = m_forest->m_tex[3];
    if (geometry->materials[0]->textures[0])
        geometry->materials[0]->textures[0]->refcount++;
    if (geometry->materials[0]->textures[1])
        geometry->materials[0]->textures[1]->refcount++;
    if (geometry->materials[0]->textures[2])
        geometry->materials[0]->textures[2]->refcount++;
    if (geometry->materials[0]->textures[3])
        geometry->materials[0]->textures[3]->refcount++;

    int k = 0;
    for (int i = 0; i <= n; i++)
    {
        for (int j = 0; j <= n; j++, k++)
        {
            float c = m_heights[i + 1][j + 1];
            float u = m_heights[i][j + 1];
            float l = m_heights[i + 1][j];
            float d = m_heights[i + 2][j + 1];
            float r = m_heights[i + 1][j + 2];
            float ul = m_heights[i][j];
            float ur = m_heights[i][j + 2];
            float dl = m_heights[i + 2][j];
            float dr = m_heights[i + 2][j + 2];
            float dx1 = r - c;
            float dx0 = l - c;
            unsigned int *shore = &((unsigned int *)geometry->_unk_0x68)[k];
            unsigned int *slope = &((unsigned int *)geometry->_unk_0x64)[k];
            float g = __max(fabs(dx0) + fabs(dx1),fabs(u - c) + fabs(d - c)) * 0.0025f;
            int land = 0;
            if (l >= 0.0f) land++;
            if (r >= 0.0f) land++;
            if (u >= 0.0f) land++;
            if (d >= 0.0f) land++;
            if (ul >= 0.0f) land++;
            if (ur >= 0.0f) land++;
            if (dl >= 0.0f) land++;
            if (dr >= 0.0f) land++;
            if (land != 8)
            {
                if (g > maxGradient)
                {
                    *slope = 0;
                    *shore = 0;
                }
                else if (g <= minGradient)
                {
                    *slope = 0xff000000;
                    *shore = 0;
                }
                else
                {
                    *slope = (-1 - (int)((g - minGradient) / (maxGradient - minGradient) * 255.0f)) << 24;
                    *shore = 0;
                }
            }
            else
            {
                if (g > maxGradient)
                    *shore = 0;
                else if (g <= minGradient)
                    *shore = 0xff000000;
                else
                    *shore = (-1 - (int)((g - minGradient) / (maxGradient - minGradient) * 255.0f)) << 24;
                *slope = 0;
            }
            float nrm[3];
            double nx = dx0; nrm[0] = (float)nx - dx1;   // FITTED: the double local is one op-269 node between `fld dx0' and `fsub dx1' (the first fstp one integer slot late without it; codegen-recipes item 192)
            nrm[1] = 200.0f;
            nrm[2] = -(u - c);
            nrm[2] += d - c;
            Normalize(nrm, nrm);
            CopyVector(geometry->normals[k], nrm);       // element copies through the pointer (a struct copy gave k * 12 eax, sh3.exe ecx)
        }
    }
}

// FUNCTION: SH3 0x00508d90
// Loads the four textures of a terrain type and its forest object (unless an already
// loaded one is passed).
CForest::CForest(CTerrainType *def, CGameSim *scene, sRefTarget *object)
{
    m_type = def->m_type;
    for (int i = 0; i < 4; i++)
    {
        m_tex[i] = LoadTgaTexture(def->m_tex[i], 0xc, 8, 0);
        if (m_tex[i])
            m_tex[i]->refcount++;
    }
    m_object = 0;
    if (def->m_forest)
    {
        char path[256];
        strcpy(path, "Data/Terrain/Forests/");
        strcat(path, def->m_forest);
        strcat(path, ".dat");
        if (!object)
        {
            CSceneLoader *loader = scene->m_loader;
            sObject *last = loader->World()->child;
            sObject *obj = 0;
            loader->LoadFile(path);
            if (loader->World()->child != last)
                obj = loader->World()->child;
            STAB_DO(if (!obj) return) obj->parent->RemoveChild(obj, false, false);   // SIM-202: no forest object (m_object stays 0)
            m_object = obj;
        }
        else
            m_object = object;
        m_object->refcount++;
    }
}

// FUNCTION: SH3 0x00508ef0
unsigned int CLocationRef::GetClassID() { return 0x7b2c391d; }
// FUNCTION: SH3 0x00508f00
bool CLocationRef::IsKindOf(unsigned int id) { return id == 0x7b2c391d || sRefTarget::IsKindOf(id); }

// Creates the 24-tile cache, the terrain types (Terrain.cfg), opens the terrain big file
// Data/Terrain/Data/TerrainData.BFI and builds the 1024 x 1024 navigation-map image
// (TerMaps.cfg).  Also sets a gameplay-settings value at +0x9c to 4500 (meaning unknown).
// FUNCTION: SH3 0x00508f30
CTerrain::CTerrain(CGameSim *scene)
{
    m_curZ = m_curX = -1;
    m_numSectors = TERRAIN_SECTORS;
    m_sectors = 0;
    m_gridW = 0;
    m_gridH = 0;
    m_purgeTimer = 0;
    m_scene = scene;
    m_sectors = new CTerrainSector *[TERRAIN_SECTORS];
    m_tiles = new CTerrainTiles(24);
    m_types = new CTerrainTypes;
    m_ambient = 0;
    m_sun = 0;
    CIBigFileManager::ms_pIBFManager->OpenBigFile("Data/Terrain/Data/TerrainData.BFI", true);
    m_maps = new CTerrainMaps("Data/Terrain/TerMaps.cfg", m_tiles, CP_TYCHO(mapRenderLimit, 1024), CP_TYCHO(mapRenderLimit, 1024));
    m_mines = 0;
    m_nets = 0;
    GetGameplaySettings()->_unk_0x9c = 4500.0f;
}

// FUNCTION: SH3 0x00509040
void CTerrain::ClearForests()
{
    for (int i = 0; i < m_forests.size(); i++)
    {
        CForest *f = m_forests[i];
        if (f)
        {
            for (int t = 0; t < 4; t++)
                if (f->m_tex[t])
                    f->m_tex[t]->DeleteMe();
            if (f->m_object)
                f->m_object->DeleteMe();
            delete f;
        }
    }
    m_forests.clear();
}

// Free the forests (textures + object) no sector of the window uses any more (Update calls
// this whenever its accumulated dt passes 3600 s).
// FUNCTION: SH3 0x005090d0
void CTerrain::PurgeForests()
{
    for (int i = 0; i < m_forests.size(); i++)
    {
        for (int s = 0; s < m_numSectors; s++)
            if (m_sectors[s]->m_forest == m_forests[i])
                goto used;
        {
        CForest *f = m_forests[i];
        if (f)
        {
            for (int t = 0; t < 4; t++)
                if (f->m_tex[t])
                    f->m_tex[t]->DeleteMe();
            if (f->m_object)
                f->m_object->DeleteMe();
            delete f;
        }
        m_forests.erase(i); STAB_DO(i--)   // SIM-227: the next forest moved to i
        }
    used:;
    }
}

// An already loaded forest object by name (so terrain types sharing a forest load it once).
// FUNCTION: SH3 0x005091a0
sRefTarget *CTerrain::FindForest(char *name)
{
    if (!name)
        return 0;
    int n = m_forests.size();
    for (int i = 0; i < n; i++)
    {
        CForest *f = m_forests[i];
        if (f->m_object && !strcmp(f->m_object->name, name))
            return f->m_object;
    }
    return 0;
}

// FUNCTION: SH3 0x00509230 (fableB3: the vertex pointer is taken before u (sh3.exe splits the zero web there); the face loop has its own cell counter (the sum order is c2's key order, item 148); the 16-bit indices are a flat array at s + t (their stride belongs to t's induction family); the face loop's own `j' is FITTED: it sets the temp parity of the second sum)
CTerrainSector::CTerrainSector(CTerrain *terrain) : sObject(0, 0, 0)
{   Ter_L1();  // FITTED: empty late inline (emission order, see line 21)
    int i, j, t, n;
    geometry = new CWaterGeometry;
    geometry->numVertices = SECTOR_VERTS * SECTOR_VERTS;
    geometry->numFaces = SECTOR_CELLS * SECTOR_CELLS * 2;
    geometry->numMaterials = 1;
    geometry->vertices = new float[geometry->numVertices][3];
    geometry->normals = new float[geometry->numVertices][3];
    geometry->faceIndices = new int[geometry->numFaces][3];
    geometry->faceFlags = new unsigned char[geometry->numFaces];
    geometry->materials = new sMaterial*[geometry->numMaterials];
    sMaterial *mat = new sMaterial(0xffffffff, 0, 0.0f, 0.0f, 0.0f, 2, 0, 0);
    geometry->texCoords = new float[geometry->numVertices][2];
    *(void **)&geometry->_unk_0x48 = new short[geometry->numFaces][3];    // 16-bit face indices

    // vertex grid: 26x26 vertices over 500 scene units (5 km), texture coordinates 0..1
    n = 0;
    for (i = 0; i <= SECTOR_CELLS; i++)
    {
        float v = i * 0.04f;
        float z = (0.5f - v) * 500.0f;
        for (j = 0; j <= SECTOR_CELLS; j++)
        {
            float *p = geometry->vertices[n]; float u = j * 0.04f;
            SetVector(p, (u - 0.5f) * 500.0f, 0.0f, z);
            SetVector(geometry->normals[n], 0.0f, 0.0f, 0.0f);
            ((float (*)[2])geometry->texCoords)[n][0] = u;
            ((float (*)[2])geometry->texCoords)[n][1] = v;
            n++;
        }
    }
    geometry->materials[0] = mat;
    mat->refcount++;
    memset(geometry->faceFlags, 0, geometry->numFaces);
    geometry->_unk_0x64 = new char[geometry->numVertices * 4];   // new[] like the buffers above (fable2: 249 -> 317 of 355 instructions; WaterObject's ctor has the same pair)
    memset(geometry->_unk_0x64, 0xff, geometry->numVertices * 4);
    geometry->_unk_0x68 = new char[geometry->numVertices * 4];
    memset(geometry->_unk_0x68, 0x7f, geometry->numVertices * 4);

    // two triangles per cell
    int c = 0;
    for (i = 0; i < SECTOR_CELLS; i++)
    {
        for (int j = 0; j < SECTOR_CELLS; j++)
        {
            int f = c * 2; int s = f * 3;
            for (t = 0; t < 6; t += 3, f++)
            {
                geometry->faceIndices[f][0] = g_cellTriangles[t] + i + c;
                (*(short **)&geometry->_unk_0x48)[s + t] = (short)geometry->faceIndices[f][0];
                geometry->faceIndices[f][1] = g_cellTriangles[t + 1] + i + c;
                (*(short **)&geometry->_unk_0x48)[s + t + 1] = (short)geometry->faceIndices[f][1];
                geometry->faceIndices[f][2] = g_cellTriangles[t + 2] + i + c;
                (*(short **)&geometry->_unk_0x48)[s + t + 2] = (short)geometry->faceIndices[f][2];
            }
            c++;
        }
    }
    SetVector(geometry->center, 0.0f, 0.0f, 0.0f);
    geometry->CreateDrawList(true, true, true, false);
    if (!geometry->_unk_0xa0)
        geometry->_unk_0x9c = (int)geometry->CreateStrips();
    m_gridY = m_gridX = 10000;
    m_originX = 0;
    m_originZ = 0;
    m_terrain = terrain;
    geometry->radius = 355.0f;
    m_minHeight = 0.0f;
    m_maxHeight = 0.0f;
    m_avgHeight = 0.0f;
    m_type = 0;
    m_forest = 0;
    m_hasLocations = false;
}

// FUNCTION: SH3 0x00509670
// CTerrainSector::`scalar deleting destructor'
// FUNCTION: SH3 0x005096c0
// CLocationRef::`scalar deleting destructor'
inline CLocationRef::CLocationRef(sRuntimeInstance **list, CLocationObj *loc, CLocations *locations) : sRefTarget(list) { m_locations = locations; m_loc = loc; ID[0] = 0xa661329f; ID[1] = 0x7b2c391d; ((sRefTarget *)loc->m_obj)->refcount++; }   // FITTED place (emission order, see Terrain.h): ??_GCLocationRef is requested here
// FUNCTION: SH3 0x00509770
CTerrain::~CTerrain()
{   Ter_L2();  // FITTED: two-level late chain (emission order, see line 21)
    if (m_sectors)
        delete[] m_sectors;
    if (m_tiles)
        delete m_tiles;
    if (m_types)
        delete m_types;
    for (int i = 0; i < m_forests.size(); i++)
    {
        CForest *f = m_forests[i];
        if (f)
        {
            for (int t = 0; t < 4; t++)
                if (f->m_tex[t])
                    f->m_tex[t]->DeleteMe();
            if (f->m_object)
                f->m_object->DeleteMe();
            delete f;
        }
    }
    if (m_maps)
        delete m_maps;
    if (m_mines)
        delete m_mines;
    if (m_nets)
        delete m_nets;
}

// End of a scene: forget the sectors (the scene graph owns them), flush the tile cache and drop
// forests, location objects, mine fields and nets.
// FUNCTION: SH3 0x00509870
void CTerrain::Clear()
{   Ter_L2();  // FITTED: two-level late chain (emission order, see line 21)
    for (int i = 0; i < m_numSectors; i++)
        m_sectors[i] = 0;
    m_tiles->Flush();
    ClearForests();
    m_locations.ClearObjects();
    m_purgeTimer = 0;
    if (m_mines)
        delete m_mines;
    m_mines = 0;
    if (m_nets)
        delete m_nets;
    m_nets = 0;
}

// Create the 49 sector objects under `parent`, each with a "WaterReflection" controller (so the
// terrain shows in the sea's reflection pass).
// FUNCTION: SH3 0x005098f0
void CTerrain::CreateSectors(sObject *parent)
{   Ter_L2();  // FITTED: two-level late chain (emission order, see line 21)
    int i;
    for (i = 0; i < m_numSectors; i++)
    {
        m_sectors[i] = new CTerrainSector(this);
        sController *refl = (sController *)sRuntimeClass::Create("WaterReflection", (sRuntimeInstance **)&m_sectors[i]->_unk_0xa0, 0, 0);
        refl->Assign(m_sectors[i], 0, 0);
        refl->Reset();
    }
    for (i = 0; i < m_numSectors; i++)
        parent->AddChild(m_sectors[i]);
}

// FUNCTION: SH3 0x00509a00
// Places the land locations of the sector's grid cell: each location object
// (Data/Terrain/Locations/<file>.dat, loaded once and shared) is cloned at its position;
// for locations on land every building is dropped onto the terrain, or removed where the
// ground is too low or too steep.
void CTerrainSector::PlaceLocations()
{
    static char name[512];      // 0x630088
    static char file[512];      // 0x62fe88
    CLocations &locations = m_terrain->m_locations;
    m_hasLocations = false;
    int key = LOC_GRID_KEY(m_gridX, m_gridY);
    LocationMap::iterator it;
    for (it = locations.find(key); it != m_terrain->m_locations.end(); ++it)
    {
        if (it->first != key)
            return;
        CLocation *loc = it->second;
        if (!loc->m_file)
            continue;
        m_hasLocations = true;
        strcpy(name, "Data/Terrain/Locations/");
        strcat(name, loc->m_file);
        CLocationObj *obj = m_terrain->m_locations.FindObject(name);
        if (!obj)
        {
            strcpy(file, name);
            strcat(file, ".dat");
            sObject *o = LoadSceneFile(file, m_terrain->m_scene->m_loader);
            if (!o)
                continue;
            o->refcount++;
            obj = new CLocationObj(o, name);
            m_terrain->m_locations.m_objects.push_back(obj);
        }
        sObject *clone = utl::CloneObject(obj->m_obj, this, 0);
        new CLocationRef(&clone->subObjects, obj, &m_terrain->m_locations);
        int x = (int)(loc->m_long * 120000.0);
        int z = (int)(loc->m_lat * 120000.0);
        SetVector(clone->local.t, (x - m_originX - SECTOR_SIZE / 2) * 0.1f, 0.0f, (z - m_originZ + SECTOR_SIZE / 2) * 0.1f);
        clone->local.Rotate(1, -(loc->m_heading * 0.017453292f), 1);
        clone->local.flag = true;
        clone->UpdateMatrix(1);
        if (loc->m_onLand)
        {
            sObject *building = clone->child;
            while (building)
            {
                sObject *next = building->sibling;
                int bx = x - (int)((building->world.t[0] - clone->world.t[0]) * -10.0f);
                int bz = z - (int)((building->world.t[2] - clone->world.t[2]) * -10.0f);
                if (!m_terrain->IsFlat(bx, bz, loc->m_minObjTerrainHeight, loc->m_maxObjSlope))
                    clone->RemoveChild(building, false, true);
                else
                {
                    building->local.t[1] += m_terrain->m_tiles->GetHeight(bx, bz) * 0.1f;
                    building->local.flag = true;
                }
                building = next;
            }
        }
    }
}

// FUNCTION: SH3 0x00509db0
// Places the mines of the sector's grid cell (mine fields active at the current game
// time) under a new dummy node; the node is dropped again when it stays empty.
void CTerrainSector::PlaceMines()
{
    int key = LOC_GRID_KEY(m_gridX, m_gridY); STAB_RET(!m_terrain->m_scene->m_libObjects->FindByName("Dummy") || !m_terrain->m_scene->m_libObjects->FindByName("NavalMine"))   // SIM-225: no mines without the library objects
    CWaterGeometry *geom = new CWaterGeometry;
    geom->numMaterials = 1;
    geom->materials = (sMaterial **)EngAlloc(4, 0, 0);
    geom->materials[0] = new sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    sObject *dummy = (sObject *)m_terrain->m_scene->m_libObjects->FindByName("Dummy")->Clone();
    dummy->ChangeParent(this, true);
    dummy->geometry = geom;
    sRefTarget *mine = m_terrain->m_scene->m_libObjects->FindByName("NavalMine");
    SYSTEMTIME t = m_terrain->m_scene->m_time;
    int date = (t.wYear * 100 + t.wMonth) * 100 + t.wDay;
    int time = t.wHour * 100 + t.wMinute;
    SetVector(dummy->local.t, 0.0f, 0.0f, 0.0f);
    dummy->local.flag = true;
    MineMap::iterator it;
    for (it = m_terrain->m_mines->find(key); it != m_terrain->m_mines->end(); ++it)
    {
        if (it->first != key)
            break;
        SimUnitDates *unit = (SimUnitDates *)it->second->m_owner;
        if (unit->m_startDate <= date && (unit->m_startDate != date || unit->m_startTime <= time) &&
            date <= unit->m_endDate && (unit->m_endDate != date || unit->m_endTime >= time))
            it->second->Place((sObject *)mine, dummy, m_originX + SECTOR_SIZE / 2, m_originZ - SECTOR_SIZE / 2);
    }
    if (!dummy->child)
        dummy->parent->RemoveChild(dummy, false, true);
    else
        dummy->UpdateMatrix(1);
}

// FUNCTION: SH3 0x00509fc0
// Places the anti-submarine net segments of the sector's grid cell (as PlaceMines).
void CTerrainSector::PlaceNets()
{
    int key = LOC_GRID_KEY(m_gridX, m_gridY); STAB_RET(!m_terrain->m_scene->m_libObjects->FindByName("AntiSubNetDummy") || !m_terrain->m_scene->m_libObjects->FindByName("Col_AntiSubNet"))   // SIM-225: no nets without the library objects
    CWaterGeometry *geom = new CWaterGeometry;
    geom->numMaterials = 1;
    geom->materials = (sMaterial **)EngAlloc(4, 0, 0);
    geom->materials[0] = new sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    sObject *dummy = (sObject *)m_terrain->m_scene->m_libObjects->FindByName("AntiSubNetDummy")->Clone();
    dummy->ChangeParent(this, true);
    dummy->geometry = geom;
    sRefTarget *net = m_terrain->m_scene->m_libObjects->FindByName("Col_AntiSubNet");
    SYSTEMTIME t = m_terrain->m_scene->m_time;
    int date = (t.wYear * 100 + t.wMonth) * 100 + t.wDay;
    int time = t.wHour * 100 + t.wMinute;
    SetVector(dummy->local.t, 0.0f, 0.0f, 0.0f);
    dummy->local.flag = true;
    NetMap::iterator it;
    for (it = m_terrain->m_nets->find(key); it != m_terrain->m_nets->end(); ++it)
    {
        if (it->first != key)
            break;
        SimUnitDates *unit = (SimUnitDates *)it->second->m_owner;
        if (unit->m_startDate <= date && (unit->m_startDate != date || unit->m_startTime <= time) &&
            date <= unit->m_endDate && (unit->m_endDate != date || unit->m_endTime >= time))
            it->second->Place((sObject *)net, dummy, m_originX + SECTOR_SIZE / 2, m_originZ - SECTOR_SIZE / 2);
    }
    if (!dummy->child)
        dummy->parent->RemoveChild(dummy, false, true);
    else
        dummy->UpdateMatrix(1);
}

// FUNCTION: SH3 0x0050a1d0 (2026-11-10 sweep: kept * 1.0f = 10.0f * 0.1f; child loop test through a pointer)
// Building positioning debug mode (g_positioning): the first location of the sector's
// grid cell is moved with the numeric keypad (4/6 longitude, 2/8 latitude, 1/9 heading);
// when it moves, the sector's objects are thrown away and the locations placed again.
bool EditLocations(sCamera *cam, CTerrainSector *sector)
{
    static char text[1024];     // 0x630288
    text[0] = 0;
    int key = LOC_GRID_KEY(sector->m_gridX, sector->m_gridY);
    if (!g_positioning)
        return false;
    bool done = false;
    LocationMap::iterator it;
    for (it = sector->m_terrain->m_locations.find(key); it != sector->m_terrain->m_locations.end(); ++it)
    {
        if (it->first != key)
            break;
        if (done)
            break;
        CLocation *loc = it->second;
        char *file = loc->m_file;
        if (!file)
            continue;
        sInput *input = sInput::Input;
        float lon = (input->keys[VK_NUMPAD6] - input->keys[VK_NUMPAD4]) * 0.0001f + loc->m_long;
        float lat = (input->keys[VK_NUMPAD8] - input->keys[VK_NUMPAD2]) * 0.0001f + loc->m_lat;
        float heading = AddAngles(loc->m_heading, (input->keys[VK_NUMPAD9] - input->keys[VK_NUMPAD1]) * 10.0f * 0.1f);   // FITTED: two constants (recipes item 36)
        done = true;
        sprintf(text, "Positioning Buildings Active\nLocation : %s\nCoords Long %f, Lat %f, Heading %f\n",
                file, lon, lat, heading);
        if (lon != loc->m_long || lat != loc->m_lat || heading != loc->m_heading)
        {
            loc->m_long = lon;
            loc->m_lat = lat;
            loc->m_heading = heading;
            sObject *trash = new CSceneNode(0);
            for (sObject **pc = &sector->child; *pc; )   // FITTED: first read through a pointer (recipes item 5)
            {
                sObject *obj = sector->child;
                sector->RemoveChild(obj, false, false);
                trash->AddChild(obj);
            }
            sector->PlaceLocations();
            trash->DeleteMe();
        }
        cam->WriteText(10, 300, -1, text, 0xffff77ff, -1);
    }
    return g_positioning;
}

// FUNCTION: SH3 0x0050a3f0 (2026-11-10 sweep: proj->z read into a double local, codegen-recipes item 32 family)
// Sets up the terrain vertex program constants (projection, fog, texture tiling, sun,
// ambient, shore transparency) and the terrain pixel shader.  Sectors entirely under water
// are skipped unless the camera is under water.
bool CTerrainSector::Render(sCamera *cam, Transform3D *tr, bool visible)
{
    float c[9][4];
    if (!EditLocations(cam, this))
    {
        if (!visible)
            return false;
        if (m_maxHeight < 0.0f && !g_bUnderwater)
            return false;
        if (m_maxHeight == 8000.0f)
            return false;
    }
    bool reflection = cam != sCamera::camlist;
    terrainProgram.Enable();
    if (terrainProgram.errorText)
    {
        cam->WriteText(10, 300, -1, terrainProgram.errorText, 0xffffffff, -1);
        return false;
    }
    CCameraProjection *proj = CameraProjection(cam);
    ScaleVector(c[0], tr->m[0], proj->x);
    c[0][3] = tr->t[0] * proj->x;
    ScaleVector(c[1], tr->m[1], proj->y);
    c[1][3] = tr->t[1] * proj->y;
    ScaleVector(c[2], tr->m[2], proj->z);
    double z = proj->z; c[2][3] = z * tr->t[2] + proj->w;
    c[3][0] = tr->m[2][0];
    c[3][1] = tr->m[2][1];
    c[3][2] = tr->m[2][2];
    c[3][3] = tr->t[2];
    c[8][2] = 0.1f;
    c[8][3] = 0.2f;
    float end = g_transparencyEnd * cam->zFar;
    c[8][0] = 1.0f / (end - g_transparencyStart * cam->zFar);
    c[8][1] = c[8][0] * end;
    if (!reflection)
        c[8][3] = 1.0f;
    c[4][0] = 1.0f / (sCamera::fogZmax - sCamera::fogZmin);
    c[4][1] = c[4][0] * sCamera::fogZmax;
    c[4][2] = m_terrain->m_types->m_texTilesPerKM * 5.0f;
    c[4][3] = (float)m_terrain->m_types->m_detailTileFactor;
    VectorInverseRotate(*(float (*)[3])c[5], world.m, g_sunDirection);
    c[5][3] = 1.0f;
    c[6][0] = g_sunColor[0];
    c[6][1] = g_sunColor[1];
    c[6][2] = g_sunColor[2];
    c[6][3] = 0.0f;
    c[7][0] = g_sunDir[0];
    c[7][1] = g_sunDir[1];
    c[7][2] = g_sunDir[2];
    c[7][3] = 0.0f;
    sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 9, c);
    g_savedPSMode = sMaterial::PSMode;
    g_savedPS = sMaterial::pGlobalPixelShader;
    if (!reflection)
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, &g_terrainShader);
    else
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, &g_terrainReflectionShader);
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    return true;
}

// FUNCTION: SH3 0x0050a6c0
// Rebuilds the sector for grid cell (x, y): edge flags, terrain type and forest (created
// on first use), the 28x28 height samples (with a one sample border; the date line wraps),
// geometry, and the placed objects.
void CTerrainSector::Build(int x, int y)
{
    if (m_gridX == x && m_gridY == y)
        return;
    m_gridX = x;
    m_gridY = y;
    m_originX = (x - 4320) * SECTOR_SIZE;
    m_originZ = (2160 - y) * SECTOR_SIZE;
    m_edges = 0;
    if (y == 0)
        m_edges = SECTOR_NORTH;
    if (x == 0)
        m_edges |= SECTOR_WEST;
    if (y == m_terrain->m_gridH - 1)
        m_edges |= SECTOR_SOUTH;
    if (x == m_terrain->m_gridW - 1)
        m_edges |= SECTOR_EAST;
    m_type = m_terrain->m_types->GetType(m_originX + SECTOR_SIZE / 2, m_originZ - SECTOR_SIZE / 2);
    m_forest = m_terrain->GetForest(m_type);
    if (!m_forest)
    {
        CMissionDate *mission = (CMissionDate *)m_terrain->m_scene->m_mission;
        int date = mission->m_year * 100 + mission->m_month;
        CTerrainType *def = m_terrain->m_types->Find(date, m_type);
        sRefTarget *object = m_terrain->FindForest(def->m_forest);
        CForest *forest = new CForest(def, m_terrain->m_scene, object);
        m_forest = forest;
        m_terrain->m_forests.push_back(forest);
    }
    for (int i = 0; i < SECTOR_SAMPLES; i++)
    {
        int z;
        if ((m_edges & SECTOR_NORTH) && i == 0)
            z = m_originZ;
        else if ((m_edges & SECTOR_SOUTH) && (i == SECTOR_VERTS || i == SECTOR_VERTS + 1))
            z = m_originZ - SECTOR_SIZE;
        else
            z = m_originZ - i * SECTOR_STEP + SECTOR_STEP;
        double dz = z;
        for (int j = 0; j < SECTOR_SAMPLES; j++)
        {
            int sx;
            if ((m_edges & SECTOR_WEST) && j == 0)
                sx = 21600000 - SECTOR_STEP;
            else if ((m_edges & SECTOR_EAST) && j == SECTOR_VERTS)
                sx = -21600000;
            else if ((m_edges & SECTOR_EAST) && j == SECTOR_VERTS + 1)
                sx = -21600000 + SECTOR_STEP;
            else
                sx = j * SECTOR_STEP - SECTOR_STEP + m_originX;
            m_heights[i][j] = m_terrain->m_tiles->GetHeight(sx, dz);
        }
    }
    UpdateHeights(SECTOR_CELLS);
    UpdateNormals(SECTOR_CELLS);
    geometry->UpdateDrawList(0, 0xffffffff, true);
    sObject *c;
    while ((c = child) != 0)
        RemoveChild(c, false, true);
    PlaceLocations();
    AddForestObjects();
    PlaceMines();
    PlaceNets();
}

inline void VecCopy(float *d, float *s)
{
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}

// FUNCTION: SH3 0x0050a9c0 (fableB4: the class's inline GetSector / DistX, `i` re-used for the row loop, the row computed inside the column loop, the position through a local vector)
// Per frame: purges unused forests every hour, updates the light parameters and moves the
// 7x7 sector window with the player (sectors more than 3 cells away are rebuilt for the
// missing cells), then repositions the sectors relative to the world origin.
void CTerrain::Update(float dt)
{
    m_purgeTimer += dt;
    if (m_purgeTimer >= 3600.0f)
    {
        m_purgeTimer -= 3600.0f;
        PurgeForests();
    }
    if (g_bSceneDirty)
        for (int i = 0; i < m_numSectors; i++)
            m_sectors[i]->geometry->UpdateDrawList(0, 0xffffffff, true);
    if (m_sun)
    {
        m_sun->world.GetColumn(g_sunDirection, 1);
        float *color = ((sLight *)m_sun)->_unk_0xb4;
        g_sunColor[0] = color[0];
        g_sunColor[1] = color[1];
        g_sunColor[2] = color[2];
    }
    sLight *ambient = (sLight *)m_ambient;
    if (ambient)
    {
        g_sunDir[0] = ambient->_unk_0xb4[0];
        g_sunDir[1] = ambient->_unk_0xb4[1];
        g_sunDir[2] = ambient->_unk_0xb4[2];
    }
    int px = 0;
    int pz = 0;
    GetPlayerPos(m_scene, &px, &pz);
    int gx = (px + 21600000) / SECTOR_SIZE;
    int gz = (10800000 - pz) / SECTOR_SIZE;
    if (gz <= 3)
        gz = 3;
    if (gz >= m_gridH - 4)
        gz = m_gridH - 4;
    if ((gx != m_curX || gz != m_curZ || m_curX == 10000) &&
        (abs(px - (m_curX * SECTOR_SIZE - 21600000 + SECTOR_SIZE / 2)) > 3000 ||
         abs(pz - (10800000 - m_curZ * SECTOR_SIZE + SECTOR_SIZE / 2)) > 3000))
    {
        // sectors outside the new window are reused for the missing cells
        CTerrainSector **unused = new CTerrainSector*[m_numSectors];
        memset(unused, 0, m_numSectors * 4);
        int numUnused = 0;
        int i;
        for (i = 0; i < m_numSectors; i++)
        {
            CTerrainSector *sector = m_sectors[i];
            int dx = DistX(gx, sector->m_gridX);
            int dz = __max(gz, sector->m_gridY) - __min(gz, sector->m_gridY);
            if (dx > 3 || dz > 3)
                unused[numUnused++] = sector;
        }
        int used = 0;
        for (i = 0; i < TERRAIN_SECTORS_X; i++)
        {
            for (int col = 0; col < TERRAIN_SECTORS_X; col++)
            {
                int y = gz - 3 + i;
                int x = (gx - 3 + col) % m_gridW;
                if (x < 0)
                    x += m_gridW;
                if (GetSector(x, y))
                    continue;
                unused[used]->Build(x, y);
                if (++used == numUnused)
                    goto done;
            }
        }
    done:
        EngFree(unused);
        m_curX = gx;
        m_curZ = gz;
        for (int j = 0; j < m_numSectors; j++)
        {
            CTerrainSector *sector = m_sectors[j];
            int x = sector->m_originX + SECTOR_SIZE / 2;
            if (x >= 21600000)
                x -= 43200000;
            else if (x < -21600000)
                x += 43200000;
            int z = sector->m_originZ - SECTOR_SIZE / 2;
            if (z > 10800000)
                z -= 21600000;
            else if (z <= -10800000)
                z += 21600000;
            float pos[3];
            SetVector(pos, x * 0.1f, 0.0f, z * 0.1f);
            VecCopy(sector->local.t, pos);
            sector->local.flag = true;
        }
    }
}
__forceinline CLocationRef::~CLocationRef() { m_loc->m_obj->DeleteMe(); if (((sRefTarget *)m_loc->m_obj)->refcount == 1) m_locations->RemoveObject(m_loc); }   // FITTED place (emission order, see Terrain.h); WORKAROUND keyword as before
inline void Ter_L1() {} inline void Ter_L2() { Ter_L2b(); } inline void Ter_L2b() {}  // FITTED (emission order, see line 21)
