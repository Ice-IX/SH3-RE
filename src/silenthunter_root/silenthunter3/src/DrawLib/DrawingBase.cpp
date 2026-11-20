// DrawingBase.cpp - CDrawing: a priority-sorted list of layers (DrawLib.dll).
#include "DrawingBase.h"
inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); } inline void __cdecl operator delete(void *p) { EngFree(p); }

// FUNCTION: DRAWLIB 0x100010a0
CDrawing::CDrawing()
{
    m_pLayers = NULL;
}

// FUNCTION: DRAWLIB 0x100010b0
CDrawing::~CDrawing()
{
    while (m_pLayers)
        delete m_pLayers;
}

// (the `new` must stay on line 27)

// Creates a layer and links it into m_pLayers; the layer constructor keeps the list sorted by
// ascending priority, and Render draws in list order (low priorities first, i.e. underneath).


// FUNCTION: DRAWLIB 0x100010d0
CDrawingLayer *CDrawing::NewLayer(int priority, char *name)
{
    return new(__FILE__, __LINE__) CDrawingLayer(&m_pLayers, priority, name);
}

// FUNCTION: DRAWLIB 0x10001110
CDrawingLayer *CDrawing::GetLayer(int priority)
{
    for (CDrawingLayer *l = m_pLayers; l; l = (CDrawingLayer *)l->next)
        if (l->m_nPriority == priority)
            return l;
    return NULL;
}

// Draws the visible layers, every object shifted by (x, y).
// FUNCTION: DRAWLIB 0x10001140
void CDrawing::Render(sCamera *cam, float x, float y)
{
    for (CDrawingLayer *l = m_pLayers; l; l = (CDrawingLayer *)l->next)
        if (l->m_bVisible)
            l->Render(cam, x, y);
}

// FUNCTION: DRAWLIB 0x10001180
void CDrawing::Render(sCamera *cam)
{
    Render(cam, m_fOffsetX, m_fOffsetY);
}

// FUNCTION: DRAWLIB 0x100011a0
void CDrawing::SetOffset(float x, float y)
{
    m_fOffsetX = x;
    m_fOffsetY = y;
}

// Compiler-generated members emitted at the class definitions (DrawingBase.h):
// FUNCTION: DRAWLIB 0x10001000
// ??4CDrawing@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001020
// ?GetLayerType@CDrawingLayer@@UAEIXZ
// FUNCTION: DRAWLIB 0x10001030
// ??0CDrawingLayer@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001070
// ??4CDrawingLayer@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x100011c0
// ??_ECDrawingLayer@@UAEPAXI@Z
