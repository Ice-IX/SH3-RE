// Terrain_decls.h - sh3.exe-side things Terrain.cpp uses that are owned by other TUs or
// pieces (names are guesses; sh3match infers the addresses from the relocations).  Part of
// the sh3.exe game library sources (Terrain.cpp only).
#ifndef TERRAIN_DECLS_H
#define TERRAIN_DECLS_H

class CGameSim;
class CMission;
struct sCamera;

// ---- piece E (sh3.exe's own objects) ----
float RandomFloat(float lo, float hi);  // 0x417ee0
float AddAngles(float a, float b);      // 0x4bc400 (degrees, wrapped)

// ---- fields read directly (views of classes declared elsewhere) ----


#endif
