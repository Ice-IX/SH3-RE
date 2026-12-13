// SavePaths.h -- the argument of the game state's save / replay commands (INetState::Command 0x12f / 0x130 and
// StartGame): the save directory and file name.  Shared by Multiplayer (Pages.h) and sh3.exe (SH3/Pages).
#ifndef MULTIPLAYER_SAVEPATHS_H
#define MULTIPLAYER_SAVEPATHS_H
struct SSavePaths
{
    char *m_pPath;
    char *m_pFile;
};
#endif
