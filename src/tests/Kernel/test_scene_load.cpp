// test_scene_load.cpp - Kernel's scene loader over real game files (stage 3c, STAGE3C_WORKPLAN section 12).
//
// Drives OUR Kernel.dll as the game's scene loader does (cEngAnswer::Load: the chunks of a scene file, sGeometry::Load,
// sObject::Load and the draw lists it builds with CreateDrawList / CreateStrips, materials, controllers of Kernel's
// own classes, clones, late bindings, and the clearing of the world at the next file's begin chunk).  Kernel.h's
// client view, linked with our Kernel.lib (run_scene_load.py).  Meant for the guarded heap (run_all.py --guard-heap,
// Modernization/GuardHeap.h): a heap overrun or a garbage pointer faults where it happens.
//
// No window and no real device: Kernel.dll's import of d3d9!Direct3DCreate9 is redirected (in this process only) to
// a fake IDirect3D9 whose device accepts every call.  Its vertex and index buffers are heap blocks of the size asked
// for, so on the guarded heap a write past a locked buffer faults too.  Texture code is not exercised (it is off
// limits here): the program runs in a folder of its own, so no "tex\<name>" file is found, and the loader below
// drops the texture-data chunks (type 3) that would hand a file's embedded textures to NewTexture.  The device
// creates no textures either (CreateTexture fails).  The game files are only read.
//
// Usage: test_scene_load.exe LISTFILE [PLUGINDIR]    LISTFILE: one scene file path per line; PLUGINDIR: a build
// folder whose *.act plugins are loaded first (their runtime classes: the files' controllers of those classes are
// then created and their properties loaded, CRuntimeProps).  Prints one line per file; exit
// status 0 when every file was processed (a file the loader rejects - not a scene file - is counted, not an error).
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <new>
#include "Kernel.h"

// ------------------------------------------------------------------ the fake Direct3D 9
// x64 has one calling convention: a stub that ignores its arguments serves any method.
static HRESULT __stdcall StubOk(void *) { return S_OK; }
static ULONG __stdcall StubRef(void *) { return 1; }
static HRESULT __stdcall StubNoInterface(void *, REFIID, void **pp) { if (pp) *pp = 0; return E_NOINTERFACE; }

template <class V> static void FillStubs(V &vt)
{
    void **s = (void **)&vt;
    for (size_t i = 0; i < sizeof(V) / sizeof(void *); i++)
        s[i] = (void *)StubOk;
}

static D3DCAPS9 g_caps;
static D3DDISPLAYMODE g_mode = { 1024, 768, 60, D3DFMT_X8R8G8B8 };
static IDirect3D9 g_d3d;
static IDirect3DDevice9 g_dev;
static long g_buffers;
static long long g_bufferBytes;

// a vertex or index buffer: its memory is a heap block of the asked length (guarded on the guarded heap)
struct FakeBuf {
    void *lpVtbl;
    ULONG ref;
    UINT len;
    DWORD usage, fvf;
    D3DFORMAT fmt;
    D3DPOOL pool;
    unsigned char *mem;
};

static ULONG __stdcall BufAddRef(FakeBuf *b) { return ++b->ref; }
static ULONG __stdcall BufRelease(FakeBuf *b)
{
    ULONG r = --b->ref;
    if (!r) {
        free(b->mem);
        free(b);
        g_buffers--;
    }
    return r;
}
static HRESULT __stdcall BufLock(FakeBuf *b, UINT off, UINT size, void **pp, DWORD)
{
    if (!pp)
        return D3DERR_INVALIDCALL;
    if (off > b->len || (size && size > b->len - off)) {
        printf("FAIL buffer Lock(%u, %u) past its %u bytes\n", off, size, b->len);
        fflush(stdout);
        exit(3);
    }
    *pp = b->mem + off;
    return S_OK;
}
static HRESULT __stdcall BufGetDevice(FakeBuf *, IDirect3DDevice9 **pp) { *pp = &g_dev; return S_OK; }
static HRESULT __stdcall VBGetDesc(FakeBuf *b, D3DVERTEXBUFFER_DESC *d)
{
    memset(d, 0, sizeof *d);
    d->Format = D3DFMT_VERTEXDATA; d->Type = D3DRTYPE_VERTEXBUFFER; d->Usage = b->usage; d->Pool = b->pool;
    d->Size = b->len; d->FVF = b->fvf;
    return S_OK;
}
static HRESULT __stdcall IBGetDesc(FakeBuf *b, D3DINDEXBUFFER_DESC *d)
{
    memset(d, 0, sizeof *d);
    d->Format = b->fmt; d->Type = D3DRTYPE_INDEXBUFFER; d->Usage = b->usage; d->Pool = b->pool; d->Size = b->len;
    return S_OK;
}
static IDirect3DVertexBuffer9Vtbl g_vbvt;
static IDirect3DIndexBuffer9Vtbl g_ibvt;

