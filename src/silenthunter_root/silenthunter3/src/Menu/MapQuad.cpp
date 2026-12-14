// MapQuad.cpp -- sh3.exe 0x4a31d0-0x4a356f (TU boundaries: Menu/TU_MAP.md).
// Two helpers of the map views, called only from NavMap.cpp (0x4a4524 .., 0x4a7314, 0x4a772e), and the map colours.
// They are an object of their own in front of NavMap.obj (sh3.exe's DrawAttackView 0x4a7190 calls WrapAngle; the
// dead `tracks[0].angle' store in front of the call is kept).  TU name invented.
//
// The object's .rdata: the five map colours (0x528f78, read by NavMap's GetSideColor / GetUnitColor / DrawUnits),
// a float nothing references (0x528fc8) and WrapAngle's -pi (0x528fcc).
#include <string.h>
#include "../Kernel/Kernel.h"
extern const float g_528f68[2] = { 3.0f, 0.0f }; extern const float g_528f70[2] = { 0.08726646f, 0.0f };   // 0x528f68 / 0x528f70: two 8-byte constants no code reads (3.0f and 5 degrees in radians, each followed by a zero dword; names, types and users unknown)
#include "MapQuad.h"   // SMapColor, SMapQuad (the map colours are defined below)
extern const SMapColor kColorGreen = { 0.1f, 0.6f, 0.1f, 1.0f };     // 0x528f78
extern const SMapColor kColorRed = { 0.6f, 0.1f, 0.1f, 1.0f };       // 0x528f88
extern const SMapColor kColorBlue = { 0.2f, 0.2f, 1.0f, 1.0f };      // 0x528f98
extern const SMapColor kColorGrey = { 0.3f, 0.3f, 0.3f, 1.0f };      // 0x528fa8
extern const SMapColor kColorDark = { 0.1f, 0.1f, 0.1f, 1.0f };      // 0x528fb8
// 0x528fc8: 14.377f, referenced by nothing in sh3.exe.  It is twice the 7.1885f of CMapView::UpdateLayers
// (0x529388, NavMap.cpp), so the original probably had a named constant that code halves; its real name and
// user are not known.
extern const float g_528fc8 = 14.377f;

// Builds a white, untransformed screen quad spanning a0..a1 along the strip and b0..b1 across it, with
// texture u running u0..u1 along the strip and v 0..1 across.  horiz = strip along screen x; otherwise the
// roles of x and y are swapped (a vertical strip).  Used by NavMap for scrolling map / scale strips.
// FUNCTION: SH3 0x004a31d0
void MakeMapQuad(SMapQuad& out, float a0, float a1, float b0, float b1, float u0, float u1, bool horiz)
{
    SMapQuad q;
    if (horiz) {
        q.p[0].x = a0;
        q.p[0].y = b0;
        q.p[0].z = 0;
        q.p[0].r = 1.0f;
        q.p[0].g = 1.0f;
        q.p[0].b = 1.0f;
        q.p[0].a = 1.0f;
        q.p[0].u = u0;
        q.p[0].v = 0;
        memset(&q.p[0].su, 0, 24);
        q.p[1].x = a1;
        q.p[1].y = b0;
        q.p[1].z = 0;
        q.p[1].r = 1.0f;
        q.p[1].g = 1.0f;
        q.p[1].b = 1.0f;
        q.p[1].a = 1.0f;
        q.p[1].u = u1;
        q.p[1].v = 0;
        memset(&q.p[1].su, 0, 24);
        q.p[2].x = a1;
        q.p[2].y = b1;
        q.p[2].z = 0;
        q.p[2].r = 1.0f;
        q.p[2].g = 1.0f;
        q.p[2].b = 1.0f;
        q.p[2].a = 1.0f;
        q.p[2].u = u1;
        q.p[2].v = 1.0f;
        memset(&q.p[2].su, 0, 24);
        q.p[3].x = a0;
        q.p[3].y = b1;
        q.p[3].z = 0;
        q.p[3].r = 1.0f;
        q.p[3].g = 1.0f;
        q.p[3].b = 1.0f;
        q.p[3].a = 1.0f;
        q.p[3].u = u0;
        q.p[3].v = 1.0f;
        memset(&q.p[3].su, 0, 24);
        out = q;
    } else {
        q.p[0].x = b0;
        q.p[0].y = a0;
        q.p[0].z = 0;
        q.p[0].r = 1.0f;
        q.p[0].g = 1.0f;
        q.p[0].b = 1.0f;
        q.p[0].a = 1.0f;
        q.p[0].u = u0;
        q.p[0].v = 0;
        memset(&q.p[0].su, 0, 24);
        q.p[1].x = b0;
        q.p[1].y = a1;
        q.p[1].z = 0;
        q.p[1].r = 1.0f;
        q.p[1].g = 1.0f;
        q.p[1].b = 1.0f;
        q.p[1].a = 1.0f;
        q.p[1].u = u1;
        q.p[1].v = 0;
        memset(&q.p[1].su, 0, 24);
        q.p[2].x = b1;
        q.p[2].y = a1;
        q.p[2].z = 0;
        q.p[2].r = 1.0f;
        q.p[2].g = 1.0f;
        q.p[2].b = 1.0f;
        q.p[2].a = 1.0f;
        q.p[2].u = u1;
        q.p[2].v = 1.0f;
        memset(&q.p[2].su, 0, 24);
        q.p[3].x = b1;
        q.p[3].y = a0;
        q.p[3].z = 0;
        q.p[3].r = 1.0f;
        q.p[3].g = 1.0f;
        q.p[3].b = 1.0f;
        q.p[3].a = 1.0f;
        q.p[3].u = u0;
        q.p[3].v = 1.0f;
        memset(&q.p[3].su, 0, 24);
        out = q;
    }
}

// Brings an angle in radians that is at most one turn out of range back into [-pi, pi].
// FUNCTION: SH3 0x004a3530
float WrapAngle(float a)
{
    return a > 3.1415925f ? a - 6.283185f : (a < -3.1415925f ? a + 6.283185f : a);
}
