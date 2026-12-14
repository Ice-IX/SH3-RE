// PageNetSync_pch.cpp -- creates PageNetSync.cpp's own precompiled header (/YcPageNetSync_ext.h; SH3/build.json
// "tu_options" "Pages/PageNetSync.cpp" "pch"): the TU's first includes, <math.h> and PageNetSync_ext.h (the Pages
// StdAfx.h clashes with PagesH_ext.h).  The two opt-ins (no code): NetStream.h then only declares
// CNetStream::Serialize(SIDNet*) and ReadStr, and PageNetSync.h CPageNetSync::GetInterface and GetID;
// PageNetSync.cpp defines them (same bodies).
#define NETSTREAM_OOL(body) ;
#define PAGENETSYNC_OOL(body) ;
#include <math.h>
#include "PageNetSync_ext.h"
