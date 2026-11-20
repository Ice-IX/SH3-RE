// TerrainMaps.h - low resolution terrain maps (Data/Terrain/TerMaps.cfg), used by the
// navigation map display. Name of the file is a guess (no __FILE__ string).  Part of sh3.exe
// (game library, code in TerrainMaps.cpp).
//
// CTerrainMaps renders a byte image (one quantised height per pixel, see TerHeights.h) of the
// area around a centre point into m_buffer, at one of several zoom levels.  A zoom level is the
// number of map units per output pixel; each level names the [MapN] source that serves it:
// either the terrain tile cache itself ("data", for close zooms) or a whole-world raw raster.
#ifndef TERRAINMAPS_H
#define TERRAINMAPS_H

#include <stdio.h>

// Coordinates are in 1/120000 degree units (1 degree = 120000), longitude -180..180,
// latitude -90..90.
#define TM_DEG          120000
#define TM_HALF_LONG    21600000    // 180 * TM_DEG
#define TM_HALF_LAT     10800000    //  90 * TM_DEG

enum TerrainMapFormat
{
    TMF_DATA = 0,   // "data": read from the terrain tile cache (TerUtils)
    TMF_RAW  = 1,   // "raw":  one byte per sample, whole world in one file
    TMF_RLE  = 2    // "rle":  not implemented
};

// One [MapN] section of TerMaps.cfg (0x20 bytes).
struct CTerrainMap
{
    int   m_format;     // +0x00 TerrainMapFormat ("Format" key; -1 when unrecognised)
    int   m_width;      // +0x04 Resolution: raster width (raw format: samples across 360 deg)
    int   m_height;     // +0x08 raster height (across 180 deg)
    int   m_tilesX;     // +0x0C Tiles (read, not used by this code)
    int   m_tilesY;     // +0x10
    char *m_file;       // +0x14 File (raw raster path)
    FILE *m_fp;         // +0x18 opened on first read, kept open
    int   m_scale;      // +0x1C Resolution (3rd value): the zoom level at which one source sample maps to one pixel

    CTerrainMap();
    // Fill the w x h byte buffer with the area left..right (west..east) / top..bottom
    // (north..south) in map units, sampled every zoom / m_scale source samples.  *outX / *outY
    // receive the sub-sample pixel offset of the first sample (data format) or 0.
    ~CTerrainMap()
    {
        delete[] m_file;
        if (m_fp)
            fclose(m_fp);
    }

    bool ReadData(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY);
    bool ReadRaw(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY);
    bool ReadRle(char *buf, int w, int h, int left, int top, int right, int bottom, int zoom, int *outX, int *outY);
};

// one zoom level of a [MapN] ZoomLevels list
struct CTerrainZoom
{
    int          m_level;   // map units per pixel
    CTerrainMap *m_map;     // the map that draws this level
};

#define TM_MAX_ZOOMS 16

// The set of terrain maps (owned by CTerrain, m_maps) and the current navigation-map image.
class CTerrainMaps
{
public:
    CTerrainMap *m_maps;                    // +0x00 [MapsNo]
    int          m_mapsNo;                  // +0x04 MapsNo
    int          m_zoomsNo;                 // +0x08
    CTerrainZoom m_zooms[TM_MAX_ZOOMS];     // +0x0C  sorted by descending level
    int          m_x;                       // +0x8C centre of the image, map units (longitude)
    int          m_y;                       // +0x90 centre (latitude, north positive)
    int          m_zoom;                    // +0x94  index into m_zooms
    int          m_initialZoom;             // +0x98 InitialZoom (a level, mapped with FindZoom)
    char        *m_buffer;                  // +0x9C m_bufW x m_bufH height bytes
    int          m_bufW;                    // +0xA0
    int          m_bufH;                    // +0xA4
    int          m_viewW;                   // +0xA8 visible part (<= buffer size)
    int          m_viewH;                   // +0xAC
    int          m_offX;                    // +0xB0 sub-sample offset of the first pixel (from Read*)
    int          m_offY;                    // +0xB4

    CTerrainMaps(char *cfg, class CTerrainTiles *tiles, int w, int h);
    ~CTerrainMaps();

    void SetViewSize(int w, int h);
    void Update(int x, int y);              // recentre on (x, y) and redraw m_buffer
    void SetZoom(int level, bool force);    // switch to the zoom serving `level` and redraw
    bool LoadConfig(char *cfg);

    // index of the first zoom (descending order) whose level is <= `level`, clamped
    int FindZoom(int level)
    {
        int i;
        for (i = 0; i < m_zoomsNo - 1; i++)
            if (level >= m_zooms[i].m_level)
                break;
        return __max(0, __min(m_zoomsNo, i));
    }
};

#endif
