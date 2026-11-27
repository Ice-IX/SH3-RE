// TerrainMaps.cpp (name guessed) - low resolution terrain maps for the navigation map.
// Code 0x506050-0x506cef (sh3.exe piece A, game library).
// Reads Data/Terrain/TerMaps.cfg ([TerrainMaps] MapsNo / InitialZoom, [Map1..N] Format,
// Resolution, Tiles, File, ZoomLevels) and draws height-byte images for the navigation map:
// see TerrainMaps.h.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "TerrainMaps.h"
#include "TerUtils.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixMapZoomSort, 1)   // SIM-226
// 0x62fc94 (not static: sh3.exe reloads it after the byte stores of ReadData's column loop)
CTerrainTiles *s_pTiles; int g_tm62fc98[8] = {0};   // FITTED (data layout, fableL17): 32 bytes of .bss at 0x62fc98-0x62fcb8 that no code of sh3.exe references, between s_pTiles and TerUtils' GetTileName buffer 0x62fcb8; name and type unknown

#define FORMAT_ID(a, b, c, d) ((long)(a) | ((long)(b) << 8) | ((long)(c) << 16) | ((long)(d) << 24))

// FUNCTION: SH3 0x00506050
CTerrainMap::CTerrainMap()
{
    m_height = 0;
    m_width = 0;
    m_tilesY = 1;
    m_tilesX = 1;
    m_file = 0;
    m_fp = 0;
    m_scale = 1;
    m_format = -1;
}

// "raw" source: one byte per sample, row 0 at 90 N, column 0 at 180 W, whole
// world in m_width x m_height; out-of-range samples are 0.
// FUNCTION: SH3 0x00506080
bool CTerrainMap::ReadRaw(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY)
{
    *outX = *outY = 0;
    if (!m_fp)
    {
        m_fp = fopen(m_file, "rb");
        if (!m_fp)
            return false;
    }
    float fw = (float)m_width;
    int x0 = (int)((left + TM_HALF_LONG) * fw / (2.0f * TM_HALF_LONG));
    int x1 = (int)((right + TM_HALF_LONG) * fw / (2.0f * TM_HALF_LONG));
    float fh = (float)m_height;
    int y0 = (int)((top + TM_HALF_LAT) * fh / (2.0f * TM_HALF_LAT));
    int y1 = (int)((bottom + TM_HALF_LAT) * fh / (2.0f * TM_HALF_LAT));
    char *line = new char[m_width];
    int row = m_height - y0;
    for (int j = 0; j < h; )
    {
        if (row >= m_height - y1)
            break;
        fseek(m_fp, m_width * row, SEEK_SET);
        fread(line, m_width, 1, m_fp);
        int col = x0;
        for (int i = 0; i < w; )
        {
            if (col >= x1)
                break;
            buf[j * w + i] = (col >= 0 && col < m_width && row >= 0 && row < m_height) ? line[col] : 0;
            i++;
            col = i * zoom / m_scale + x0;
        }
        j++;
        row = j * zoom / m_scale - y0 + m_height;
    }
    delete[] line;
    return true;
}

// "rle" source: never implemented in the game; logs a message and returns a blank image.
// FUNCTION: SH3 0x00506290
bool CTerrainMap::ReadRle(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY)
{
    if (WriteMessage)
        WriteMessage("RLE compression on terrain maps not implemented!");
    *outX = *outY = 0;
    for (int j = 0; j < h; j++)
    {
        for (int i = 0; i < w; i++)
            buf[i] = 0;
        buf += w;
    }
    if (!m_fp)
    {
        m_fp = fopen(m_file, "rb");
        if (!m_fp)
            return false;
    }
    return true;
}

// floor division (rounds toward minus infinity); sh3.exe stores each result once at the join, as a returned value (plain `inline`: a `static inline` helper's local COMDAT counts in the object's code span, fullcheck)
inline int FloorDiv(int a, int b)
{
    int q = a / b;
    return q * b != a ? q - ((a >> 31) & 1) : q;
}

