// imgdrv.cpp - the image side of the differential-function harness (STAGE3A_WORKPLAN 6.3, WP8 item 3).
//
// usage: imgdrv <image dir> <syms.txt> <cases.bin> <out.bin> [nosse2]
//   nosse2: _set_SSE2_enable(0) in the UCRT first (its x87 asin / acos paths: what the wrappers of 3.2 give)
//
// Loads the game images named in syms.txt from <image dir> (one build: VC7.1 or VS2022) and calls functions
// of them by address (module base + the RVA from the image's .map file, which run_diff.py writes into
// syms.txt).  The driver is built ONCE (by VS2022) and run against both builds, so only the images' code
// differs between the two runs.  Every case is data (cases.bin, made by img_cases.py): the buffers, the
// pointer fixups between them, the arguments, the calling convention, the FPU control word, data pokes and
// dumps of image globals, and an optional repeat count (iterated functions: the same buffers, N calls).
// Per call the driver writes eax, edx, ST0 (as float and as double when the function returns a float),
// the FPU control and status words after the call, a fault flag, every buffer and every dump.
//
// cases.bin (little endian):  "SH3C" u32 ncases, then per case
//   u16 len, symbol ("Image!decorated")   u8 conv (0 cdecl, 1 thiscall, 2 stdcall)   u8 ret (0 eax, 1 ST0)
//   u16 cw   u32 repeat   u32 every (record after call k when k % every == every - 1 or k == repeat - 1)
//   u8 nbuf, per buffer: u32 size, bytes
//   u8 nfix, per fixup: u8 buf, u32 off, u8 target buf, u32 target off   (a pointer to target + off)
//   u8 this (buffer index, 0xff none)
//   u8 narg, per argument: u8 kind (0 dword, 1 pointer into a buffer, 2 null, 3 the high dword of the double whose
//        low dword is the argument before: x86 pushes it as a dword, x64 joins the two into one slot), u32 value
//        (dword / buf), u32 off
//   u8 npoke, per poke: u16 len, symbol, u32 size, bytes   (written into the image before the first call)
//   u8 ndump, per dump: u16 len, symbol, u32 size           (read after each recorded call)
// out.bin: per recorded call: u32 eax, u32 edx, u32 st0 as float bits, u64 st0 as double bits, u16 cw, u16 sw,
//   u32 fault, then the buffers and the dumps in order.
//
// x64 (stage 3c X4, run_diff_x64.py; built with imgcall64.asm): one calling convention, `this` the first argument;
// each argument one 8-byte slot, the first four in both the integer and the xmm register (imgcall64.asm).  The
// record: eax / edx = the low / high half of rax, st0 = xmm0 (its low 32 bits as the float, all 64 as the double),
// cw = the case's control word (no x87), sw = 0.  A pointer fixup writes 8 bytes: run_diff_x64.py passes only the cases
// whose buffers are laid out for the architecture (img_cases.py arch_layout: the x87 virtual returners).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <float.h>
#include "diffrec.h"     // dr_game_cw / dr_report_cw: the VS2022 build's float state (SH3DIFF_GAME_FPU)

struct Image { std::string name; HMODULE mod; };
static std::vector<Image> g_images;
static std::map<std::string, unsigned char *> g_syms;

static unsigned char *Resolve(const std::string &s)
{
    std::map<std::string, unsigned char *>::iterator it = g_syms.find(s);
    if (it == g_syms.end()) {
        fprintf(stderr, "imgdrv: unknown symbol %s\n", s.c_str());
        exit(3);
    }
    return it->second;
}

struct Reader {
    const unsigned char *p, *end;
    unsigned u8() { return *p++; }
    unsigned u16() { unsigned v = p[0] | p[1] << 8; p += 2; return v; }
    unsigned u32() { unsigned v; memcpy(&v, p, 4); p += 4; return v; }
    std::string str() { unsigned n = u16(); std::string s((const char *)p, n); p += n; return s; }
};

