// NavMap.cpp -- sh3.exe 0x4a3570-0x4a9d1f (TU boundaries: Menu/TU_MAP.md): the map views.
// Image: sh3.exe.  The navigation map and the attack map; an overview of how they work is the comment block
// after the MapQuad.cpp declarations below.  This file keeps its line count (blank padding lines; comments
// replace blank lines or sit at line ends).  MenuStub.h is still included, unused.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "TVector.h"
#include "../Kernel/Kernel.h"
#include "../FileManager/FileManager.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I
#include "../SimData/SimData.h"
#include "../DrawLib/DrawingBase.h"
#include "MenuStub.h"
#include "../game/Locations.h"
#ifdef CP_ENABLED                           // community-patch options (docs/community-patches/PLAN.md, WP2)
#include "../CommunityPatches/CPTycho.h"
#else                                       // the byte-identical build: the vanilla tokens (no include: it takes a $L number)
#define CP_TYCHO(field, vanilla)            vanilla
#define CP_TYCHO_PAPER(view, vanilla)       vanilla
#endif
#ifdef MOD_ENABLED                          // native resolution / UI scaling (docs/modernization/RESOLUTION_DESIGN.md)
#include "../Modernization/Modernization.h"
#else                                       // the byte-identical build: the vanilla tokens (no include)
#define MOD_UI_VIEWPORT(w, h)               GetViewport(w, h)
#endif
#include "../Stability/Stability.h"
STAB_SWITCH(FixMapGridDarkLines, 1)    // A3-G2-15
STAB_SWITCH(FixMapKeyScrollSpeed, 1)   // A3-G2-23
#line 17
// DrawLib's drawable objects as sh3.exe sees them (DrawLib/DrawingObjects.h is the DLL's view).
// The constructors have in-class noinline bodies (as sMaterial in Kernel.h): cl calls the
// import and then stores the client's own vtable (0x529120 bitmap, 0x5290e4 lines, ...), so
// the `scalar deleting destructor's (0x4a5e20, 0x4a5e40, 0x4a9a20, 0x4a9a40) are local.
class __declspec(dllimport) CDrawingObject : public sAutoList {
public:
    char* m_pName;                      // +0x0c
    float m_fRect[4];                   // +0x10
    unsigned int m_dwColor;             // +0x20
    bool m_bVisible;                    // +0x24
    CDrawingObject* m_pChildren;        // +0x28

    __declspec(noinline) CDrawingObject(char* name) : sAutoList(0) {}
    virtual ~CDrawingObject();
    virtual unsigned int GetObjectType();
    virtual void Render(sCamera* cam, float x, float y);
    virtual void SetPosition(float x, float y, float w, float h);
    virtual void SetColor(unsigned int color);
};
class __declspec(dllimport) CDrawingBitmap : public CDrawingObject {
public:
    float m_fCrop[4];                   // +0x2c
    sMaterial* m_pMaterial;             // +0x3c
    Quat m_Color;                       // +0x40

    __declspec(noinline) CDrawingBitmap(char* name) : CDrawingObject(name) {}
    virtual ~CDrawingBitmap();
    virtual unsigned int GetObjectType();
    virtual void Render(sCamera* cam, float x, float y);
    virtual void SetColor(unsigned int color);
    void SetMaterial(sMaterial* mat);
    void SetTexCrop(float u0, float v0, float u1, float v1);
};
class __declspec(dllimport) CDrawingLines : public CDrawingObject {
public:
    sMaterial* m_pMaterial;             // +0x2c
    void* m_pPoints;                    // +0x30
    int m_nPoints;                      // +0x34
    int m_nSegments;                    // +0x38
    bool m_bPenDown;                    // +0x3c

    __declspec(noinline) CDrawingLines(char* name) : CDrawingObject(name) {}
    virtual ~CDrawingLines();
    virtual unsigned int GetObjectType();
    virtual void Render(sCamera* cam, float x, float y);
    void Rectangle(float x0, float y0, float x1, float y1);
};
class __declspec(dllimport) CDrawingPrimitive : public CDrawingObject {
public:
    char _2c[0xc8 - 0x2c];

    __declspec(noinline) CDrawingPrimitive(char* name) : CDrawingObject(name) {}
    virtual ~CDrawingPrimitive();
    virtual unsigned int GetObjectType();
    virtual void Render(sCamera* cam, float x, float y);
    void SetMaterial(sMaterial* mat);
    void SetPoints(int count, sPoint* points, bool);
    void SetRotation(sPoint& center, float angle);
};
namespace font { class CFont; }
class __declspec(dllimport) CDrawingText : public CDrawingObject {
public:
    char _2c[0x38 - 0x2c];

    __declspec(noinline) CDrawingText(char* name) : CDrawingObject(name) {}
    virtual ~CDrawingText();
    virtual unsigned int GetObjectType();
    virtual void Render(sCamera* cam, float x, float y);
    void SetText(char* text, bool);
    void SetFont(font::CFont* f);
    void SetFlags(unsigned short flags);
};

using namespace MsgNet;

// SH3/Pages/MenuUtils.h: thick 2D line drawn as a strip of textured quads.
class CThickLine {
public:
    sPoint m_pts[4];            // +0x00
    sPoint* m_list[4];          // +0xf0
    float m_u;                  // +0x100
    float m_uScale;             // +0x104
    float m_width;              // +0x108
    float m_alpha;              // +0x10c

    CThickLine();                                                           // 0x446610
    void Init(float texLen, float width, float r, float g, float b, float a);   // 0x4479d0
    void DrawSegment(sCamera* cam, float x0, float y0, float x1, float y1, float a0, float a1); // 0x447d80
    void DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step); // 0x448200
    void DrawCircle(sCamera* cam, float x, float y, float r, float step);  // 0x447dc0
    void DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step,
                 bool radii);                                               // 0x447ef0
};
void DrawLabel(sCamera* cam, char* text, float x, float y, unsigned int color, unsigned int flags);  // 0x4487b0
void VecAdd(float* out, float* a, float* b);                    // 0x449c10 (MenuMovie)

#include "MapTools.h"

// The map views (base map 0x529198, attack map 0x529260, navigation map 0x5292d8;
// SH3/Pages/PagesF_ext.h has a view of the class).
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
    virtual float ScreenToMapX(float x);                        // 13 0x4a3af0
    virtual float ScreenToMapY(float y);                        // 14 0x4a3b10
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
    int m_04;
    int m_id;                           // +0x08
    float m_x, m_y;                     // +0x0c
    float m_w, m_h;                     // +0x14 viewport
    float m_1c, m_20, m_24, m_28;       // +0x1c
    int m_width;                        // +0x2c
    float m_30, m_34;                   // +0x30
    float m_scrLeft, m_scrTop, m_scrRight, m_scrBottom;         // +0x38 screen rect
    float m_mapLeft, m_mapTop, m_mapRight, m_mapBottom;         // +0x48 map rect
    double m_58, m_60;                  // +0x58
    int m_zoom;                         // +0x68
    int m_nZooms;                       // +0x6c
    int* m_zooms;                       // +0x70
    int m_defZoom;                      // +0x74
    int m_78, m_7c, m_80, m_84, m_88;   // +0x78
    float m_offX, m_offY;               // +0x8c map -> screen
    float m_scaleX, m_scaleY;           // +0x94
    float m_sOffX, m_sOffY;             // +0x9c screen -> map
    float m_sScaleX, m_sScaleY;         // +0xa4
    bool m_ac;                          // +0xac
    bool m_ad;                          // +0xad
    float m_b0, m_b4;                   // +0xb0
    CDrawing* m_drawing;                // +0xb8
    void FreeDrawing() { delete m_drawing; }   // the destructor's delete as an in-class inline (name is ours, fableL10): sh3.exe loads ??1CDrawing as the image's first DrawLib import, in front of InitLayers' NewLayer / ??0CDrawing, so the first deleter of a CDrawing (the local ??_GCDrawing follows it) was compiled in front of the object's functions; same code in ~CMapView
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

class CMapTools;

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
    int m_114;                          // +0x114 (size 0x118: CreateMapViews)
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
    bool m_e4;                          // +0xe4
};

// menubase/menuruntime.h
class CMenuInput {
public:
    void SetCursor(int cursor);                                 // 0x4ca3e0
};
extern CMenuInput g_MenuInput;          // 0x565560

class CTerrainMaps;
// sh3commands (SH3Commands.cpp)
class SH3Commands {
public:
    static int GetCommandID(const char* name);                  // 0x50f1c0
};

// The terrain colour layer (TerrainPal.cpp).
class CTerrainPal {
public:
    sMaterial* m_material;              // +0x00
    CTerrainMaps* m_maps;               // +0x04
    unsigned char* m_palette;           // +0x08
    void SetZoom(int level, bool force);                        // 0x4afdd0
    void Update(float x0, float y0, float x1, float y1, float fw, float fh);  // 0x4aff00
    ~CTerrainPal();                                             // 0x4afeb0
    CTerrainPal(CTerrainMaps* maps, int w, int h);              // 0x4afde0
};
extern CTerrainPal* g_pTerrainPal;      // 0x5543e8
extern float g_cursorX, g_cursorY;      // 0x55447c
extern float g_prevCursorX, g_prevCursorY;  // 0x554484

// The player's contact (Mission/MisContacts.h; only its map position is used here).
struct SUnitDescV {
    char _pad_00[8];
    char* m_name;                       // +0x08
    EUnitType m_type;                   // +0x0c
};
struct SDisplayInfoV {
    SUnitDescV* m_desc;                 // +0x00
    sMaterial* m_pShape;                // +0x04 the unit's map shape (tga)
};
struct sUnitContact {
    char _pad_00[4];
    sUnitContact* m_next;               // +0x04
    char _pad_08[0x30 - 8];
    unsigned short m_hour, m_min;       // +0x30 time of the last report
    unsigned int m_reportTime;          // +0x34 seconds since the mission start
    char _pad_38[0x40 - 0x38];
    double m_x;                         // +0x40
    double m_z;                         // +0x48
    char _pad_50[0x64 - 0x50];
    float m_heading;                    // +0x64
    float m_speed;                      // +0x68
    char _pad_6c[0xf4 - 0x6c];
    struct SSensorHolderV* m_pSensors;  // +0xf4 (+4: the sensors node)
    char _pad_f8[0xfc - 0xf8];
    int m_type;                         // +0xfc
    unsigned int m_flags;               // +0x100
    char _pad_104[0x108 - 0x104];
    int m_side;                         // +0x108
    int m_nSizeClass;                   // +0x10c
    bool m_bMarker;                     // +0x110 drawn as a plain marker
    char _pad_111[0x114 - 0x111];
    SDisplayInfoV* m_pTrueInfo;         // +0x114
    SDisplayInfoV* m_pDisplayInfo;      // +0x118
    int m_kind;                         // +0x11c
    float m_fVectorLen;                 // +0x120
    unsigned int m_lifetime;            // +0x124 seconds a report stays on the map
    bool m_bShowSensors;                // +0x128
};

// Mission (MisEvTrigObj.h): the torpedo and the torpedo data computer, as the attack map uses
// them (DrawAttackView 0x4a7190).
class CTorpedo {
public:
    virtual void _v00(); virtual void _v04();
    virtual bool IsKindOf(unsigned int id);         // +08
    virtual void _v0c(); virtual void _v10(); virtual void _v14(); virtual void _v18();
    virtual void _v1c(); virtual void _v20(); virtual void _v24(); virtual void _v28();
    virtual void _v2c(); virtual void _v30(); virtual void _v34(); virtual void _v38();
    virtual void _v3c(); virtual void _v40(); virtual void _v44(); virtual void _v48();
    virtual void _v4c(); virtual void _v50(); virtual void _v54(); virtual void _v58();
    virtual void _v5c(); virtual void _v60(); virtual void _v64(); virtual void _v68();
    virtual void _v6c(); virtual void _v70(); virtual void _v74();
    virtual float GetRunLength();                   // +78 first leg (pattern torpedoes)
    virtual void _v7c();
    virtual float GetPatternCourse();               // +80 degrees
    virtual void _v84();
    virtual float GetLegLength();                   // +88
    virtual void _v8c();
    virtual float GetTurnAngle();                   // +90 degrees
    char _t04[0x120 - 4];
    float m_fLegSpacing;                            // +120
};
class CTDC {
public:
    char _00[0x34];
    bool m_bManualSpeed;                // +34 (spread salvo)
    char _35[0x60 - 0x35];
    union {
        // Indexed TDC values from +60: DrawAttackView 0x4a7190 reads the run time as m_fParams[stern ? 12 : 11]
        // (evidence: the original's dead `add ecx,0xb` after `setne cl / fld [edx+ecx*4+0x8c]`).
        float m_fParams[13];            // +60
        struct {
            char _60[0x88 - 0x60];
            float m_fTorpRunSpeed;      // +88
            float m_fRunTime[2];        // +8c bow / stern
        };
    };
    char _94[0x9c - 0x94];
    float m_fFireAngle;                 // +9c degrees
    int m_nSolution;                    // +a0 bit 0 bow, bit 1 stern
    int CountSelected();                                        // 0x4b6100
    int GetNextTube(int t);                                     // 0x4b60c0 (out-of-line copy)
    int IsSternTube(int t);                                     // 0x4b62a0
    CTorpedo* GetTorpedo(int t);                                // 0x4b6310
    float GetF5c();                                             // 0x4b61d0 (spread angle)
};
// Mission (MisContacts.cpp): the player's weapon/targeting object.
struct CSubTargeting {
    CTDC* m_pTDC;                       // +00
    void* GetSelectionB();                                      // 0x4b4110
};
extern CSubTargeting* g_pSubWeapon;     // 0x5546c4
// GetSelectionB()'s object (+0x494: the submarine's tube positions)
struct STubeOffsetsV { char _00[0x134]; float m_fOffset[2]; };     // +0x134 bow / stern
struct SSelectionViewV { char _00[0x494]; STubeOffsetsV* m_tubes; };

// menubase/menuruntime.h
class CMenuStrings {
public:
    virtual char* GetString(int i);                             // 0x4ca800
};
extern CMenuStrings g_MenuStrings;      // 0x566058
// Mission/MisFight.h
class CContactSettings {
public:
    int GetSpeedClass(float speed, int category, int unitType); // 0x4c0370
};
extern CContactSettings g_ContactSettings;  // 0x554aa0
char* GetCompassName(float heading);                            // 0x448a50 (MenuUtils)
char* GetEmptyContactName();                                    // 0x4b2700 (MisContacts; called with an argument)

extern sUnitContact* g_pOwnContact;     // 0x554698
extern int g_nMapViews;                 // 0x554474
extern CMapView** g_mapViews;           // 0x554478
// MapGrid.cpp
class CMapGrid {
public:
    void Draw(sCamera* cam, float x0, float y0, float x1, float y1, float offX, float offY,
              float scaleX, float scaleY, int flags, FILE* fp);     // 0x4a0e60
};
extern CMapGrid* g_pMapGrid;            // 0x53cfa8

