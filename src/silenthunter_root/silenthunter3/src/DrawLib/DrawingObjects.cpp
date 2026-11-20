// DrawingObjects.cpp - DrawLib.dll drawable objects (0x10001ab0-0x10002dd0).
#include <string.h>
#include <math.h>
#include "DrawingObjects.h"
inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
// FUNCTION: DRAWLIB 0x10001ab0
CDrawingLayer::~CDrawingLayer() { EngFree(m_pName); while (m_pObjects) delete m_pObjects; }
class CLinePoint : public sAutoList   // one point of a CDrawingLines path (appended at the list's end)
{
public:
    float m_fX, m_fY; bool m_bMove;   // +0x0C, +0x10, +0x14 (MoveTo, else LineTo)
    CLinePoint(CLinePoint **list, float x, float y, bool move) : sAutoList(0)
    { m_fX = x; m_fY = y; m_bMove = move; while (*list) list = (CLinePoint **)&(*list)->next; Link((sAutoList **)list); }
};
// FUNCTION: DRAWLIB 0x10001b40
CDrawingObject::CDrawingObject(char *name) : sAutoList(0)
{
    if (!name) name = ""; char *p = (char *)EngAlloc(strlen(name) + 1, __FILE__, __LINE__);
    strcpy(m_pName = p, name);

    m_bVisible = true;
    m_pChildren = 0;
}

// FUNCTION: DRAWLIB 0x100026b0
CDrawingObject::~CDrawingObject()
{
    delete[] m_pName;
}
// Base Render draws the children only (tests m_bVisible inside the loop, as the original does).
// FUNCTION: DRAWLIB 0x10001bb0
void CDrawingObject::Render(sCamera *cam, float x, float y)
{
    for (CDrawingObject *child = m_pChildren; child; child = (CDrawingObject *)child->next)
    {
        if (!m_bVisible)
            return;
        child->Render(cam, x, y);
    }
}
// Appends the object at the end of `list` (draw order = insertion order).
// FUNCTION: DRAWLIB 0x10001c00
void CDrawingObject::LinkDrawObj(CDrawingObject **list)
{
    if (!list)
        return;
    while (*list)
        list = (CDrawingObject **)&(*list)->next;
    Link((sAutoList **)list);
}

// FUNCTION: DRAWLIB 0x10001c30
void CDrawingObject::AddChild(CDrawingObject *child)
{
    child->LinkDrawObj(&m_pChildren);
}
// Stores the rectangle as given; Render uses [2] - [0] as width and [1] - [3] as height.
// FUNCTION: DRAWLIB 0x10001c60
void CDrawingObject::SetPosition(float x, float y, float w, float h)
{
    m_fRect[0] = x;
    m_fRect[1] = y;
    m_fRect[2] = w;
    m_fRect[3] = h;
}

// FUNCTION: DRAWLIB 0x10001c80
void CDrawingObject::SetColor(unsigned int color)
{
    m_dwColor = color;
}
// Bitmap: whole texture (crop 0..1), white, no material yet.
// FUNCTION: DRAWLIB 0x100026d0
CDrawingBitmap::CDrawingBitmap(char *name) : CDrawingObject(name)
{
    m_fRect[0] = m_fRect[1] = m_fRect[2] = m_fRect[3] = 0.0f;
    m_fCrop[0] = m_fCrop[1] = 0.0f;
    m_fCrop[2] = m_fCrop[3] = 1.0f;
    m_pMaterial = 0;
    m_Color.x = m_Color.y = m_Color.z = m_Color.w = 1.0f;
}

// FUNCTION: DRAWLIB 0x10002720
CDrawingBitmap::~CDrawingBitmap()
{
    if (m_pMaterial)
        m_pMaterial->DeleteMe();
}
// One textured quad at offset + rectangle (depth -1), tinted by m_Color, crop as (u, v, du, dv).
// FUNCTION: DRAWLIB 0x10001c90
void CDrawingBitmap::Render(sCamera *cam, float x, float y)
{
    if (!m_bVisible || !m_pMaterial)
        return;
    cam->BeginDrawPrimitive(m_pMaterial, 4, false);
    cam->DrawBitmap(x + m_fRect[0], y + m_fRect[1], m_fRect[2] - m_fRect[0], m_fRect[1] - m_fRect[3], -1.0f,
                    m_Color.x, m_Color.y, m_Color.z, m_Color.w,
                    m_fCrop[0], m_fCrop[1], m_fCrop[2] - m_fCrop[0], m_fCrop[3] - m_fCrop[1]);
    cam->EndDrawPrimitive();
    CDrawingObject::Render(cam, x, y);
}

