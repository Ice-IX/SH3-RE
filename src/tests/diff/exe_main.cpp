// exe_main.cpp - the exe side of the differential-function harness (run_diff.py builds it twice: VC7.1 with the
// sh3.exe TUs' flags against MSVCR71, VS2022 with the 3a flags against the UCRT + ftol_compat).
// usage: diffexe <out dir> <samples> <atof tokens file or ->
#include "diffrec.h"

void RunCp(int n);
void RunCrt(int n, const char* tokens);

int main(int argc, char** argv)
{
    if (argc != 4) {
        printf("usage: diffexe <out dir> <samples> <tokens>\n");
        return 2;
    }
    int n = atoi(argv[2]);
    dr_init(argv[1], n < 20000);
    RunCp(n);
    RunCrt(n, argv[3]);
    printf("diffexe (_MSC_VER %d): done\n", _MSC_VER);
    return 0;
}
