// test_fixa_fmt_sdl.cpp -- round 2 slice fix_a, formats row Sound::SoundDataLib::Serialize: a read -> write round
// trip of a fixture sound library (.sdl-style: per record a u16 little-endian length, then the SoundInfoProp record:
// the "SoundInfo" group [u32 size]["SoundInfo\0"] and its 16 member records [u32 size][name\0][value], strings with
// their NUL, the rest raw), written by this test in a fresh run folder (no game data).
// Serialize, FindData and the property code are OUR built DLLs (the folder FIXA_IMG names, built by run_fixa_native.py from the IMAGES line below: Sound.act,
// property.dll, Kernel.dll, Utils.dll, MessageNet.dll, FileManager.dll), run
// natively (ours only; the CRT DLLs msvcr71 / msvcp71 come from the vc71 tooling: SH3_VC71, else SH3_TOOLS\vc71,
// else E:\tools\vc71, as re/tools/toolpaths.py).
// Checks: the loaded records' fields (FindData), a save writes the records back byte for byte (in the list's
// order: the load links each record at the head, so one round trip reverses the records and a second restores
// the fixture exactly), a missing file fails, Serialize(0) frees the library.
// LINK:
// INCLUDE:
// IMAGES: kernel property utils messagenet filemanager sound
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

typedef bool (*SerializeFn)(const char *, bool);
typedef void *(*FindDataFn)(const char *);

struct Rec { const char *name, *wave; unsigned char isFolder, loop, play, is3D; float vol, volVar, pitch, pitchVar,
             doppler, minR, maxR, delay; int category, priority; };

static int Prop(char *out, const char *name, const void *val, int n)
{
    int l = (int)strlen(name) + 1;
    unsigned size = l + n;
    memcpy(out, &size, 4);
    memcpy(out + 4, name, l);
    memcpy(out + 4 + l, val, n);
    return 4 + size;
}

// one library record: u16 length + the SoundInfo group (SoundInfoProp's member order)
static int Record(char *out, const Rec &r)
{
    char *g = out + 2, *p = g + 4 + 10;
    p += Prop(p, "Name", r.name, (int)strlen(r.name) + 1);
    p += Prop(p, "WaveName", r.wave, (int)strlen(r.wave) + 1);
    p += Prop(p, "IsFolder", &r.isFolder, 1);
    p += Prop(p, "Loop", &r.loop, 1);
    p += Prop(p, "Play", &r.play, 1);
    p += Prop(p, "Volume", &r.vol, 4);
    p += Prop(p, "VolumeVar", &r.volVar, 4);
    p += Prop(p, "Pitch", &r.pitch, 4);
    p += Prop(p, "PitchVar", &r.pitchVar, 4);
    p += Prop(p, "Is3D", &r.is3D, 1);
    p += Prop(p, "DopplerFactor", &r.doppler, 4);
    p += Prop(p, "MinRadius", &r.minR, 4);
    p += Prop(p, "MaxRadius", &r.maxR, 4);
    p += Prop(p, "Category", &r.category, 4);
    p += Prop(p, "Priority", &r.priority, 4);
    p += Prop(p, "Delay", &r.delay, 4);
    unsigned gsize = (unsigned)(p - g) - 4;
    memcpy(g, &gsize, 4);
    memcpy(g + 4, "SoundInfo", 10);
    unsigned short len = (unsigned short)(p - g);
    memcpy(out, &len, 2);
    return (int)(p - out);
}

static long ReadAll(const char *path, char *buf, long max)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    long n = (long)fread(buf, 1, max, f);
    fclose(f);
    return n;
}

static void Put(const char *path, const char *b, int n)
{
    FILE *f = fopen(path, "wb");
    fwrite(b, 1, n, f);
    fclose(f);
}

static HMODULE LoadOurs()
{
    typedef void *(WINAPI *AddDir)(const wchar_t *);
    AddDir add = (AddDir)GetProcAddress(GetModuleHandleA("kernel32.dll"), "AddDllDirectory");
    if (!add)
        return 0;
    char cwd[MAX_PATH], vc[MAX_PATH] = "", buf[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, cwd);
    if (!GetEnvironmentVariableA("SH3_VC71", vc, MAX_PATH)) {
        char tools[MAX_PATH];
        if (!GetEnvironmentVariableA("SH3_TOOLS", tools, MAX_PATH))
            strcpy(tools, "E:\\tools");
        sprintf(vc, "%s\\vc71", tools);
    }
    const char *dirs[] = { "kernel", "property", "utils", "messagenet", "filemanager", "sound" };
    wchar_t w[MAX_PATH];
    for (int i = 0; i < 7; i++) {
        if (i < 6)
            sprintf(buf, "%s\\%s", getenv("FIXA_IMG") ? getenv("FIXA_IMG") : ".", dirs[i]);
        else
            sprintf(buf, "%s\\bin", vc);
        char full[MAX_PATH];
        GetFullPathNameA(buf, MAX_PATH, full, 0);
        MultiByteToWideChar(CP_ACP, 0, full, -1, w, MAX_PATH);
        if (!add(w)) {
            printf("no folder %s\n", full);
            return 0;
        }
    }
    sprintf(buf, "%s\\sound\\Sound.act", getenv("FIXA_IMG") ? getenv("FIXA_IMG") : ".");
    char full[MAX_PATH];
    GetFullPathNameA(buf, MAX_PATH, full, 0);
    HMODULE h = LoadLibraryExA(full, 0, 0x00001000 | 0x00000400);   // SEARCH_DEFAULT_DIRS | USER_DIRS
    if (!h)
        printf("LoadLibraryEx %s: error %lu\n", full, GetLastError());
    return h;
}