// Map colours (RGBA).
struct SMapColor {
    float r, g, b, a;
};
extern const SMapColor kColorGreen;     // 0x528f78  (the five are defined in MapQuad.cpp: sh3.exe has them in front of
extern const SMapColor kColorRed;       // 0x528f88   WrapAngle's -pi 0x528fcc, i.e. in the plain .rdata of the object
extern const SMapColor kColorBlue;      // 0x528f98   that holds WrapAngle, fableL5)
extern const SMapColor kColorGrey;      // 0x528fa8
extern const SMapColor kColorDark;      // 0x528fb8
extern SMapColor g_mapColor;            // 0x554464
extern sMaterial* g_pMapBackground[9];  // 0x554440 (the map materials; [0] the background)
extern sMaterial* g_mapIcons[5][4]; static inline sMaterial* StabMapIcon(int flat) { return (unsigned)flat < 20 ? (&g_mapIcons[0][0])[flat] : 0; }   // 0x5543f0; UI-42: read flat as sh3.exe (flat -1 is the always-zero gap 0x5543ec)
extern char g_mapLabels[5][0x20];       // 0x554490

class CGame;
extern CGame* g_pGame;                  // 0x5449b0
// views of CGame (+0xd8 the scene) and the scene (+0x7f8 the player's object)
struct CEngSceneV { char _pad_00[0x2240]; sObject* m_root; };      // Kernel.h cEngAnswer (+0x2240 root sector)
// the terrain (game/Terrain.h CTerrain, +0x20 the land locations) and the mission's units (SimData)
struct CTerrainV { char _pad_00[0x20]; LocationMap m_locations; SH3_STL_PAD };
struct SMisUnitV {
    char _pad_00[8];
    double m_x;                         // +0x08
    double m_z;                         // +0x10
    char _pad_18[0x4c - 0x18];
    int m_class;                        // +0x4c (0x197: a location label)
    char _pad_50[0x58 - 0x50];
    char* m_name;                       // +0x58
    int m_side;                         // +0x5c
    char _pad_60[0xa4 - 0x60];
    int m_startDate, m_startTime;       // +0xa4 yyyymmdd, hhmm
    int m_endDate, m_endTime;           // +0xac
};
struct SMisUnitsV { char _pad_00[0x27b0]; SMisUnitV** m_units; int m_nUnits; };
struct CSceneV {
    char _pad_00[0xc4];
    CEngSceneV* m_eng;                  // +0xc4
    char _pad_c8[0x79c - 0xc8];
    CTerrainV* m_terrain;               // +0x79c
    char _pad_7a0[0x7e4 - 0x7a0];
    SMisUnitsV* m_mission;              // +0x7e4
    char _pad_7e8[0x7f8 - 0x7e8];
    sObject* m_player;                  // +0x7f8
    char _pad_7fc[0x82c - 0x7fc];
    unsigned short m_year, m_month, m_dow, m_day, m_hour, m_minute;    // +0x82c game time (SYSTEMTIME)
};
inline CSceneV* GameScene() { return *(CSceneV**)((char*)g_pGame + 0xd8); }
// SH3/input.h: the game's input (+0x855 dragging)
struct CInputV : public sInput { char _pad_80c[0x855 - 0x80c]; bool m_dragging; };
inline CInputV* GameInput() { return (CInputV*)sInput::Input; }
class MenuItem;
extern MenuItem* g_MenuFocus_p3;       // 0x565554 (menuruntime.h)
// menubase/menuruntime.h MenuFont, viewed with its text painter (vtable slot 2)
class MenuFont {
public:
    virtual ~MenuFont();
    virtual void _v1();
    virtual int DrawText(sCamera* cam, float x, float y, float w, float h, char* text,
                          unsigned short format, unsigned int color, float sx, float sy,
                          int a, int* totalLines, int* visibleLines, int firstLine);
};
// menubase/menuruntime.h (UpdateLayers calls GetFont out of line, 0x403e50)
class CMenuFontList {
public:
    int m_max;          // +0
    int m_count;        // +4
    MenuFont** m_fonts; // +8
    MenuFont* GetFont(int i) { return i < m_max ? m_fonts[i] : 0; }
};
extern CMenuFontList* g_pMenuFonts;     // 0x544998 (Game.cpp)

char g_mapTime[] = "00:00";             // 0x53d070

// A screen quad for sCamera::DrawPrimitive (as SH3/Pages/MenuMovie.cpp's SQuad).
struct SMapQuad {
    sPoint p[4];
};

// MakeMapQuad 0x4a31d0 and WrapAngle 0x4a3530 are defined in MapQuad.cpp, the object in front of this one
// (fableS4 / fableL5: sh3.exe's DrawAttackView 0x4a7190 was compiled without WrapAngle's body, and this
// object begins with the inline AngleDiff below).  The blank lines keep this file's line numbers.
void MakeMapQuad(SMapQuad& out, float a0, float a1, float b0, float b1, float u0, float u1, bool horiz);
float WrapAngle(float a);
// ---- How the map views work (overview)
//
// CreateMapViews (called by the game page with data/menu/cfg/Maps.cfg) loads the map materials ([MAPS]
// Mat0..Mat8 = "0xW,0xH,file.tga": 0 background, 1/2 line textures, 3 scale bar, 4 torpedo, 5 selection,
// 6 marker, 8 location icon; MatSymb<r><c> = unit symbols by category r and size class c) and creates one
// view per section Map0..Map<MapsNb-1>: MapID CMD_Navigation_map (0x23) -> CNavMapView, CMD_Attack_map
// (0x25) -> CAttackMapView.  It also creates the 1024 x 1024 terrain texture (TerrainPal.cpp).
// Per view, section Map<i>: Position, Resolution (screen rect), MajorSqrs / MinorSqrs (grid squares),
// PixPerUnit (grid cell in pixels), ZoomLevels ("m per pixel" list), and the zoom thresholds
// InitialZoom, SymbolZoom (symbols instead of shapes), GroupsZoom, CityZoom (location labels),
// KriegZoom (sub-square labels of the naval grid) and HarborZoom (location bitmaps), each given in
// m/pixel and converted to the first zoom level at least that coarse.
//
// Coordinates: map coordinates are metres (x east, z north), the engine's world units are 10 m
// (positions are multiplied by 10), and the grid / degree scale uses 120 000 m per degree (the
// constant 8.333333e-06 = 1 / 120000): the map is clamped to +-180 / +-90 degrees in Center.
// Center keeps the view centre (m_58, m_60) and the two affine transforms map <-> screen
// (m_offX/m_scaleX ..., m_sOffX/m_sScaleX ...).  m_zooms[m_zoom] is metres per pixel.
//
// Drawing (each frame): the background, terrain and location layers (DrawLib CDrawing layers built
// in InitLayers / UpdateLayers), then the units and tools, then the mask layer (the frame around the
// map).  The navigation map draws, up to zoom level 4, the fine grid, the map tools, the units and the
// scale; beyond that the naval grid (MapGrid.cpp), the tools, the units and the degree frame; always
// the ruler.  The attack map draws the contacts, the torpedo tracks of the TDC solution
// (DrawAttackView) and the running torpedoes.
//
// Contacts (Mission's contact list): drawn as a marker, a bearing line from the own boat (sound or
// radio bearings: flags 0x3c only), a symbol (zoomed out, or kind 0 / 3 contacts) or the unit's own
// top-view shape; colour by side (GetSideColor: 0 green, 1 red, 2 blue, else grey), faded with the
// age of the report (now - report time) / lifetime.  Clicking a contact toggles its labels (class,
// course, speed class, report time) and its sensor arcs (DrawSensorArcs).  Gameplay switch 8 hides
// all contacts on the attack map and all but flag-0x40 ones on the navigation map (the realism
// option NoMapUpdate, GameplaySettings +0x20).
//
// Mouse and keys: dragging with button 1 pans the map; SetZoom zooms keeping the point under the
// cursor in place; CMD_To_left/right/up/down (OnCommand, message 0xaaaa0022) scroll at 5 * the
// command id pixels per second (sic).  On the navigation map the active map tool (MapTools.cpp) takes
// the clicks (key indices are VK codes): button 1 adds a point or grabs the hovered one, Delete
// removes the grabbed point, Shift+Delete all points of the tool (Ctrl: of all tools).  CMD_Plot_course (0xb3)
// selects the waypoint tool; CMD_Search_pattern_1..3 add a search pattern oriented by the own heading.




























































































// FUNCTION: SH3 0x004a3570
//   (`inline': DrawAttackView keeps the angle in esi over the two calls and spills the first result, fableS4)
inline float AngleDiff(float a, float b)
{
    float d = b - a;
    if (d < 0.0f)
        d = -d;
    if (!(d <= 3.1415925f))
        d = 6.283185f - d;
    return d;
}

// FUNCTION: SH3 0x004a35a0
SMapColor* GetSideColor(int side, float fade)   // contact colour by side (0 green, 1 red, 2 blue, else grey); fade 0..1 lowers alpha
{
    switch (side) {
    case 0:
        g_mapColor = kColorGreen;
        break;
    case 1:
        g_mapColor = kColorRed;
        break;
    case 2:
        g_mapColor = kColorBlue;
        break;
    default:
        g_mapColor = kColorGrey;
        break;
    }
    g_mapColor.a *= 1.0f - fade;
    return &g_mapColor;
}

// FUNCTION: SH3 0x004a3680
SMapColor* GetUnitColor(int type, float fade)   // bearing-line colour by class group (0 warship red, 1 submarine dark, else grey)
{
    switch (type) {
    case 0:
        g_mapColor = kColorRed;
        break;
    case 1:
        g_mapColor = kColorDark;
        break;
    default:
        g_mapColor = kColorGrey;
        break;
    }
    g_mapColor.a *= 1.0f - fade;
    return &g_mapColor;
}

// FUNCTION: SH3 0x004a3740
char* FormatMapTime(unsigned short hour, unsigned short min)   // "HH:M0": only the tens of minutes are written (the last digit stays '0'), as in sh3.exe
{
    char tens = (char)(hour / 10);
    g_mapTime[0] = tens + '0';
    g_mapTime[1] = (char)hour - tens * 10 + '0';
    g_mapTime[3] = (char)(min / 10 + '0');
    return g_mapTime;
}







// CMD_To_left / _right / _up / _down (message 0xaaaa0022): the scroll speed for the next Action, in
// screen pixels per second (5 * the command id).
// FUNCTION: SH3 0x004a37a0
int CMapView::OnCommand(unsigned int msg, unsigned int cmd)
{
    if (msg == 0xaaaa0022) {
        float v = STAB_FIX(FixMapKeyScrollSpeed) ? 400.0f : cmd * 5.0f;   // A3-G2-23: 5 x the command id = 375 / 390 / 405 / 420 px/s for left / right / up / down; fixed: 400 for all four
        switch (cmd) {
        case 0x4b:
            m_b0 = -v;
            break;
        case 0x4e:
            m_b0 = v;
            break;
        case 0x51:
            m_b4 = v;
            break;
        case 0x54:
            m_b4 = -v;
            break;
        }
    }
    return 0;
}

// FUNCTION: SH3 0x004a3820
void ReleaseMapMaterials()
{
    int i;
    for (i = 0; i < 9; i++) {
        if (g_pMapBackground[i])
            g_pMapBackground[i]->DeleteMe();
        g_pMapBackground[i] = 0;
    }
    for (i = 0; i < 5; i++)
        for (int j = 0; j < 4; j++) {
            if (g_mapIcons[i][j])
                g_mapIcons[i][j]->DeleteMe();
            g_mapIcons[i][j] = 0;
        }
}

// FUNCTION: SH3 0x004a3880
CMapView* GetMapView(int id)   // id = the view's command (CMD_Navigation_map / CMD_Attack_map)
{
    int i = 0;
    if (g_mapViews) {
    next:
        while (i < g_nMapViews) {
            if (g_mapViews[i] && g_mapViews[i]->m_id == id)
                return g_mapViews[i];
            i++;
            goto next;
        }
    }
    return 0;
}

// FUNCTION: SH3 0x004a38c0
void BroadcastMenuCommand(unsigned int msg, int cmd)   // passes a game command to every map view
{
    for (int i = 0; g_mapViews && i < g_nMapViews; i++)
        if (g_mapViews[i])
            g_mapViews[i]->OnCommand(msg, cmd);
}


// The mouse position in screen pixels (and the previous one, for panning).
// FUNCTION: SH3 0x004a3900
void CMapView::Track(float x, float y, int flags)
{
    g_prevCursorX = g_cursorX;
    g_cursorX = x;
    g_prevCursorY = g_cursorY;
    g_cursorY = y;
}

// FUNCTION: SH3 0x004a3930
bool CMapView::ZoomIn(bool wrap)   // to the next finer level (lower index); wrap: from the finest to the coarsest
{
    int old = m_zoom;
    if (--m_zoom < 0)
        m_zoom = wrap ? m_nZooms - 1 : 0;
    return old != m_zoom;
}

// FUNCTION: SH3 0x004a3970
bool CMapView::ZoomOut(bool wrap)
{
    int old = m_zoom;
    if (++m_zoom >= m_nZooms)
        m_zoom = wrap ? 0 : m_nZooms - 1;
    return old != m_zoom;
}

// FUNCTION: SH3 0x004a39b0
void CMapView::Zoom(bool in, bool wrap, bool b)   // a changed level also re-samples the terrain at its resolution
{
    bool changed;
    if (in)
        changed = ZoomIn(wrap);
    else
        changed = ZoomOut(wrap);
    if (changed) {
        if (g_pTerrainPal)
            g_pTerrainPal->SetZoom(m_zooms[m_zoom], false);
        Center(0.0, 0.0, 0, b);
    }
}





// Zoom keeping the map point under the cursor fixed: map the cursor before and after the zoom
// and shift the centre by the difference.
// FUNCTION: SH3 0x004a3a20
void CMapView::SetZoom(bool in)
{
    float y2, y1, x2, x1;
    x2 = x1 = m_scrRight + m_scrLeft - g_cursorX;
    y2 = y1 = m_scrBottom + m_scrTop - g_cursorY;
    ScreenToMap(&x1, &y1);
    Zoom(in, false, 0);
    ScreenToMap(&x2, &y2);
    Center(x2 - x1, y2 - y1, 0, 1);
}

// FUNCTION: SH3 0x004a3ab0
float CMapView::MapToScreenX(double x)
{
    return (float)x * m_scaleX + m_offX;
}

// FUNCTION: SH3 0x004a3ad0
float CMapView::MapToScreenY(double z)
{
    return (float)z * m_scaleY + m_offY;
}

// FUNCTION: SH3 0x004a3af0
float CMapView::ScreenToMapX(float x)
{
    return x * m_sScaleX + m_sOffX;
}

// FUNCTION: SH3 0x004a3b10
float CMapView::ScreenToMapY(float y)
{
    return y * m_sScaleY + m_sOffY;
}

// FUNCTION: SH3 0x004a3b30
bool CMapView::MapToScreen(float* x, float* y)   // in place; true when the point is inside the screen rect
{
    *x = MapToScreenX(*x);
    float sy = MapToScreenY(*y);
    *y = sy;
    return *x >= m_scrLeft && *x <= m_scrRight && sy >= m_scrBottom && sy <= m_scrTop;
}

// FUNCTION: SH3 0x004a3bb0
bool CMapView::ScreenToMap(float* x, float* y)
{
    *x = ScreenToMapX(*x);
    float my = ScreenToMapY(*y);
    *y = my;
    return *x >= m_mapLeft && *x <= m_mapRight && my >= m_mapBottom && my <= m_mapTop;
}

// FUNCTION: SH3 0x004a3c30
void CMapView::ShowCursor(bool show)
{
    float pos[2];
    pos[0] = g_cursorX;
    pos[1] = g_cursorY;
    SetCursor(show ? pos : 0);
}

// FUNCTION: SH3 0x004a3c70
void CMapView::Reset()   // back to the configured InitialZoom, centred on the own boat
{
    ShowCursor(false);
    m_zoom = m_defZoom;
    if (g_pTerrainPal)
        g_pTerrainPal->SetZoom(m_zooms[m_zoom], true);
}












