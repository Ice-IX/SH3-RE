// StdAfx.h - the precompiled header of the multiplayer controllers (docs/multiplayer.md).  Attested:
// a PCH holding <string> (basic_string's c_str and find are called through their MSVCP71 imports:
// CLobbyRemote's constructor and GetURL, logic_error::what in FileTransfer.cpp).  The file name and
// the include list are ours.
// Users (build.json "pch"): FileTransfer.cpp, LobbyRemote.cpp; the other TUs show no evidence.
#ifndef STDAFX_H
#define STDAFX_H

#include <string>

#endif