static FakeBuf *NewBuf(void *vt, UINT len, DWORD usage, DWORD fvf, D3DFORMAT fmt, D3DPOOL pool)
{
    FakeBuf *b = (FakeBuf *)malloc(sizeof(FakeBuf));
    b->lpVtbl = vt; b->ref = 1; b->len = len; b->usage = usage; b->fvf = fvf; b->fmt = fmt; b->pool = pool;
    b->mem = (unsigned char *)malloc(len ? len : 1);
    g_buffers++;
    g_bufferBytes += len;
    return b;
}
static HRESULT __stdcall DevCreateVB(IDirect3DDevice9 *, UINT len, DWORD usage, DWORD fvf, D3DPOOL pool,
                                     IDirect3DVertexBuffer9 **pp, HANDLE *)
{
    *pp = (IDirect3DVertexBuffer9 *)NewBuf(&g_vbvt, len, usage, fvf, D3DFMT_VERTEXDATA, pool);
    return S_OK;
}
static HRESULT __stdcall DevCreateIB(IDirect3DDevice9 *, UINT len, DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
                                     IDirect3DIndexBuffer9 **pp, HANDLE *)
{
    *pp = (IDirect3DIndexBuffer9 *)NewBuf(&g_ibvt, len, usage, 0, fmt, pool);
    return S_OK;
}
// creations that fail (no textures, surfaces, shaders, queries): the out pointer is cleared
static HRESULT __stdcall DevFail5(void *, void *, void *, void *, void *, void **pp) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateTexture(IDirect3DDevice9 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                          IDirect3DTexture9 **pp, HANDLE *) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateVolTexture(IDirect3DDevice9 *, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                             IDirect3DVolumeTexture9 **pp, HANDLE *) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateCubeTexture(IDirect3DDevice9 *, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                              IDirect3DCubeTexture9 **pp, HANDLE *) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateSurface8(IDirect3DDevice9 *, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                                           IDirect3DSurface9 **pp, HANDLE *) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateOffscreen(IDirect3DDevice9 *, UINT, UINT, D3DFORMAT, D3DPOOL, IDirect3DSurface9 **pp,
                                            HANDLE *) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevGet2(IDirect3DDevice9 *, DWORD, void **pp) { if (pp) *pp = 0; return D3DERR_NOTFOUND; }