// FUNCTION: DRAWLIB 0x10001d50
void CDrawingBitmap::SetTexCrop(float u0, float v0, float u1, float v1)
{
    m_fCrop[0] = u0;
    m_fCrop[1] = v0;
    m_fCrop[2] = u1;
    m_fCrop[3] = v1;
}
// Also keeps the colour as four floats for DrawBitmap.
// FUNCTION: DRAWLIB 0x10001d70
void CDrawingBitmap::SetColor(unsigned int color)
{
    m_dwColor = color;
    ColorToQuat(color, m_Color, true);
}

// FUNCTION: DRAWLIB 0x10002760
CDrawingPrimitive::CDrawingPrimitive(char *name) : CDrawingObject(name)
{
    m_pMaterial = 0;
    m_nPoints = 0;
    m_pPoints = 0;
    m_pDraw = 0;
    m_ppDraw = 0;
    m_bFlag = false;
    m_RotCenter.x = 0.0f;
    m_RotCenter.y = 0.0f;
    m_RotCenter.z = 0.0f;
    m_fRotation = 0.0f;
    m_ScaleCenter.x = 0.0f;
    m_ScaleCenter.y = 0.0f;
    m_ScaleCenter.z = 0.0f;
    m_fScaleX = 1.0f;
    m_fScaleY = 1.0f;
}

// FUNCTION: DRAWLIB 0x100027c0
CDrawingPrimitive::~CDrawingPrimitive()
{
    if (m_pMaterial)
        m_pMaterial->DeleteMe();
    EngFree(m_pPoints);
    EngFree(m_ppDraw);
    EngFree(m_pDraw);
}

void TransformPoint(sPoint *out, Transform3D &t, sPoint *in);   // defined below (emitted before Text::Render)
// Offset added to points and centres for the call, scale about m_ScaleCenter, rotate about m_RotCenter.
// FUNCTION: DRAWLIB 0x10002810
void CDrawingPrimitive::Render(sCamera *cam, float x, float y)
{
    if (!m_bVisible)
        return;
    if (!m_pMaterial || !m_pPoints || !m_ppDraw || !m_pDraw)
        return;
    int i;
    if (x != 0.0f || y != 0.0f)
        for (i = 0; i < m_nPoints; i++)
        {
            m_pPoints[i].x += x;
            m_pPoints[i].y += y;
        }
    m_RotCenter.x += x;
    m_RotCenter.y += y;
    m_ScaleCenter.x += x;
    m_ScaleCenter.y += y;
    Transform3D t;
    t.Init(true, true);
    t.SetRotation(0.0f, 0.0f, m_fRotation, (AxisMode)2);
    t.t[0] = 0.0f;
    t.t[1] = 0.0f;
    t.t[2] = 0.0f;
    for (i = 0; i < m_nPoints; i++)
    {
        m_pDraw[i] = m_pPoints[i];
        m_pDraw[i].x -= m_ScaleCenter.x;
        m_pDraw[i].y -= m_ScaleCenter.y;
        m_pDraw[i].x *= m_fScaleX;
        m_pDraw[i].y *= m_fScaleY;
        m_pDraw[i].x += m_ScaleCenter.x;
        m_pDraw[i].y += m_ScaleCenter.y;
        m_pDraw[i].x -= m_RotCenter.x;
        m_pDraw[i].y -= m_RotCenter.y;
        TransformPoint(&m_pDraw[i], t, &m_pDraw[i]);
        m_pDraw[i].x += m_RotCenter.x;
        m_pDraw[i].y += m_RotCenter.y;
    }
    cam->BeginDrawPrimitive(m_pMaterial, m_nPoints, m_bFlag);
    cam->DrawPrimitive(m_ppDraw, true);
    cam->EndDrawPrimitive();
    if (x != 0.0f || y != 0.0f)
        for (i = 0; i < m_nPoints; i++)
        {
            m_pPoints[i].x -= x;
            m_pPoints[i].y -= y;
        }
    m_RotCenter.x -= x;
    m_RotCenter.y -= y;
    m_ScaleCenter.x -= x;
    m_ScaleCenter.y -= y;
    CDrawingObject::Render(cam, x, y);
}
// (Re)allocates the vertex arrays; points == NULL fills them with a default vertex.  The third
// parameter is handed to sCamera::BeginDrawPrimitive (meaning not established).
// FUNCTION: DRAWLIB 0x10002b10
void CDrawingPrimitive::SetPoints(int count, sPoint *points, bool flag)
{
    delete[] m_pPoints;
    delete[] m_ppDraw;
    delete[] m_pDraw;
    m_bFlag = flag;
    m_nPoints = count;
    if (count <= 0)
    {
        m_nPoints = 0;
        m_pPoints = 0;
        m_ppDraw = 0;
        m_pDraw = 0;
        return;
    }
    sPoint def = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    m_pPoints = new(__FILE__, __LINE__) sPoint[m_nPoints];
    m_pDraw = new(__FILE__, __LINE__) sPoint[m_nPoints];
    m_ppDraw = new(__FILE__, __LINE__) sPoint *[m_nPoints + 1];

    int i;
    for (i = 0; i < m_nPoints; i++)
    {
        m_pPoints[i] = points ? points[i] : def;
        m_ppDraw[i] = &m_pDraw[i];
    }
    m_ppDraw[i] = 0;
}

