// MenuUtils.h -- menu helpers of sh3.exe (MenuUtils.cpp, code 0x446480-0x448d4f): the menu
// key characters, 2D line shapes for the map/periscope overlays, text labels and the
// position / date / time strings.  Names are reconstructed.
#pragma once

class CIniFile;
struct sCamera;

// ---- menu keys ("Settings" section of the menu ini)
void LoadMenuKeySettings(CIniFile* ini);                                    // 0x446480
char* FindMenuKey(char* text, int which);                                   // 0x4464e0
bool IsMenuKey(char c, int which);                                          // 0x446510  which >= 3: any key
class MenuItem;
MenuItem* FindItemByKeyName(char* name, MenuItem* item);                   // 0x446550

// ---- line shapes (sCamera::BeginLines .. EndLines)
void DrawLine(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color);            // 0x446820
void DrawCrossMark(sCamera* cam, float x, float y, float size, unsigned int color, bool diagonal);   // 0x446870
void DrawCross(sCamera* cam, float x, float y, float size, float gap, unsigned int color);          // 0x446980
void DrawFlag(sCamera* cam, float x, float y, float w, float h, unsigned int color);                // 0x446a60
void DrawDiamond(sCamera* cam, float x, float y, float size, unsigned int color);                   // 0x446af0
void DrawCircle(sCamera* cam, float x, float y, float r, unsigned int color, float step);           // 0x446b90

void DrawMarker(sCamera* cam, float x, float y, float size, unsigned int color, int dir,
                bool filled);                                               // 0x446c50  triangle, dir 0..3 = right/left/up/down
struct sMaterial;
struct Quat;
void DrawRotatedSprite(sCamera* cam, sMaterial* mat, float x, float y, float c, float s,
                       Quat* color);                                        // 0x447100  quarter-size texture quad
void DrawDial(sCamera* cam, MenuItem* item, float value, float scale, float alpha); // 0x4473e0  scrolling strip (compass tape)
void DrawArcLine(sCamera* cam, float x, float y, float r, float a0, float a1, unsigned int color,
                 float step);                                               // 0x4484e0
void DrawArrow(sCamera* cam, float x0, float y0, float x1, float y1, unsigned int color, float size); // 0x448680

#ifdef KERNEL_SPOINT_DEFINED
#include "ThickLine.h"                  // CThickLine
#endif

// ---- strings
char* GetTorpedoName(int type);                                           // 0x447870  roman numerals
char* ParseIntList(char** p, int* value);                                   // 0x4478f0
void SplitDegrees(float v, int* deg, int* min, int* sec);                   // 0x447960
void DrawLabel(sCamera* cam, char* text, float x, float y, unsigned int color, unsigned int flags);  // 0x4487b0
void DrawValue(sCamera* cam, float value, float x, float y, unsigned int color, unsigned int flags,
               char* suffix, int precision);                                // 0x448830
void DrawClock(sCamera* cam, int seconds, float x, float y, unsigned int color, unsigned int flags); // 0x448900
char* GetCompassName(float heading);                                        // 0x448a50
char* FormatPosition(double x, double y, bool grid);                        // 0x448aa0
char* FormatDate(unsigned short day, unsigned short month, unsigned short year, char* out);         // 0x448c30
char* FormatDateTime(int date, int time, char* out);                        // 0x448c70
