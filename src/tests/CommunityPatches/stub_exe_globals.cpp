// Stand-ins for the sh3.exe globals that the community-patch TUs under test reference but the tests do not
// link (the game itself is not part of the test programs).  CPInterface.cpp: &g_pGuiDials -> CPLiveState::guiDials.
struct CGuiDials;
CGuiDials* g_pGuiDials;