static HRESULT __stdcall DevGet1(IDirect3DDevice9 *, void **pp) { if (pp) *pp = 0; return D3DERR_NOTFOUND; }
static HRESULT __stdcall DevGetBackBuffer(IDirect3DDevice9 *, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9 **pp)
{ if (pp) *pp = 0; return D3DERR_NOTFOUND; }
static HRESULT __stdcall DevCreateQuery(IDirect3DDevice9 *, D3DQUERYTYPE, IDirect3DQuery9 **pp) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateShader(IDirect3DDevice9 *, const DWORD *, void **pp) { if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateDecl(IDirect3DDevice9 *, const D3DVERTEXELEMENT9 *, IDirect3DVertexDeclaration9 **pp)
{ if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevCreateStateBlock(IDirect3DDevice9 *, D3DSTATEBLOCKTYPE, IDirect3DStateBlock9 **pp)
{ if (pp) *pp = 0; return D3DERR_NOTAVAILABLE; }
static HRESULT __stdcall DevGetDirect3D(IDirect3DDevice9 *, IDirect3D9 **pp) { *pp = &g_d3d; return S_OK; }
static HRESULT __stdcall DevGetCaps(IDirect3DDevice9 *, D3DCAPS9 *c) { *c = g_caps; return S_OK; }
static HRESULT __stdcall DevGetDisplayMode(IDirect3DDevice9 *, UINT, D3DDISPLAYMODE *m) { *m = g_mode; return S_OK; }
static HRESULT __stdcall DevGetCreationParameters(IDirect3DDevice9 *, D3DDEVICE_CREATION_PARAMETERS *p)
{
    memset(p, 0, sizeof *p);
    p->DeviceType = D3DDEVTYPE_HAL;
    p->BehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
    return S_OK;
}
static UINT __stdcall DevGetTexMem(IDirect3DDevice9 *) { return 256u << 20; }
static IDirect3DDevice9Vtbl g_devvt;

static HRESULT __stdcall D3DGetCaps(IDirect3D9 *, UINT, D3DDEVTYPE, D3DCAPS9 *c) { *c = g_caps; return S_OK; }
static HRESULT __stdcall D3DGetMode(IDirect3D9 *, UINT, D3DDISPLAYMODE *m) { *m = g_mode; return S_OK; }
static UINT __stdcall D3DCount(IDirect3D9 *) { return 1; }
static HRESULT __stdcall D3DIdentifier(IDirect3D9 *, UINT, DWORD, D3DADAPTER_IDENTIFIER9 *id)
{
    memset(id, 0, sizeof *id);
    strcpy(id->Description, "test_scene_load fake device");
    return S_OK;
}
static HMONITOR __stdcall D3DMonitor(IDirect3D9 *, UINT) { return 0; }
static HRESULT __stdcall D3DCreateDevice(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *,
                                         IDirect3DDevice9 **pp) { *pp = &g_dev; return S_OK; }
static IDirect3D9Vtbl g_d3dvt;

static IDirect3D9 *WINAPI FakeDirect3DCreate9(UINT) { return &g_d3d; }

static void InitFakes()
{
    memset(&g_caps, 0, sizeof g_caps);
    g_caps.DeviceType = D3DDEVTYPE_HAL;
    g_caps.DevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT;
    g_caps.VertexShaderVersion = D3DVS_VERSION(3, 0);
    g_caps.PixelShaderVersion = D3DPS_VERSION(3, 0);
    g_caps.MaxSimultaneousTextures = 8;
    g_caps.MaxTextureBlendStages = 8;
    g_caps.MaxTextureWidth = g_caps.MaxTextureHeight = 4096;
    g_caps.MaxStreams = 16;
    g_caps.MaxVertexIndex = 0xffffff;
    g_caps.MaxPrimitiveCount = 0xffffff;
    g_caps.MaxPointSize = 64.0f;
    g_caps.FVFCaps = D3DFVFCAPS_PSIZE | 8;
    g_caps.TextureCaps = D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_ALPHA;
    g_caps.TextureOpCaps = 0x03ffffff;
    g_caps.TextureFilterCaps = D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR | D3DPTFILTERCAPS_MINFANISOTROPIC;
    g_caps.MaxAnisotropy = 16;
    g_caps.TextureAddressCaps = D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_WRAP;
    g_caps.RasterCaps = D3DPRASTERCAPS_MIPMAPLODBIAS;
    g_caps.MaxVertexShaderConst = 256;

    FillStubs(g_vbvt);
    g_vbvt.QueryInterface = (decltype(g_vbvt.QueryInterface))StubNoInterface;
    g_vbvt.AddRef = (decltype(g_vbvt.AddRef))BufAddRef;
    g_vbvt.Release = (decltype(g_vbvt.Release))BufRelease;
    g_vbvt.GetDevice = (decltype(g_vbvt.GetDevice))BufGetDevice;
    g_vbvt.Lock = (decltype(g_vbvt.Lock))BufLock;
    g_vbvt.GetDesc = (decltype(g_vbvt.GetDesc))VBGetDesc;
    FillStubs(g_ibvt);
    g_ibvt.QueryInterface = (decltype(g_ibvt.QueryInterface))StubNoInterface;
    g_ibvt.AddRef = (decltype(g_ibvt.AddRef))BufAddRef;
    g_ibvt.Release = (decltype(g_ibvt.Release))BufRelease;
    g_ibvt.GetDevice = (decltype(g_ibvt.GetDevice))BufGetDevice;
    g_ibvt.Lock = (decltype(g_ibvt.Lock))BufLock;
    g_ibvt.GetDesc = (decltype(g_ibvt.GetDesc))IBGetDesc;

    FillStubs(g_devvt);
    g_devvt.QueryInterface = (decltype(g_devvt.QueryInterface))StubNoInterface;
    g_devvt.AddRef = (decltype(g_devvt.AddRef))StubRef;
    g_devvt.Release = (decltype(g_devvt.Release))StubRef;
    g_devvt.GetAvailableTextureMem = DevGetTexMem;
    g_devvt.GetDirect3D = DevGetDirect3D;
    g_devvt.GetDeviceCaps = DevGetCaps;
    g_devvt.GetDisplayMode = DevGetDisplayMode;
    g_devvt.GetCreationParameters = DevGetCreationParameters;
    g_devvt.CreateAdditionalSwapChain = (decltype(g_devvt.CreateAdditionalSwapChain))DevFail5;
    g_devvt.GetSwapChain = (decltype(g_devvt.GetSwapChain))DevGet2;
    g_devvt.GetBackBuffer = DevGetBackBuffer;
    g_devvt.CreateTexture = DevCreateTexture;
    g_devvt.CreateVolumeTexture = DevCreateVolTexture;
    g_devvt.CreateCubeTexture = DevCreateCubeTexture;
    g_devvt.CreateVertexBuffer = DevCreateVB;
    g_devvt.CreateIndexBuffer = DevCreateIB;
    g_devvt.CreateRenderTarget = DevCreateSurface8;
    g_devvt.CreateDepthStencilSurface = DevCreateSurface8;
    g_devvt.CreateOffscreenPlainSurface = DevCreateOffscreen;
    g_devvt.GetRenderTarget = (decltype(g_devvt.GetRenderTarget))DevGet2;
    g_devvt.GetDepthStencilSurface = (decltype(g_devvt.GetDepthStencilSurface))DevGet1;
    g_devvt.CreateStateBlock = DevCreateStateBlock;
    g_devvt.GetTexture = (decltype(g_devvt.GetTexture))DevGet2;
    g_devvt.CreateVertexDeclaration = DevCreateDecl;
    g_devvt.GetVertexDeclaration = (decltype(g_devvt.GetVertexDeclaration))DevGet1;
    g_devvt.CreateVertexShader = (decltype(g_devvt.CreateVertexShader))DevCreateShader;
    g_devvt.GetVertexShader = (decltype(g_devvt.GetVertexShader))DevGet1;
    g_devvt.CreatePixelShader = (decltype(g_devvt.CreatePixelShader))DevCreateShader;
    g_devvt.GetPixelShader = (decltype(g_devvt.GetPixelShader))DevGet1;
    g_devvt.GetIndices = (decltype(g_devvt.GetIndices))DevGet1;
    g_devvt.CreateQuery = DevCreateQuery;
    g_dev.lpVtbl = &g_devvt;

    FillStubs(g_d3dvt);
    g_d3dvt.QueryInterface = (decltype(g_d3dvt.QueryInterface))StubNoInterface;
    g_d3dvt.AddRef = (decltype(g_d3dvt.AddRef))StubRef;
    g_d3dvt.Release = (decltype(g_d3dvt.Release))StubRef;
    g_d3dvt.GetAdapterCount = D3DCount;
    g_d3dvt.GetAdapterIdentifier = D3DIdentifier;
    g_d3dvt.GetAdapterDisplayMode = D3DGetMode;
    g_d3dvt.GetDeviceCaps = D3DGetCaps;
    g_d3dvt.GetAdapterMonitor = D3DMonitor;
    g_d3dvt.CreateDevice = D3DCreateDevice;
    g_d3d.lpVtbl = &g_d3dvt;
}

// Kernel.dll's import of d3d9!Direct3DCreate9, pointed at the fake (this process only)
static bool RedirectDirect3DCreate9()
{
    unsigned char *base = (unsigned char *)GetModuleHandleA("Kernel.dll");
    if (!base)
        return false;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((char *)base + d->Name, "d3d9.dll"))
            continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            IMAGE_IMPORT_BY_NAME *n = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (strcmp((char *)n->Name, "Direct3DCreate9"))
                continue;
            DWORD old;
            VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old);
            iat->u1.Function = (ULONG_PTR)FakeDirect3DCreate9;
            VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
            return true;
        }
    }
    return false;
}

