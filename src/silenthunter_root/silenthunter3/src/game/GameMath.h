// GameMath.h -- VecCopy (float pointers) and SetPosition, shared by SH3Controllers/BirdCtrl.cpp, game/MineFields.cpp,
// game/Terrain.cpp, game/scene.cpp.  Each file includes it where its own first copy stood (every call follows).  Needs
// sObject (Kernel.h) first.
#ifndef GAME_GAMEMATH_H
#define GAME_GAMEMATH_H

inline void VecCopy(float *d, float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
inline void SetPosition(sObject *obj, float x, float y, float z) { obj->local.t[0] = x; obj->local.t[1] = y; obj->local.t[2] = z; }

#endif
