// StdAfx.h -- precompiled header of the page TUs that are compiled /Yu (SH3/build.json "pch" users).
// The original page objects were compiled with a precompiled header; its content is ours (Game.h plus
// PagesL_ext.h).  <string> is evidence: with <string>/<stdexcept> inside the PCH, std::logic_error::what
// calls basic_string::c_str through the msvcp71 import, as the originals of PageNetLobby (0x481010) and
// PageComLobby (GetRowText) do.  Which other STL header (here <algorithm>) the original had is unknown.
#pragma once
#include "../Game.h"
#include "PagesL_ext.h"
#include <algorithm>
#include <string>