#define F(r, off, T) (*(T *)((char *)(r) + 0x0C + (off)))

int main()
{
    HMODULE h = LoadOurs();
    CHECK(h != 0);
    if (!h)
        return 1;
    SerializeFn ser = (SerializeFn)GetProcAddress(h, "?Serialize@SoundDataLib@@SA_NPBD_N@Z");
    FindDataFn find = (FindDataFn)GetProcAddress(h, "?FindData@SoundDataLib@@SAPAUSSourceData@@PBD@Z");
    void **pData = (void **)GetProcAddress(h, "?pData@SoundDataLib@@2PAUSSourceData@@A");
    char *szFolder = (char *)GetProcAddress(h, "?szFolder@SoundDataLib@@2PADA");
    CHECK(ser && find && pData && szFolder);
    if (!ser || !find || !pData || !szFolder)
        return 1;

    const Rec recs[3] = {
        { "Torpedo_Launch", "Torpedo\\launch.wav", 0, 0, 1, 1, 90.0f, 5.0f, 1.0f, 0.1f, 1.0f, 10.0f, 300.0f, 0.0f, 4, 1 },
        { "Engine_Diesel", "diesel_loop.ogg", 0, 1, 0, 1, 100.0f, 0.0f, 0.95f, 0.0f, 0.5f, 20.0f, 1000.0f, 0.25f, 5, 2 },
        { "Menu_Click", "click.wav", 1, 0, 0, 0, 75.5f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 10.0f, 0.0f, 1, 0 } };
    char fix[4096], rev[4096], got[4096];
    int nf = 0, nr = 0, off[3];
    for (int i = 0; i < 3; i++) {
        off[i] = nf;
        nf += Record(fix + nf, recs[i]);
    }
    for (int i = 2; i >= 0; i--)
        nr += Record(rev + nr, recs[i]);
    CreateDirectoryA("lib", 0);
    Put("lib\\fixture.sdl", fix, nf);

    CHECK(ser("lib\\fixture.sdl", true));
    CHECK(!strcmp(szFolder, "lib\\"));
    for (int i = 0; i < 3; i++) {
        void *d = find(recs[i].name);
        CHECK(d != 0);
        if (!d)
            continue;
        CHECK(!strcmp(&F(d, 0x100, char), recs[i].wave));
        CHECK(F(d, 0x200, unsigned char) == recs[i].isFolder && F(d, 0x201, unsigned char) == recs[i].is3D);
        CHECK(F(d, 0x202, unsigned char) == recs[i].loop && F(d, 0x203, unsigned char) == recs[i].play);
        CHECK(F(d, 0x204, float) == recs[i].delay && F(d, 0x208, float) == recs[i].vol);
        CHECK(F(d, 0x20C, float) == recs[i].pitch && F(d, 0x210, float) == recs[i].doppler);
        CHECK(F(d, 0x214, float) == recs[i].minR && F(d, 0x218, float) == recs[i].maxR);
        CHECK(F(d, 0x21C, float) == recs[i].pitchVar && F(d, 0x220, float) == recs[i].volVar);
        CHECK(F(d, 0x224, int) == recs[i].category && F(d, 0x228, int) == recs[i].priority);
    }
    CHECK(find("Missing") == 0);
    // write: the list order (the last record read first)
    CHECK(ser("lib\\saved1.sdl", false));
    long n = ReadAll("lib\\saved1.sdl", got, sizeof got);
    CHECK(n == nr && !memcmp(got, rev, nr));
    // the second round trip gives the fixture back
    CHECK(ser(0, true) && *pData == 0 && find(recs[0].name) == 0);
    CHECK(ser("lib\\saved1.sdl", true));
    CHECK(ser("lib\\saved2.sdl", false));
    n = ReadAll("lib\\saved2.sdl", got, sizeof got);
    CHECK(n == nf && !memcmp(got, fix, nf));
    CHECK(ser(0, false) && *pData == 0);
    // a record whose properties are in another order and partly missing: the named ones load, the rest stay the
    // SoundInfo defaults of the new record (the record is keyed by name, not position)
    char part[512];
    int k = 4 + 10;
    float vol = 42.0f;
    k += Prop(part + 2 + k, "Volume", &vol, 4);
    k += Prop(part + 2 + k, "Name", "Partial", 8);
    unsigned gs = k - 4;
    memcpy(part + 2, &gs, 4);
    memcpy(part + 6, "SoundInfo", 10);
    unsigned short l16 = (unsigned short)k;
    memcpy(part, &l16, 2);
    Put("lib\\partial.sdl", part, k + 2);
    CHECK(ser("lib\\partial.sdl", true));
    void *d = find("Partial");
    CHECK(d && F(d, 0x208, float) == 42.0f);
    CHECK(ser(0, false));
    // a missing file: false, nothing loaded
    CHECK(!ser("lib\\none.sdl", true) && *pData == 0);
    // a truncated file (the last record cut): the complete records load, the cut one is dropped
    Put("lib\\cut.sdl", fix, off[2] + 10);
    CHECK(ser("lib\\cut.sdl", true));
    CHECK(find(recs[0].name) && find(recs[1].name) && !find(recs[2].name));
    CHECK(ser(0, false));
    printf("test_fixa_fmt_sdl: %d failure(s)\n", s_fail);
    return s_fail != 0;
}