// cEngAnswer as the game's CSceneLoader uses it (a subclass that passes the chunks on), without the texture data
struct SceneLoader : public cEngAnswer {
    long texChunks;
    bool trace;
    SceneLoader() : cEngAnswer(0), texChunks(0), trace(getenv("SCENE_TRACE") != 0) { }
    virtual int Answer(int cmd, int sub, int size)
    {
        if (cmd == 3) {     // texture data for the pending slot: none (the slot stays empty)
            texChunks++;
            pendingTex = 0;
            return 0;
        }
        if (cmd == 10 && trace && data && size > 0x11)    // SCENE_TRACE=1: each controller's class, before it loads
            printf("  controller %.64s\n", ((sControllerChunk *)data)->className);
        return cEngAnswer::Answer(cmd, sub, size);
    }
};

static int CountList(sRuntimeInstance *l)
{
    int n = 0;
    for (; l && n < 100000000; l = (sRuntimeInstance *)l->next)
        n++;
    return n;
}

// FindByName / FindByID over the loaded objects: each named object found by its name, each object by its IDs (the
// finders' Sweep over sObject::globallist).  The guarded heap puts every object above 4 GB (GuardHeap.h reserves the
// low 4 GB), so a finder that hands back a pointer cut to 32 bits (f0b7a8a0) gives a pointer that does not match, or
// faults.  Returns the number of lookups that did not give an object with that name / those IDs.
static long CheckFinders(long *lookups)
{
    long bad = 0;
    sRefTarget *head = (sRefTarget *)sObject::globallist;
    for (sRefTarget *o = head; o; o = (sRefTarget *)o->next) {
        if (o->name && o->name[0]) {
            sRefTarget *r = head->FindByName(o->name);
            ++*lookups;
            if (!r || !r->name || strcmp(r->name, o->name)) {
                if (bad++ < 5)
                    printf("  FAIL FindByName(\"%s\") gave %p (the object is %p)\n", o->name, (void *)r, (void *)o);
            }
        }
        if (o->ID[0]) {
            sRuntimeInstance *r = head->FindByID(o->ID[0], o->ID[1], 0);
            ++*lookups;
            if (!r || r->ID[0] != o->ID[0] || r->ID[1] != o->ID[1]) {
                if (bad++ < 5)
                    printf("  FAIL FindByID(%08x, %08x) gave %p (the object is %p)\n", o->ID[0], o->ID[1], (void *)r, (void *)o);
            }
        }
    }
    return bad;
}

