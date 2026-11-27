// TerUtils.cpp - terrain tile utilities: RLE decoding, height (de)quantisation, Bezier upsampling of the height grid and the terrain tile cache.
#include "../Stability/Stability.h"
// Code 0x506cf0-0x5081af (sh3.exe piece A, game library).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "TerUtils.h"
#include <math.h>
inline int FastFloatToIntT(float f) { f += 8388608.0f; return *(int*)&f & 0x7fffff; }   inline void GetMapSquare(double x, double z, int* lonSq, int* latSq, int* subX, int* subZ, float* offX, float* offZ) { *lonSq = FastFloatToIntT((float)floor((x + 21600000.0) * 8.333333333333334e-06)) - 180; *latSq = FastFloatToIntT((float)ceil((z + 10800000.0) * 8.333333333333334e-06)) - 90; double dx = fabs(x - *lonSq * 120000.0); double dz = fabs(*latSq * 120000.0 - z); double fx = floor(dx * 0.005); double fz = floor(dz * 0.005); *subX = FastFloatToIntT((float)fx); *subZ = FastFloatToIntT((float)fz); *offX = dx - fx * 200.0; *offZ = dz - fz * 200.0; }   // FITTED (pb25): MissionGenerator.cpp's 0x4bc480 body, inline there too; sh3.exe's GetHeight packs lat into a dead slot, which cl does only when it has the callee's body (the out-parameters do not escape, codegen-recipes item 116)
// Run-length decoders of the tile files: a count (char / short) n > 0 repeats the next byte n times, n < 0 copies -n literal bytes.  Return the bytes written.
// FUNCTION: SH3 0x00506cf0
int RleDecode8(char *dst, char *src, int len)
{
    char *start = dst;
    while (len > 0)
    {
        char n = *src++;
        len--; STAB_RETV(n == -128 || (n > 0 ? len < 1 : -n > len) || dst - start + (n > 0 ? n : -n) > 126 * 126, -1)   // SIM-204: a run past the source or the 126x126 height tile, or the -128 count: an error size
        if (n > 0)
        {
            memset(dst, *(unsigned char *)src++, n);
            len--;
        }
        else if (n < 0)
        {
            n = -n;
            memcpy(dst, src, n);
            src += n;
            len -= n;
        }
        dst += n;
    }
    return dst - start;
}

// FUNCTION: SH3 0x00506da0
int RleDecode16(char *dst, char *src, int len)
{
    char *start = dst;
    while (len > 0)
    {
        STAB_RETV(len < 2, -1)   // SIM-204: a cut count (A2-EXE-18: tested before the count is read)
        short n = *(short *)src;
        len -= 2; STAB_RETV(n == -32768 || (n > 0 ? len < 1 : -n > len) || dst - start + (n > 0 ? n : -n) > 601 * 601, -1)   // SIM-204: a run past the source or the 601x601 mask, or the -32768 count: an error size
        src += 2;
        if (n > 0)
        {
            memset(dst, *(unsigned char *)src++, n);
            len--;
        }
        else if (n < 0)
        {
            n = -n;
            memcpy(dst, src, n);
            src += n;
            len -= n;
        }
        dst += n;
    }
    return dst - start;
}

