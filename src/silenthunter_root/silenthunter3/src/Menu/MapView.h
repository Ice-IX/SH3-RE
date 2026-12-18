// MapView.h -- the navigation / attack map views (NavMap.cpp, sh3.exe 0x4a3570-0x4a9d1f), used by NavMap.cpp and
// the map pages (SH3/Pages/PagesF_ext.h).  Needs Kernel.h first.
#ifndef MENU_MAPVIEW_H
#define MENU_MAPVIEW_H

#include "../DrawLib/DrawingBase.h"   // CDrawing, CDrawingLayer (~CMapView deletes its drawing)

class CIniFile;
struct sUnitContact;
class CMapTools;

// The map views (base map 0x529198, attack map 0x529260, navigation map 0x5292d8).  CMapView, CAttackMapView and
// CNavMapView are these classes themselves (their GetName: "Base map", "Attack map", "Navigation map"), not
// views of other classes (the cleanup inventory's ...View row excludes their names).
#pragma pack(push, 4)               // the doubles at +0x58 would 8-align the members after the vptr
class CMapView {
public:
    virtual ~CMapView();                                        // 0
    virtual char* GetName();                                    // 1
    virtual int GetCommand();                                   // 2
    virtual void Reset();                                       // 3  0x4a3c70
    virtual void Action(float dt);                              // 4  0x4a3ca0
    virtual void Draw(void* cam) {}                             // 5  vftable 0x529198: the fold survivor 0x516bd0
    virtual void Release() {}                                   // 6  vftable 0x529198: the fold survivor 0x4c4d80
    virtual bool ResetView();                                   // 7  0x4a8330
    virtual int OnCommand(unsigned int msg, unsigned int cmd);  // 8  0x4a37a0
    virtual void SetScreenRect(float l, float t, float r, float b);  // 9  0x4a3e10
    virtual void Center(double x, double z, bool absolute, bool update);   // 10 0x4a9a60
    virtual void Recenter();                                    // 11 0x4a3e50
    virtual bool ScreenToMap(float* x, float* y);               // 12 0x4a3bb0
    virtual x87float ScreenToMapX(float x);                      // 13 0x4a3af0
    virtual x87float ScreenToMapY(float y);                      // 14 0x4a3b10
    virtual bool MapToScreen(float* x, float* y);               // 15 0x4a3b30
    virtual float MapToScreenX(double x);                       // 16 0x4a3ab0
    virtual float MapToScreenY(double z);                       // 17 0x4a3ad0
    virtual void SetCursor(float* pos);                         // 18 0x4a58e0
    virtual void ShowCursor(bool show);                         // 19 0x4a3c30
    virtual void Track(float x, float y, int flags);            // 20 0x4a3900
    virtual bool ZoomIn(bool wrap);                             // 21 0x4a3930
    virtual bool ZoomOut(bool wrap);                            // 22 0x4a3970
    virtual void Zoom(bool in, bool wrap, bool b);              // 23 0x4a39b0
    virtual void SetZoom(bool in);                              // 24 0x4a3a20
    virtual long GetRange() { return 1; }                       // 25 vftable 0x529198: the fold survivor 0x482d60
    float GetCursorX();                                        // 0x4a5960
    float GetCursorY();                                         // 0x4a5980
    CMapView(int id, CIniFile* ini, int width);                 // 0x4a81b0
    bool LoadConfig(CIniFile* ini, int width);                  // 0x4a5560
    void AddBitmap(char* tga, float x, float y, float r, float b, float u0, float v0, float u1, float v1,
                   int texW, int texH, int color, float border);     // 0x4a5a10
    void DrawContacts(sCamera* cam, bool click);                // 0x4a6c20
    void DrawScale(sCamera* cam, long range);                   // 0x4a4480
    void DrawGrid(sCamera* cam, float range, int width, float sx, float sy);   // 0x4a4620
    void DrawCoarseGrid(sCamera* cam);                          // 0x4a4ef0
    void DrawVector(sCamera* cam, float x0, float y0, float x1, float y1, float* color, float ext); // 0x4a4290
    bool DrawMarker(sCamera* cam, float x, float y, float* color, bool test);  // 0x4a4360
    void DrawRuler(sCamera* cam, long range, int steps);        // 0x4a5f20
    void DrawTerrain(sCamera* cam);                             // 0x4a66e0
    void DrawTorpedoes(sCamera* cam);                           // 0x4a4820
    void AddMask(sMaterial* mat, float l, float t, float r, float b, unsigned int color);  // 0x4a5e60
    bool DrawSymbol(sCamera* cam, float x, float y, char (*labels)[0x20], sMaterial* mat, float* color,
                    float* dir, bool selected, bool hover);       // 0x4a3eb0
    bool DrawShape(sCamera* cam, float x, float y, char* label, sMaterial* mat, float* color, float* dir,
                   bool selected, bool hover);                     // 0x4a61a0
    void DrawSensorArcs(sCamera* cam, struct sUnitContact* c, float x, float y);   // 0x4a7ec0
    int m_unused_04;                    // +0x04  no access in Menu (MapView.cpp, NavMap.cpp, AttackMap.cpp) or the pages
    int m_id;                           // +0x08
    float m_x, m_y;                     // +0x0c
    float m_w, m_h;                     // +0x14 viewport
    float m_majorX, m_majorY, m_minorX, m_minorY; // +0x1c "MajorSqrs", "MinorSqrs"
    int m_width;                        // +0x2c
    float m_marginX, m_marginY;         // +0x30 the margins centring the grid in the viewport
    float m_scrLeft, m_scrTop, m_scrRight, m_scrBottom;         // +0x38 screen rect
    float m_mapLeft, m_mapTop, m_mapRight, m_mapBottom;         // +0x48 map rect
    double m_centerX, m_centerZ;        // +0x58 the view centre
    int m_zoom;                         // +0x68
    int m_nZooms;                       // +0x6c
    int* m_zooms;                       // +0x70
    int m_defZoom;                      // +0x74
    int m_symbolZoom, m_groupsZoom, m_cityZoom, m_kriegZoom, m_harborZoom; // +0x78 zoom indices of "SymbolZoom" .. "HarborZoom"
    float m_offX, m_offY;               // +0x8c map -> screen
    float m_scaleX, m_scaleY;           // +0x94
    float m_sOffX, m_sOffY;             // +0x9c screen -> map
    float m_sScaleX, m_sScaleY;         // +0xa4
    bool m_noTool;                      // +0xac no map tool active
    bool m_plotCourse;                  // +0xad CMD_Plot_course pending
    float m_scrollX, m_scrollY;         // +0xb0 scroll speed for the next Action (px/s)
    CDrawing* m_drawing;                // +0xb8
    void FreeDrawing() { delete m_drawing; }   // the destructor's delete as an in-class inline (name is ours); same code in ~CMapView
    CDrawingLayer* m_bgLayer;           // +0xbc "Background"
    CDrawingLayer* m_terrainLayer;      // +0xc0 "Terrain"
    CDrawingLayer* m_depthsLayer;       // +0xc4 "Depths"
    CDrawingLayer* m_locLayer;          // +0xc8 "Locations"
    CDrawingLayer* m_guidesLayer;       // +0xcc "Guides"
    CDrawingLayer* m_scaleLayer;        // +0xd0 "ScaleAndLegend"
    CDrawingLayer* m_unitsLayer;        // +0xd4 "Units"
    CDrawingLayer* m_toolsLayer;        // +0xd8 "Tools"
    CDrawingLayer* m_maskLayer;         // +0xdc "Mask"

