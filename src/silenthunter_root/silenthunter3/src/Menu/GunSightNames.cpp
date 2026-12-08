// GunSightNames.cpp -- the gun sight's shell names: a data-only object linked right after GunSight.cpp. TU name is ours.
// sh3.exe: .data 0x53d078-0x53d087 (no code reference), .rdata 0x529978-0x5299a7 (the four strings, newest first).
// Evidence: GunSight's own plain-.rdata 5.0f (0x529974) precedes these strings, and cl 13.10 emits a TU's .data
// initializer literals before any plain-.rdata object of the same TU, so the table is not in GunSight's object.
char* g_szShellNames[] = { "AP_shell", "HE_shell", "AA_shell", "SS_shell" };   // 0x53d078
