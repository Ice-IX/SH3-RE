// PageFore_inl.h -- PageFore.cpp's includes and inlines; the TU's own precompiled header ends here (/YcPageFore_inl.h,
// SH3/build.json "tu_options" "Pages/PageFore.cpp").
#pragma once
#include "PagesD_ext.h"
#include "PageFore.h"

// A page pointer behind an assertion (`__assume' in the release build; its text is not recoverable).
inline CPageFore* CheckedFore(CPageFore* p) { CPageFore* page = p; __assume(page); return page; }

// Used by Action and Back (sh3.exe folded both into other pages' copies at 0x476980 / 0x477500).
inline bool IsShownFore(CPageFore* p) { return p->m_state == 1; }
inline void BackFore(CPageFore* p) { p->MenuPage::Back(); }