// Per frame: button 1 held (and no menu control under the cursor) -- Ctrl recentres on the cursor,
// dragging pans by the mouse movement times the zoom (metres per pixel); otherwise the scroll
// commands' speed is applied.
// FUNCTION: SH3 0x004a3ca0
void CMapView::Action(float dt)
{
    if (GameInput()->keys[1] != 0.0f && !g_MenuFocus_p3) {
        if (GameInput()->keys[0x11] != 0.0f)
            ShowCursor(true);
        if (GameInput()->prevKeys[1] != 0.0f && GameInput()->m_dragging) {
            float dx = g_prevCursorX - g_cursorX;
            if (dx != 0.0f || g_prevCursorY - g_cursorY != 0.0f) {
                float zoom = (float)m_zooms[m_zoom];
                Center(dx * zoom, (g_prevCursorY - g_cursorY) * zoom, 0, 1);
            }
        }
    } else if (m_b0 != 0.0f || m_b4 != 0.0f) {
        float zoom = (float)m_zooms[m_zoom];
        Center(m_b0 * (zoom * dt), zoom * m_b4 * dt, 0, 1);
    }
    m_b4 = 0.0f;
    m_b0 = 0.0f;
}

// FUNCTION: SH3 0x004a3e10
void CMapView::SetScreenRect(float l, float t, float r, float b)
{
    m_scrLeft = l;
    m_scrRight = r;
    m_scrTop = t;
    m_scrBottom = b;
    Center(0.0, 0.0, 0, 1);
}

// FUNCTION: SH3 0x004a3e50
void CMapView::Recenter()
{
    m_b4 = 0.0f;
    m_b0 = 0.0f;
    if (g_pTerrainPal)
        g_pTerrainPal->SetZoom(m_zooms[m_zoom], true);
    Center(0.0, 0.0, 0, 1);
}



// FUNCTION: SH3 0x004a3eb0 (the selection sprite's half sizes reuse hw/hh: sh3.exe keeps its height in hh's frame slot
//   and alpha in lx's; buf[128] in the else block)
bool CMapView::DrawSymbol(sCamera* cam, float x, float y, char (*labels)[0x20], sMaterial* mat, float* color,
                          float* dir, bool selected, bool hover)   // symbol + heading line; selected / hovered: highlight and the 5 label lines; returns hovered
{
    if (mat && mat->textures[0]) {
        float hw = mat->textures[0]->width * 0.5f;
        float hh = mat->textures[0]->height * 0.5f;
        bool over = hover && x - hw <= g_cursorX && hw + x >= g_cursorX && y - hh <= g_cursorY && hh + y >= g_cursorY;
        cam->BeginDrawPrimitive(mat, 4, false);
        cam->DrawBitmap(x - hw, hh + y, hw + hw, hh + hh, -1.0f, color[0], color[1], color[2], color[3],
                        0.0f, 0.0f, 1.0f, 1.0f);
        cam->EndDrawPrimitive();
        if (STAB_SEL((selected || over) && g_pMapBackground[5] && g_pMapBackground[5]->textures[0], selected || over)) {   // GD-19: no highlight material
            hw = g_pMapBackground[5]->textures[0]->width * 0.5f;
            hh = g_pMapBackground[5]->textures[0]->height * 0.5f;
            cam->BeginDrawPrimitive(g_pMapBackground[5], 4, false);
            float alpha = selected ? 0.7f : 0.3f;
            cam->DrawBitmap(x - hw, hh + y, hw + hw, hh + hh, -1.0f, 0.0f, 0.0f, 0.0f, alpha, 0.0f, 0.0f, 1.0f, 1.0f);
            cam->EndDrawPrimitive();
            float lx = hw + x;
            if (selected && labels) {
                DrawLabel(cam, labels[3], lx, y + 24.0f, 0x22222277, 4);
                DrawLabel(cam, labels[0], lx, y + 12.0f, 0x22222277, 4);
                DrawLabel(cam, labels[1], lx, y, 0x22222277, 4);
                DrawLabel(cam, labels[2], lx, y - 12.0f, 0x22222277, 4);
                DrawLabel(cam, labels[4], lx, y - 24.0f, 0x22222277, 4);
            }
        }
        cam->BeginDrawPrimitive(g_pMapBackground[1], 4, false);
        CThickLine line;
        line.Init(256.0f, 2.0f, color[0], color[1], color[2], color[3]);
        line.DrawSegment(cam, x, y, x - mat->textures[0]->width * dir[0], y - mat->textures[0]->width * dir[2],
                         1.0f, 0.0f);
        cam->EndDrawPrimitive();
        return over;
    } else {
        char buf[128];
        sprintf(buf, "Unit symbol not found");
        cam->WriteText((int)x, (int)y, -1, buf, 0xff, -1);
        return false;
    }
}

// FUNCTION: SH3 0x004a4290
void CMapView::DrawVector(sCamera* cam, float x0, float y0, float x1, float y1, float* color, float ext)   // a bearing line from the own boat through the contact, extended by `ext' times its length
{
    CThickLine line;
    line.Init(256.0f, 2.0f, color[0], color[1], color[2], color[3]);
    cam->BeginDrawPrimitive(g_pMapBackground[1], 4, false);
    line.DrawSegment(cam, x0, y0, (x1 - x0) * (ext + 1.0f) + x0, (y1 - y0) * (ext + 1.0f) + y0, 1.0f, 0.1f);
    cam->EndDrawPrimitive();
}

// FUNCTION: SH3 0x004a4360
bool CMapView::DrawMarker(sCamera* cam, float x, float y, float* color, bool test)   // the plain marker (material 6), only for naval contacts (`test'); returns hovered
{
    if (!test)
        return false;
    sMaterial* mat = g_pMapBackground[6]; STAB_RETV(!mat || !mat->textures[0], false)   // GD-19
    float hw = mat->textures[0]->width * 0.5f;
    float hh = mat->textures[0]->height * 0.5f;
    bool hit;
    if (g_cursorX >= x - hw && hw + x >= g_cursorX && y - hh <= g_cursorY && hh + y >= g_cursorY)
        hit = true;
    else
        hit = false;
    cam->BeginDrawPrimitive(mat, 4, false);
    cam->DrawBitmap(x - hw, hh + y, hw + hw, hh + hh, -1.0f, color[0], color[1], color[2], color[3],
                    0.0f, 0.0f, 1.0f, 1.0f);
    cam->EndDrawPrimitive();
    return hit;
}

// u0/u1 are one array: sh3.exe keeps them in adjacent frame slots, u[0] below u[1] (was h/u1 swapped)
// FUNCTION: SH3 0x004a4480
void CMapView::DrawScale(sCamera* cam, long range)   // the scale strips along the four edges, textured so one stripe = `range' metres
{
    sMaterial* mat = g_pMapBackground[3]; STAB_RET(!mat || !mat->textures[0])   // GD-19
    float h = (float)mat->textures[0]->height;
    SMapQuad q;
    sPoint* list[4] = { &q.p[0], &q.p[1], &q.p[2], &q.p[3] };
    float s = 0.5f / (float)range;
    cam->BeginDrawPrimitive(mat, 4, false);
    float u[2]; u[0] = s * m_mapLeft;
    u[1] = s * m_mapRight;
    MakeMapQuad(q, m_scrLeft, m_scrRight, m_scrTop, m_scrTop - h, u[0], u[1], true);
    cam->DrawPrimitive(list, true);
    MakeMapQuad(q, m_scrRight, m_scrLeft, m_scrBottom, h + m_scrBottom, u[1], u[0], true);
    cam->DrawPrimitive(list, true);
    u[0] = s * m_mapTop;
    u[1] = s * m_mapBottom;
    MakeMapQuad(q, m_scrTop, m_scrBottom, m_scrRight, m_scrRight - h, u[0], u[1], false);
    cam->DrawPrimitive(list, true);
    MakeMapQuad(q, m_scrBottom, m_scrTop, m_scrLeft, h + m_scrLeft, u[1], u[0], false);
    cam->DrawPrimitive(list, true);
    cam->EndDrawPrimitive();
}

// The y cell count is converted first, in its own statement (`fld sy; ftol' before `x0 / sx' at 0x4a473c,
// stored in sy's slot); that also keeps cl from sharing a reciprocal 1/sx between the two fdivs.
// FUNCTION: SH3 0x004a4620
void CMapView::DrawGrid(sCamera* cam, float range, int width, float sx, float sy)   // fine grid: a line every `range' metres (`width' px), every sx-th / sy-th one darker
{
    STAB_RET(!(range >= 1.0f)) cam->BeginLines(false);   // GD-17: a zero (or NaN / negative) cell never advances the loops
    float inv = 1.0f / range;
    float l = inv * m_mapLeft;
    int x0 = (int)l;
    int n = (int)(sx - ((int)(l / sx * sx) - x0) - 1.0f);
    // A3-G2-15 (B, FixMapGridDarkLines): (int)(l / sx * sx) is x0 again, so n was always sx - 1 and the dark
    // vertical lines were counted from the first line of the frame (they slid over the map while scrolling); the
    // horizontal lines below are counted from the map's origin.  Fixed: line number k (from x0) is dark when
    // x0 + k is a multiple of sx.
    if (STAB_FIX(FixMapGridDarkLines) && (int)sx > 0) {
        int m = x0 % (int)sx;
        if (m < 0)
            m += (int)sx;
        n = m == 0 ? (int)sx - 1 : m - 1;
    }
    float x = x0 * range;
    float px = MapToScreenX(x);
    while (x < m_mapRight) {
        unsigned int color;
        if (++n >= (int)sx) {
            color = CP_TYCHO(mapScaleLineColors[0], 0x11111177);
            n -= (int)sx;
        } else
            color = CP_TYCHO(mapScaleLineColors[2], 0x11111133);
        cam->MoveTo2D(px, m_scrTop, color);
        cam->LineTo2D(px, m_scrBottom, 0u);
        x += range;
        px += (float)width;
    }
    x0 = (int)(inv * m_mapBottom);
    int ny = (int)sy; n = (int)(sx - ((int)(x0 / sx) * ny - x0) - 1.0f);
    float y = x0 * range;
    float py = MapToScreenY(y);
    while (y < m_mapTop) {
        unsigned int color;
        if (++n >= (int)sy) {
            color = CP_TYCHO(mapScaleLineColors[1], 0x11111177);
            n -= (int)sy;
        } else
            color = CP_TYCHO(mapScaleLineColors[3], 0x11111133);
        cam->MoveTo2D(m_scrLeft, py, color);
        cam->LineTo2D(m_scrRight, py, 0u);
        y += range;
        py += (float)width;
    }
    cam->EndLines();
}

// game/GameInfoSensor.h (view: the torpedo list; +0x2c sController::target)
class CGameInfoTorpedo {
public:
    char _pad_00[0x2c];
    sObject* m_target;                  // +0x2c
    char _pad_30[0x68 - 0x30];
    CGameInfoTorpedo* m_next;           // +0x68
    static CGameInfoTorpedo* s_head;    // 0x5fefc4
};
void DrawRotatedSprite(sCamera* cam, sMaterial* mat, float x, float y, float c, float s, Quat* color); // 0x447100

// FUNCTION: SH3 0x004a4820 (origin components through float locals, each next to its own sum)
void CMapView::DrawTorpedoes(sCamera* cam)   // the running torpedoes (game info list) as rotated sprites; world position * 10 = map metres
{
    if (g_pMapBackground[4]) {
        for (CGameInfoTorpedo* t = CGameInfoTorpedo::s_head; t; t = t->m_next) {
            sObject* obj;
            if (t->m_target && (obj = t->m_target->parent) != 0) {
                float* org = GameScene()->m_eng->m_root->local.t;
                float o0 = org[0];
                float x = MapToScreenX((o0 + obj->world.t[0]) * 10.0);
                float o2 = org[2]; float y = MapToScreenY((o2 + obj->world.t[2]) * 10.0);
                float dir[3];
                t->m_target->parent->world.GetColumn(dir, 1);
                dir[1] = 0.0f;
                FastNormalize(dir, dir);
                Quat color;
                color.x = 0.3f;
                color.y = 0.3f;
                color.z = 0.0f;
                color.w = 1.0f;
                DrawRotatedSprite(cam, g_pMapBackground[4], x, y, dir[0] * m_scaleX * 3.5f, dir[2] * m_scaleY * 3.5f, &color);
            }
        }
    }
}

// FUNCTION: SH3 0x004a4980
void CAttackMapView::Action(float dt)
{
    CMapView::Action(dt);
    m_xform = GameScene()->m_player->world;
    g_MenuInput.SetCursor(((CInputV*)sInput::Input)->m_dragging && !g_MenuFocus_p3 ? 8 : 0);
}

// FUNCTION: SH3 0x004a49f0
void CAttackMapView::Recenter()   // the attack map is centred on the own boat at screen point (356, 532)
{
    float pos[2];
    pos[0] = 356.0f;
    pos[1] = 532.0f;
    SetCursor(pos);
    CMapView::Recenter();
}

// One leg of a torpedo's predicted track on the attack map (DrawAttackView 0x4a7190): a turn
// (arc around `pos' from `start' to `mid') followed by a straight run from `mid' to `end'.
struct STorpTrack {
    float pos[3];                       // +0x00 turn centre
    float dir[3];                       // +0x0c run direction
    float start[3];                     // +0x18
    float mid[3];                       // +0x24
    float end[3];                       // +0x30
    float _3c;                          // +0x3c
    float radius;                       // +0x40
    float angle;                        // +0x44
    float a0, a1;                       // +0x48 arc angles
    float sign;                         // +0x50
// FUNCTION: SH3 0x004a4a20
    STorpTrack() { memset(this, 0, sizeof(*this)); }
};

// FUNCTION: SH3 0x004a4a40
void CNavMapView::ZoomStep(bool in, bool wrap)
{
    CMapView::Zoom(in, wrap, 1);
    g_MenuInput.SetCursor(0);
}

// FUNCTION: SH3 0x004a4a60
void CNavMapView::SetZoom(bool in)
{
    CMapView::SetZoom(in);
    g_MenuInput.SetCursor(0);
}



// FUNCTION: SH3 0x004a4a80
void CNavMapView::Action(float dt)   // cursor shape per tool, then the mouse / key handling of the map tools (see the overview)
{
    if (!g_MenuFocus_p3) {
        switch (m_tools->m_cur) {
        case -1:
            g_MenuInput.SetCursor(GameInput()->m_dragging ? 8 : 0);
            break;
        case 0:
            g_MenuInput.SetCursor(m_e4 ? 10 : 1);
            break;
        case 1:
            g_MenuInput.SetCursor(m_e4 ? 11 : 2);
            break;
        case 2:
            g_MenuInput.SetCursor(m_e4 ? 13 : 4);
            break;
        case 3:
            g_MenuInput.SetCursor(m_e4 ? 15 : 9);
            break;
        case 4:
            g_MenuInput.SetCursor(m_e4 ? 12 : 3);
            break;
        case 5:
            g_MenuInput.SetCursor(m_e4 ? 14 : 5);
            break;
        case 6:
            g_MenuInput.SetCursor(6);
            break;
        }
    } else
        g_MenuInput.SetCursor(0);
    float x = ScreenToMapX(g_cursorX);
    float y = ScreenToMapY(g_cursorY);
    if (m_tools->m_cur != -1) {
        m_ac = false;
        if (sInput::Input->keys[1] > sInput::Input->prevKeys[1]) {
            if (g_MenuFocus_p3) {
                m_tools->CancelTool();
                return;
            }
            if (m_tools->HasHover()) {
                m_tools->ActivateTool(sInput::Input->keys[0x10] != 0.0f);
                return;
            }
            m_tools->AddPointAt(x, y, 0.0f, sInput::Input->keys[0x11] != 0.0f);
            return;
        }
        if (sInput::Input->keys[1] != 0.0f) {
            if (sInput::Input->keys[2] != 0.0f)
                m_tools->CancelTool();
            if (GameInput()->m_dragging && !g_MenuFocus_p3)
                m_tools->MoveTool(x, y);
            return;
        }
        if (sInput::Input->keys[0x2e] > sInput::Input->prevKeys[0x2e]) {
            if (sInput::Input->keys[0x10] == 0.0f)
                m_tools->ClickTool();
            else
                m_tools->HideTools(sInput::Input->keys[0x11] == 0.0f);
        }
    } else
        m_ac = true;
    if (m_ad) {
        m_ad = false;
        m_tools->SetTool(1, 4);
    }
    CMapView::Action(dt);
}

