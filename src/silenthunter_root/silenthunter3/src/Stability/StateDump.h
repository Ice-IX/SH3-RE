// StateDump.h -- communitypatches.ini [Debug] StateDump: text dumps for comparing two builds of sh3.exe
// (stage 3a WP8 items 4 and 7, docs/modernization/STAGE3A_WORKPLAN.md section 6; user guide
// docs/modernization/WP8_STATEDUMP.md).  Code: StateDump.cpp (sh3.exe only, every build mode).
//
// With StateDump=0 (the default, or no communitypatches.ini) every entry point returns at once: no file is
// written and nothing changes.  With StateDump=1:
//  * at start (StateDumpStartup): statedump_ini.txt in the game folder, the effective value of every
//    communitypatches.ini key plus the file's raw contents;
//  * a single-player game that enters the 3D world (a save loaded, or a new mission / patrol started:
//    CPageGame::ResetAlpha) runs from that point on the fixed 0.01 s frame clock of the sequence capture
//    (g_bRecord), with the keyboard and mouse buttons ignored and the random generators re-seeded, for
//    StateDumpSeconds seconds of game time; then statedump_<n>.txt gets the state of the world (units,
//    environment, the player's boat, crew); the game is then paused (StateDumpPause=1, the default: a save made
//    now holds the dumped state) and goes on normally from there.
//
// Included by .cpp files only, never by a header.
#ifndef STATEDUMP_H
#define STATEDUMP_H

void StateDumpStartup(const char *exeDir);      // WinMain, after CP_STARTUP: reads [Debug], writes the ini dump
bool StateDumpEnabled();                        // [Debug] StateDump=1
bool StateDumpFrame(float *dt);                 // DoFrame: true (and *dt = 0.01) while a run is on: block input
void StateDumpScene(void *sim, float done);     // CGameSim::Action's end: `done` seconds of game time ran
void StateDumpLoadBegin(int mode);              // CPageGame::ResetAlpha's start (multiplayer master mode)
void StateDumpLoadEnd(int mode);                // CPageGame::ResetAlpha, the world is loaded (no frame ran yet)

// [Debug] CommandLog=N (0 = off, the default): CommandLog.log in the game folder, at most N lines, each
// "f=<frame> <text>": the posted and executed commands, the menu and camera command handlers, SendGameMessage,
// the radio page, and a "tick" every 30 frames (to see whether frames run).  For comparing two builds' input path.
bool CmdLogOn();
void CmdLog(const char *fmt, ...);
void CmdTrace(int frames);                      // per-frame lines (CmdTraceOn) for the next `frames` frames
bool CmdTraceOn();

#endif