// "data" source: copies the samples straight out of the cached 1-degree terrain tiles (200 map
// units per sample), walking the tiles from the north-west corner, row of tiles by row of tiles.
// FUNCTION: SH3 0x00506330 (pb23: FloorDiv returning one value, the row/column loops as
//   `while (a && b)' (sh3.exe's guard / top test / bottom test shape) over counters j/i (sh3.exe's j*zoom, i*zoom and
//   buf + y*w induction variables, started after the guards), s_pTiles reloaded in the column loop (not static);
//   fableS7: the position inside the first tile is two new variables (`sub' of the product; `left -= ..' adds the negated
//   one), row divides the written-out expression again (not paired with ty / 200), sy right behind the store, lat first)
bool CTerrainMap::ReadData(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY)
{
    if (!s_pTiles)
        return false;
    // tile coordinates (sh3.exe: each result through a register temp, the clamps `mov eax,c / cmp / jg')
    int tLeft = FloorDiv(left, TM_DEG);
    int tRight = FloorDiv(right, TM_DEG);
    int tTop = FloorDiv(top, TM_DEG);
    int tBottom = FloorDiv(bottom, TM_DEG);
    tLeft = __max(tLeft, -179);
    tRight = __min(tRight, 179);
    tTop = __min(tTop, 89);
    tBottom = __max(tBottom, -89);
    int lx = left - tLeft * TM_DEG;     // position inside the first tile
    int ty = top - tTop * TM_DEG;
    int step = m_scale / zoom;
    int col0 = lx / 200;
    *outX = (lx - col0 * 200) * step / 200;
    *outY = step - (ty - ty / 200 * 200) * step / 200 - 1;
    int sy = *outY;
    int row = s_pTiles->m_sizeY - (top - tTop * TM_DEG) / 200 - 1;
    if (row < 0)
        row += s_pTiles->m_sizeY - 1;
    int lat = tTop + 1, x = 0, y = 0;
    for (; lat >= tBottom; lat--)
    {
        int colStart = col0;
        if (colStart < 0)
            colStart += s_pTiles->m_sizeX - 1;
        int sx = *outX;
        int yStart = y;
        for (int lon = tLeft; lon <= tRight; lon++)
        {
            CTerrainTile *tile = s_pTiles->GetTile(lon, lat);
            int xStart = x;
            y = yStart;
            int j = sy;
            int r = j * zoom / m_scale + row;
            while (r < s_pTiles->m_sizeY - 1 && y < h)
            {
                int i = sx;
                int c = i * zoom / m_scale + colStart;
                x = xStart;
                while (c < s_pTiles->m_sizeX - 1 && x < w)
                {
                    buf[y * w + x] = STAB_SEL(tile ? tile->m_data[s_pTiles->m_sizeX * r + c] : 0, tile->m_data[s_pTiles->m_sizeX * r + c]);   // SIM-203: a missing tile reads as deep water
                    x++;
                    i++;
                    c = i * zoom / m_scale + colStart;
                }
                y++;
                j++;
                r = j * zoom / m_scale + row;
            }
            colStart = 0;
            sx = 0;
        }
        x = 0;
        row = 0;
        sy = 0;
    }
    return true;
}

// FUNCTION: SH3 0x005066c0
void CTerrainMaps::SetViewSize(int w, int h)
{
    m_viewW = __min(w, m_bufW);
    m_viewH = __min(h, m_bufH);
}

// The image spans viewW x viewH pixels of `level` map units each, centred on (x, y).
// FUNCTION: SH3 0x00506700
void CTerrainMaps::Update(int x, int y)
{
    CTerrainZoom *z = &m_zooms[m_zoom];
    m_x = x;
    m_y = y;
    if (!z || !z->m_map)
        return;
    CTerrainMap *map = z->m_map;
    int level = z->m_level;
    int dx = m_viewW / 2 * level;
    int dy = m_viewH / 2 * level;
    switch (map->m_format)
    {
    case TMF_DATA:
        map->ReadData(m_buffer, m_bufW, m_bufH, x - dx, y + dy, x + dx, y - dy, level, &m_offX, &m_offY);
        break;
    case TMF_RAW:
        map->ReadRaw(m_buffer, m_bufW, m_bufH, x - dx, y + dy, x + dx, y - dy, level, &m_offX, &m_offY);
        break;
    case TMF_RLE:
        map->ReadRle(m_buffer, m_bufW, m_bufH, x - dx, y + dy, x + dx, y - dy, level, &m_offX, &m_offY);
        break;
    }
}

// FUNCTION: SH3 0x00506840
void CTerrainMaps::SetZoom(int level, bool force)
{
    int zoom = FindZoom(level);
    if (!force && m_zoom == zoom)
        return;
    m_zoom = zoom;
    Update(m_x, m_y);
}