// 0x530ac0: height in metres of every quantised height byte (s_heights), HEIGHT_MIN / HEIGHT_MAX / HEIGHT_SEA_IDX and
#include "TerHeights.h"   // QuantizeHeight: a header Terrain.cpp includes too (sh3.exe has the table a second time in Terrain.obj, 0x5314f0; fableL4)
// (the lines below keep the EngAlloc __LINE__ values: the table stood here)
//
// Terrain tiles.  The world height map is cut into 1 x 1 degree tiles, stored per tile in
// Data/Terrain/Data/<name>/ (<name> from GetTileName, e.g. "E010N54").  Map coordinates are the
// terrain's integer units, 120000 per degree (GetMapSquare: x = longitude, z = latitude, north
// positive), so a tile is 120000 x 120000 units.  A loaded tile (LoadTile) holds 601 x 601
// quantised height bytes, one sample every 200 units (600 cells + the shared border):
//   <name>RS.RL   126 x 126 coarse height bytes (120 cells + 3-sample border on each side),
//                 8-bit RLE, int unpacked size in front;
//   <name>MK.RL2  601 x 601 land/water mask bytes, 16-bit RLE, int unpacked size in front.
// The coarse heights are decoded to metres, upsampled x5 with bicubic Bezier patches, forced to
// the coastline mask (ApplyMask), and quantised back to bytes (TerHeights.h).  CTerrainTiles keeps
// the most recently used tiles (CTerrain asks for 24), and GetHeight interpolates a height in
// metres anywhere on the map.  Tiles at 85 N and beyond get a random polar ice cap (AddPolarIce).
// Map units are metres (Terrain.cpp converts scene positions, 10 m units, with * 10 and heights
// with * 0.1), so the game's globe has 120 km per degree and a sample every 200 m.
//
#ifdef CP_ENABLED                   // community-patch hook (stiebler.shallow_water_asdic, WP8; docs/community-patches/PLAN.md)
#include "../CommunityPatches/CPStieblerSim.h"
#else                               // the byte-identical build: nothing (no include: it takes a $L number)
#define CP_ASDIC_HEIGHT(h)
#endif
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

#define TILE_HEIGHT_RES 126         // quantised heights per tile side (120 + 6 border)
#define TILE_HEIGHT_N   120
#define TILE_UPSAMPLE   5
#define TILE_HEIGHT_SIZE (TILE_HEIGHT_RES * TILE_HEIGHT_RES)
#define TILE_MASK_SIZE  (TT_TILE_SIZE * TT_TILE_SIZE)

#define SEA_FLOOR       (-16.0f)    // height forced on water samples
#define LAND_MIN        4.0f        // height forced on land samples

// height data: <tile>RS.RL  (int unpacked size, then 8-bit RLE stream)
// mask data:   <tile>MK.RL2 (int unpacked size, then 16-bit RLE stream)
// (QuantizeHeight, the quantiser of a height in metres to the nearest s_heights entry at or above it: TerHeights.h)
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
//
//
//
//
//
//
// (padding: keeps the EngAlloc __LINE__ values of the original)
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

// (padding: keeps the EngAlloc __LINE__ values of the original)
//
//
//
//
//
//
//
//
// Read a whole file from `offset` on into a new[] buffer (plain stdio, not the big-file
// manager); 0 when the file is missing, shorter than offset, or the read comes up short.
// FUNCTION: SH3 0x00506e40
char *LoadFilePart(char *file, int offset)
{
    long fileSize = GetFileSize(file);
    if (!fileSize || fileSize < offset)
        return 0;
    int size = fileSize - offset;
    char *data = new(__FILE__, __LINE__) char[size];
    if (!data)
        return 0;
    FILE *fp = fopen(file, "rb"); STAB_DO(if (!fp) { delete[] data; return 0; })   // SIM-224: an unreadable file
    fseek(fp, offset, SEEK_SET);
    int read = fread(data, 1, size, fp);
    fclose(fp);
    if (read != size)
    {
        delete[] data;
        return 0;
    }
    return data;
}
// (padding: keeps the EngAlloc __LINE__ values of the original)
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
// DecodeHeights: size x size height bytes -> new[] heights in metres (s_heights lookup).
// EncodeHeights: the inverse, each height quantised to the nearest table entry at or above it.
// FUNCTION: SH3 0x00506ed0
float *DecodeHeights(unsigned char *src, int size)
{
    if (!src)
        return 0;
    int n = size * size;
    float *out = new(__FILE__, __LINE__) float[n];
    if (!out) return out;
    for (int i = 0; i < n; i++) out[i] = s_heights[src[i]];
    return out;
}

