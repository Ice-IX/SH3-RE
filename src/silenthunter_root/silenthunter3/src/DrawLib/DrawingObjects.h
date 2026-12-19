// DrawingObjects.h - the drawable objects (DrawingObjects.cpp).
#ifndef DRAWLIB_DRAWINGOBJECTS_H
#define DRAWLIB_DRAWINGOBJECTS_H

#include "DrawingBase.h"

namespace font { class CFont; }   // defined by sh3.exe (font.cpp)

// sPoint (the 0x3c-byte vertex of CDrawingPrimitive) is defined in Kernel.h
// (included through DrawingBase.h).

class CLinePoint;                // DrawingObjects.cpp: one MoveTo/LineTo of a CDrawingLines

#ifdef DRAWLIB_EXPORTS
// font::CFont as DrawLib.dll calls it (the class is sh3.exe's, game/font.h: slot 0 the destructor, 1 Reload(char *),
// 2 draws a string).
struct IFontDraw
{
    virtual void vf00();
    virtual void Reload();
    virtual void Draw(sCamera *cam, float x, float y, float w, float h, char *text, unsigned short flags,
                      unsigned int color, float sx, float sy, int additive, int *lines, int *drawn, int firstLine);   // x64: lines / drawn were int (CFontBase::Render writes through them when not 0: a 0 passed as int left the upper half of the 8-byte slot undefined)
};
#endif

// Base drawable.  vtable: sAutoList + [5] GetObjectType [6] Render
//                         [7] SetPosition [8] SetColor
class DRAWLIB_API CDrawingObject : public sAutoList
{
public:
    char           *m_pName;        // +0x0C
    float           m_fRect[4];     // +0x10  x0, y0, x1, y1 (one array: the implicit copy ctor copies 16 bytes as a block)
    unsigned int    m_dwColor;      // +0x20  packed colour (text and lines; bitmaps convert it)
    bool            m_bVisible;     // +0x24  =1  hides the object and its children
    CDrawingObject *m_pChildren;    // +0x28  drawn after the object itself

    DRAWLIB_CTOR(CDrawingObject(char *name = "Generic object"), : sAutoList(0))
    virtual ~CDrawingObject();
    virtual unsigned int GetObjectType() DRAWLIB_INLINE({ return 0xE8CFE5B7; })
    virtual void Render(sCamera *cam, float x, float y);
    virtual void SetPosition(float x, float y, float w, float h);
    virtual void SetColor(unsigned int color);

    void LinkDrawObj(CDrawingObject **list);
    void AddChild(CDrawingObject *child);
};
ENG_ASSERT_SIZE(CDrawingObject, 0x2C);

// A textured rectangle (a material, optionally cropped and tinted).
class DRAWLIB_API CDrawingBitmap : public CDrawingObject
{
public:
    float      m_fCrop[4];          // +0x2C  u0, v0, u1, v1
    sMaterial *m_pMaterial;         // +0x3C  (reference counted: +0x18)
    Quat       m_Color;             // +0x40  from m_dwColor (ColorToQuat)

    DRAWLIB_CTOR(CDrawingBitmap(char *name = "Bitmap"), : CDrawingObject(name))
    virtual ~CDrawingBitmap();
    virtual unsigned int GetObjectType() DRAWLIB_INLINE({ return 0x64D180A7; })
    virtual void Render(sCamera *cam, float x, float y);
    virtual void SetColor(unsigned int color);

    void SetMaterial(sMaterial *mat) DRAWLIB_INLINE({ m_pMaterial = mat; if (mat) mat->refcount++; })
    void SetTexCrop(float u0, float v0, float u1, float v1);
};
ENG_ASSERT_SIZE(CDrawingBitmap, 0x50);