// FUNCTION: DRAWLIB 0x10001d90
void CDrawingPrimitive::SetRotation(sPoint &center, float angle) { m_RotCenter = center; m_fRotation = angle; }

// FUNCTION: DRAWLIB 0x10001db0
void CDrawingPrimitive::SetScale(sPoint &center, float sx, float sy) { m_ScaleCenter = center; m_fScaleX = sx; m_fScaleY = sy; }
// out = m * in + t (the operand order of each sum is the original's).
// FUNCTION: DRAWLIB 0x10001de0
inline void TransformPoint(sPoint *out, Transform3D &t, sPoint *in)
{
    float x = t.m[0][2] * in->z + t.m[0][1] * in->y + t.m[0][0] * in->x + t.t[0];
    float y = t.m[1][2] * in->z + t.m[1][0] * in->x + t.m[1][1] * in->y + t.t[1];
    float z = t.m[2][2] * in->z + t.m[2][0] * in->x + t.m[2][1] * in->y + t.t[2];
    out->z = z; out->x = x; out->y = y;
}

// FUNCTION: DRAWLIB 0x10002c90
CDrawingText::CDrawingText(char *name) : CDrawingObject(name) { m_pText = 0; m_pFont = 0; m_wFlags = 0; m_bOwnText = false; }

// FUNCTION: DRAWLIB 0x10002cc0
CDrawingText::~CDrawingText() { if (m_bOwnText) delete[] m_pText; }
// Draws the string through sh3.exe's font class (IFontDraw slot 2), scale 1.
// FUNCTION: DRAWLIB 0x10001e40
void CDrawingText::Render(sCamera *cam, float x, float y)
{
    if (!m_bVisible || !m_pText || !m_pFont)
        return;
    ((IFontDraw *)m_pFont)->Draw(cam, x + m_fRect[0], y + m_fRect[1], m_fRect[2] - m_fRect[0], m_fRect[1] - m_fRect[3],
                                  m_pText, m_wFlags, m_dwColor, 1.0f, 1.0f, 0, 0, 0, 0);
    CDrawingObject::Render(cam, x, y);
}
// copy = true: keep a private heap copy (freed by the next SetText / destructor); else borrow.
// FUNCTION: DRAWLIB 0x10001ed0
void CDrawingText::SetText(char *text, bool copy)
{
    if (m_bOwnText)
    {
        EngFree(m_pText);
        m_pText = 0;
    }
    if (copy)
    {
        m_bOwnText = true;
        if (text)
        {
            char *p = (char *)EngAlloc(strlen(text) + 1, __FILE__, __LINE__);
            strcpy(m_pText = p, text);
        }
    }
    else
    {
        m_bOwnText = false;
        m_pText = text;
    }
}

// FUNCTION: DRAWLIB 0x10001f50
void CDrawingText::SetFont(font::CFont *f) { m_pFont = f; }

// FUNCTION: DRAWLIB 0x10001f60
void CDrawingText::SetFlags(unsigned short flags) { m_wFlags = flags; }

// FUNCTION: DRAWLIB 0x10002d00
CDrawingLines::CDrawingLines(char *name) : CDrawingObject(name)
{ m_pMaterial = 0; m_pPoints = 0; m_nPoints = 0; m_nSegments = 0; m_bPenDown = false; }

