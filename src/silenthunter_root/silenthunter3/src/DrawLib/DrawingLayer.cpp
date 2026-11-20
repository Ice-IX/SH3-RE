// DrawingLayer.cpp - CDrawingLayer: a named, prioritised list of drawing objects (DrawLib.dll).
#include <string.h>
#include "DrawingObjects.h"
#include "../Kernel/EngOperators.h"   // after the classes: see build.json

// The implicit/inline members of the object classes come first in this object
// (emitted at their class definitions in DrawingObjects.h), see the end of the file.

// (the EngAlloc must stay on line 19)

// The name is copied; the layer is inserted before the first layer of higher priority (after
// any of equal priority).


// FUNCTION: DRAWLIB 0x10001770
CDrawingLayer::CDrawingLayer(CDrawingLayer **list, int priority, char *name) : sAutoList(NULL)
{
    if (!name) name = "";
    char *p = (char *)EngAlloc(strlen(name) + 1, __FILE__, __LINE__);
    strcpy(m_pName = p, name);
    m_nPriority = priority;
    m_bVisible = true;
    if (list)
    {
        CDrawingLayer **pp = list;
        while (*pp && (*pp)->m_nPriority < priority)
            pp = (CDrawingLayer **)&(*pp)->next;
        Link((sAutoList **)pp);
    }
    m_pObjects = NULL;
}

// FUNCTION: DRAWLIB 0x10001810
void CDrawingLayer::Render(sCamera *cam, float x, float y)
{
    for (CDrawingObject *o = m_pObjects; o; o = (CDrawingObject *)o->next)
        o->Render(cam, x, y);
}

// FUNCTION: DRAWLIB 0x10001840
void CDrawingLayer::AddObject(CDrawingObject *obj)
{
    obj->LinkDrawObj(&m_pObjects);
}

// FUNCTION: DRAWLIB 0x10001850
void CDrawingLayer::DeleteObjects()
{
    while (m_pObjects)
        delete m_pObjects;
}

// (~CDrawingLayer, 0x10001ab0, is the first function of DrawingObjects.cpp: this object
// ends with the deleting destructors of the object classes.)

// Compiler-generated / header-inline members emitted into this object:
// FUNCTION: DRAWLIB 0x10001230
// ?GetObjectType@CDrawingObject@@UAEIXZ
// FUNCTION: DRAWLIB 0x10001240
// ??0CDrawingObject@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001290
// ??4CDrawingObject@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x100012e0
// ??_FCDrawingObject@@QAEXXZ
// FUNCTION: DRAWLIB 0x100012f0
// ?GetObjectType@CDrawingBitmap@@UAEIXZ
// FUNCTION: DRAWLIB 0x10001300
// ?SetMaterial@CDrawingBitmap@@QAEXPAUsMaterial@@@Z
// FUNCTION: DRAWLIB 0x10001320
// ??0CDrawingBitmap@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001380
// ??4CDrawingBitmap@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001410
// ??_FCDrawingBitmap@@QAEXXZ
// FUNCTION: DRAWLIB 0x10001420
// ?GetObjectType@CDrawingPrimitive@@UAEIXZ
// FUNCTION: DRAWLIB 0x10001430
// ?SetMaterial@CDrawingPrimitive@@QAEXPAUsMaterial@@@Z (identical to CDrawingLines::SetMaterial: folded by link /OPT:ICF)
// FUNCTION: DRAWLIB 0x10001450
// ?SetScale@CDrawingPrimitive@@QAEXAAUsPoint@@M@Z
// FUNCTION: DRAWLIB 0x10001470
// ?GetPoints@CDrawingPrimitive@@QAEPAUsPoint@@XZ
// FUNCTION: DRAWLIB 0x10001480
// ??0CDrawingPrimitive@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001510
// ??4CDrawingPrimitive@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x100015d0
// ??_FCDrawingPrimitive@@QAEXXZ
// FUNCTION: DRAWLIB 0x100015e0
// ?GetObjectType@CDrawingText@@UAEIXZ
// FUNCTION: DRAWLIB 0x100015f0
// ??0CDrawingText@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001630
// ??4CDrawingText@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001690
// ??_FCDrawingText@@QAEXXZ
// FUNCTION: DRAWLIB 0x100016a0
// ?GetObjectType@CDrawingLines@@UAEIXZ
// FUNCTION: DRAWLIB 0x100016b0
// ??0CDrawingLines@@QAE@ABV0@@Z
// FUNCTION: DRAWLIB 0x100016f0
// ??4CDrawingLines@@QAEAAV0@ABV0@@Z
// FUNCTION: DRAWLIB 0x10001760
// ??_FCDrawingLines@@QAEXXZ
// FUNCTION: DRAWLIB 0x10001870
// ??_ECDrawingObject@@UAEPAXI@Z
// FUNCTION: DRAWLIB 0x100018e0
// ??_ECDrawingBitmap@@UAEPAXI@Z
// FUNCTION: DRAWLIB 0x10001950
// ??_ECDrawingPrimitive@@UAEPAXI@Z
// FUNCTION: DRAWLIB 0x100019d0
// ??_ECDrawingText@@UAEPAXI@Z
// FUNCTION: DRAWLIB 0x10001a40
// ??_ECDrawingLines@@UAEPAXI@Z