// Parse the [MapN] sections.  Format is compared as a 4-byte tag ("data", "raw", "rle");
// every ZoomLevels entry (comma separated) is inserted into m_zooms in descending order.
// FUNCTION: SH3 0x005068c0
bool CTerrainMaps::LoadConfig(char *cfg)
{
    CIniFile ini(cfg, false);
    char section[32];
    m_mapsNo = ini.GetPrivateProfileInt("TerrainMaps", "MapsNo", 0);
    m_initialZoom = ini.GetPrivateProfileInt("TerrainMaps", "InitialZoom", 0);
    if (m_mapsNo <= 0)
        return false;
    m_maps = new CTerrainMap[m_mapsNo];
    for (int i = 0; i < m_mapsNo; i++)
    {
        sprintf(section, "Map%d", i + 1);
        switch (*(long *)ini.GetPrivateProfileStringPtr(section, "Format", ""))
        {
        case FORMAT_ID('d', 'a', 't', 'a'):
            m_maps[i].m_format = TMF_DATA;
            break;
        case FORMAT_ID('r', 'a', 'w', 0):
            m_maps[i].m_format = TMF_RAW;
            break;
        case FORMAT_ID('r', 'l', 'e', 0):
            m_maps[i].m_format = TMF_RLE;
            break;
        }
        char *s = ini.GetPrivateProfileStringPtr(section, "Resolution", "");
        sscanf(s, "%ld,%ld,%ld", &m_maps[i].m_width, &m_maps[i].m_height, &m_maps[i].m_scale);
        s = ini.GetPrivateProfileStringPtr(section, "Tiles", "");
        sscanf(s, "%ld,%ld", &m_maps[i].m_tilesX, &m_maps[i].m_tilesY);
        s = ini.GetPrivateProfileStringPtr(section, "File", "");
        CTerrainMap *map = &m_maps[i];
        if (!s)
            s = "";
        map->m_file = new char[strlen(s) + 1];
        strcpy(map->m_file, s);
        s = ini.GetPrivateProfileStringPtr(section, "ZoomLevels", "");
        while (atol(s) > 0)
        {
            CTerrainMap *m = &m_maps[i];
            long level = atol(s);
            if (m_zoomsNo < TM_MAX_ZOOMS)
            {
                int j;
                // SIM-226 (B, FixMapZoomSort): the insertion also compares with (and moves) the first level, so the
                // list is sorted largest first whatever order TerMaps.cfg lists them in
                for (j = m_zoomsNo - 1; j > (STAB_FIX(FixMapZoomSort) ? -1 : 0); j--)
                {
                    if (level < m_zooms[j].m_level)
                        break;
                    m_zooms[j + 1] = m_zooms[j];
                }
                j++;
                m_zooms[j].m_level = level;
                m_zooms[j].m_map = m;
                m_zoomsNo++;
            }
            while (*s && *s++ != ',')
                ;
        }
    }
    return true;
}

// FUNCTION: SH3 0x00506b60
//   (was a DIFF: m_buffer stored after the memset's xor eax,eax; matches since pb23 with s_pTiles not static)
CTerrainMaps::CTerrainMaps(char *cfg, CTerrainTiles *tiles, int w, int h)
{
    m_maps = 0;
    m_mapsNo = 0;
    m_zoomsNo = 0;
    for (int i = 0; i < TM_MAX_ZOOMS; i++)
    {
        m_zooms[i].m_level = 0;
        m_zooms[i].m_map = 0;
    }
    m_bufW = m_viewW = w;
    m_y = 0;
    m_x = 0;
    m_zoom = 0;
    m_initialZoom = 0;
    m_offX = 0;
    m_offY = 0;
    m_bufH = m_viewH = h;
    m_buffer = new char[w * h];
    memset(m_buffer, 0, m_bufW * m_bufH);
    s_pTiles = tiles;
    if (LoadConfig(cfg))
    {
        int level = m_initialZoom;
        m_zoom = FindZoom(level);
        Update(m_x, m_y);
    }
}

// FUNCTION: SH3 0x00506c80
CTerrainMaps::~CTerrainMaps()
{
    delete[] m_buffer;
    delete[] m_maps;
    s_pTiles = 0;
}
