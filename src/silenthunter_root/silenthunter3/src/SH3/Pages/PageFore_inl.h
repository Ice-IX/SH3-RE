// PageFore_inl.h -- PageFore.cpp's includes and inlines; the TU's own precompiled header ends here (/YcPageFore_inl.h,
// SH3/build.json "tu_options" "Pages/PageFore.cpp").
#pragma once
#include "PagesD_ext.h"
#include "PageFore.h"

// FITTED (small, codegen-recipes item 160): a page pointer behind an assertion (`__assume` in the release build; its text
// is not recoverable). Members read through the result are loaded again, not taken from the values read through `this`.
inline CPageFore* CheckedFore(CPageFore* p) { CPageFore* page = p; __assume(page); return page; }

// FITTED (emission order): Action and Back read through PCH inlines, so they are end-phase functions behind Message
// (sh3.exe folded both into other pages' copies at 0x476980 / 0x477500, i.e. behind this TU's range). Code unchanged.
inline bool IsShownFore(CPageFore* p) { return p->m_state == 1; }
inline void BackFore(CPageFore* p) { p->MenuPage::Back(); }
