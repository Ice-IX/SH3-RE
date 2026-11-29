// Stand-ins for the sh3.exe globals that the community-patch TUs under test reference but the tests do not
// link (the game itself is not part of the test programs).  CPInterface.cpp: &g_pGuiDials -> CPLiveState::guiDials.
struct CGuiDials;
CGuiDials* g_pGuiDials;
// CommunityPatches::Startup -> Sensors/SensorParams.cpp's re-read of Sensors.cfg when [GWX] IniParserFix is on: counted
// (test_cp_loader's TestIniParserFix)
int g_cpReloadSensorParamsCalls;
void CP_ReloadSensorParams() { g_cpReloadSensorParamsCalls++; }
