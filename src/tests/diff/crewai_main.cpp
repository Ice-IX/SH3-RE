// crewai_main.cpp - the test program of x_crewai.py (6.3b: CrewAI aiming and the CTDC members).  Built twice:
// VC7.1 with the sh3.exe TUs (MisTDC.cpp, UnitUtils.cpp, CrewAI.cpp) and their flags against MSVCR71, VS2022 with
// the 3a settings against the UCRT; each runs in its own build's image folder.
// usage: crewai <image dir> <syms.txt> <out dir> <samples>
#include <windows.h>
#include "diffrec.h"

void RunTdc(int n, void* vft);      // crewai_tdc.cpp
void RunCrew(int n, void* vft);     // crewai_crew.cpp

int main(int argc, char** argv)
{
    if (argc != 5) {
        printf("usage: crewai <image dir> <syms.txt> <out dir> <samples>\n");
        return 2;
    }
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    char p[600];
    sprintf(p, "%s\\SH3Sim.act", argv[1]);
    HMODULE sim = LoadLibraryExA(p, 0, 8);     // LOAD_WITH_ALTERED_SEARCH_PATH: its imports from the image folder
    if (!sim) { printf("LoadLibrary %s failed (%lu)\n", p, GetLastError()); return 4; }
    FILE* f = fopen(argv[2], "r");
    if (!f) { printf("no %s\n", argv[2]); return 2; }
    char line[1024];
    unsigned rva = 0;
    while (fgets(line, sizeof line, f)) {
        char a[900], b[100];
        if (sscanf(line, "%899s %99s", a, b) == 2 && !strcmp(a, "SH3Sim!??_7wpn_SubTorpedoSys@@6B@"))
            rva = (unsigned)strtoul(b, 0, 16);
    }
    fclose(f);
    if (!rva) { printf("no wpn_SubTorpedoSys vftable in %s\n", argv[2]); return 3; }
    int n = atoi(argv[4]);
    dr_init(argv[3], n < 1000);
    void* vft = (char*)sim + rva;
    RunTdc(n, vft);
    RunCrew(n, vft);
    printf("crewai (_MSC_VER %d): done\n", _MSC_VER);
    return 0;
}