struct Arg { unsigned kind, value, off; };
struct Poke { unsigned char *at; std::vector<unsigned char> bytes; };
struct Dump { unsigned char *at; unsigned size; };

struct CallOut { unsigned eax, edx, f; unsigned __int64 d; unsigned short cw, sw; unsigned fault; };

#if defined(_M_X64)
extern "C" void CallX64(void *fn, const unsigned __int64 *slots, unsigned __int64 n, unsigned __int64 *out);

static void DoCall64(void *fn, const unsigned __int64 *slots, int nslots, unsigned short cw, CallOut *o)
{
    unsigned __int64 s[64] = { 0 }, r[2] = { 0, 0 };
    memcpy(s, slots, nslots * 8);
    dr_mxcsr();
    CallX64(fn, s, nslots < 4 ? 4 : nslots, r);
    o->eax = (unsigned)r[0];
    o->edx = (unsigned)(r[0] >> 32);
    o->f = (unsigned)r[1];
    o->d = r[1];
    o->cw = cw;
    o->sw = 0;
}
#else
// one call: pushes nargs dwords (args[0] first argument), ecx = thisp; returns eax / edx / ST0
static void DoCall(void *fn, unsigned *args, int nargs, void *thisp, int retst0, unsigned short cw, CallOut *o)
{
    unsigned r_eax = 0, r_edx = 0, r_f = 0;
    unsigned __int64 r_d = 0;
    unsigned short r_cw = 0, r_sw = 0;
    unsigned saved_esp = 0;
    __asm {
        mov     saved_esp, esp
        mov     ecx, nargs
        mov     edx, args
    pushloop:
        test    ecx, ecx
        jz      pushed
        dec     ecx
        push    dword ptr [edx + ecx * 4]
        jmp     pushloop
    pushed:
        fninit
        fldcw   cw
        mov     ecx, thisp
        call    dword ptr fn
        mov     esp, saved_esp
        mov     r_eax, eax
        mov     r_edx, edx
        cmp     retst0, 0
        je      noret
        fst     dword ptr r_f
        fstp    qword ptr r_d
    noret:
        fnstcw  r_cw
        fnstsw  r_sw
        fninit
    }
    o->eax = r_eax;
    o->edx = r_edx;
    o->f = r_f;
    o->d = r_d;
    o->cw = r_cw;
    o->sw = r_sw;
}
#endif

#if defined(_M_X64)
static int CallGuarded64(void *fn, const unsigned __int64 *slots, int nslots, unsigned short cw, CallOut *o)
{
    __try {
        DoCall64(fn, slots, nslots, cw, o);
        o->fault = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(o, 0, sizeof(*o));
        o->fault = GetExceptionCode();
    }
    return o->fault;
}
#else
static int CallGuarded(void *fn, unsigned *args, int nargs, void *thisp, int retst0, unsigned short cw, CallOut *o)
{
    __try {
        DoCall(fn, args, nargs, thisp, retst0, cw, o);
        o->fault = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(o, 0, sizeof(*o));
        o->fault = GetExceptionCode();
        unsigned short c = 0x037f;
        __asm fninit
        __asm fldcw c
    }
    return o->fault;
}
#endif