// FUNCTION: SH3 0x004a4d70
void CNavMapView::Release()
{
    m_tools->Finish(true);
    g_MenuInput.SetCursor(0);
}

// FUNCTION: SH3 0x004a4d90
bool CNavMapView::ResetView()
{
    bool r = m_tools->Finish(false);
    if (!m_tools->IsActive())
        g_MenuInput.SetCursor(0);
    return r;
}



// FUNCTION: SH3 0x004a4dd0
int CNavMapView::OnCommand(unsigned int msg, unsigned int cmd)   // CMD_Plot_course; CMD_Search_pattern_1..3 mirrored by the own heading's quadrant
{
    if (msg == 0xaaaa0022) {
        switch (cmd) {
        case 0xb3:
            m_ad = true;
            break;
        case 0xb5:
        case 0xb6:
        case 0xb7: {
            CMapWaypoint* wp = (CMapWaypoint*)m_tools->GetTool(4);
            if (wp) {
                float sx = 1.0f;
                float sy = 1.0f;
                if (g_pOwnContact) {
                    float h = g_pOwnContact->m_heading;
                    if (h > 180.0f && h <= 360.0f)
                        sx = -1.0f;
                    if (h > 90.0f && h <= 270.0f)
                        sy = -1.0f;
                }
                wp->AddPattern(cmd, sx, sy);
            }
            break;
        }
        }
    }
    return CMapView::OnCommand(msg, cmd);
}

// FUNCTION: SH3 0x004a4ee0
long CAttackMapView::GetRange()   // metres per grid cell: metres per pixel * PixPerUnit
{
    return m_zooms[m_zoom] * m_width;
}

// CNavMapView::GetRange: = 0x4a4ee0 (ICF)
long CNavMapView::GetRange()
{
    return m_zooms[m_zoom] * m_width;
}

// FUNCTION: SH3 0x004a4ef0 (FITTED: the redundant `(float)(...)` around the four map-rect products puts the flags compare in sh3.exe's slot of the x87 chain)
void CMapView::DrawCoarseGrid(sCamera* cam)   // the naval grid in degrees (map / 120000); sub-square labels from KriegZoom on
{
    float r = (float)(m_mapRight * 8.333333e-06f);
    float l = (float)(m_mapLeft * 8.333333e-06f);
    float t = (float)(m_mapTop * 8.333333e-06f);
    float b = (float)(m_mapBottom * 8.333333e-06f);
    int flags = m_zoom >= m_84 ? 0x30 : 0x40;
    flags |= 0xf;
    float sx = (m_scrRight - m_scrLeft) / (r - l);
    float sy = (m_scrTop - m_scrBottom) / (t - b);
    g_pMapGrid->Draw(cam, l, t, r, b, (m_scrLeft + m_scrRight - (l + r) * sx) * 0.5f,
                     (m_scrTop + m_scrBottom - (b + t) * sy) * 0.5f, sx, sy, flags, 0);
}

// FUNCTION: SH3 0x004a4fe0
void CNavMapView::Recenter()
{
    CMapView::Recenter();
}

// FUNCTION: SH3 0x004a4ff0
//   = std::_Tree<std::_Tmap_traits<int, CLocation*, ...> >::_Min (the location multimap of
//   UpdateLayers 0x4a9190; the iterator's _Inc is the game library's copy 0x509710)

// FUNCTION: SH3 0x004a5010
void LerpVector(float* out, float* a, float* b, float t)
{
    out[0] = t * b[0] + a[0];
    out[1] = t * b[1] + a[1];
    out[2] = t * b[2] + a[2];
}

// FUNCTION: SH3 0x004a5050
//   (not inlined into 0x4a5080 although /Ob2: noinline)
__declspec(noinline) bool IsUntrackedType(long cls)
{
    if (cls == 105 || cls == 203 || cls == 306 || cls == 408)
        return true;
    return false;
}

// FUNCTION: SH3 0x004a5080
int GetTargetClassGroup(int cls)   // 0 warships 0-13, 1 submarines 100-104, 2 classes 200-203, 3 land 300-306, 4 ordnance 400-408, 6 the "untracked" types, 5 other
{
    if (cls >= 100 && cls <= 104)
        return 1;
    if (cls >= 0 && cls <= 13)
        return 0;
    if (cls >= 300 && cls <= 306)
        return 3;
    if (cls >= 200 && cls <= 203)
        return 2;
    if (cls >= 400 && cls <= 408)
        return 4;
    return IsUntrackedType(cls) ? 6 : 5;
}





// The sensors node of a unit model (game/GameInfoSensor_decls.h has the same view).
struct CSensorParams;
struct CSensorsObj {
    char _pad_00[0xd8];
    struct SSensorTable {
        char _pad_00[0xc];
        CSensorParams* m_sensors[1];    // +0x0c
    }* m_d8;                            // +0xd8
    char _pad_dc[0xfc - 0xdc];
    struct SSensorMask {
        char _pad_00[0x14];
        unsigned int m_mask;            // +0x14 sensors in use
    }* m_fc;                            // +0xfc
    CSensorParams* GetSensor(int type);
};

// FUNCTION: SH3 0x004a50f0
CSensorParams* CSensorsObj::GetSensor(int type)
{
    if (m_d8)
        return m_d8->m_sensors[type];
    return 0;
}

// FUNCTION: SH3 0x004a5110
char* GetContactClassName(sUnitContact* c)   // unidentified (kind 0 / 3): a size word (small / large warship, or merchant size 0-3); else the identified class name
{
    if (c->m_kind == 0 || c->m_kind == 3) {
        if (c->m_type >= 0 && c->m_type <= 13) {
            if (c->m_nSizeClass == 0)
                return g_MenuStrings.GetString(0x10a4);
            return g_MenuStrings.GetString(0x10a5);
        }
        switch (c->m_nSizeClass) {
        case 0:
            return g_MenuStrings.GetString(0x109f);
        case 1:
            return g_MenuStrings.GetString(0x10a0);
        case 2:
            return g_MenuStrings.GetString(0x10a1);
        case 3:
            return g_MenuStrings.GetString(0x10a2);
        }
    }
    if (!c->m_pDisplayInfo)
        return g_MenuStrings.GetString(0x7fb);
    return GetDisplayName(c->m_pDisplayInfo->m_desc->m_name, c->m_pDisplayInfo->m_desc->m_type);
}

static __forceinline void SetMapLabel(char* dst, char* label, char* value)
{
    if (!label || !value || strlen(label) + strlen(value) >= 0x20)
        label = value = "";
    sprintf(dst, "%s%s", label, value);
}

// FUNCTION: SH3 0x004a51f0 (|speed| an inline argument; the time read into locals first (permute.py); 0x4a5210 is the `fill' path)
char* GetContactLabels(sUnitContact* c, bool fill)   // the 5 label lines: class, course (compass name), speed class, report time, a name from the flags
{
    if (!fill) {
        for (int i = 0; i < 5; i++)
            g_mapLabels[i][0] = 0;
        return 0;
    }
    char* label = g_MenuStrings.GetString(0x835);
    char* value = GetContactClassName(c);
    SetMapLabel(g_mapLabels[0], label, value);
    label = g_MenuStrings.GetString(0x836);
    float f = c->m_heading;
    value = GetCompassName(f);   // GA-14: GetCompassName guards -inf / huge negative headings itself
    SetMapLabel(g_mapLabels[1], label, value);
    label = g_MenuStrings.GetString(0x837);
    // |speed| as the argument: the implicit narrowing goes through sh3.exe's stack temp (0x4a530f)
    value = g_MenuStrings.GetString(g_ContactSettings.GetSpeedClass(fabs(c->m_speed), c->m_kind, c->m_type) + 0x84e);
    SetMapLabel(g_mapLabels[2], label, value);
    label = g_MenuStrings.GetString(0x834);
    unsigned short minute = c->m_min;
    unsigned short hour = c->m_hour;
    value = FormatMapTime(hour, minute);
    if (!label || !value || strlen(label) + strlen(value) >= 0x20) label = value = ""; sprintf(g_mapLabels[3], "%s%s", label, value);
    value = ((char* (*)(unsigned int))GetEmptyContactName)(c->m_flags);
    if (!value || strlen(value) >= 0x20)
        value = "";
    sprintf(g_mapLabels[4], "%s%s", value, "");
    return g_mapLabels[0];
}

// FUNCTION: SH3 0x004a5440
//   (not inlined into the ctor 0x4a81b0 although /Ob2: noinline)
__declspec(noinline) void CMapView::InitLayers()
{
    m_bgLayer = 0;
    m_terrainLayer = 0;
    m_depthsLayer = 0;
    m_locLayer = 0;
    m_guidesLayer = 0;
    m_scaleLayer = 0;
    m_unitsLayer = 0;
    m_toolsLayer = 0;
    m_maskLayer = 0;
    m_drawing = new CDrawing;
    m_bgLayer = m_drawing->NewLayer(0, "Background");
    m_terrainLayer = m_drawing->NewLayer(1, "Terrain");
    m_depthsLayer = m_drawing->NewLayer(2, "Depths");
    m_locLayer = m_drawing->NewLayer(3, "Locations");
    m_guidesLayer = m_drawing->NewLayer(4, "Guides");
    m_scaleLayer = m_drawing->NewLayer(5, "ScaleAndLegend");
    m_unitsLayer = m_drawing->NewLayer(6, "Units");
    m_toolsLayer = m_drawing->NewLayer(7, "Tools");
    m_maskLayer = m_drawing->NewLayer(8, "Mask");
}

// FUNCTION: SH3 0x004a5560
bool CMapView::LoadConfig(CIniFile* ini, int width)   // section Map<width> of Maps.cfg (keys: see the overview); the grid is centred in the viewport
{
    if (!ini)
        return false;
    char key[32];
    sprintf(key, "Map%d", width);
    sscanf(ini->GetPrivateProfileStringPtr(key, "Position", "1,1"), "%f,%f", &m_x, &m_y);
    sscanf(ini->GetPrivateProfileStringPtr(key, "Resolution", "1,1"), "%f,%f", &m_w, &m_h);
    sscanf(ini->GetPrivateProfileStringPtr(key, "MajorSqrs", "1,1"), "%f,%f", &m_1c, &m_20);
    sscanf(ini->GetPrivateProfileStringPtr(key, "MinorSqrs", "1,1"), "%f,%f", &m_24, &m_28);
    m_width = ini->GetPrivateProfileInt(key, "PixPerUnit", 1); STAB_DO(if (m_width <= 0) m_width = 1)   // GD-17: the default
    m_30 = (m_w - m_width * m_1c * m_24) * 0.5f;
    m_34 = (m_h - m_width * m_20 * m_28) * 0.5f;
    char* str = ini->GetPrivateProfileStringPtr(key, "ZoomLevels", "");
    int n = 0;
    char* p;
    for (p = str; p; n++) {
        if (atof(p) == 0.0)
            break;
        char c;
        do {
            c = *p;
            if (!c)
                break;
            p++;
        } while (c != ',');
    }
    if (n) {
        m_nZooms = n;
        EngFree(m_zooms);
        m_zooms = new int[m_nZooms];
        int i = 0;
        for (p = str; p; i++) {
            if (atof(p) == 0.0)
                break;
            m_zooms[i] = atol(p); STAB_DO(if (m_zooms[i] < 1) m_zooms[i] = 1)   // GD-17: "0.5" is accepted by atof but is 0 here
            char c;
            do {
                c = *p;
                if (!c)
                    break;
                p++;
            } while (c != ',');
        }
    }
    int v;
    v = ini->GetPrivateProfileInt(key, "InitialZoom", 0);
    for (m_defZoom = 0; m_defZoom < m_nZooms - 1; m_defZoom++)
        if (v <= m_zooms[m_defZoom])
            break;
    v = ini->GetPrivateProfileInt(key, "SymbolZoom", 0);
    for (m_78 = 0; m_78 < m_nZooms - 1; m_78++)
        if (v <= m_zooms[m_78])
            break;
    v = ini->GetPrivateProfileInt(key, "GroupsZoom", 0);
    for (m_7c = 0; m_7c < m_nZooms - 1; m_7c++)
        if (v <= m_zooms[m_7c])
            break;
    v = ini->GetPrivateProfileInt(key, "CityZoom", 0);
    for (m_80 = 0; m_80 < m_nZooms - 1; m_80++)
        if (v <= m_zooms[m_80])
            break;
    v = ini->GetPrivateProfileInt(key, "KriegZoom", 0);
    for (m_84 = 0; m_84 < m_nZooms - 1; m_84++)
        if (v <= m_zooms[m_84])
            break;
    v = ini->GetPrivateProfileInt(key, "HarborZoom", 0);
    for (m_88 = 0; m_88 < m_nZooms - 1; m_88++)
        if (v <= m_zooms[m_88])
            break;
    return true;
}

// FUNCTION: SH3 0x004a58e0
void CMapView::SetCursor(float* pos)   // centre on the own boat, then (pos) so that the boat appears at screen point pos
{
    if (g_pOwnContact)
        Center(g_pOwnContact->m_x, g_pOwnContact->m_z, 1, 1);
    if (pos)
        Center(ScreenToMapX(m_scrRight + m_scrLeft - pos[0]), ScreenToMapY(m_scrBottom + m_scrTop - pos[1]), 1, 1);
}

// FUNCTION: SH3 0x004a5960
float CMapView::GetCursorX()
{
    double x = g_pOwnContact->m_x;
    return MapToScreenX(x);
}

// FUNCTION: SH3 0x004a5980
float CMapView::GetCursorY()
{
    double z = g_pOwnContact->m_z;
    return MapToScreenY(z);
}



// FUNCTION: SH3 0x004a59a0
sMaterial* LoadMapMaterial(char* tga, unsigned int w, unsigned int h, unsigned int color)
{
    return new sMaterial(color, 0, 0.0f, 0.0f, 0.0f, 0, tga ? LoadTgaTexture(tga, w, h, (char*)0) : 0, 0);
}

