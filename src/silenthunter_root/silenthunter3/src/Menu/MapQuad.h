// MapQuad.h -- the map colours and the two map-view helpers of MapQuad.cpp (sh3.exe 0x4a31d0-0x4a356f),
// used by NavMap.cpp.  Needs Kernel.h (sPoint) first.
#ifndef MENU_MAPQUAD_H
#define MENU_MAPQUAD_H

// Map colours (RGBA).
struct SMapColor {
    float r, g, b, a;
};
extern const SMapColor kColorGreen;     // 0x528f78  (the five are defined in MapQuad.cpp: sh3.exe has them in front of
extern const SMapColor kColorRed;       // 0x528f88   WrapAngle's -pi 0x528fcc, i.e. in the plain .rdata of the object
extern const SMapColor kColorBlue;      // 0x528f98   that holds WrapAngle, fableL5)
extern const SMapColor kColorGrey;      // 0x528fa8
extern const SMapColor kColorDark;      // 0x528fb8

// A screen quad for sCamera::DrawPrimitive (as SH3/Pages/MenuMovie.cpp's SQuad).
struct SMapQuad {
    sPoint p[4];
};

void MakeMapQuad(SMapQuad& out, float a0, float a1, float b0, float b1, float u0, float u1, bool horiz);   // 0x4a31d0
float WrapAngle(float a);                                                                                  // 0x4a3530

#endif
