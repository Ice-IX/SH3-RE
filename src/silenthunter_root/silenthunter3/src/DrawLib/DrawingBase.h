// DrawingBase.h - CDrawing and CDrawingLayer (DrawingBase.cpp, DrawingLayer.cpp).
// The drawing object classes are in DrawingObjects.h.
#ifndef DRAWLIB_DRAWINGBASE_H
#define DRAWLIB_DRAWINGBASE_H

#include "../Kernel/Kernel.h"

#ifndef DRAWLIB_API
#ifdef DRAWLIB_EXPORTS
#define DRAWLIB_API __declspec(dllexport)
#define DRAWLIB_INLINE(body) body
#else
#define DRAWLIB_API __declspec(dllimport)
#define DRAWLIB_INLINE(body) ;
#endif
// A drawable's constructor: the DLL defines it (DrawingObjects.cpp); sh3.exe's view has an in-class body that is only
// the base call, so it must never be inlined: __declspec(noinline) makes cl call DrawLib's constructor (which
// initialises the members: CDrawingLines' point list, the name, ...) and then store the client's own vtable (the
// scalar deleting destructors are local to sh3.exe).  Inlined (VC7.1 without noinline, C7 step 6 to 2026-12-15),
// the members stay garbage and the map's first Rectangle crashes.  VS2022 calls the import either way.
#ifdef DRAWLIB_EXPORTS
#define DRAWLIB_CTOR(decl, init) decl;
#else
#define DRAWLIB_CTOR(decl, init) __declspec(noinline) decl init {}
#endif

#endif

class CDrawingObject;
class CDrawingLayer;

// Owner of a priority-sorted list of layers.
class DRAWLIB_API CDrawing
{
public:
    CDrawingLayer *m_pLayers;       // +0x00
    float          m_fOffsetX;      // +0x04  offset used by Render(cam) (SetOffset)
    float          m_fOffsetY;      // +0x08

    CDrawing();
    ~CDrawing();
    CDrawingLayer *NewLayer(int priority, char *name);
    CDrawingLayer *GetLayer(int priority);
    void Render(sCamera *cam, float x, float y);
    void Render(sCamera *cam);
    void SetOffset(float x, float y);
};
ENG_ASSERT_SIZE(CDrawing, 0xC);

// Layer: sorted by priority in the owning CDrawing.
// vtable: sAutoList + [5] GetLayerType [6] Render
class DRAWLIB_API CDrawingLayer : public sAutoList
{
public:
    char           *m_pName;        // +0x0C
    int             m_nPriority;    // +0x10
    bool            m_bVisible;     // +0x14  =1
    CDrawingObject *m_pObjects;     // +0x18

    CDrawingLayer(CDrawingLayer **list, int priority, char *name);
    virtual ~CDrawingLayer();
    virtual unsigned int GetLayerType() DRAWLIB_INLINE({ return 0x7B37E277; })
    virtual void Render(sCamera *cam, float x, float y);

    void AddObject(CDrawingObject *obj);
    void DeleteObjects();
};
ENG_ASSERT_SIZE(CDrawingLayer, 0x1C);

#endif // DRAWLIB_DRAWINGBASE_H