// FUNCTION: SH3 0x00506f90
unsigned char *EncodeHeights(float *src, int size)
{
    if (!src) return 0;
    int n = size * size; unsigned char *out = new(__FILE__, __LINE__) unsigned char[n];
    if (!out)
        return out;
    for (int i = 0; i < n; i++)
        out[i] = QuantizeHeight(src[i]);
    return out;
}
// (padding: keeps the EngAlloc __LINE__ values of the original)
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
// Upsample an n x n cell height grid (src: (n + 6)^2 samples, a 3-sample border round the
// cells) by k: every cell becomes a bicubic Bezier patch through its 4 x 4 neighbourhood,
// sampled k x k times, giving (n * k + 1)^2 heights.  LoadTile: n = 120, k = 5 -> 601 x 601.
// STUB: SH3 0x00507670 (logic complete; fableS3: the loops run from 3 to n + 4 (sh3.exe's `cmp eax, 3' guard and m - 3 counts), the output origin is two running variables, the 4x4 copy indexes src directly (16 straight moves, frame 0x94 as sh3.exe); left: the colourer gives sh3.exe k / dim / stride / out the callee-saved registers, ours k / n / src / the IAT pointer)
float *UpsampleHeights(float *src, int n, int k)
{
    int dim = n * k + 1;
    int stride = n + 6;
    if (!n || !k || k == 1 || !src)
        return 0;
    float *out = new(__FILE__, __LINE__) float[dim * dim];
    if (!out)
        return 0;

    float *patch = new(__FILE__, __LINE__) float[k * k];
    int oy = 0;
    for (int y = 3; y < n + 4; y++)
    {
        int ox = 0; float *volatile p0 = src + (y - 1) * stride + 2, *p1 = src + y * stride + 2, *volatile p2 = src + (y + 1) * stride, *volatile p3 = src + (y + 2) * stride + 4;   // FITTED: length device: row pointers p0..p3 (p0 / p2 / p3 volatile, biases 2 / 2 / 0 / 4) give sh3.exe's 1035 bytes; same loads
        for (int x = 3; x < n + 4; x++, p0++, p1++, p2++, p3++)
        {
            float ctrl[16];
            for (int c = 0; c < 4; c++)
            {
                ctrl[c] = p0[c];
                ctrl[4 + c] = p1[c];
                ctrl[8 + c] = p2[c + 2];
                ctrl[12 + c] = p3[c - 2];
            }
            BezierPatch(ctrl, patch, k - 1);
            for (int j = 0; j < k; j++)
            {
                if (oy + j >= dim)
                    break;
                for (int i = 0; i < k; i++)
                {
                    if (ox + i >= dim)
                        break;
                    out[(oy + j) * dim + ox + i] = patch[j * k + i];
                }
            }
            ox += k;
        }
        oy += k;
    }
    delete[] patch;
    return out;
}
// Force the coastline mask onto the heights: 0 = water (at most -16 m), 1 = land (at least 4 m), other values keep the height.
// FUNCTION: SH3 0x00507090
void ApplyMask(float *heights, char *mask, int n)
{
    for (int i = 0; i < n; i++)
    {
        float h = heights[i];
        if (mask[i] == 0 && h > SEA_FLOOR)
            heights[i] = SEA_FLOOR;
        else if (mask[i] == 1 && h < LAND_MIN)
            heights[i] = LAND_MIN;
    }
}
// One bicubic Bezier patch through a 4 x 4 grid of control heights (Kernel's Bezier helpers, columns then rows): (n + 1)^2 samples.
// FUNCTION: SH3 0x005070f0
void BezierPatch(float *ctrl, float *out, int n)
{
    float tan0, tan1, tan2, tan3, rtan, p[4]; Quat c0, c1, c2, c3, row;   // scalars, not arrays: sh3.exe reuses ret0..3's slots for i/n/j/r
    float ret0 = GetDefBezierTangents(ctrl, 4, 4, 1, &tan0);
    float ret1 = GetDefBezierTangents(ctrl + 1, 4, 4, 1, &tan1);
    float ret2 = GetDefBezierTangents(ctrl + 2, 4, 4, 1, &tan2);
    float ret3 = GetDefBezierTangents(ctrl + 3, 4, 4, 1, &tan3);
    GetBezierCoefs(c0, ctrl[4], ctrl[8], tan0, ret0);
    GetBezierCoefs(c1, ctrl[5], ctrl[9], tan1, ret1);
    GetBezierCoefs(c2, ctrl[6], ctrl[10], tan2, ret2);
    GetBezierCoefs(c3, ctrl[7], ctrl[11], tan3, ret3);
    int k = 0;
    for (int i = 0; i <= n; i++)
    {
        float t[3];     // t, t^2, t^3 as one frame object (re/docs/c2-internals.md "Frame slots")
        t[0] = (float)i / (float)n;
        t[1] = t[0] * t[0]; t[2] = t[1] * t[0];
        p[0] = c0.z * t[2] + c0.y * t[1] + c0.x * t[0] + c0.w;
        p[1] = c1.z * t[2] + c1.y * t[1] + c1.x * t[0] + c1.w;
        p[2] = c2.z * t[2] + c2.y * t[1] + c2.x * t[0] + c2.w;
        p[3] = c3.z * t[2] + c3.y * t[1] + c3.x * t[0] + c3.w;
        float r = GetDefBezierTangents(p, 4, 1, 1, &rtan);
        GetBezierCoefs(row, p[1], p[2], rtan, r);
        for (int j = 0; j <= n; j++, k++)   // FITTED: k++ in the loop header puts inc eax (j) before inc esi (k)
        {
            float s = (float)j / (float)n;
            float s2 = s * s;
            float s3 = s2 * s;
            out[k] = row.z * s3 + row.y * s2 + row.x * s + row.w;
        }
    }
}
// Tile directory/file name from integer degrees: "W"/"E" + 3-digit longitude (lon <= 0 is west), "S"/"N" + 3-digit latitude.  Static buffer.
// FUNCTION: SH3 0x00507350
char *GetTileName(int lon, int lat)
{
    static char s_name[256];
    char latName[256];
    char lonName[256];
    if (lon <= 0)
        sprintf(lonName, "W%03d", abs(lon));
    else
        sprintf(lonName, "E%03d", lon);
    if (lat < 0)
        sprintf(latName, "S%03d", abs(lat));
    else
        sprintf(latName, "N%03d", lat);
    sprintf(s_name, "%s%s", lonName, latName);
    return s_name;
}

