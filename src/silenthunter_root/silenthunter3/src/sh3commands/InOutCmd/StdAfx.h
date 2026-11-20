// StdAfx.h -- precompiled header of the InOutCmd handler TUs that build.json lists as "pch" users
// (/YuStdAfx.h; created by StdAfx.cpp).  FITTED: the include set and the user list reproduce
// sh3.exe's emission order.  Inline functions defined in a precompiled header get their IL at the
// end of a /Yu TU, so their users are compiled in the end phase (re/docs/cl-emission-order.md,
// "PCH inlines"): SoundCmd's ExecuteCmd (inline fabs from <math.h>), and through it Stop and Execute.
#ifndef SH3COMMANDS_INOUTCMD_STDAFX_H
#define SH3COMMANDS_INOUTCMD_STDAFX_H
#include <stdlib.h>
#include <math.h>
#include "../_pending_engine_decls.h"
#endif
