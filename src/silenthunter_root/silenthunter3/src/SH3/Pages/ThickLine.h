// ThickLine.h -- CThickLine, the thick 2D line of the map / periscope overlays (MenuUtils.cpp; used by
// NavMap.cpp).  Needs Kernel.h (sPoint, sCamera) first.
#ifndef SH3_PAGES_THICKLINE_H
#define SH3_PAGES_THICKLINE_H

// Thick 2D line drawn as a strip of textured quads (sCamera::DrawPrimitive, 4 points).
// u runs along the line (texture length 1/m_uScale), v across it.
class CThickLine {
public:
    sPoint m_pts[4];            // +0x00  0/1 = start side, 2/3 = end side
    sPoint* m_list[4];          // +0xf0
    float m_u;                  // +0x100
    float m_uScale;             // +0x104
    float m_width;              // +0x108
    float m_alpha;              // +0x10c

    CThickLine();                                                           // 0x446610
    void Init(float texLen, float width, float r, float g, float b, float a);   // 0x4479d0
    sPoint** Segment(float x0, float y0, float x1, float y1, float a0, float a1); // 0x447a90
    sPoint** Continue(float x, float y, float a);                           // 0x447c20
    void DrawSegment(sCamera* cam, float x0, float y0, float x1, float y1, float a0, float a1); // 0x447d80
    void DrawCircle(sCamera* cam, float x, float y, float r, float step);  // 0x447dc0
    void DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step,
                 bool radii);                                               // 0x447ef0
    void DrawArc(sCamera* cam, float x, float y, float r, float a0, float a1, float step); // 0x448200
};

#endif