// FUNCTION: SH3 0x005073f0
CTerrainTile::CTerrainTile(sAutoList **list) : sAutoList(list)
{
    m_id = m_long = m_lat = TT_NO_COORD;
    m_data = 0;
}
// Cache of at most maxCount tiles, each TT_TILE_SIZE (601) samples square.
// FUNCTION: SH3 0x00507420
CTerrainTiles::CTerrainTiles(int maxCount)
{
    m_count = 0;
    m_tiles = 0;
    m_maxCount = maxCount;
    m_sizeY = m_sizeX = TT_TILE_SIZE;
    m_loaded = false;
}

// FUNCTION: SH3 0x00507450
CTerrainTiles::~CTerrainTiles()
{
    m_count = 0;
    while (m_tiles)
        delete m_tiles;
}

// FUNCTION: SH3 0x00507480
void CTerrainTiles::Flush()
{
    m_count = 0;
    while (m_tiles)
        delete m_tiles;
    m_loaded = false;
}

// uniform random number in [0, 1)
static inline float RandomUnit()
{
    return (float)(Random32() * (1.0 / 4294967296.0));
}
// Polar ice: north of 85 N the whole tile becomes random heights of table index 56..71 (16..46 m); the 85 N tile gets a band of random depth (3..50 samples, changing every second column) from its north edge.  Seeded with m_id (repeatable), the global seed restored.
// FUNCTION: SH3 0x005074b0 (pin pass: MATCH with the zero-trip pin on the brace line; without it sh3.exe adds m_data to m_sizeX * y before indexing with x and uses ecx/edx the other way round in the lat == 85 branch)
void CTerrainTiles::AddPolarIce(CTerrainTile *tile)
{ for (int zp0 = 0; zp0 < 0; zp0++) ;   // FITTED (pin pass): one zero-trip loop with its own local, code-free: the IL-local count that the m_data + m_sizeX * y operand order and the lat == 85 ecx/edx tie read (codegen-recipes items 82, 94)
    if (tile->m_lat > 85)
    {
        unsigned int seed = Random32();
        RandomSeed(tile->m_id);
        for (int x = 0; x < m_sizeX; x++)
            for (int y = 0; y < m_sizeY; y++)
                *(tile->m_data + m_sizeX * y + x) = '8' - (int)(RandomUnit() * -16.0);
        RandomSeed(seed);
    }
    else if (tile->m_lat == 85)
    {
        unsigned int seed = Random32();
        RandomSeed(tile->m_id);
        int depth = 25;
        for (int x = 0; x < m_sizeX; x++)
        {
            if (x % 2 == 0)
            {
                depth += -6 - (int)(RandomUnit() * -12.0);
                if (depth < 0)
                    depth = 3;
                else if (depth > 50)
                    depth = 47;
            }
            for (int y = 0; y < depth; y++)
            {
                unsigned char c = '8' - (int)(RandomUnit() * -16.0);
                if (c >= '0')
                    *(tile->m_data + m_sizeX * y + x) = c;
            }
        }
        RandomSeed(seed);
    }
}