// FUNCTION: SH3 0x004a5a10 (fableX7: every quotient cast to float, the u quotients with a negated numerator:
//   the cast is one op-269 node each, which sets the scheduler heights and the 81-node cut; no local, no device)
void CMapView::AddBitmap(char* tga, float x, float y, float r, float b, float u0, float v0, float u1, float v1,
                         int texW, int texH, int color, float border)   // map background + four mask strips around the map rect + the border lines
{
    sMaterial* mat = tga ? LoadMapMaterial(tga, texW, texH, -2) : 0;
    if (m_bgLayer && mat) {
        CDrawingBitmap* bmp = new CDrawingBitmap("Map background");
        m_bgLayer->AddObject(bmp);
        bmp->SetMaterial(mat);
        bmp->SetPosition(x, y, r, b);
        bmp->SetTexCrop(u0, v0, u1, v1);
        bmp->SetColor(color);
    }
    if (m_maskLayer && mat) {
        float pos[4][4];
        float crop[4][4];
        pos[0][0] = x;
        pos[0][1] = y;
        pos[0][2] = r;
        pos[0][3] = m_scrTop;
        pos[1][0] = x;
        pos[1][1] = m_scrBottom;
        pos[1][2] = r;
        pos[1][3] = b;
        pos[2][0] = x;
        pos[2][1] = y;
        pos[2][2] = m_scrLeft;
        pos[2][3] = b;
        pos[3][0] = m_scrRight;
        pos[3][1] = y;
        pos[3][2] = r;
        pos[3][3] = b;
        crop[0][0] = u0;
        crop[0][1] = v0;
        crop[0][2] = u1;
        crop[0][3] = (float)((y - m_scrTop) / (y - b)) + v0;
        crop[1][0] = u0;
        crop[1][1] = (float)((b - m_scrBottom) / (y - b)) + v1;
        crop[1][2] = u1;
        crop[1][3] = v1;
        crop[2][0] = u0;
        crop[2][1] = v0;
        crop[2][2] = (float)(-(x - m_scrLeft) / (r - x)) + u0;
        crop[2][3] = v1;
        crop[3][0] = (float)(-(r - m_scrRight) / (r - x)) + u1;
        crop[3][1] = v0;
        crop[3][2] = u1;
        crop[3][3] = v1;
        for (int i = 0; i < 4; i++) {
            CDrawingBitmap* bmp = new CDrawingBitmap("Map mask");
            m_maskLayer->AddObject(bmp);
            bmp->SetMaterial(mat);
            bmp->SetPosition(pos[i][0], pos[i][1], pos[i][2], pos[i][3]);
            bmp->SetTexCrop(crop[i][0], crop[i][1], crop[i][2], crop[i][3]);
            bmp->SetColor(color);
        }
    }
    float d[4];
    d[0] = border + 2.0f;
    d[1] = border;
    d[2] = border - 1.0f;
    d[3] = border - 3.0f;
    CDrawingLines* lines = new CDrawingLines("Map border");
    m_maskLayer->AddObject(lines);
    for (int i = 0; i < 4; i++) {
        lines->SetColor(CP_TYCHO(mapBorderColor, 0x222222f0));
        lines->Rectangle(m_scrLeft - d[i], d[i] + m_scrTop, m_scrRight + d[i], m_scrBottom - d[i]);
    }
}

// FUNCTION: SH3 0x004a5e20
//   = CDrawingBitmap::`scalar deleting destructor' (local vtable 0x529120)

// FUNCTION: SH3 0x004a5e40
//   = CDrawingLines::`scalar deleting destructor' (local vtable 0x5290e4)

// FUNCTION: SH3 0x004a5e60
void CMapView::AddMask(sMaterial* mat, float l, float t, float r, float b, unsigned int color)   // the terrain texture as the terrain layer (half transparent, -0x80)
{
    if (STAB_SEL(m_terrainLayer && mat && mat->textures[0], m_terrainLayer && mat)) {   // GD-19
        CDrawingBitmap* bmp = new CDrawingBitmap("Map terrain");
        m_terrainLayer->AddObject(bmp);
        bmp->SetMaterial(mat);
        bmp->SetPosition(l, t, r, b);
        bmp->SetTexCrop(0.0f, 0.0f, (r - l) / mat->textures[0]->width, (t - b) / mat->textures[0]->height);
        bmp->SetColor(color);
    }
}

// FUNCTION: SH3 0x004a5f20
void CMapView::DrawRuler(sCamera* cam, long range, int steps)   // the scale bar at the lower left: `steps' cells labelled in m (range <= 1000) or km
{
    char buf[8];
    sMaterial* mat = g_pMapBackground[3]; STAB_RET(!mat || !mat->textures[0])   // GD-19
    float h = (float)mat->textures[0]->height;
    float scale = (float)range / m_zooms[m_zoom];
    cam->BeginDrawPrimitive(mat, 4, false);
    float x = m_scrLeft + 16.0f;
    float y = h * 6.0f + m_scrBottom;
    cam->DrawBitmap(x, y, steps * scale, h, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0.0f, steps * 0.5f, 1.0f);
    cam->EndDrawPrimitive();
    y -= h + 10.0f;
    if (range <= 1000) {
        for (int i = 0; i <= steps; i++) {
            sprintf(buf, "%d", i * range);
            cam->WriteText((int)x - strlen(buf) * 4, (int)y, -1, buf, CP_TYCHO(mapScaleTextColors[0], 0x222222ff), -1);
            x += scale;
        }
        cam->WriteText((int)(x - scale) + strlen(buf) * 4, (int)y, -1, g_MenuStrings.GetString(0xa89), CP_TYCHO(mapScaleTextColors[1], 0x222222ff), -1);
    } else {
        for (int i = 0; i <= steps; i++) {
            sprintf(buf, "%.0f", i * range * 0.001f);
            cam->WriteText((int)x - strlen(buf) * 4, (int)y, -1, buf, CP_TYCHO(mapScaleTextColors[2], 0x222222ff), -1);
            x += scale;
        }
        cam->WriteText((int)(x - scale) + strlen(buf) * 4, (int)y, -1, g_MenuStrings.GetString(0xa8a), CP_TYCHO(mapScaleTextColors[3], 0x222222ff), -1);
    }
}

// FUNCTION: SH3 0x004a61a0 (frame from the packer rules: the scaled direction is one float d[3] (d[1] dead),
//   buf[128] at function scope keeps its own slot below the CThickLine; FITTED declarations)
bool CMapView::DrawShape(sCamera* cam, float x, float y, char* label, sMaterial* mat, float* color, float* dir,
                         bool selected, bool hover)   // the unit's top-view tga rotated to its heading, sized by the zoom (2 / metres per pixel); selected: a 500 px heading line
{
    char buf[128];
    if (mat && mat->textures[0]) {
        float hw = mat->textures[0]->width * 0.5f;
        float hh = mat->textures[0]->height * 0.5f;
        bool over = hover && x - 8.0f <= g_cursorX && x + 8.0f >= g_cursorX && y - 8.0f <= g_cursorY && y + 8.0f >= g_cursorY;
        float s = 2.0f / m_zooms[m_zoom];
        float d[3];
        d[0] = s * dir[0]; d[1] = s * dir[1]; d[2] = s * dir[2];
        float a = d[0] * hh;
        float x0 = a - d[2] * hw;
        float x1 = d[2] * hw + a;
        float b = d[2] * hh;
        float y0 = b + d[0] * hw;
        float y1 = b - d[0] * hw;
        cam->BeginDrawPrimitive(g_pMapBackground[2], 4, false);
        CThickLine line;
        if (selected) {
            line.Init(512.0f, 2.0f, 0.2f, 0.2f, 0.2f, 0.5f);
            line.DrawSegment(cam, a + x, b + y, (hh + 500.0f) * d[0] + x, d[2] * (hh + 500.0f) + y, 1.0f, 0.1f);
        }
        cam->EndDrawPrimitive();
        cam->BeginDrawPrimitive(mat, 4, false);
        sPoint* list[4];
        sPoint p[4];
        p[0].x = x0 + x;
        p[0].y = y0 + y;
        p[0].z = 0.0f;
        p[0].r = color[0];
        p[0].g = color[1];
        p[0].b = color[2];
        p[0].a = color[3];
        p[0].u = 0.0f;
        p[0].v = 0.0f;
        memset(&p[0].su, 0, 24);





        p[1].x = x1 + x;
        p[1].y = y1 + y;
        p[1].z = 0.0f;
        p[1].r = color[0];
        p[1].g = color[1];
        p[1].b = color[2];
        p[1].a = color[3];
        p[1].u = 1.0f;
        p[1].v = 0.0f;
        memset(&p[1].su, 0, 24);





        p[2].x = x - x0;
        p[2].y = y - y0;
        p[2].z = 0.0f;
        p[2].r = color[0];
        p[2].g = color[1];
        p[2].b = color[2];
        p[2].a = color[3];
        p[2].u = 1.0f;
        p[2].v = 1.0f;
        memset(&p[2].su, 0, 24);





        p[3].x = x - x1;
        p[3].y = y - y1;
        p[3].z = 0.0f;
        p[3].r = color[0];
        p[3].g = color[1];
        p[3].b = color[2];
        p[3].a = color[3];
        p[3].u = 0.0f;
        p[3].v = 1.0f;
        memset(&p[3].su, 0, 24);





        list[0] = &p[0];
        list[1] = &p[1];
        list[2] = &p[2];
        list[3] = &p[3];
        cam->DrawPrimitive(list, true);
        cam->EndDrawPrimitive();
        if ((selected || over) && label)
            DrawLabel(cam, label, hw + x, y, selected ? 0x22222277 : 0x666666ff, 4);
        return over;
    } else {
        sprintf(buf, "Tga shape not found");
        cam->WriteText((int)x, (int)y, -1, buf, 0xff, -1);
        return false;
    }
}

// float -> int for 0 <= f < 2^23 (the mantissa of f + 2^23; the engine's fast conversion, Kernel FastFtoi)
inline int FastFloatToInt(float f) { f += 8388608.0f; return *(int*)&f & 0x7fffff; }
// FUNCTION: SH3 0x004a66e0
//   The coarse map's frame: equator / Greenwich lines, the degree scale bars and their labels.
void CMapView::DrawTerrain(sCamera* cam)
{
    float lonR = m_mapRight * 8.333333e-06f;
    float lonL = m_mapLeft * 8.333333e-06f;
    float latT = m_mapTop * 8.333333e-06f;
    float latB = m_mapBottom * 8.333333e-06f;
    bool equator = latB * latT <= 0.0f;
    bool meridian = lonL * lonR <= 0.0f;
    if (equator || meridian) {
        float sx = MapToScreenX(0.0);
        float sy = MapToScreenY(0.0);
        cam->BeginLines(false);
        if (equator) {
            cam->MoveTo2D(m_scrLeft, sy, CP_TYCHO(equatorColor, 0xa0111177));
            cam->LineTo2D(m_scrRight, sy, 0u);
        }
        if (meridian) {
            cam->MoveTo2D(sx, m_scrTop, CP_TYCHO(greenwichColor, 0x1111a077));
            cam->LineTo2D(sx, m_scrBottom, 0u);
        }
        cam->EndLines();
    }
    float dLon = lonR - lonL;
    if (!(dLon > 30.0f)) {
        SMapQuad q;
        sPoint* list[4];
        list[0] = &q.p[0];
        list[1] = &q.p[1];
        list[2] = &q.p[2];
        list[3] = &q.p[3];
        cam->BeginDrawPrimitive(g_pMapBackground[3], 4, false);
        float u[2]; u[0] = lonL * 0.5f;
        u[1] = lonR * 0.5f;
        MakeMapQuad(q, m_scrLeft, m_scrRight, m_scrTop, m_scrTop - 4.0f, u[0], u[1], true);
        cam->DrawPrimitive(list, true);
        MakeMapQuad(q, m_scrRight, m_scrLeft, m_scrBottom, m_scrBottom + 4.0f, u[1], u[0], true);
        cam->DrawPrimitive(list, true);
        u[0] = latT * 0.5f;
        u[1] = latB * 0.5f;
        MakeMapQuad(q, m_scrTop, m_scrBottom, m_scrRight, m_scrRight - 4.0f, u[0], u[1], false);
        cam->DrawPrimitive(list, true);
        MakeMapQuad(q, m_scrBottom, m_scrTop, m_scrLeft, m_scrLeft + 4.0f, u[1], u[0], false);
        cam->DrawPrimitive(list, true);
        cam->EndDrawPrimitive();
        MenuFont* font = g_pMenuFonts->GetFont(4);
        // (pixels per degree, an int: sh3.exe masks before the ceil calls and converts it once behind them)
        int lonStep = FastFloatToInt((m_scrRight - m_scrLeft) / dLon);
        int i = (int)ceil(lonL);
        int iEnd = (int)ceil(lonR);

        float x = (i - lonL) * lonStep + m_scrLeft - 1.0f - 10.0f;
        for (; i < iEnd; i++) {
            char buf[8];
            sprintf(buf, "%d", abs(i));
            font->DrawText(cam, x, m_scrTop + 12.0f, 20.0f, CP_TYCHO(longLabelPos, 12.0f), buf, 9, CP_TYCHO(longLabelColor, 0xee), 1.0f, 1.0f, 0, 0, 0, 0);
            font->DrawText(cam, x, m_scrBottom, 20.0f, 12.0f, buf, 1, 0xee, 1.0f, 1.0f, 0, 0, 0, 0);
            x += lonStep;
        }
        // (the first latitude line in its own variable: sh3.exe compares it in eax before the loop counter takes it)
        int latStep = FastFloatToInt((m_scrTop - m_scrBottom) / (latT - latB));
        int jEnd = (int)ceil(latT);
        int jFirst = (int)ceil(latB);

        float y = (jFirst - latB) * latStep + m_scrBottom + 6.0f;
        for (int j = jFirst; j < jEnd; j++) {
            char buf[8];
            sprintf(buf, "%d", abs(j));
            font->DrawText(cam, m_scrLeft - 20.0f, y, CP_TYCHO(latLabelPos, 20.0f), 12.0f, buf, CP_TYCHO(latLabelSetup, 6), CP_TYCHO(latLabelColor, 0xee), 1.0f, 1.0f, 0, 0, 0, 0);
            font->DrawText(cam, m_scrRight, y, 20.0f, 12.0f, buf, 4, 0xee, 1.0f, 1.0f, 0, 0, 0, 0);
            y += latStep;
        }
    }
}

extern sUnitContact* g_pContactList;    // 0x554694 (MisContacts.cpp)
extern sUnitContact* g_pSourceContact;  // 0x5547ec (MisSelection.cpp)
class CGameSim;
extern CGameSim* g_pSim;                // 0x554a88 (Mission/MisUnitsConfig.cpp)
struct SGameTime;
extern struct _SYSTEMTIME g_StartDate;    // 0x554a8c (Mission)
unsigned long __cdecl SecondsBetween(struct _SYSTEMTIME* from, struct _SYSTEMTIME* to);   // 0x4b83b0 (Mission/Logging.cpp)
bool __cdecl IsLandType(int type);      // 0x467340
int __cdecl GetUnitCategory(int type);  // 0x47b6b0
// Utils.dll (Utils/GameplaySettings.h; called through its jmp thunk): +0x20 NoMapUpdate
struct GameplaySettings {
    int m_bSwitch[17];                  // +0x00
};
GameplaySettings* GetGameplaySettings();