    void InitLayers();                                          // 0x4a5440
    void UpdateLayers(float l, float t, float r, float b);      // 0x4a9190
};
#pragma pack(pop)

// The attack map (vtable 0x529260).
class CAttackMapView : public CMapView {
public:
    CAttackMapView(int id, CIniFile* ini, int width);           // 0x4a86a0
    virtual char* GetName();
    virtual void Action(float dt);
    virtual void Draw(void* cam);
    void Project(float* v, float x, float z);
    void DrawAttackView(sCamera* cam);                          // 0x4a7190
    Transform3D m_xform;                // +0xe0 the player's world transform
    int m_unused_114;                   // +0x114 (size 0x118: CreateMapViews); no access in Menu or the pages
    virtual void Recenter();
    virtual long GetRange();
};

// The navigation map (vtable 0x5292d8).
class CNavMapView : public CMapView {
public:
    CNavMapView(int id, CIniFile* ini, int width);              // 0x4a8840
    virtual ~CNavMapView();
    virtual char* GetName();
    virtual void Action(float dt);
    virtual void Release();
    virtual bool ResetView();
    virtual int OnCommand(unsigned int msg, unsigned int cmd);
    virtual void Recenter();
    virtual void SetZoom(bool in);
    virtual long GetRange();
    virtual void ZoomStep(bool in, bool wrap);                  // 26
    virtual void Draw(void* cam);
    void DrawUnits(sCamera* cam, bool click);                   // 0x4a8990
    CMapTools* m_tools;                 // +0xe0
    bool m_altCursors;                  // +0xe4  Action picks the alternate cursor of each tool (10..15); the
                                        //        navigation page sets it from its option check box 0x311a000a
};

#endif
