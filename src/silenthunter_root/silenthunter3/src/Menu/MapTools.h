// MapTools.h -- the navigation map tools (MapTools.cpp, sh3.exe 0x4a9d20-0x4ad4ff): points,
// Mark/Ruler/Range/Angle/Waypoint tools and the CMapTools message that owns them.  Used by
// NavMap.cpp (CNavMapView::m_tools).  Needs Kernel.h, FileManager.h, IMessageNet.h (MsgNet
// names), SimData.h and <string.h> first.
#pragma once

// A point of a map tool, linked into the tool's list (vtable 0x529470).
struct CMapPoint : public sAutoList {
    CEarthCoords* m_obj;                // +0x0c
    bool m_bShared;                     // +0x10 m_obj not owned
    CMapPoint(sAutoList** list, CEarthCoords* obj);
    CMapPoint(sAutoList** list, double x, double z, float y);
    CMapPoint(sAutoList** list, const char** text);
    virtual ~CMapPoint();
    virtual char* ToString();                                   // 5 (0x14)
};

// A labelled point ("Mark %d"; vtable 0x5296c4).
struct CMapLabelPoint : public CMapPoint {
    char m_label[0x14];                 // +0x14
    CMapLabelPoint(sAutoList** list, double x, double z, float y);
    CMapLabelPoint(sAutoList** list, const char** text) : CMapPoint(list, text)
    {
        strncpy(m_label, *text, 0x14);
        m_label[0x13] = 0;
    }
    virtual char* ToString();
};

// A map tool (Mark, Ruler, Range, Angle, Waypoint, ...; base vtable 0x529488, 0x40-0x50 bytes).
// Each tool keeps its points in world coordinates (CEarthCoords: x east, z north, y height) and is
// driven by the map view through CMapTools: NewPoint on a click on the map, OnMove while the mouse
// moves, OnClick on a click on a point, Deactivate when another tool is chosen; Save / Load write the
// points into the tool's section of the .map file.
class CMapTool {
public:
    char m_name[0x20];                  // +0x04 ini section
    CMapPoint* m_points;                // +0x24 point list
    CMapPoint* m_hover;                 // +0x28 point under the cursor
    CMapPoint* m_drag;                  // +0x2c point being moved
    int m_hidden;                       // +0x30  the tools' Draw returns at once when set (only the constructor writes it, 0)
    float m_markW, m_markH;             // +0x34 the point markers' half width / height in pixels (hit box, drawing)
    unsigned int m_color;               // +0x3c line / marker colour 0xRRGGBBAA

    CMapTool(const char* name)
    {
        strncpy(m_name, name, 0x20);
        m_name[0x1f] = 0;
        m_drag = 0;
        m_hover = 0;
        m_points = 0;
        m_hidden = 0;
        m_markW = 8.0f;
        m_markH = 8.0f;
        m_color = 0x55555588;
    }
    sAutoList** GetTail()
    {
        sAutoList** tail = (sAutoList**)&m_points;
        while (tail && *tail)
            tail = &(*tail)->next;
        return tail;
    }
    sAutoList** GetInsertPos(bool keep);                        // 0x4aaa60
    virtual ~CMapTool()                                         // 0 (sdd 0x4abb40)
    {
        while (m_points)
            delete m_points;
    }
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);   // 1 0x4aa440
    virtual CMapPoint* AddPoint(const char* text);              // 2  0x4ab630
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a); // 3  0x4ab5d0
    virtual bool HasHover();                                    // 4  (0x10)
    virtual bool Activate();                                    // 5  (0x14)
    virtual bool ActivateFirst();                               // 6  (0x18)
    virtual bool OnClick();                                     // 7  (0x1c)
    virtual bool Hide();                                        // 8  (0x20)
    virtual bool OnMove(double x, double y);                    // 9  (0x24)
    virtual void Highlight();                                   // 10 (0x28)
    virtual void Deactivate();                                  // 11 (0x2c)
    virtual bool IsBusy() { return false; }                     // 12 (0x30) vftable 0x529488: the fold survivor 0x4c9a40
    virtual void Cancel() {}                                    // 13 (0x34) vftable 0x529488: the fold survivor 0x4c4d80
    virtual void Save(CIniFile* ini);                           // 14 (0x38) 0x4ab520
    virtual void Load(CIniFile* ini);                           // 15 (0x3c) 0x4aa540
};

// The mark tool (vtable 0x5294e0, 0x40 bytes).
class CMapMark : public CMapTool {
public:
    CMapMark(const char* name);
    virtual ~CMapMark();
    virtual CMapPoint* AddPoint(const char* text);
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a);
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);
};

// The ruler tool (vtable 0x529520, 0x44 bytes): points in pairs.
class CMapRuler : public CMapTool {
public:
    CMapPoint* m_pending;               // +0x40 first point of an unfinished line
    CMapRuler(const char* name); virtual ~CMapRuler();           // out of line, empty: ??_G = 0x4abb40 (see MapTools.cpp)
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a); // 0x4abe90
    virtual bool OnClick();
    virtual void Deactivate();
    virtual bool IsBusy();
    virtual void Cancel();
    virtual bool Hide();                // A3-G2-01 (new override): also forgets the unfinished line's first point
};

