// PageNetSession_pch.h -- the precompiled header of PageNetSession.cpp (SH3/build.json "tu_options"; created by
// PageNetSession_pch.cpp).  Evidence for its two properties (re/archive/docs/sh3exe-link.md):
//  * <stdexcept> / <xstring> are inside it (through <vector>): the session model's vftable 0x525654 holds
//    TListModel<T>::GetRowText 0x48c810, the body that calls basic_string::c_str through the msvcp71 import.  cl emits
//    that form only when basic_string is a precompiled class; with it in the TU's text c_str is expanded and the TU
//    keeps a 108-byte GetRowText of its own, which sh3.exe does not have.
//  * sh3.exe's import table has, at this object's place in the load order, the 52 msvcp71 names that only the
//    discarded code of <string>'s tail (<istream>: the sentry classes, use_facet, the string operators) references.
//    A /Yu object does not emit COMDATs of its precompiled header; the object that CREATES it does: PageNetSession_pch.obj
//    (a plain compile of this header) is linked behind PageNetSession.obj.
// So everything through PagesH_ext.h is precompiled (the form of the other four list models' objects).
// The TU's two opt-ins stand here because a /Yu compile skips the source text in front of this header:
//  * PAGENETSESSION_EMIT_ORDER: PageNetSession.h's definition-order opt-in;
//  * LISTMODEL_NO_CTOR_SORT: leaves out ListModel.h's ctor Sort(-1) (no code).
#pragma once
#define PAGENETSESSION_EMIT_ORDER
#define LISTMODEL_NO_CTOR_SORT
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../Game.h"
#include "../GameShared.h"
#include "../_pending_game_decls.h"
#include <vector>
#include "PagesH_ext.h"