// FUNCTION: DRAWLIB 0x10002d30
CDrawingLines::~CDrawingLines()
{
    if (m_pMaterial)
        m_pMaterial->DeleteMe();
    while (m_pPoints)
        delete m_pPoints;
}
// Lines are drawn in m_dwColor; with a material the same code runs (RenderMatLines ignores it).
// FUNCTION: DRAWLIB 0x10002d80
void CDrawingLines::Render(sCamera *cam, float x, float y)
{
    if (!m_bVisible)
        return;
    if (m_pMaterial)
        RenderMatLines(cam, x, y);
    else
        RenderLines(cam, x, y);
    CDrawingObject::Render(cam, x, y);
}
// BeginLines' flag: more connected segments than half the points (camera flag meaning not established).
// FUNCTION: DRAWLIB 0x10001f70
void CDrawingLines::RenderLines(sCamera *cam, float x, float y)
{
    cam->BeginLines(m_nSegments * 2 > m_nPoints);
    for (CLinePoint *p = m_pPoints; p; p = (CLinePoint *)p->next)
    {
        if (p->m_bMove)
            cam->MoveTo2D(x + p->m_fX, y + p->m_fY, m_dwColor);
        else
            cam->LineTo2D(x + p->m_fX, y + p->m_fY, m_dwColor);
    }
    cam->EndLines();
}

// FUNCTION: DRAWLIB 0x10002000
void CDrawingLines::RenderMatLines(sCamera *cam, float x, float y) { RenderLines(cam, x, y); }

// (blank/comment lines here keep the two `new` lines below at their original __LINE__ values)
// Path building: MoveTo starts a sub-path, LineTo extends it; m_nSegments counts the LineTos
// that follow another LineTo.
// FUNCTION: DRAWLIB 0x10002010
void CDrawingLines::MoveTo(float x, float y)
{
    new(__FILE__, __LINE__) CLinePoint(&m_pPoints, x, y, true);
    m_bPenDown = false;
    m_nPoints++;
}
// FUNCTION: DRAWLIB 0x10002060
void CDrawingLines::LineTo(float x, float y)
{
    new(__FILE__, __LINE__) CLinePoint(&m_pPoints, x, y, false);
    if (m_bPenDown)
        m_nSegments++;
    m_bPenDown = true;
    m_nPoints++;
}

// FUNCTION: DRAWLIB 0x100020b0
void CDrawingLines::Rectangle(float x0, float y0, float x1, float y1)
{
    MoveTo(x0, y0);
    LineTo(x1, y0);
    LineTo(x1, y1);
    LineTo(x0, y1);
    LineTo(x0, y0);
}

// Closed ellipse around (cx, cy) with radii rx, ry; `step` in degrees.
// FUNCTION: DRAWLIB 0x10002200
void CDrawingLines::Ellipse(float cx, float cy, float rx, float ry, float step)
{
    step *= 0.017453292f;
    MoveTo(cx + fastcos(-step) * rx, cy + fastsin(-step) * ry);
    for (float a = 0.0f; a < 6.283185f; a += step)
        LineTo(cx + fastcos(a) * rx, cy + fastsin(a) * ry);
}

// Arc from a0 to a1 (radians here, unlike Ellipse's degree step; either direction); `pie`
// adds the two radii to the centre.
// FUNCTION: DRAWLIB 0x10002350
void CDrawingLines::EllipseArc(float cx, float cy, float rx, float ry, float a0, float a1, float step, bool pie)
{
    if (pie)
    {
        MoveTo(cx, cy);
        LineTo(cx + fastcos(a0) * rx, cy + fastsin(a0) * ry);
    }
    else
        MoveTo(cx + fastcos(a0) * rx, cy + fastsin(a0) * ry);
    if (fabs(a1 - a0) > step)
    {
        if (a0 <= a1)
        {
            for (float a = a0 + step; a < a1; a += step)
                LineTo(cx + fastcos(a) * rx, cy + fastsin(a) * ry);
        }
        else
        {
            for (float a = a0 - step; a > a1; a -= step)
                LineTo(cx + fastcos(a) * rx, cy + fastsin(a) * ry);
        }
    }
    LineTo(cx + fastcos(a1) * rx, cy + fastsin(a1) * ry);
    if (pie)
        MoveTo(cx, cy);
}

// The inline operator delete/delete[] are defined only here, after every use (the placement
// operator new/new[] are defined at the top).  cl 13.10 defers a function that calls a
// not-yet-defined function to the end of the object: that reproduces the original order,
// where the destructors, the derived constructors, CDrawingPrimitive::Render/SetPoints and
// CDrawingLines::Render (0x10002690-0x10002dc0) follow ??_GCLinePoint after EllipseArc.
inline void __cdecl operator delete(void *p) { EngFree(p); }
inline void __cdecl operator delete[](void *p) { EngFree(p); }
