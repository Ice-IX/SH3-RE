// kernel_probe.cpp - load test of OUR rebuilt Kernel.dll (package K7, docs/dll-rebuild/K7.md).
//
// Loads the DLL given on the command line with LoadLibraryEx (no import library: the DLL is not
// loaded before this call), resolves every export of a list file by name AND by ordinal and prints
// both RVAs, then unloads it (DLL_PROCESS_DETACH runs the static destructors).  run_tests.py writes
// the list from the export table of a COPY of the original Kernel.dll (read as data, never loaded)
// and compares the output with that table and with our DLL's own export table.
//
// Usage: kernel_probe.exe KERNEL_DLL EXPORT_LIST OUT
//   EXPORT_LIST: one "ordinal name" per line.  OUT: "base <hex>", then one
//   "ordinal name rva_by_name rva_by_ordinal" per export (-1 when not resolved), then
//   "free <FreeLibrary result> <module still loaded>".
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: kernel_probe KERNEL_DLL EXPORT_LIST OUT\n");
        return 2;
    }
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (GetModuleHandleA("Kernel.dll")) {
        fprintf(stderr, "Kernel.dll already loaded before LoadLibrary\n");
        return 2;
    }
    // altered search path: msvcr71.dll is found next to the DLL
    HMODULE h = LoadLibraryExA(argv[1], 0, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) {
        fprintf(stderr, "LoadLibrary failed: error %lu\n", GetLastError());
        return 3;
    }
    FILE *in = fopen(argv[2], "r");
    FILE *out = fopen(argv[3], "w");
    if (!in || !out) {
        fprintf(stderr, "cannot open the list or the output file\n");
        return 2;
    }
    fprintf(out, "base %08lx\n", (unsigned long)h);
    char line[1024], name[1000];
    int ord, n = 0, bad = 0;
    while (fgets(line, sizeof(line), in)) {
        if (sscanf(line, "%d %999s", &ord, name) != 2)
            continue;
        FARPROC byName = GetProcAddress(h, name);
        FARPROC byOrd = GetProcAddress(h, (LPCSTR)(ULONG_PTR)(WORD)ord);
        long rn = byName ? (long)((char *)byName - (char *)h) : -1;
        long ro = byOrd ? (long)((char *)byOrd - (char *)h) : -1;
        fprintf(out, "%d %s %ld %ld\n", ord, name, rn, ro);
        n++;
        bad += rn < 0 || rn != ro;
    }
    fclose(in);
    BOOL freed = FreeLibrary(h);
    fprintf(out, "free %d %d\n", freed ? 1 : 0, GetModuleHandleA("Kernel.dll") ? 1 : 0);
    fclose(out);
    printf("kernel_probe: %d exports, %d not resolved or name/ordinal mismatch, FreeLibrary %d\n", n, bad,
           freed ? 1 : 0);
    return bad ? 1 : 0;
}
