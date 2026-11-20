// StdAfx.h -- precompiled header of the page TUs that are compiled /Yu (SH3/build.json "pch" users).
// The original page objects were compiled with a precompiled header: under /Yu every inline defined
// in the PCH (operator delete, GetMultiplayerMaster, MenuListBox::GetItem, ...) gets its IL at the
// end of the TU, which defers ??_G and every function using such an inline into the end phase
// (re/docs/cl-emission-order.md "??_G and late callees").  The content is FITTED: Game.h plus
// PagesL_ext.h (CListBoxH::SelText) is the smallest common set found that reproduces the original
// order of all users (re/experiments/gemit; Game.h alone: 12 of the 13).
// <string> is evidence, not fitted: with <string>/<stdexcept> inside the PCH, std::logic_error::what is
// compiled before basic_string::c_str's IL and calls it through the msvcp71 import, as the originals
// of PageNetLobby (0x481010: add ecx,0xc / jmp [__imp_c_str]) and PageComLobby (GetRowText) do.
// <algorithm> is FITTED (2026-11-09, NetResults/NetClassament): an STL header between PagesL_ext.h and
// <string> moves the template/PCH-inline merge so that the vector<Entry> chain of PageNetResults and
// PageNetClassament lands one end sweep later and copy_backward inlines _Copy_backward_opt, as in sh3.exe
// (<xutility>/<list>/<map>/<memory> do the same; which header the original had is unknown).  The order of
// the other users is unchanged (Pages TU_MAP "Network pages", fourth pass).
#pragma once
#include "../Game.h"
#include "PagesL_ext.h"
#include <algorithm>
#include <string>
