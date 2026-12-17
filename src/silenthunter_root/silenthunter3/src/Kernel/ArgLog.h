// ArgLog.h - communitypatches.ini [Debug] ArgLog=N (TEST_PLAN.md T2, record and replay): the float-heavy functions
// of the emulator differentials (Kernel, EnvSim, SH3Sim) record their inputs to ArgLog.bin, for the differential
// harnesses to replay them against the emulated original 1.4b (src/tests/replay/README in arglog.py's docstring).
//
// ONLY the instrumented build compiles anything here: SH3_ARGLOG is defined by `build_vs.cmd -ArgLog` (VS2022) or
// `build_all_dlls.py / build_dll.py / build_kernel.py --arglog` (VC7.1).  Without it SH3_ARGLOG(...) expands to
// nothing and the shipped images are byte-identical to a build without this header (re/tools/image_same.py; the
// include replaces a blank line of each instrumented TU, so no __LINE__ moves).
//
// Use, at the opening brace of a function (on the same line, again so that no line number moves):
//     { SH3_ARGLOG(SH3ArgRec("Kernel!MatrixProduct").P(1, a, sizeof(a)).P(2, b, sizeof(b)));
// The record names the function ("Image!Class::Name", the id of src/tests/invariants/functions_list.tsv) and lists
// its inputs, each an item with a SLOT = the argument's position in dwords on the stack (this not counted; a double
// takes two slots):
//     F(slot, float) / U(slot, dword) / D(slot, double)   an argument's value
//     P(slot, pointer, size)                               the bytes a pointer argument's function reads (from +0)
//     Q(slot, pointer, offset, size)                       ... from +offset; a null pointer records "null"
//     T(this, offset, size)                                bytes of the object (pointer-free fields only: a pointer
//                                                          cannot be replayed; the harness gives generated memory)
// The instrumented Kernel.dll (ArgLog.cpp) owns the flag, the file and the caps; the other images import them.
// When the key is 0 or missing, a recorded function costs one test of SH3ArgLogOn.
#ifndef SH3_ARGLOG_H
#define SH3_ARGLOG_H

#ifdef SH3_ARGLOG

#ifdef KERNEL_EXPORTS
#define SH3_ARGLOG_API
#else
#define SH3_ARGLOG_API __declspec(dllimport)
#endif
extern "C" SH3_ARGLOG_API int SH3ArgLogOn;
extern "C" SH3_ARGLOG_API void __cdecl SH3ArgLogRecord(const char *fn, const unsigned char *items, unsigned int size);

// One record, built on the stack and handed to Kernel.dll by the destructor (the end of the SH3_ARGLOG statement).
// Item: u8 kind ('V' value, 'P' pointed-to bytes, 'Z' null pointer, 'T' object bytes), u8 slot (0xff: this),
// u16 offset, u16 size, the bytes.  A record longer than the buffer is dropped (Kernel.dll counts it).
struct SH3ArgRec
{
    const char *fn;
    unsigned int n;
    unsigned char b[1536];
    explicit SH3ArgRec(const char *f) : fn(f), n(0) {}
    ~SH3ArgRec() { SH3ArgLogRecord(fn, b, n); }
    SH3ArgRec &Item(int kind, int slot, unsigned int off, const void *p, unsigned int size)
    {
        if (n == 0xffffffffu || n + 6 + size > sizeof(b)) {
            n = 0xffffffffu;        // too long: dropped
            return *this;
        }
        unsigned char *o = b + n;
        o[0] = (unsigned char)kind;
        o[1] = (unsigned char)slot;
        o[2] = (unsigned char)off;
        o[3] = (unsigned char)(off >> 8);
        o[4] = (unsigned char)size;
        o[5] = (unsigned char)(size >> 8);
        const unsigned char *s = (const unsigned char *)p;
        for (unsigned int i = 0; i < size; i++)
            o[6 + i] = s[i];
        n += 6 + size;
        return *this;
    }
    SH3ArgRec &F(int slot, float v) { return Item('V', slot, 0, &v, 4); }
    SH3ArgRec &U(int slot, unsigned int v) { return Item('V', slot, 0, &v, 4); }
    SH3ArgRec &D(int slot, double v) { return Item('V', slot, 0, &v, 8); }
    SH3ArgRec &Q(int slot, const void *p, unsigned int off, unsigned int size)
    {
        return p ? Item('P', slot, off, (const unsigned char *)p + off, size) : Item('Z', slot, 0, 0, 0);
    }
    SH3ArgRec &P(int slot, const void *p, unsigned int size) { return Q(slot, p, 0, size); }
    SH3ArgRec &T(const void *self, unsigned int off, unsigned int size)
    {
        return Item('T', 0xff, off, (const unsigned char *)self + off, size);
    }
};

#define SH3_ARGLOG(rec) do { if (SH3ArgLogOn) { rec; } } while (0)

#else   // the shipped build: nothing

#define SH3_ARGLOG(rec)

#endif  // SH3_ARGLOG
#endif  // SH3_ARGLOG_H
