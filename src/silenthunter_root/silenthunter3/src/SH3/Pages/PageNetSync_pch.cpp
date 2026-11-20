// PageNetSync_pch.cpp -- creates PageNetSync.cpp's own precompiled header (/YcPageNetSync_ext.h; SH3/build.json
// "tu_options" "Pages/PageNetSync.cpp" "pch"): the TU's first includes, <math.h> and PageNetSync_ext.h.  FITTED
// (emission order, codegen-recipes item 110): under /Yu the inlines of these headers get their IL at the end of the TU,
// so their users are end-phase functions and the two adjustor thunks follow their vftables' first users as in sh3.exe
// (re/docs/cl-emission-order.md "Dead references without a caller..."; the Pages StdAfx.h clashes with PagesH_ext.h).
// The two opt-ins (FITTED, no code): NetStream.h then only declares CNetStream::Serialize(SIDNet*) and ReadStr, and
// PageNetSync.h CPageNetSync::GetInterface and GetID; PageNetSync.cpp defines them (same bodies) at sh3.exe's positions.
#define NETSTREAM_OOL(body) ;
#define PAGENETSYNC_OOL(body) ;
#include <math.h>
#include "PageNetSync_ext.h"