// FUNCTION: SH3 0x004a6c20
//   Worker BM: `anySource = anySource || source' (bl/[esp+0x12] split), fill flags inline, block-scoped dir.
//   Worker BN: own position through GetCursorX/GetCursorY (inlined under /Ob2): fixes the eax/ecx/edx rotation.
//   The attack map's contacts: markers, unit symbols / shapes with heading and sensor arcs, and
//   the player's own boat.
void CMapView::DrawContacts(sCamera* cam, bool click)
{

    bool anySource = false;
    bool coarse = m_zoom >= m_78;
    unsigned int now = SecondsBetween((struct _SYSTEMTIME*)&g_StartDate,
                                      (struct _SYSTEMTIME*)&((CSceneV*)g_pSim)->m_year);
    float ownX = 0.0f;
    float ownY = 0.0f;
    if (g_pOwnContact) {
        ownX = GetCursorX();
        ownY = GetCursorY();
    }
    if (!GetGameplaySettings()->m_bSwitch[8]) {
        for (sUnitContact* c = g_pContactList; c; c = c->m_next) {
            bool source = c == g_pSourceContact;
            anySource = anySource || source;

            float sx = MapToScreenX(c->m_x);
            float sy = MapToScreenY(c->m_z);
            if (c->m_bMarker && c->m_kind != 0 && c->m_kind != 3) {
                bool naval = (c->m_type >= 0 && c->m_type <= 13) || (c->m_type >= 100 && c->m_type <= 104);
                DrawMarker(cam, sx, sy, (float*)GetSideColor(c->m_side, 0.0f), naval);
            } else {
                bool drawn = false;
                float fade = (float)(now - c->m_reportTime) / (float)c->m_lifetime;
                if (c->m_kind != 0 && c->m_kind != 3) {
                    float dir[3]; float a = 1.5707963f - c->m_heading * 0.017453292f;
                    dir[0] = fastcos(a);
                    dir[1] = 0.0f;
                    dir[2] = fastsin(a);
                    unsigned int flags = c->m_flags;
                    if ((flags & 0x3c) && !(flags & 0xffffffc3)) {
                        DrawVector(cam, ownX, ownY, sx, sy,
                                   (float*)GetUnitColor(GetTargetClassGroup(c->m_type), fade), c->m_fVectorLen);
                        c->m_bShowSensors = false;
                    } else if (coarse || c->m_kind == 0 || (flags & 0x40)) {

                        drawn = DrawSymbol(cam, sx, sy, (char(*)[0x20])GetContactLabels(c, source || c->m_bShowSensors),
                                           STAB_SEL(StabMapIcon(GetUnitCategory(c->m_type) * 4 + c->m_nSizeClass), g_mapIcons[GetUnitCategory(c->m_type)][c->m_nSizeClass]),   // UI-42: g_mapIcons[5][4], indexed flat as [cat * 4 + size class]
                                           (float*)GetSideColor(c->m_side, fade), dir, source, true);
                    } else {
                        if (!IsLandType(c->m_type))
                            GetSideColor(c->m_side, fade);

                        drawn = DrawShape(cam, sx, sy, GetContactLabels(c, source || c->m_bShowSensors), c->m_pTrueInfo->m_pShape,
                                          (float*)GetSideColor(c->m_side, fade), dir, source, true);
                    }
                    if (click && drawn && c->m_kind != 0)
                        c->m_bShowSensors = true;
                } else if (c->m_kind == 3) {
                    float dir[3]; float a = 1.5707963f - c->m_heading * 0.017453292f;
                    dir[0] = fastcos(a);
                    dir[1] = 0.0f;
                    dir[2] = fastsin(a);

                    DrawSymbol(cam, sx, sy, (char(*)[0x20])GetContactLabels(c, source || c->m_bShowSensors),
                               STAB_SEL(StabMapIcon(GetUnitCategory(c->m_type) * 4 + c->m_nSizeClass), g_mapIcons[GetUnitCategory(c->m_type)][c->m_nSizeClass]),   // UI-42: g_mapIcons[5][4], indexed flat as [cat * 4 + size class]
                               (float*)GetSideColor(c->m_side, fade), dir, source, true);
                }
            }
        }
    }
    sUnitContact* own = g_pOwnContact;
    if (own) {
        float dir[3]; ((Transform3D*)((char*)GameScene()->m_player + 0x6c))->GetColumn(dir, 2);
        if (!coarse)
            DrawShape(cam, ownX, ownY, 0, own->m_pTrueInfo->m_pShape, (float*)&kColorDark, dir, false, false);
        else
            DrawSymbol(cam, ownX, ownY, 0, g_mapIcons[2][0], (float*)&kColorDark, dir, false, false);
    }
}

void TransformPoint(float* out, Transform3D* tr, float* in);      // 0x44c080 (PageGame.cpp; camera AxisRender's signature)

// FUNCTION: SH3 0x004a7120
void CAttackMapView::Project(float* v, float x, float z)
{
    TransformPoint(v, &m_xform, v);
    v[0] *= 10.0f;
    v[1] *= 10.0f;
    v[2] *= 10.0f;
    v[0] = MapToScreenX(v[0] + x);
    v[2] = MapToScreenY(z + v[2]);
}
inline void Add3(float* o, float* a, float b[3]) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; }   // FITTED (hB12)
inline void SetVec3(float* v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }
__forceinline int SignOf(float v)
{
    return v < 0.0f ? -1 : 1;
}
inline void Copy3(float* d, float* s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
__forceinline int RoundUpMinus1(float f)
{
    f += 0.49999f;
    f += 8388608.0f;
    return (*(int*)&f & 0x7fffff) - 1;
}
inline void Scale3(float* o, float* a, float s) { o[0] = s * a[0]; o[1] = s * a[1]; o[2] = s * a[2]; }   // FITTED (hB12)
// TransformPoint's body (0x44c080: x, y, z, stored z, x, y) as the inline the spread loop expands; the transform is the
// last parameter (fableS9: 37 aligned lines of DrawAttackView; 49 with it in front of `v', TransformPoint's own order)
inline void XformPoint(float* out, float* v, Transform3D* tr)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z; out[0] = x; out[1] = y;
}
// STUB: SH3 0x004a7190 (fableS4: 219 -> 167 aligned lines here, 70 once WrapAngle's body is out of this TU: sh3.exe's c2
//   does not know WrapAngle (the dead `tracks[0].angle' store in front of the call is kept and pushed from memory) and
//   knows AngleDiff only as an inline (no register / x87 knowledge), so MakeMapQuad + WrapAngle are another object's;
//   fableS8 (item 193, 1639 -> 1171 differing bytes): the early return + the first leg through `t0'; left: k in front of
//   tracks[1].dir[0], dt in front of the forwarded a0 (both `fld / f.. st(1) / fstp st(0)'), the spread transform's orders)
void CAttackMapView::DrawAttackView(sCamera* cam)   // the predicted torpedo track(s) of the TDC solution, see below
{
    STubeOffsetsV* tubes = g_pSubWeapon ? ((SSelectionViewV*)g_pSubWeapon->GetSelectionB())->m_tubes : 0;
    CTDC* tdc = g_pSubWeapon ? g_pSubWeapon->m_pTDC : 0;
    if (tubes && tdc && g_pOwnContact) {
        int n = tdc->CountSelected(); STAB_DO(if (n > 6) n = 6)   // GD-18: float pts[6][3] (the fan and the later reads)
        int tube = tdc->GetNextTube(-1);
        int stern = tdc->IsSternTube(tube);
        bool spread = tdc->m_bManualSpeed && n > 1;
        CTorpedo* t = tdc->GetTorpedo(tube);
        CTorpedo* torp = t && t->IsKindOf(0xb383d103) ? t : 0;     // stored per arm (0x4a724a / 0x4a7250)
        // an early return, not a block: `tracks' is then declared in the scope that assigns `torp', and c2 lets its stores
        if (!(tdc->m_nSolution & (stern ? 2 : 1))) return;     // alias torp's vtable loads (fableS8, codegen-recipes item 193)
            STorpTrack tracks[7]; STorpTrack* t0 = tracks;   // the first leg through a pointer: its fields get their numbers
            int nTracks = torp ? 7 : 1;                      //   where the text names tracks[0] later (item 193 B)
            float origin[3];
            origin[2] = tubes->m_fOffset[stern] * 0.1f;     // z first: the load is issued in front of the two zero stores
            origin[0] = 0.0f;
            origin[1] = 0.0f;
            float side = (float)SignOf(tubes->m_fOffset[stern]);
            float heading = -(g_pOwnContact->m_heading * 0.017453292f);
            t0->angle = tdc->m_fFireAngle * 0.017453292f;
            t0->angle = -WrapAngle(t0->angle);
            t0->sign = (float)SignOf(t0->angle);
            t0->radius = t0->sign * -9.5f;   // the turn onto the gyro angle: radius 95 m (9.5 world units of 10 m), from the tube (origin, offset by the tube position)
            t0->a0 = (t0->sign * side - 1.0f) * 1.5707963f + heading;
            t0->a1 = t0->a0 + t0->angle;
            float len;   // the straight run: a pattern torpedo's first leg minus the turn (95 m per radian), else run time * speed (knots) * 0.515 (m/s per knot) - 7 m
            if (!spread && torp) {
                len = (float)(torp->GetRunLength() - (float)fabs(t0->angle) * 95.0f);   // the casts: a narrowing node per arm
            } else                                                                              // (the next load is issued in front of `fmul 0.1', 0x4a73d1)
                len = (float)(tdc->m_fRunTime[stern] * tdc->m_fTorpRunSpeed * 0.51499933f - 7.0f);
            len *= 0.1f;
            t0->pos[0] = t0->radius * side;
            t0->pos[1] = 0.0f;
            t0->pos[2] = side * 10.0f * 0.1f + origin[2];     // fmul [1.0f] at 0x4a73fe (item 36)
            float s = fastsin(t0->angle) * side;
            t0->dir[0] = fastcos(t0->angle) * side;
            t0->dir[1] = 0.0f;
            t0->dir[2] = s;
            t0->start[0] = 0.0f;              // = origin[0], origin[1] (sh3.exe stores the constant 0,
            t0->start[1] = 0.0f;              //   0x4a7470 / 0x4a747c)
            t0->start[2] = t0->pos[2];
            // mid = pos - radius * dir and end = len * perp(dir) + mid, each as a product pass and then a sum pass
            // (the original keeps the first two products on the x87 stack and stores the third into its target)
            t0->mid[0] = t0->radius * t0->dir[0];
            t0->mid[1] = t0->radius * t0->dir[1];
            t0->mid[2] = t0->radius * t0->dir[2];
            t0->mid[0] = t0->pos[0] - t0->mid[0];
            t0->mid[1] = t0->pos[1] - t0->mid[1];
            t0->mid[2] = t0->pos[2] - t0->mid[2];
            t0->end[0] = (-s) * len;
            t0->end[1] = len * t0->dir[1];
            t0->end[2] = t0->dir[0] * len;
            t0->end[0] = t0->end[0] + t0->mid[0];
            t0->end[1] = t0->end[1] + t0->mid[1];
            t0->end[2] = t0->end[2] + t0->mid[2];
            float pts[6][3];
            float v[3];
            if (spread) {   // a spread salvo: n lines fanned over the spread angle around the gyro angle
                float a = tracks[0].angle - tdc->GetF5c() * 0.5f;
                float step = tdc->GetF5c() / (n - 1);
                for (int i = 0; i < n; i++) {
                    float s = fastsin(a) * side;
                    tracks[0].dir[0] = fastcos(a) * side;
                    tracks[0].dir[1] = 0.0f;
                    tracks[0].dir[2] = s;
                    pts[i][0] = -tracks[0].dir[2];
                    pts[i][1] = tracks[0].dir[1];
                    pts[i][2] = tracks[0].dir[0];
                    // pts[i] = len * pts[i] + mid through pointer helpers (FITTED, hB12): sh3.exe re-reads every
                    // pts[i][k] it has just stored (0x4a759c-0x4a75d8: fld len / fmul [esi-0x14] / fstp [esi-0x14]
                    // ...), which the index form forwards in registers
                    Scale3(pts[i], pts[i], len);
                    Add3(pts[i], tracks[0].mid, pts[i]);
                    //
                    a += step;
                }
            } else if (torp) {   // a pattern-running torpedo (class 0xb383d103): turn onto the pattern course, then 5 more legs zig-zagging by the turn angle, leg spacing apart
                float course = torp->GetPatternCourse(); course = -(course * 0.017453292f);   // two steps: the next vtable load is issued in front of the fmul
                float turn = torp->GetTurnAngle(); turn = -(turn * 0.017453292f);
                float d = AngleDiff(tracks[0].angle, course - turn);
                if (d > AngleDiff(tracks[0].angle, turn + course))   // d first, then the second call (fcomp [d] / test ah, 5)
                    turn = -turn;
                tracks[1].radius = torp->m_fLegSpacing * 0.1f;
                float c = course - turn;
                tracks[1].angle = side * 1.5707963f + c;
                tracks[1].sign = (float)SignOf(fastsin(t0->angle - c)) * side;
                tracks[1].a0 = (2.0f - (t0->sign * tracks[1].sign * side + 1.0f) * 0.5f) * 3.1415925f
                             + t0->a1;
                tracks[1].a1 = WrapAngle(c - t0->angle) + tracks[1].a0;
                // dir through the vector setter and start through Copy3, as in the leg loop below (fableS6:
                // 98 -> 66 aligned lines; the element-wise stores had other orders around the dir / start stores)
                SetVec3(tracks[1].dir, fastcos(tracks[1].angle), 0.0f, fastsin(tracks[1].angle));
                float k = tracks[1].sign * tracks[1].radius;
                //
                Copy3(tracks[1].start, t0->end);
                // (the first leg's end through t0 here: its fields are then numbered at the label call at the end of the
                // function, behind tracks[0].mid: `fld end[2] / fadd mid[2]' in the first leg's sum pass, fableS8)
                // pos / mid through the by-value vector setter (arguments right to left: z first, x last, then the
                // stores 0, 1, 2; sh3.exe 0x4a77c4 .. 0x4a7882), fableS4
                SetVec3(tracks[1].pos, k * t0->dir[0] * side + t0->end[0], t0->end[1], t0->dir[2] * k * side + t0->end[2]);
                SetVec3(tracks[1].mid, tracks[1].pos[0] - tracks[1].dir[2] * k * side, t0->end[1], k * tracks[1].dir[0] * side + tracks[1].pos[2]);
                LerpVector(tracks[1].end, tracks[1].mid, tracks[1].dir, torp->GetLegLength() * 0.05f);
                course = (1.0f - side * 0.5f) * 3.1415925f + course;
                float sv = fastsin(course);             // the sine first, scaled behind the cosine call (0x4a7883)
                v[0] = fastcos(course) * 100.0f;
                v[1] = 0.0f;
                v[2] = sv * 100.0f;
                VecAdd(v, v, tracks[1].mid);
                float dt = turn + turn;         // a variable of its own (numbered behind tracks[1].sign: `fst [dt] / fmul [sign]')
                float off = dt * tracks[1].sign * side >= 0.0f ? 3.1415925f : 0.0f;
                // the legs: the loop runs on `cur' (sh3.exe's base is &cur[-1].end[2], the source of the start copy)
                STorpTrack* cur = &tracks[2];
                for (int volatile i = 0; i < 5; i++, cur++) {   // FITTED: length device: the leg counter in memory (sh3.exe: a frame down-counter, 3373 bytes)
                    STorpTrack* prev = cur - 1;
                    cur->radius = torp->m_fLegSpacing * 0.1f;
                    cur->angle = dt + prev->angle;
                    cur->sign = dt <= 0.0f ? 1.0f : -1.0f;
                    cur->a0 = off + prev->a1;
                    cur->a1 = dt + cur->a0;
                    SetVec3(cur->dir, fastcos(cur->angle), 0.0f, fastsin(cur->angle));
                    Copy3(cur->start, prev->end);
                    float k2 = cur->sign * cur->radius;
                    SetVec3(cur->pos, k2 * prev->dir[2] + cur->start[0], tracks[1].start[1], cur->start[2] - k2 * prev->dir[0]);
                    SetVec3(cur->mid, cur->pos[0] - k2 * cur->dir[2], cur->pos[1], k2 * cur->dir[0] + cur->pos[2]);
                    LerpVector(cur->end, cur->mid, cur->dir, torp->GetLegLength() * 0.1f);
                    dt = -dt;
                    off = 3.1415925f;
                }
            }
            float ox = GameScene()->m_eng->m_root->local.t[0] * 10.0f;   // read in place: no `add eax, 0x5c' (0x4a7a45)
            float oz = GameScene()->m_eng->m_root->local.t[2] * 10.0f;
            Project(origin, ox, oz);
            int i;
            for (i = 0; i < nTracks; i++) {
                Project(tracks[i].start, ox, oz);
                Project(tracks[i].mid, ox, oz);
                Project(tracks[i].pos, ox, oz);
                Project(tracks[i].end, ox, oz);
            }
            if (spread) {
                for (i = 0; i < n; i++) {
                    float* p = pts[i];
                    XformPoint(p, p, &m_xform);            // Project's statements with the transform inline (z stored first and read back)
                    p[0] *= 10.0f;
                    p[1] *= 10.0f;
                    float z = p[2] * 10.0f; p[2] = z;       // the scaled z in a local (`fst [z] / fstp [esi]', 0x4a7b85)
                    p[0] = MapToScreenX(p[0] + ox);
                    p[2] = MapToScreenY(z + oz);
                }
            }
            if (torp)
                Project(v, ox, oz);
            CThickLine line;
            cam->BeginDrawPrimitive(g_pMapBackground[1], 4, false);
            line.Init(256.0f, 2.0f, 0.1f, 0.4f, 0.1f, 0.7f);
            line.DrawSegment(cam, origin[0], origin[2], tracks[0].start[0], tracks[0].start[2], -1.0f, -1.0f);
            for (i = 0; i < nTracks; i++) {
                float dz = tracks[i].pos[2] - tracks[i].start[2];
                float dx = tracks[i].pos[0] - tracks[i].start[0];
                line.DrawArc(cam, tracks[i].pos[0], tracks[i].pos[2], (float)sqrt(dx * dx + dz * dz),
                             tracks[i].a0, tracks[i].a1, 0.08726646f);
                line.DrawSegment(cam, tracks[i].mid[0], tracks[i].mid[2], tracks[i].end[0], tracks[i].end[2],
                                 1.0f, i == nTracks - 1 ? 0.2f : 1.0f);
            }
            if (!spread && torp) {
                line.Init(256.0f, 2.0f, 0.1f, 0.1f, 0.4f, 0.7f);
                line.DrawSegment(cam, tracks[1].mid[0], tracks[1].mid[2], v[0], v[2], 1.0f, 0.0f);
            }
            cam->EndDrawPrimitive();
            if (spread) {
                cam->BeginDrawPrimitive(g_pMapBackground[2], 4, false);
                for (i = 0; i < n; i++) {
                    line.m_u = 0.0f;
                    line.DrawSegment(cam, tracks[0].mid[0], tracks[0].mid[2], pts[i][0], pts[i][2], 0.7f, 0.4f);
                }
                cam->EndDrawPrimitive();
            }
            float tm = tdc->m_fParams[stern ? 12 : 11];   // the run time to the target [s], shown as mm:ss at the end of a straight track
            if (!torp && tm > 0.0f && tm < 100000.0f) {
                char* buf = (char*)pts;
                int m = RoundUpMinus1(tm * 0.016666668f);
                sprintf(buf, "%02d:%02d", m, RoundUpMinus1(tm) - m * 60);
                DrawLabel(cam, buf, tracks[0].end[0], tracks[0].end[2], 0x666666ff, 8);
            }
        // (the body above keeps the indentation of the block it was)
    }
}