// A free vertex primitive (sPoint vertices drawn with a material through
// sCamera::DrawPrimitive), scaled and rotated in the screen plane around two centres.
class DRAWLIB_API CDrawingPrimitive : public CDrawingObject
{
public:
    sMaterial *m_pMaterial;         // +0x2C
    int        m_nPoints;           // +0x30
    sPoint    *m_pPoints;           // +0x34  the points as set
    sPoint   **m_ppDraw;            // +0x38  NULL-terminated list into m_pDraw (sCamera::DrawPrimitive)
    bool       m_bFlag;             // +0x3C  passed to BeginDrawPrimitive
    sPoint     m_RotCenter;         // +0x40
    float      m_fRotation;         // +0x7C  about the screen-normal axis (Transform3D::SetRotation)
    sPoint     m_ScaleCenter;       // +0x80
    float      m_fScaleX;           // +0xBC
    float      m_fScaleY;           // +0xC0
    sPoint    *m_pDraw;             // +0xC4  transformed copy drawn by Render

    DRAWLIB_CTOR(CDrawingPrimitive(char *name = "Primitive"), : CDrawingObject(name))
    virtual ~CDrawingPrimitive();
    virtual unsigned int GetObjectType() DRAWLIB_INLINE({ return 0x66431AC7; })
    virtual void Render(sCamera *cam, float x, float y);

    void SetMaterial(sMaterial *mat) DRAWLIB_INLINE({ m_pMaterial = mat; if (mat) mat->refcount++; })
    void SetPoints(int count, sPoint *points, bool);
    void SetRotation(sPoint &center, float angle);
    void SetScale(sPoint &center, float scale) DRAWLIB_INLINE({ SetScale(center, scale, scale); })
    void SetScale(sPoint &center, float sx, float sy);
    sPoint *GetPoints() DRAWLIB_INLINE({ return m_pPoints; })
};
ENG_ASSERT_SIZE(CDrawingPrimitive, 0xC8);

// A string drawn in a rectangle with one of sh3.exe's fonts.
class DRAWLIB_API CDrawingText : public CDrawingObject
{
public:
    char           *m_pText;        // +0x2C
    font::CFont    *m_pFont;        // +0x30
    unsigned short  m_wFlags;       // +0x34
    bool            m_bOwnText;     // +0x36  m_pText is a heap copy

    DRAWLIB_CTOR(CDrawingText(char *name = "Text"), : CDrawingObject(name))
    virtual ~CDrawingText();
    virtual unsigned int GetObjectType() DRAWLIB_INLINE({ return 0xD0810F97; })
    virtual void Render(sCamera *cam, float x, float y);

    void SetText(char *text, bool);
    void SetFont(font::CFont *f);
    void SetFlags(unsigned short flags);
};
ENG_ASSERT_SIZE(CDrawingText, 0x38);

// A 2D line path built with MoveTo/LineTo (and the Rectangle/Ellipse helpers), one colour.
class DRAWLIB_API CDrawingLines : public CDrawingObject
{
public:
    sMaterial  *m_pMaterial;        // +0x2C
    CLinePoint *m_pPoints;          // +0x30
    int         m_nPoints;          // +0x34
    int         m_nSegments;        // +0x38
    bool        m_bPenDown;         // +0x3C  last point was a LineTo

    DRAWLIB_CTOR(CDrawingLines(char *name = "Lines"), : CDrawingObject(name))
    virtual ~CDrawingLines();
    virtual unsigned int GetObjectType() DRAWLIB_INLINE({ return 0x0E524CD7; })
    virtual void Render(sCamera *cam, float x, float y);

    void SetMaterial(sMaterial *mat) DRAWLIB_INLINE({ m_pMaterial = mat; if (mat) mat->refcount++; })
    void RenderLines(sCamera *cam, float x, float y);
    void RenderMatLines(sCamera *cam, float x, float y);
    void MoveTo(float x, float y);
    void LineTo(float x, float y);
    void Rectangle(float x0, float y0, float x1, float y1);
    void Ellipse(float, float, float, float, float);
    void EllipseArc(float, float, float, float, float, float, float, bool);
};
ENG_ASSERT_SIZE(CDrawingLines, 0x40);

#endif // DRAWLIB_DRAWINGOBJECTS_H