// The range tool (vtable 0x529560, 0x44 bytes): a ruler whose second point follows the
// first.  Not derived from CMapRuler (its ctor inlines only CMapTool's); the members it
// shares with the ruler are identical code folded by /OPT:ICF.
class CMapRange : public CMapTool {
public:
    CMapPoint* m_pending;               // +0x40 the second point, following the mouse
    CMapRange(const char* name); virtual ~CMapRange();
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a); // = 0x4abe90 (ICF)
    virtual bool OnClick();                                     // = 0x4aa800 (ICF)
    virtual bool OnMove(double x, double y);
    virtual void Deactivate();                                  // = 0x4aa8e0 (ICF)
    virtual bool IsBusy();                                      // = 0x4aa900 (ICF)
    virtual void Cancel();                                      // = 0x4aaa30 (ICF)
    virtual bool Hide();                // A3-G2-01 (new override)
};

// The angle tool (vtable 0x5295a0, 0x48 bytes): points in triples.
class CMapAngle : public CMapTool {
public:
    CMapPoint* m_pending;               // +0x40 the last point placed of an unfinished angle
    int m_placed;                       // +0x44 points placed of the current angle
    CMapAngle(const char* name); virtual ~CMapAngle();
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a); // 0x4ac310
    virtual bool OnClick();
    virtual void Deactivate();
    virtual bool IsBusy();
    virtual void Cancel();                                      // = 0x4aaa30 (ICF)
    virtual bool Hide();                // A3-G2-01 (new override)
};

// The waypoint tool (0x50 bytes, ctor 0x4ace80).
// A search pattern of the waypoint tool (0x20 bytes, array new[] at CMapWaypoint+0x4c).
struct SWaypointPattern {
    char* m_name;                       // +0x00
    int m_key;                          // +0x04 command (0xb5..0xb7)
    CWaypointList m_list;               // +0x08
    SWaypointPattern() { m_name = 0; m_key = 0; }               // 0x4aaa40 (new[] iterator)
    ~SWaypointPattern() { EngFree(m_name); }
    void Load(const char* file);                                // 0x4ac460
};

struct sUnitContact;                    // the player's contact (g_pOwnContact)
class CUnit;

class CMapWaypoint : public CMapTool {
public:
    sUnitContact** m_contact;           // +0x40 &g_pOwnContact
    bool m_attached;                    // +0x44 attached to the unit
    bool m_mapNewer;                    // +0x45 the map points are the newer copy
    int m_nPatterns;                    // +0x48
    SWaypointPattern* m_patterns;       // +0x4c
    CMapWaypoint(const char* name, sUnitContact** contact);     // 0x4ace80
    virtual ~CMapWaypoint();                                    // 0x4ac540
    bool ReadUnit(sUnitContact* c);                             // 0x4ac5c0
    bool WriteUnit(sUnitContact* c);                            // 0x4ac800
    void CopyToUnit(sUnitContact* c);                           // 0x4ac8a0
    bool DropReached(CUnit* unit);                              // 0x4ac9c0
    void Attach(sUnitContact* c);                               // 0x4acc40
    void AddPattern(int key, float dirX, float dirY);           // 0x4accf0
    virtual void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size, bool active);
    virtual CMapPoint* NewPoint(double x, double z, float y, bool a);
    virtual bool OnClick();
    virtual bool Hide();
    virtual void Deactivate();
    virtual void Save(CIniFile* ini);
    virtual void Load(CIniFile* ini);
    virtual CMapPoint* InsertPoint(CEarthCoords* pos);          // 16 (0x40) 0x4acaf0
};

#define MAP_TOOL_COUNT 7

// The map tools (message object 0x342; ctor 0x4ad3a0, dtor 0x4aab30).  The tools are saved
// with the game (ISaveLoad::InstantSave) and reloaded by the message (OnReceive) into
// "<save path>/<save file>.map".
class CMapTools : public MsgNet::CMessage, public MsgNet::ISaveLoad {
public:
    CMapTool* m_tools[MAP_TOOL_COUNT];  // +0x28
    int m_cur;                          // +0x44 active tool, -1 none
    MsgNet::SIDNet m_id;                        // +0x48

    CMapTools(intptr_t a);
    virtual ~CMapTools();
    // IBaseObject (GetInterface: ICF 0x40a690, vftable 0x52965c slot 0, the CPageNetObject body (PageBarracks.h))
    virtual void* GetInterface(unsigned int iid, unsigned short role) { if (iid == 0xdc4d7b64) return static_cast<MsgNet::ISaveLoad*>(this); if (iid == 0xef92d140) return static_cast<IMessage*>(this); return 0; } virtual unsigned short GetObjectType();
    virtual MsgNet::SIDNet& GetID();
    // own
    virtual void Save(const char* path, const char* file, const char* ext);
    virtual void Load(const char* path, const char* file, const char* ext);
    // IMessage (GetPhysicalDest: ICF 0x412db0, vftable 0x5295f0 slot 1, the CPageNetObject body)
    virtual unsigned int GetPhysicalDest() { return 2; } virtual void Serialize(MsgNet::CMsgStream* stream);
    virtual bool OnReceive(IMessenger* messenger);
    // MsgNet::ISaveLoad
    virtual int InstantSave(IMessenger* messenger, char const* const file, char const* const name);

    CMapTool* GetTool(int i);
    void Draw(sCamera* cam, float x, float y, float* off, float* scale, float size);   // 0x4aabb0
    int SetTool(int mode, int tool);
    bool Finish(bool cancel);
    bool IsActive();
    bool AddPointAt(double x, double z, float y, bool a);
    bool HasHover();
    bool ActivateTool(bool click);
    bool MoveTool(double x, double y);
    bool ClickTool();
    bool HideTools(bool current);
    void CancelTool();
    void Clear();
    void EndTool()
    {
        if (m_cur != -1 && m_tools[m_cur])
            m_tools[m_cur]->Deactivate();
        m_cur = -1;
    }
};
