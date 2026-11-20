// StdAfx.h - the precompiled header of the multiplayer controllers (docs/multiplayer.md, seventh
// pass).  Attested: a PCH holding <string> (under /Yu, basic_string's c_str and find are called
// through their MSVCP71 imports: CLobbyRemote's constructor and GetURL, logic_error::what in
// FileTransfer.cpp; compiled directly, cl inlines them).  FITTED: the file name and the include list
// (only <string>; adding <map>, <vector>, windows/winsock or the engine headers changes nothing).
// Users (build.json "pch"): FileTransfer.cpp, LobbyRemote.cpp; the other TUs show no evidence.
#ifndef STDAFX_H
#define STDAFX_H

#include <string>

#endif
