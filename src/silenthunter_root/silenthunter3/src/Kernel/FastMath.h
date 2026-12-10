// FastMath.h -- fast float bit tricks and unit random values, shared by EnvSim/Rain.cpp, EventCamera/EventCamera.cpp,
// Kernel/Math.cpp, LipsSync/EyeBall.cpp, Menu/NavMap.cpp, Mission/MissionGenerator.cpp,
// SH3Collisions/ColisionableObject.cpp, SH3Controllers/CityLights.cpp, StateMachineCtl/AnimActions.cpp,
// camera/CameraBehavior/ShocksCollision.cpp, game/MineFields.cpp, game/Sea.cpp, game/SunHalo.cpp, game/TerUtils.cpp,
// game/WaterObject.cpp, game/gameinfo.cpp, movietex/movietex.cpp, sh3commands/InOutCmd/SubCmd.cpp.  Each file includes
// it where its own first copy stood (every call follows).  Needs Random32 (Kernel.h) for Random01 / RandomUnit first.
#ifndef KERNEL_FASTMATH_H
#define KERNEL_FASTMATH_H

inline float FastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }   // a square root through the exponent
inline float FastInvSqrt(float x) { int i = 0x5f3485bd - (*(int *)&x >> 1); return *(float *)&i; }   // its inverse
inline unsigned char FtoB(float f) { f += 8388608.0f; return *(unsigned char *)&f; }   // round to a byte (0 <= f < 256)
inline int FastFloatToInt(float f) { f += 8388608.0f; return *(int*)&f & 0x7fffff; }   // round (0 <= f < 2^23)
inline float Random01() { return (float)(Random32() * (1.0 / 4294967296.0)); }   // [0, 1)
inline float RandomUnit() { return (float)(Random32() * (1.0 / 4294967296.0)); }   // [0, 1) (Random01 under the game's name)

#endif