// The sensor parameters (game/GameInfoSensor_decls.h) as DrawSensorArcs uses them.
struct CSensorParams {
    char _pad_00[0xb4];
    float m_range;                      // +0xb4
    char _pad_b8[0xc0 - 0xb8];
    float m_cosMax;                     // +0xc0
    float m_cosMin;                     // +0xc4
    char _pad_c8[0xd8 - 0xc8];
    bool m_bActive;                     // +0xd8
};
struct IKindOfV {
    virtual void _v00();
    virtual void _v04();
    virtual bool IsKindOf(unsigned int id);
};
struct SSensorHolderV {
    char _pad_00[4];
    CSensorsObj* m_obj;                 // +0x04
};

// FUNCTION: SH3 0x004a7ec0
void CMapView::DrawSensorArcs(sCamera* cam, sUnitContact* c, float x, float y)   // selected contact: range circle / arcs of each active sensor (only sensor 0 if not identified)
{
    SSensorHolderV* h = c->m_pSensors;
    if (c->m_bShowSensors && c->m_kind != 0 && c->m_kind != 3 && h && h->m_obj
        && ((IKindOfV*)h->m_obj)->IsKindOf(0x4dcab593)) {
        CSensorsObj* obj = h->m_obj;
        float base = 1.5707963f - c->m_heading * 0.017453292f;
        float minRange = 1000000.0f;
        CThickLine line;
        line.Init(256.0f, 2.0f, 0.2f, 0.2f, 0.2f, 0.3f);
        cam->BeginDrawPrimitive(g_pMapBackground[2], 4, false);
        for (int i = 0; i < 4; i++) {
            CSensorParams* s = obj->GetSensor(i);
            if (s && s->m_bActive && (c->m_pDisplayInfo == c->m_pTrueInfo || i == 0)) {
                float r = s->m_range / m_zooms[m_zoom];
                float a0 = (float)acos(s->m_cosMin);
                float a1 = (float)acos(s->m_cosMax);
                if (a1 - a0 >= 3.1384509f)
                    line.DrawCircle(cam, x, y, r, 0.08726646f);
                else if (a0 <= 0.0031415925f)
                    line.DrawArc(cam, x, y, r, base - a1, a1 + base, 0.08726646f, true);
                else if (a1 >= 3.1384509f)
                    line.DrawArc(cam, x, y, r, a0 + base, (base + 6.283185f) - a0, 0.08726646f, true);
                else {
                    line.DrawArc(cam, x, y, r, a0 + base, a1 + base, 0.08726646f, true);
                    line.DrawArc(cam, x, y, r, (base + 6.283185f) - a1, (base + 6.283185f) - a0, 0.08726646f, true);
                }
                if (obj->m_fc && (obj->m_fc->m_mask & (1 << i)) && s->m_range < minRange)
                    minRange = s->m_range;
            }
        }
        cam->EndDrawPrimitive();
    }
}

// FUNCTION: SH3 0x004a81b0 (worker BN: +0x2c is set from the viewport height `h', not from `width'
//   (behaviour fix); the end is the inlined SetScreenRect, whose Center call stays virtual)
CMapView::CMapView(int id, CIniFile* ini, int width)
{
    m_60 = 0.0;
    m_58 = 0.0;
    m_id = id;
    int w, h;
    MOD_UI_VIEWPORT(w, h);   // GetViewport (modernization build: the UI layout size; Maps.cfg pixels are layout pixels)
    m_w = (float)w;
    m_h = (float)h;
    m_x = m_y = 0.0f;
    m_30 = m_34 = 0.0f;
    m_1c = m_20 = m_24 = m_28 = 1.0f;
    m_width = h;
    m_nZooms = 1;
    m_zooms = (int*)EngAlloc(4, 0, 0); STAB_DO(if (m_zooms) m_zooms[0] = 1)   // UI-20: a map section without ZoomLevels
    m_zoom = 0;
    m_defZoom = m_78 = m_7c = m_80 = m_84 = m_88 = 0;
    m_offX = m_offY = m_sOffX = m_sOffY = 0.0f;
    m_scaleX = m_scaleY = m_sScaleX = m_sScaleY = 1.0f;
    m_ac = true;
    InitLayers();
    LoadConfig(ini, width);
    m_y = h - m_y;
    SetScreenRect(m_30 + m_x, m_y - m_34, m_x + m_w - m_30, m_y - m_h + m_34);
    m_b0 = m_b4 = 0.0f;
}

// FUNCTION: SH3 0x004a8310
char* CMapView::GetName()
{
    return "Base map";
}

// FUNCTION: SH3 0x004a8320
int CMapView::GetCommand()
{
    return m_id;
}

// FUNCTION: SH3 0x004a8330
bool CMapView::ResetView()
{
    return true;
}

// FUNCTION: SH3 0x004a8340
CMapView::~CMapView()
{
    EngFree(m_zooms);
    FreeDrawing();
}







// FUNCTION: SH3 0x004a8380
void DestroyMapViews()
{
    for (int i = 0; i < g_nMapViews; i++)
        if (g_mapViews && g_mapViews[i])
            delete g_mapViews[i];
    EngFree(g_mapViews);
    g_mapViews = 0;
    g_nMapViews = 0;
    ReleaseMapMaterials();
    delete g_pTerrainPal;
    g_pTerrainPal = 0;
}

// FUNCTION: SH3 0x004a8400
bool LoadMapMaterials(CIniFile* ini)   // [MAPS] Mat0..8 and MatSymb00..43 of Maps.cfg ("0xW,0xH,file")
{
    char key[32];
    char tga[260];
    unsigned int w, h;
    for (int i = 0; i < 9; i++)
        g_pMapBackground[i] = 0;
    for (int k = 0; k < 5; k++)
        for (int j = 0; j < 4; j++)
            g_mapIcons[k][j] = 0;
    for (int n = 0; n < 9; n++) {
        sprintf(key, "Mat%d", n);
        tga[0] = 0;
        char* str = ini->GetPrivateProfileStringPtr("MAPS", key, "0x3B,0x0B,");
        sscanf(str, STAB_SEL("0x%x,0x%x,%259s", "0x%x,0x%x,%s"), &w, &h, tga);   // UI-43: tga[260]
        sMaterial* mat = LoadMapMaterial(tga, w, h, -2);
        g_pMapBackground[n] = mat;
        if (mat)
            mat->refcount++;
    }
    w = 0x29;
    h = 0xb;
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 4; c++) {
            sprintf(key, "MatSymb%d%d", r, c);
            char* str = ini->GetPrivateProfileStringPtr("MAPS", key, "");
            sscanf(str, STAB_SEL("0x%x,0x%x,%259s", "0x%x,0x%x,%s"), &w, &h, tga);   // UI-43: tga[260]
            sMaterial* mat = LoadMapMaterial(tga, w, h, -2);
            g_mapIcons[r][c] = mat;
            if (mat)
                mat->refcount++;
        }
    }
    return true;
}

// FUNCTION: SH3 0x004a86a0
CAttackMapView::CAttackMapView(int id, CIniFile* ini, int width)
    : CMapView(id, ini, width)
{
    AddBitmap("data/menu/gui/StrTactMap.tga", m_x, m_y, m_w + m_x, m_y - m_h, 0.0f, 0.0f, 1.0f, 1.0f,
              0x20, 8, -2, 8.0f);
    AddMask(g_pTerrainPal ? g_pTerrainPal->m_material : 0, m_scrLeft, m_scrTop, m_scrRight, m_scrBottom, CP_TYCHO_PAPER(1, -0x80));
    ShowCursor(false);
    m_xform.Init(true, true);
}

// FUNCTION: SH3 0x004a8780
char* CAttackMapView::GetName()
{
    return "Attack map";
}

// FUNCTION: SH3 0x004a8790
void CAttackMapView::Draw(void* cam)
{
    bool click;
    if (m_ac && GameInput()->keys[1] > GameInput()->prevKeys[1] && !GameInput()->m_dragging)
        click = true;
    else
        click = false;
    m_bgLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    m_terrainLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    m_locLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    DrawContacts((sCamera*)cam, click);
    DrawAttackView((sCamera*)cam);
    DrawTorpedoes((sCamera*)cam);
    m_maskLayer->Render((sCamera*)cam, 0.0f, 0.0f);
}

// FUNCTION: SH3 0x004a8840
CNavMapView::CNavMapView(int id, CIniFile* ini, int width)
    : CMapView(id, ini, width)
{
    m_tools = 0;
    SetScreenRect(m_30 + m_x, m_y - m_34, m_x + m_w - m_30, m_y - m_h + m_34);
    AddBitmap("data/menu/gui/StrTactMap.tga", m_x, m_y, m_x + m_w, m_y - m_h, 0.0f, 0.0f, 1.0f, 1.0f,
              0x20, 8, -2, 8.0f);
    AddMask(g_pTerrainPal ? g_pTerrainPal->m_material : 0, m_scrLeft, m_scrTop, m_scrRight, m_scrBottom, CP_TYCHO_PAPER(0, -0x80));
    ShowCursor(false);
    m_ad = false;
    m_tools = new CMapTools((int)&g_pOwnContact);
    m_e4 = false;
}

// FUNCTION: SH3 0x004a8980
char* CNavMapView::GetName()
{
    return "Navigation map";
}

// FUNCTION: SH3 0x004a8990
//   Worker BK: the inline IsKindShown gives the `setne al; test al,al' arm (a plain ternary gave setne cl).
//   Worker BN: own position through GetCursorX/GetCursorY (inlined under /Ob2), as in DrawContacts.
//   Navigation map contacts (as DrawContacts 0x4a6c20 plus sensor arcs) and the own boat.
static inline bool IsKindShown(sUnitContact* c, bool distant) { if (c->m_kind == 3) return true; if (distant) return c->m_kind == 2 || c->m_kind == 0; return c->m_kind != 0; }
void CNavMapView::DrawUnits(sCamera* cam, bool click)
{
    float dir[3];
    bool coarse = m_zoom >= m_78;
    bool distant = m_zoom >= m_7c;
    unsigned int now = SecondsBetween((struct _SYSTEMTIME*)&g_StartDate,
                                      (struct _SYSTEMTIME*)&((CSceneV*)g_pSim)->m_year);
    float ownX = 0.0f;
    float ownY = 0.0f;
    if (g_pOwnContact) {
        ownX = GetCursorX();
        ownY = GetCursorY();
    }
    for (sUnitContact* c = g_pContactList; c; c = c->m_next) {
        if (GetGameplaySettings()->m_bSwitch[8] && !(c->m_flags & 0x40))
            continue;
        if (c->m_bMarker && c->m_kind != 0 && c->m_kind != 3) {
            float sx = MapToScreenX(c->m_x);
            float sy = MapToScreenY(c->m_z);
            bool naval = (c->m_type >= 0 && c->m_type <= 13) || (c->m_type >= 100 && c->m_type <= 104);
            DrawMarker(cam, sx, sy, (float*)GetSideColor(c->m_side, 0.0f), naval);
            continue;
        }
        bool drawn = false;
        if (!c->m_bMarker && IsKindShown(c, distant)) {
            float fade = (float)(now - c->m_reportTime) / (float)c->m_lifetime;
            float sx = MapToScreenX(c->m_x);
            float sy = MapToScreenY(c->m_z);
            float a = 1.5707963f - c->m_heading * 0.017453292f;
            dir[0] = fastcos(a);
            dir[1] = 0.0f;
            dir[2] = fastsin(a);
            unsigned int flags = c->m_flags;
            if ((flags & 0x3c) && !(flags & 0xffffffc3)) {
                DrawVector(cam, ownX, ownY, sx, sy,
                           (float*)GetUnitColor(GetTargetClassGroup(c->m_type), fade), c->m_fVectorLen);
                c->m_bShowSensors = false;
            } else if (coarse || c->m_kind == 0 || c->m_kind == 3 || (flags & 0x40)) {
                drawn = DrawSymbol(cam, sx, sy, (char(*)[0x20])GetContactLabels(c, c->m_bShowSensors),
                                   STAB_SEL(StabMapIcon(GetUnitCategory(c->m_type) * 4 + c->m_nSizeClass), g_mapIcons[GetUnitCategory(c->m_type)][c->m_nSizeClass]),   // UI-42: g_mapIcons[5][4], indexed flat as [cat * 4 + size class]
                                   (float*)GetSideColor(c->m_side, fade), dir, c->m_bShowSensors, true);
            } else {
                if (!IsLandType(c->m_type))
                    GetSideColor(c->m_side, fade);
                drawn = DrawShape(cam, sx, sy, GetContactLabels(c, c->m_bShowSensors), c->m_pTrueInfo->m_pShape,
                                  (float*)GetSideColor(c->m_side, fade), dir, c->m_bShowSensors, true);
            }
            DrawSensorArcs(cam, c, sx, sy);
        }
        if (click)
            c->m_bShowSensors = drawn;
    }
    sUnitContact* own = g_pOwnContact;
    if (own) {
        ((Transform3D*)((char*)GameScene()->m_player + 0x6c))->GetColumn(dir, 2);
        if (!coarse)
            DrawShape(cam, ownX, ownY, 0, own->m_pTrueInfo->m_pShape, (float*)&kColorDark, dir, false, false);
        else
            DrawSymbol(cam, ownX, ownY, 0, g_mapIcons[2][0], (float*)&kColorDark, dir, false, false);
    }
}