// an access violation: the call stack (module + offset per frame, x64 unwind data), then the process ends as before
static LONG WINAPI OnFault(EXCEPTION_POINTERS *ep)
{
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT c = *ep->ContextRecord;
    printf("FAIL access violation; call stack:\n");
    for (int i = 0; i < 32 && c.Rip; i++) {
        HMODULE m = 0;
        char name[MAX_PATH] = "?";
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)c.Rip, &m);
        if (m)
            GetModuleFileNameA(m, name, sizeof name);
        const char *base = strrchr(name, '\\');
        printf("  #%d %s + 0x%llx\n", i, base ? base + 1 : name, (unsigned long long)(c.Rip - (DWORD64)m));
        DWORD64 imageBase;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &imageBase, 0);
        if (!f) {       // a leaf function: the return address is at rsp
            c.Rip = *(DWORD64 *)c.Rsp;
            c.Rsp += 8;
            continue;
        }
        void *handlerData;
        DWORD64 establisher;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, c.Rip, f, &c, &handlerData, &establisher, 0);
    }
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char **argv)
{
    SetUnhandledExceptionFilter(OnFault);
    if (argc < 2) {
        printf("usage: test_scene_load.exe LISTFILE\n");
        return 2;
    }
    setvbuf(stdout, 0, _IONBF, 0);
    InitFakes();
    if (!RedirectDirect3DCreate9()) {
        printf("FAIL Kernel.dll has no d3d9!Direct3DCreate9 import\n");
        return 2;
    }
    if (!Init3DEngine(1024, 768, 32, false, 0, false, 0x100)) {
        printf("FAIL Init3DEngine on the fake device\n");
        return 2;
    }
    if (argc > 2) {     // the plugins (*.act of a build folder) register their runtime classes, as sh3.exe's CActLoader
        char pat[1024], path[1024];
        WIN32_FIND_DATAA fd;
        snprintf(pat, sizeof pat, "%s\\*.act", argv[2]);
        HANDLE h = FindFirstFileA(pat, &fd);
        int n = 0, bad = 0;
        if (h != INVALID_HANDLE_VALUE) {
            do {
                snprintf(path, sizeof path, "%s\\%s", argv[2], fd.cFileName);
                if (LoadLibraryExA(path, 0, LOAD_WITH_ALTERED_SEARCH_PATH))
                    n++;
                else {
                    bad++;
                    printf("plugin %s: not loaded (error %lu)\n", fd.cFileName, GetLastError());
                }
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        printf("plugins: %d loaded, %d not\n", n, bad);
    }
    FILE *lf = fopen(argv[1], "r");
    if (!lf) {
        printf("FAIL cannot read %s\n", argv[1]);
        return 2;
    }
    // in no list: the begin chunk's DeleteObjects must not take it.  The game's world is a CGameSim (an sObject with
    // more members after it); plugin controllers read those (SH3Collisions' CZonesPropsData: CGameSim::m_equipmentLib),
    // so the world here sits in a zeroed block of a CGameSim's size or more (members null: no library, no sim)
    sObject *world = ::new(calloc(1, 0x4000)) sObject(0, 0, 0);
    SceneLoader *loader = new SceneLoader();
    loader->SetWorld(world);
    char line[1024];
    int files = 0, scenes = 0, rejected = 0, maxObjects = 0, maxGeometries = 0;
    long finderBad = 0, lookups = 0;
    while (fgets(line, sizeof line, lf)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        if (!n)
            continue;
        files++;
        printf("load %s\n", line);
        if (loader->Load(line)) {
            scenes++;
            int o = CountList(sObject::globallist), g = CountList(sGeometry::globallist);
            printf("  ok: %d objects, %d geometries, %d materials, %ld buffers\n", o, g,
                   CountList(sMaterial::globallist), g_buffers);
            finderBad += CheckFinders(&lookups);
            if (o > maxObjects) maxObjects = o;
            if (g > maxGeometries) maxGeometries = g;
        } else {
            rejected++;
            printf("  not a scene file (or unreadable)\n");
        }
    }
    fclose(lf);
    // the clearing of the last file's world (what the next begin chunk does)
    loader->Answer(0, 0, 0);
    printf("cleared: %d objects, %d geometries, %d materials, %ld buffers left\n", CountList(sObject::globallist),
           CountList(sGeometry::globallist), CountList(sMaterial::globallist), g_buffers);
    printf("scene load: %d files, %d loaded, %d rejected; at most %d objects / %d geometries in one scene; "
           "%lld buffer bytes created; %ld texture-data chunks dropped\n", files, scenes, rejected, maxObjects,
           maxGeometries, g_bufferBytes, loader->texChunks);
    printf("finders: %ld FindByName / FindByID lookups, %ld wrong\n", lookups, finderBad);
    if (finderBad) {
        printf("FAIL %ld finder lookups gave the wrong object\n", finderBad);
        return 1;
    }
    return 0;
}