// FUNCTION: SH3 0x00507a80
// CTerrainTile::`scalar deleting destructor'

// (padding: keeps the EngAlloc __LINE__ values of the original)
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
//
//
//
//
//
//
// Load one tile through the big-file manager (see the pipeline at the top of the file).  Every
// failure (missing file, wrong unpacked size, out of memory, RLE size mismatch) logs an
// "ERROR!" line through WriteMessage and returns 0.  The new tile is linked at the cache head.
// FUNCTION: SH3 0x00507ac0
CTerrainTile *CTerrainTiles::LoadTile(int lon, int lat)
{
    char buf[512];
    char *data;
    char *maskData;
    char *name = GetTileName(lon, lat);
    sprintf(buf, "Data/Terrain/Data/%s/%sRS.RL", name, name);
    data = 0;
    int size = CIBigFileManager::ms_pIBFManager->FileRead(buf, 0, 0, &data);
    if (size <= 0)
    {
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed reading height data for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    if (!*(int *)data || *(int *)data != TILE_HEIGHT_SIZE)
    {
        delete[] data;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed decompressing height data for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    char *heights = new(__FILE__, __LINE__) char[*(int *)data];
    if (!heights)
    {
        delete[] data;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed allocating height data memory for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    if (RleDecode8(heights, data + 4, size - 4) != TILE_HEIGHT_SIZE)
    {
        delete[] data;
        delete[] heights;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed decompressing height data for tile %s, different size!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    delete[] data;
    // (padding: keeps the EngAlloc __LINE__ values of the original)
    //
    //
    //
    //
    //
    //
    //
    // coarse heights unpacked (126 x 126 bytes); now the 601 x 601 land/water mask
    sprintf(buf, "Data/Terrain/Data/%s/%sMK.RL2", name, name);
    maskData = 0;
    size = CIBigFileManager::ms_pIBFManager->FileRead(buf, 0, 0, &maskData);
    if (size <= 0)
    {
        delete[] heights;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed reading mask data for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    if (!*(int *)maskData || *(int *)maskData != TILE_MASK_SIZE)
    {
        delete[] heights;
        delete[] maskData;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed decompressing mask data for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    char *mask = new(__FILE__, __LINE__) char[*(int *)maskData];
    if (!mask)
    {
        delete[] heights;
        delete[] maskData;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed allocating mask data memory for tile %s!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    if (RleDecode16(mask, maskData + 4, size - 4) != TILE_MASK_SIZE)
    {
        delete[] heights;
        delete[] maskData;
        delete[] mask;
        if (WriteMessage)
        {
            sprintf(buf, "ERROR! Failed decompressing mask data for tile %s, different size!!!", name);
            WriteMessage(buf);
        }
        return 0;
    }
    delete[] maskData;
    // (padding: keeps the EngAlloc __LINE__ values of the original)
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
    // metres -> x5 Bezier upsampling -> coastline mask -> requantised 601 x 601 bytes
    float *coarse = DecodeHeights((unsigned char *)heights, TILE_HEIGHT_RES);
    delete[] heights;
    float *fine = UpsampleHeights(coarse, TILE_HEIGHT_N, TILE_UPSAMPLE);
    delete[] coarse;
    ApplyMask(fine, mask, TILE_MASK_SIZE);
    delete[] mask;
    unsigned char *bytes = EncodeHeights(fine, TT_TILE_SIZE);
    delete[] fine;
    CTerrainTile *tile = new(__FILE__, __LINE__) CTerrainTile(&m_tiles);
    tile->m_lat = lat;
    tile->m_long = lon;
    tile->m_data = (char *)bytes;
    m_count++;
    if (tile->m_lat >= 85)
        AddPolarIce(tile);
    return tile;
}

// The tile with integer corner (lon, lat), loaded on a miss.  A full cache drops its least
// recently used tile (the list tail); a hit moves the tile to the list head.
// FUNCTION: SH3 0x00507ea0
CTerrainTile *CTerrainTiles::GetTile(int lon, int lat)
{
    char msg[128];
    CTerrainTile *tile;
    for (tile = (CTerrainTile *)m_tiles; tile; tile = (CTerrainTile *)tile->next)
        if (tile->m_long == lon && tile->m_lat == lat)
            break;
    if (!tile)
    {
        if (m_count == m_maxCount)
        {
            sAutoList *last;
            for (last = m_tiles; last; last = last->next)
                if (!last->next)
                    break;
            delete last;
            m_count--;
        }
        tile = LoadTile(lon, lat);
    }
    else if (tile != m_tiles)
    {
        tile->Remove();
        tile->Link(&m_tiles);
    }
    if (!tile && WriteMessage)
    {
        sprintf(msg, "ERROR! Terrain tile at long=%ld and lat=%ld could not be loaded!!!", lon, lat);
        WriteMessage(msg);
    }
    return tile;
}

// Terrain height in metres at map position (x, z): the 200-unit sample cell is split along its
// diagonal into two triangles and the height is interpolated linearly on the triangle holding
// the point (0.005 = 1/200).
// FUNCTION: SH3 0x00507f70 (each return assigns its result to the float h: the assignment narrows the value (c2 IL op 269, as a (float) cast or a float local would) after the final add, so h2 / h3 stay on the x87 stack and are popped after it, as in sh3.exe; codegen-recipes item 139)
float CTerrainTiles::GetHeight(double x, double z)
{
    int lon, lat, sx, sz;
    float fx, fz;
    GetMapSquare(x, z, &lon, &lat, &sx, &sz, &fx, &fz);
    CTerrainTile *tile = GetTile(lon, lat); STAB_RETV(!tile, SEA_FLOOR)   // SIM-203: a tile that could not be loaded: sea floor
    unsigned char *p = &((unsigned char *)tile->m_data)[m_sizeX * sz + sx];
    float h = s_heights[p[0]]; CP_ASDIC_HEIGHT(h)
    if (fx == 0.0f && fz == 0.0f)
        return h;
    float h1 = s_heights[p[1]];
    float h2 = s_heights[p[m_sizeX]];
    if (fx + fz <= 200.0f)
        return h = ((h1 - h) * fx + (h2 - h) * fz) * 0.005f + h;
    float h3 = s_heights[p[m_sizeX + 1]];
    return h = ((h2 - h3) * (200.0f - fx) + (h1 - h3) * (200.0f - fz)) * 0.005f + h3;
}

// The four sample heights (metres) of the cell holding (x, z).
// FUNCTION: SH3 0x005080b0
void CTerrainTiles::GetCorners(double x, double z, float *h00, float *h10, float *h11, float *h01)
{
    int lon, lat, sx, sz;
    float fx, fz;
    GetMapSquare(x, z, &lon, &lat, &sx, &sz, &fx, &fz);
    CTerrainTile *tile = GetTile(lon, lat); STAB_DO(if (!tile) { *h00 = *h10 = *h01 = *h11 = SEA_FLOOR; return; })   // SIM-203
    unsigned char *p = &((unsigned char *)tile->m_data)[m_sizeX * sz + sx];
    *h00 = s_heights[p[0]];
    *h10 = s_heights[p[1]];
    *h01 = s_heights[p[m_sizeX]];
    *h11 = s_heights[p[m_sizeX + 1]];
}

// Height (metres) of sample (x, y) of tile (lon, lat); y counts from the tile's north edge.
// FUNCTION: SH3 0x00508170
float CTerrainTiles::GetSample(int lon, int lat, int x, int y)
{
    CTerrainTile *tile = GetTile(lon, lat); STAB_RETV(!tile, SEA_FLOOR)   // SIM-203
    return s_heights[((unsigned char *)tile->m_data)[m_sizeX * y + x]];
}