int main(int argc, char **argv)
{
    if (argc != 5 && argc != 6) {
        fprintf(stderr, "usage: imgdrv <image dir> <syms.txt> <cases.bin> <out.bin> [nosse2]\n");
        return 2;
    }
#if !defined(_M_X64)
    if (argc == 6 && !strcmp(argv[5], "nosse2"))
        _set_SSE2_enable(0);
#endif        // the driver's UCRT is the VS2022 images' ucrtbase.dll (MSVCR71 is not touched)
    std::string dir = argv[1];
    SetDllDirectoryA(dir.c_str());
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    // syms.txt: "image <file>" lines (load order), then "<Image>!<symbol> <rva hex>" lines
    FILE *fs = fopen(argv[2], "r");
    if (!fs) { fprintf(stderr, "imgdrv: no %s\n", argv[2]); return 2; }
    char line[4096];
    std::vector<std::pair<std::string, unsigned> > pend;
    while (fgets(line, sizeof line, fs)) {
        char a[2048], b[2048];
        if (sscanf(line, "%2047s %2047s", a, b) != 2)
            continue;
        if (!strcmp(a, "image")) {
            std::string path = dir + "\\" + b;
            HMODULE m = LoadLibraryA(path.c_str());
            if (!m) {
                fprintf(stderr, "imgdrv: LoadLibrary %s failed (%lu)\n", path.c_str(), GetLastError());
                return 4;
            }
            Image im;
            im.name = b;
            size_t dot = im.name.rfind('.');
            if (dot != std::string::npos)
                im.name = im.name.substr(0, dot);
            im.mod = m;
            g_images.push_back(im);
        } else {
            pend.push_back(std::make_pair(std::string(a), (unsigned)strtoul(b, 0, 16)));
        }
    }
    fclose(fs);
    for (size_t i = 0; i < pend.size(); i++) {
        std::string s = pend[i].first;
        std::string img = s.substr(0, s.find('!'));
        HMODULE m = 0;
        for (size_t k = 0; k < g_images.size(); k++)
            if (!_stricmp(g_images[k].name.c_str(), img.c_str()))
                m = g_images[k].mod;
        if (!m) { fprintf(stderr, "imgdrv: image %s not loaded\n", img.c_str()); return 4; }
        g_syms[s] = (unsigned char *)m + pend[i].second;
    }

    FILE *fc = fopen(argv[3], "rb");
    if (!fc) { fprintf(stderr, "imgdrv: no %s\n", argv[3]); return 2; }
    fseek(fc, 0, SEEK_END);
    long n = ftell(fc);
    fseek(fc, 0, SEEK_SET);
    std::vector<unsigned char> data(n);
    fread(&data[0], 1, n, fc);
    fclose(fc);
    Reader r = { &data[0], &data[0] + n };
    if (memcmp(r.p, "SH3C", 4)) { fprintf(stderr, "imgdrv: bad cases file\n"); return 2; }
    r.p += 4;
    unsigned ncases = r.u32();
    FILE *fo = fopen(argv[4], "wb");
    if (!fo) { fprintf(stderr, "imgdrv: cannot write %s\n", argv[4]); return 2; }
    setvbuf(fo, 0, _IOFBF, 1 << 20);
    unsigned faults = 0;
    for (unsigned c = 0; c < ncases; c++) {
        std::string sym = r.str();
        unsigned conv = r.u8(), ret = r.u8(), cw = r.u16(), repeat = r.u32(), every = r.u32();
        unsigned nb = r.u8();
        std::vector<std::vector<unsigned char> > bufs(nb);
        for (unsigned i = 0; i < nb; i++) {
            unsigned sz = r.u32();
            bufs[i].assign(r.p, r.p + sz);
            bufs[i].resize(sz + 16);         // slack: a wrong size does not write past the heap block
            r.p += sz;
        }
        std::vector<unsigned> sizes(nb);
        for (unsigned i = 0; i < nb; i++)
            sizes[i] = (unsigned)bufs[i].size() - 16;
        unsigned nf = r.u8();
        for (unsigned i = 0; i < nf; i++) {     // a pointer: 4 bytes on x86, 8 on x64 (run_diff_x64.py passes x64
            unsigned b = r.u8(), off = r.u32(), tb = r.u8(), toff = r.u32();    // only cases laid out for x64)
            unsigned char *p = &bufs[tb][0] + toff;
            memcpy(&bufs[b][off], &p, sizeof p);
        }
        unsigned th = r.u8();
        unsigned na = r.u8();
        std::vector<Arg> args(na);
        for (unsigned i = 0; i < na; i++) {
            args[i].kind = r.u8();
            args[i].value = r.u32();
            args[i].off = r.u32();
        }
        unsigned np = r.u8();
        for (unsigned i = 0; i < np; i++) {
            std::string s = r.str();
            unsigned sz = r.u32();
            unsigned char *at = Resolve(s);
            DWORD old;
            VirtualProtect(at, sz, PAGE_READWRITE, &old);
            memcpy(at, r.p, sz);
            r.p += sz;
        }
        unsigned nd = r.u8();
        std::vector<Dump> dumps(nd);
        for (unsigned i = 0; i < nd; i++) {
            dumps[i].at = Resolve(r.str());
            dumps[i].size = r.u32();
        }
        void *fn = Resolve(sym);
#if defined(_M_X64)
        std::vector<unsigned __int64> slots;
        if (th != 0xff)
            slots.push_back((unsigned __int64)&bufs[th][0]);
        for (unsigned i = 0; i < na; i++) {
            if (args[i].kind == 3 && !slots.empty())
                slots.back() |= (unsigned __int64)args[i].value << 32;
            else if (args[i].kind == 1)
                slots.push_back((unsigned __int64)(&bufs[args[i].value][0] + args[i].off));
            else
                slots.push_back(args[i].kind == 0 ? args[i].value : 0);
        }
        if (slots.size() > 64) {
            fprintf(stderr, "imgdrv (x64): case %u: too many arguments\n", c);
            return 2;
        }
        slots.push_back(0);
#else
        std::vector<unsigned> words(na + 1);
        for (unsigned i = 0; i < na; i++) {
            if (args[i].kind == 0 || args[i].kind == 3)
                words[i] = args[i].value;
            else if (args[i].kind == 1)
                words[i] = (unsigned)(&bufs[args[i].value][0] + args[i].off);
            else
                words[i] = 0;
        }
        void *thisp = th == 0xff ? 0 : &bufs[th][0];
        if (conv == 2 && th != 0xff) {     // not used
            fprintf(stderr, "imgdrv: stdcall with this\n");
            return 2;
        }
#endif
        if (!every)
            every = 1;
        unsigned dead = 0;       // after a fault the remaining calls of the case are not made (records say so)
        for (unsigned k = 0; k < (repeat ? repeat : 1); k++) {
            CallOut o;
            if (dead) {
                memset(&o, 0, sizeof o);
                o.fault = dead;
            } else {
#if defined(_M_X64)
                (void)conv; (void)ret;
                CallGuarded64(fn, &slots[0], (int)slots.size() - 1, (unsigned short)cw, &o);
#else
                CallGuarded(fn, na ? &words[0] : 0, (int)na, thisp, ret == 1, dr_game_cw((unsigned short)cw), &o);
                o.cw = dr_report_cw(o.cw, (unsigned short)cw);
#endif
                faults += o.fault != 0;
                dead = o.fault;
            }
            unsigned rep = repeat ? repeat : 1;
            if (k % every == every - 1 || k == rep - 1) {
                fwrite(&o.eax, 4, 1, fo);
                fwrite(&o.edx, 4, 1, fo);
                fwrite(&o.f, 4, 1, fo);
                fwrite(&o.d, 8, 1, fo);
                fwrite(&o.cw, 2, 1, fo);
                fwrite(&o.sw, 2, 1, fo);
                fwrite(&o.fault, 4, 1, fo);
                for (unsigned i = 0; i < nb; i++)
                    fwrite(&bufs[i][0], 1, sizes[i], fo);
                for (unsigned i = 0; i < nd; i++)
                    fwrite(dumps[i].at, 1, dumps[i].size, fo);
            }
        }
    }
    fclose(fo);
    printf("imgdrv: %u cases, %u faults\n", ncases, faults);
    return 0;
}