// FUNCTION: SH3 0x004a8df0
//   = CMapView::`scalar deleting destructor'

// FUNCTION: SH3 0x004a8e40 (fable2: the store per case (c2 merges the two tails after RegForTemp, so each copy's g_mapViews load is a rotation pick), `new CMapView*[n]' (operator new[]'s size parameter), `i' declared after the count is read: codegen-recipes item 147)
int CreateMapViews(char* cfg, CTerrainMaps* maps)
{
    char key[32];
    CIniFile ini(cfg, false);
    g_pTerrainPal = new CTerrainPal(maps, CP_TYCHO(mapRenderLimit, 0x400), CP_TYCHO(mapRenderLimit, 0x400));
    LoadMapMaterials(&ini);
    g_nMapViews = ini.GetPrivateProfileInt("MAPS", "MapsNb", 0); STAB_DO(if (g_nMapViews < 0) g_nMapViews = 0)   // UI-20
    int i = 0;
    if (g_nMapViews) {
        g_mapViews = new CMapView*[g_nMapViews]; STAB_DO(for (int z_ = 0; z_ < g_nMapViews; z_++) g_mapViews[z_] = 0)   // UI-20: an unknown MapID leaves its slot NULL
        for (; i < g_nMapViews; i++) {
            sprintf(key, "Map%d", i);
            switch (SH3Commands::GetCommandID(ini.GetPrivateProfileStringPtr(key, "MapID", ""))) {
            case 0x23:
                g_mapViews[i] = new CNavMapView(0x23, &ini, i);
                break;
            case 0x25:
                g_mapViews[i] = new CAttackMapView(0x25, &ini, i);
                break;
            }
        }
    }
    return g_nMapViews;
}

// FUNCTION: SH3 0x004a8fa0
//   = CAttackMapView::`scalar deleting destructor' (calls ~CMapView: the implicit
//   ~CAttackMapView is ICF-folded into it)

CNavMapView::~CNavMapView()
{
    delete m_tools;
}

// FUNCTION: SH3 0x004a8fc0
//   = CNavMapView::`scalar deleting destructor'

// FUNCTION: SH3 0x004a9020
void CNavMapView::Draw(void* cam)   // tool step = 5 grid cells (range * 5 metres)
{
    m_bgLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    m_terrainLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    m_locLayer->Render((sCamera*)cam, 0.0f, 0.0f);
    bool click;
    if (m_ac && GameInput()->keys[1] > GameInput()->prevKeys[1] && !GameInput()->m_dragging)
        click = true;
    else
        click = false;
    long range = CNavMapView::GetRange();
    if (m_zoom <= 4) {
        DrawGrid((sCamera*)cam, (float)range, m_width, m_24, m_28);
        m_tools->Draw((sCamera*)cam, g_cursorX, g_cursorY, &m_offX, &m_scaleX, (float)(range * 5));
        DrawUnits((sCamera*)cam, click);
        DrawScale((sCamera*)cam, range);
    } else {
        DrawCoarseGrid((sCamera*)cam);
        m_tools->Draw((sCamera*)cam, g_cursorX, g_cursorY, &m_offX, &m_scaleX, (float)(range * 5));
        DrawUnits((sCamera*)cam, click);
        DrawTerrain((sCamera*)cam);
    }
    DrawRuler((sCamera*)cam, range, 5);
    m_maskLayer->Render((sCamera*)cam, 0.0f, 0.0f);
}

// FUNCTION: SH3 0x004a9190
//   (zero sPoint tails are memsets, recipe 17; `/ m_zooms[m_zoom]' gives `fdiv st(1)' (worker BO).  fableS8, item 193: the
//   texture test is a `continue', so w / h / c / pts live in the scope that assigns `tex' and their stores order
//   against its loads (w stored at once); the label dates are two locals behind a `continue' of the box test)
//   The location layer: the terrain's land locations (Locations.cfg, a std::multimap) as rotated
//   tga quads, then the mission's location labels (unit class 0x197) shown at the current date.
void CMapView::UpdateLayers(float l, float t, float r, float b)
{
    if (m_locLayer) {
        char path[] = "data/Terrain/Locations/";
        sAutoList* old = m_locLayer->m_pObjects;
        if (old)
            old->pprev = &old;
        m_locLayer->m_pObjects = 0;
        CSceneV* scene = GameScene();
        SMisUnitsV* mission = scene->m_mission;
        CTerrainV* terrain = scene->m_terrain;
        char* lastName = 0;
        if (terrain && m_zoom < m_88) {
            LocationMap::iterator it = terrain->m_locations.begin();
            float x0 = (l - 5000.0f) * 8.333333e-06f;
            float y0 = (t + 5000.0f) * 8.333333e-06f;
            float x1 = (r + 5000.0f) * 8.333333e-06f;
            float y1 = (b - 5000.0f) * 8.333333e-06f;
            for (; it != terrain->m_locations.end(); ++it) {
                CLocation* loc = it->second;
                if (loc && loc->m_name && !(loc->m_long < x0) && !(loc->m_long > x1) && !(loc->m_lat > y0)
                    && !(loc->m_lat < y1)) {
                    float sx = MapToScreenX(loc->m_long * 120000.0f);
                    float sy = MapToScreenY(loc->m_lat * 120000.0f);
                    char file[MAX_PATH];
                    sprintf(file, "%s%s.tga", path, loc->m_file);
                    sTexture* tex = LoadTgaTexture(file, 9, 4, 0);
                    if (!tex) continue;
                        CDrawingPrimitive* prim = new CDrawingPrimitive(loc->m_name);
                        m_locLayer->AddObject(prim);
                        prim->SetMaterial(new sMaterial(-2, 0, 0.0f, 0.0f, 0.0f, 0, tex, 0));

                        float w = tex->width * 7.1885f / m_zooms[m_zoom];
                        float h = tex->height * 7.1885f / m_zooms[m_zoom];
                        sPoint c;
                        sPoint pts[4];
                        c.x = sx; c.y = sy; c.z = 0;
                        c.r = 1.0f; c.g = 1.0f; c.b = 1.0f; c.a = 1.0f;
                        c.u = 0; c.v = 0; memset(&c.su, 0, 24);

                        pts[0].x = sx - w; pts[0].y = h + sy; pts[0].z = 0;
                        pts[0].r = 1.0f; pts[0].g = 1.0f; pts[0].b = 1.0f; pts[0].a = 1.0f;
                        pts[0].u = 0; pts[0].v = 0; memset(&pts[0].su, 0, 24);

                        pts[1].x = w + sx; pts[1].y = h + sy; pts[1].z = 0;
                        pts[1].r = 1.0f; pts[1].g = 1.0f; pts[1].b = 1.0f; pts[1].a = 1.0f;
                        pts[1].u = 1.0f; pts[1].v = 0; memset(&pts[1].su, 0, 24);

                        pts[2].x = w + sx; pts[2].y = sy - h; pts[2].z = 0;
                        pts[2].r = 1.0f; pts[2].g = 1.0f; pts[2].b = 1.0f; pts[2].a = 1.0f;
                        pts[2].u = 1.0f; pts[2].v = 1.0f; memset(&pts[2].su, 0, 24);

                        pts[3].x = sx - w; pts[3].y = sy - h; pts[3].z = 0;
                        pts[3].r = 1.0f; pts[3].g = 1.0f; pts[3].b = 1.0f; pts[3].a = 1.0f;
                        pts[3].u = 0; pts[3].v = 1.0f; memset(&pts[3].su, 0, 24);

                        prim->SetPoints(4, pts, false);
                        prim->SetRotation(c, loc->m_heading * 0.017453292f);
                        lastName = loc->m_name;
                    // (the lines above keep the indentation of the `if (tex)' block they were)
                }
            }
        }
        sTexture* icon = g_pMapBackground[8]->textures[0];
        float hw = 0.0f;
        float hh = 0.0f;
        if (icon) {
            hw = icon->width * 0.5f;
            hh = icon->height * 0.5f;
        }
        if (m_zoom < m_80) {
            int date = (scene->m_year * 100 + scene->m_month) * 100 + scene->m_day;
            int time = scene->m_hour * 100 + scene->m_minute;
            for (int i = 0; i < mission->m_nUnits; i++) {
                SMisUnitV* u = mission->m_units[i];
                if (u->m_class != 0x197 || l > u->m_x || r < u->m_x || t < u->m_z || b > u->m_z) continue;
                int d0 = u->m_startDate, d1 = u->m_endDate;     // both loaded in front of the first date branch (0x4a9806)
                if (date >= d0 && date <= d1 && (date != d0 || time >= u->m_startTime)
                    && (date != d1 || time <= u->m_endTime)) {
                    float sx = MapToScreenX(u->m_x);
                    float sy = MapToScreenY(u->m_z);
                    unsigned int color = QuatToColor(*(Quat*)GetSideColor(u->m_side, 0.0f));
                    if (!lastName || strcmpi(lastName, u->m_name)) {
                        CDrawingBitmap* bmp = new CDrawingBitmap(u->m_name);
                        m_locLayer->AddObject(bmp);
                        if (bmp && g_pMapBackground[8]) {
                            bmp->SetPosition(sx - hw, sy + hh, sx + hw, sy - hh);
                            bmp->SetMaterial(g_pMapBackground[8]);
                            bmp->SetColor(color);
                        }
                    }
                    CDrawingText* txt = new CDrawingText(u->m_name);
                    if (txt) {
                        m_locLayer->AddObject(txt);
                        txt->SetPosition(sx + hw, hh + hh + sy, sx + 200.0f, sy - (hh + hh));
                        txt->SetFont((font::CFont*)g_pMenuFonts->GetFont(14));
                        txt->SetText(u->m_name, true);
                        txt->SetFlags(4);
                        txt->SetColor(color);
                    }
                }
            }
        }
        while (old)
            delete old;
    }
}

// FUNCTION: SH3 0x004a9a20
//   = CDrawingPrimitive::`scalar deleting destructor' (local vtable 0x52938c)

// FUNCTION: SH3 0x004a9a40
//   = CDrawingText::`scalar deleting destructor' (local vtable 0x529364)

// FUNCTION: SH3 0x004a9a60
//   (the centre is read into float locals: sh3.exe loads each double once and consumes it at its second use.
//   The (double) divisors stop cl's reciprocal CSE (the original divides 8 times); 1/120000 is the double 8.333333333333334e-06 (worker BO fix))
void CMapView::Center(double x, double z, bool absolute, bool update)   // set / move the centre (metres), clamp to +-180 / +-90 degrees, rebuild the transforms; update: terrain + locations
{
    if (absolute) {
        m_58 = x;
        m_60 = z;
    } else {
        m_58 += x;
        m_60 += z;
    }
    float zoom = (float)m_zooms[m_zoom];
    float w = m_scrRight - m_scrLeft;
    float hw = w * zoom * 0.5f;
    float h = m_scrTop - m_scrBottom;
    float hh = h * zoom * 0.5f;
    if ((m_58 - hw) * 8.333333333333334e-06< -180.0)
        m_58 = hw - 2.16e7f;
    if ((hw + m_58) * 8.333333333333334e-06> 180.0)
        m_58 = 2.16e7f - hw;
    if ((m_58 - hw) * 8.333333333333334e-06<= -180.0 && (hw + m_58) * 8.333333333333334e-06>= 180.0)
        m_58 = 0.0;
    if ((hh + m_60) * 8.333333333333334e-06> 90.0)
        m_60 = 1.08e7f - hh;
    if ((m_60 - hh) * 8.333333333333334e-06< -90.0)
        m_60 = hh - 1.08e7f;
    if ((hh + m_60) * 8.333333333333334e-06>= 90.0 && (m_60 - hh) * 8.333333333333334e-06<= -90.0)
        m_60 = 0.0;
    float cx = (float)m_58;     // float copies of the centre: the double loads are consumed in place
    float l = cx - hw;
    float r = cx + hw;
    m_mapLeft = l;
    m_mapRight = r;
    float cz = (float)m_60; float t = cz + hh;
    float b = cz - hh;
    m_mapTop = t;
    m_mapBottom = b;
    float a = r * m_scrLeft;
    float c = l * m_scrRight;
    float dx = r - l;
    m_offX = (a - c) / (double)dx;
    float e = t * m_scrBottom;
    float f = b * m_scrTop;
    float dy = t - b;
    m_offY = (e - f) / (double)dy;
    m_scaleX = w / (double)dx;
    m_scaleY = h / (double)dy;
    m_sOffX = (c - a) / (double)w;
    m_sOffY = (f - e) / (double)h;
    m_sScaleX = dx / (double)w;
    m_sScaleY = dy / (double)h;
    if (update && g_pTerrainPal) {
        g_pTerrainPal->Update(l, t, r, b, w, h);
        UpdateLayers(m_mapLeft, m_mapTop, m_mapRight, m_mapBottom);
    }
}

// The TU's globals (.bss 0x5543e8-0x554530, all of this object's range).  Zero-initialised definitions keep
// their definition order in .bss (docs/cl-data-order.md, second group), so they are written in address order;
// cl's 8-byte alignment of the arrays gives the two gaps of the original (0x5543ec, 0x55448c).  fableL2: no
// object defined them (11 of the link's absolute fillers).
CTerrainPal* g_pTerrainPal = 0;             // 0x5543e8
sMaterial* g_mapIcons[5][4] = { 0 };        // 0x5543f0
sMaterial* g_pMapBackground[9] = { 0 };     // 0x554440
SMapColor g_mapColor = { 0 };               // 0x554464
int g_nMapViews = 0;                        // 0x554474
CMapView** g_mapViews = 0;                  // 0x554478
float g_cursorX = 0, g_cursorY = 0;         // 0x55447c, 0x554480
float g_prevCursorX = 0, g_prevCursorY = 0; // 0x554484, 0x554488
char g_mapLabels[5][0x20] = { 0 };          // 0x554490
