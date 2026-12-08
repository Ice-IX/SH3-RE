// drvcore.h - the common part of the typed image drivers of the differential-function harness (6.3b targets:
// drv_*.cpp, built ONCE by VS2022 like imgdrv.cpp and run against both builds' images).
//
// A typed driver loads the images named in a syms.txt (run_diff.py's format: "image <file>" lines in load order,
// then "<Image>!<symbol> <rva hex>") from one build's folder, resolves the symbols to addresses, sets up the
// objects in C++ (byte buffers at the members' offsets, fake engine objects whose virtual functions are the
// driver's own code) and calls the image functions through typed pointers.  Its results go out as diffrec.h
// tables (<out>\<name>.cols / .bin), which run_diff.py compares between the two runs exactly as the exe side's.
// Only the images' code differs between the two runs: the driver's own float code is the same binary.
//
// Calling conventions from a plain function pointer: __thiscall is spelled __fastcall with a dummy edx
// argument (this in ecx, the rest on the stack, callee pops: the same as thiscall for dword-sized first
// arguments), see DRV_THISCALL.
#ifndef SH3_DRVCORE_H
#define SH3_DRVCORE_H
#include <windows.h>
#include <float.h>
#include <string>
#include <vector>
#include <map>
#include "diffrec.h"

struct DrvImage { std::string name; HMODULE mod; };
static std::vector<DrvImage> g_drvImages;
static std::map<std::string, unsigned char *> g_drvSyms;

// loads the images of syms.txt from dir; returns 0 on success
static int DrvLoad(const char *dir, const char *syms)
{
    SetDllDirectoryA(dir);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    FILE *fs = fopen(syms, "r");
    if (!fs) { fprintf(stderr, "drv: no %s\n", syms); return 2; }
    char line[4096];
    std::vector<std::pair<std::string, unsigned> > pend;
    while (fgets(line, sizeof line, fs)) {
        char a[2048], b[2048];
        if (sscanf(line, "%2047s %2047s", a, b) != 2)
            continue;
        if (!strcmp(a, "image")) {
            std::string path = std::string(dir) + "\\" + b;
            HMODULE m = LoadLibraryA(path.c_str());
            if (!m) { fprintf(stderr, "drv: LoadLibrary %s failed (%lu)\n", path.c_str(), GetLastError()); return 4; }
            DrvImage im;
            im.name = b;
            size_t dot = im.name.rfind('.');
            if (dot != std::string::npos)
                im.name = im.name.substr(0, dot);
            im.mod = m;
            g_drvImages.push_back(im);
        } else {
            pend.push_back(std::make_pair(std::string(a), (unsigned)strtoul(b, 0, 16)));
        }
    }
    fclose(fs);
    for (size_t i = 0; i < pend.size(); i++) {
        std::string s = pend[i].first;
        std::string img = s.substr(0, s.find('!'));
        HMODULE m = 0;
        for (size_t k = 0; k < g_drvImages.size(); k++)
            if (!_stricmp(g_drvImages[k].name.c_str(), img.c_str()))
                m = g_drvImages[k].mod;
        if (!m) { fprintf(stderr, "drv: image %s not loaded\n", img.c_str()); return 4; }
        g_drvSyms[s] = (unsigned char *)m + pend[i].second;
    }
    return 0;
}

// the address of "<Image>!<decorated name>" (exits when syms.txt does not have it)
static unsigned char *DrvSym(const char *s)
{
    std::map<std::string, unsigned char *>::iterator it = g_drvSyms.find(s);
    if (it == g_drvSyms.end()) { fprintf(stderr, "drv: unknown symbol %s\n", s); exit(3); }
    return it->second;
}

// an image global made writable (pokes of pointers etc.)
static void *DrvGlobal(const char *s, unsigned size)
{
    unsigned char *p = DrvSym(s);
    DWORD old;
    VirtualProtect(p, size, PAGE_READWRITE, &old);
    return p;
}

// the game's per-frame x87 state (DoFrame: _PC_64, round to nearest, all masked); call before each image call
static void DrvFpu(unsigned short cw = 0x037f)
{
    cw = dr_game_cw(cw);     // the VS2022 build: 53-bit, MXCSR 0x1F80 (diffrec.h)
    __asm fninit
    __asm fldcw cw
}

#define DRV_THISCALL __fastcall      // usage: typedef R (DRV_THISCALL *Fn)(void *self, void *edx, args...)

#endif
