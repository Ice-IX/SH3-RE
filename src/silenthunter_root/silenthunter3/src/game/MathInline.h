// MathInline.h -- small float helpers shared by the game objects and two pages (SetVector, FtoU; RoundToUInt is FtoU
// under the name Main.cpp and PeriscopePage.cpp use). Each file includes it where its own copy stood (every caller follows).
// font.cpp's stands late, behind CTextCursor::Prev, after a declaration: its earlier calls stay out of line.
#ifndef GAME_MATHINLINE_H
#define GAME_MATHINLINE_H

inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }

// Round a non-negative float to an integer through the 2^23 mantissa trick.
inline unsigned int FtoU(float f)   // plain inline (was static inline: a local COMDAT counts in the object's code span, fullcheck; fableL6)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}

inline unsigned RoundToUInt(float f) { f += 8388608.0f; return *(unsigned*)&f & 0x7fffff; }   // round(f) for 0 <= f < 2^23 (8388608.0f: Main.obj's first constant)

#endif
