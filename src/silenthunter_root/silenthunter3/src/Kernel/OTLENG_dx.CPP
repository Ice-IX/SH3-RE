// OTLENG_dx.CPP - Kernel.dll's Direct3D 9 renderer (__FILE__ ".\OTLENG_dx.CPP").
//
// One LTCG object, 0x10010a70-0x1001810f: its strings share one per-object .rdata block
// (0x10056290-0x10056787) in which the strings of both halves of the range are interleaved, so
// there is no TU boundary inside it.  Contents: engine set-up and the frame (BufferSwap ..
// PresentFrame), the primitive batcher, ActivateMaterial, sCamera's render-state and drawing
// members (to SetDepthBufferBias 0x10015960), then the vertex-cache index optimiser, sGeometry's
// draw lists, vertex programs, pixel shaders, occlusion queries, point-sprite draw lists,
// sMaterial's stage statics and the render-state reset InitRenderStates (0x100177f0, the last
// function of the object).
// Verify with: python re/tools/ltcgmatch.py Kernel.cpp UserInput.cpp Lights.cpp Load.cpp
//   Runtime.cpp Object.cpp Math.cpp OTLENG_dx.CPP TEXMGR_dx.CPP tga.cpp --report-only OTLENG_dx.CPP
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "KernelImpl_D3D.h"
STAB_SWITCH(FixDeviceResetRetry, 0)     // KRN-70
STAB_SWITCH(FixKernelControllers, 1)    // K-Controllers (4): SetSwapTarget / SetSwapSource rectangle height

// sTexture fields Kernel.h leaves anonymous (TEXMGR_dx.CPP owns the class)
#define TEX_KIND(t)     (*(int *)((char *)(t) + 0x40))    // 3, 6: device render targets

// Fields Kernel.h leaves anonymous
#define FLDP(p, type, off)  (*(type *)((char *)(p) + (off)))
typedef float sPlane[4];
typedef float sTexCoord[2];
#define GEO_FACEPLANES(g)   FLDP(g, sPlane *, 0x44)          // plane (normal, d) of each face
#define GEO_TCINDEX(g)      (&FLDP(g, unsigned short *, 0x48))  // per stage: tex coord index of each face corner
#define GEO_TEXCOORDS(g)    FLDP(g, sTexCoord *, 0x60)
#define GEO_DIFFUSE(g)      FLDP(g, unsigned char *, 0x64)        // ARGB per vertex
#define GEO_SPECULAR(g)     FLDP(g, unsigned char *, 0x68)
#define GEO_STRIPS(g)       FLDP(g, unsigned char *, 0x9C)        // CreateStrips' strip list
#define GEO_DRAWLIST(g)     FLDP(g, sDrawListHeader *, 0xA0)
#define GEO_TCDIM(g)        FLDP(g, unsigned char, 0xA7)          // floats per tex coord (2..4)
#define GEO_MINRENDERDIM(g) FLDP(g, float, 0xA8)                  // sGeometry::fDefMinRenderDim
#define PSG_SIZES(g)        FLDP(g, float *, 0xAC)                // point size per vertex
#define PS_CODE(p)          FLDP(p, char *, 0x28)
#define PS_SIZE(p)          FLDP(p, unsigned int, 0x2C)
#define PS_SHADER(p)        FLDP(p, IDirect3DPixelShader9 *, 0x30)
#define PS_ERROR(p)         FLDP(p, char *, 0x34)
#define PS_LOADED(p)        FLDP(p, bool, 0x39)
#define OBJ_SORTBIAS(o)     FLDP(o, float, 0xA8)                  // added to the sort depth

unsigned int PresentFrame();

// ---------------------------------------------------------------------------
// Device state (OTLENG .data/.bss)
// ---------------------------------------------------------------------------
// .bss of this object, 0x100771f8-0x10077677, in definition order: every item `= 0` (zero
// groups follow all uninitialised groups and keep definition order, codegen-recipes item 23).
// Input, WriteMessage, seed, allocsize and the class statics of other objects sit inside this
// block in the original, so they are defined here.
// the batcher's vertex template (FVF 0x452: XYZ, NORMAL, DIFFUSE, TEX4)
struct sPrimVertex
{
    float pos[3];                 // +0x00
    float normal[3];              // +0x0C
    DWORD diffuse;                // +0x18  ARGB
    float tex[4][2];              // +0x1C
};
struct sTri;
struct sCacheVertex;
static unsigned char *FaceDone = 0;               // 0x100771f8
static sTri *OutTri = 0;                          // 0x100771fc
static unsigned short *OutBuf = 0;                // 0x10077200
static sCacheVertex *CacheVerts = 0;              // 0x10077204
static int CacheMisses = 0;                       // 0x10077208
static int Cache[16] = { 0 };                     // 0x10077210
static float SavedParams[5] = { 0 };              // 0x10077250 the camera's parameters
static sCamera *SavedCamera = 0;                  // 0x10077264
static unsigned int SavedHeight = 0, SavedWidth = 0;   // 0x10077268
static IDirect3DSurface9 *SavedDepth = 0;         // 0x10077270
static IDirect3DSurface9 *SavedTarget = 0;        // 0x10077274
static int StencilFunc = 0;                       // 0x10077278
static unsigned int StencilRef = 0;               // 0x1007727c (SetStencilFunc stores ref here)
static unsigned int StencilMaskR = 0;             // 0x10077280 (and the mask here)
static int StencilFail = 0;                       // 0x10077284
static int StencilZFail = 0;                      // 0x10077288
static int StencilPass = 0;                       // 0x1007728c
signed char nActiveStages = 0;                    // 0x10077290
static unsigned char bLineStrip = 0;              // 0x10077291 a strip is open
unsigned char bNoFlush = 0;                       // 0x10077292
unsigned int TexCoordIndex[4] = { 0 };            // 0x10077294 per stage (MapTexCoord)
DWORD TexXformFlags[4] = { 0 };                   // 0x100772a4 D3DTSS_TEXTURETRANSFORMFLAGS per stage
unsigned int TexCoordTCI[4] = { 0 };              // 0x100772b4 D3DTSS_TEXCOORDINDEX value
unsigned char TexGenEye[4] = { 0 };               // 0x100772c4 coordinates generated from planes (TexGenPlaneMatrices)
unsigned char TexGenCoords[4] = { 0 };            // 0x100772c8 per stage: coordinates EnableTexGen generates (1 S, 2 T, 4 R, 8 Q)
D3DPRIMITIVETYPE        PrimType = (D3DPRIMITIVETYPE)0;   // 0x100772cc
float StageLodBias[4] = { 0 };                    // 0x100772d0 D3DSAMP_MIPMAPLODBIAS per stage
DWORD StageTFactor[4] = { 0 };                    // 0x100772e0 ([0]: the D3DRS_TEXTUREFACTOR set)
unsigned __int64 StageEnv[4] = { 0 };             // 0x100772f0 the fields set on each stage
unsigned int VertexProcessing = 0;                // 0x10077310
static RECT SwapSrcRect = { 0 };                   // 0x10077314
static RECT SwapDstRect = { 0 };                   // 0x10077324
D3DDISPLAYMODE         DesktopMode = { 0 };       // 0x10077334
static int FogModeState = 0;                      // 0x10077344 D3DRS_FOGTABLEMODE / FOGVERTEXMODE
int                     PrimCount = 0;            // 0x10077348 vertices in the batch
int                     PrimBase = 0;             // 0x1007734c first vertex of the batch
static sPrimVertex Vtx = { 0 };                    // 0x10077350
static D3DMATERIAL9 Material = { 0 };              // 0x10077390
D3DCAPS9               DeviceCaps = { (D3DDEVTYPE)0 };   // 0x100773d8
bool bWorldIdentity = 0;                          // 0x10077508 D3DTS_WORLD was set (BeginDB loads the identity otherwise)
bool bBlendFunc = 0;                              // 0x10077509 a blend function is set
bool bVertexNormals = 0;                          // 0x1007750a the vertices need their normals (lights, texgen)
sInput *sInput::Input = 0;                        // 0x1007750c (UserInput.cpp's)
void (__cdecl *WriteMessage)(char *) = 0;         // 0x10077510
unsigned int seed = 0;                            // 0x10077514 Math.cpp's RandomSeed / Random32
int allocsize = 0;                                // 0x10077518 EngAlloc / EngFree
sGeometry *sGeometry::globallist = 0;             // 0x1007751c
bool sGeometry::bVertexWeighting = 0;             // 0x10077520
sObject *sObject::globallist = 0;                 // 0x10077524
sMaterial *sMaterial::globallist = 0;             // 0x10077528
unsigned char sMaterial::TexEnvCaps = 0;          // 0x1007752c
sPixelShader *sMaterial::pGlobalPixelShader = 0;  // 0x10077530
float sMaterial::fMaxLODBias = 0;                 // 0x10077534
bool sVertexProgram::bAvailable = 0;              // 0x10077538
sVertexProgram *sVertexProgram::activeprogram = 0;   // 0x1007753c
bool sPixelShader::bAvailable = 0;                // 0x10077540
sPixelShader *sPixelShader::PixelShadersList = 0; // 0x10077544
sCamera *sCamera::camlist = 0;                    // 0x10077548
bool sCamera::bReflectionTexGen = 0;              // 0x1007754c
unsigned char sCamera::AlphaBits = 0;             // 0x1007754d
unsigned char sCamera::StencilBits = 0;           // 0x1007754e
unsigned int sCamera::dwStencilMask = 0;          // 0x10077550
bool sCamera::bSpecularEnabled = 0;               // 0x10077554
sCamera *sCamera::activeCamera = 0;               // 0x10077558
bool sCamera::sortmode = 0;                       // 0x1007755c (Object.cpp's sCamera::Render sets it for the sorted pass)
unsigned int sCamera::dLightState = 0;            // 0x10077560
bool sPointSpriteGeometry::bVertexSizeAvailable = 0;   // 0x10077564
sMaterial              *ActiveMaterial = 0;       // 0x10077568
bool                    bPrimPending = 0;         // 0x1007756c a batch is open
bool bInScene = 0;                                // 0x1007756d BeginScene called
static unsigned int MatColor = 0;                 // 0x10077570
static unsigned int MatSpecColor = 0;             // 0x10077574
static unsigned int MatEmisColor = 0;             // 0x10077578
static bool bTexAddrClamp = 0;                    // 0x1007757c D3DPTADDRESSCAPS_CLAMP
IDirect3DVertexBuffer9 *PrimVB = 0;               // 0x10077580
IDirect3DVertexBuffer9 *CurStreamSource = 0;      // 0x10077584
IDirect3DIndexBuffer9  *CurIndices = 0;           // 0x10077588
DWORD                   CurFVF = 0;               // 0x1007758c
IDirect3DVertexShader9 *CurVertexShader = 0;      // 0x10077590
IDirect3DPixelShader9  *CurPixelShader = 0;       // 0x10077594
ID3DXBuffer            *VSCode = 0;               // 0x10077598
float                  *PrimLock = 0;             // 0x1007759c locked vertices
IDirect3D9            *pD3D = 0;                  // 0x100775a0
IDirect3DDevice9      *pD3DDevice = 0;            // 0x100775a4
MS_STATIC D3DMULTISAMPLE_TYPE AntiAlias = (D3DMULTISAMPLE_TYPE)0;   // 0x100775a8 (SetAntiAliasing, before Init3DEngine)
static SwapTgt SwapTarget = (SwapTgt)0;           // 0x100775ac
static SwapSrc SwapSource = (SwapSrc)0;           // 0x100775b0
unsigned char bColorVertex = 0;                   // 0x100775b4
unsigned char bLighting = 0;                      // 0x100775b5
static unsigned char bAlphaBlend = 0;             // 0x100775b6
static float MatSpecular = 0;                     // 0x100775b8
static float MatPower = 0;                        // 0x100775bc
static float MatEmissive = 0;                     // 0x100775c0
static unsigned char bAlphaTest = 0;              // 0x100775c4
static unsigned char bLocalViewer = 0;            // 0x100775c5
unsigned char           bSoftwareVP = 0;          // 0x100775c6 cached SetSoftwareVertexProcessing
int State_775c8 = 0;                              // 0x100775c8
int State_775cc = 0;                              // 0x100775cc
static unsigned char bNormalize = 0;              // 0x100775d0
static unsigned int TexGenMask = 0;               // 0x100775d4 stages whose texture matrix follows the world
static int FogMode = 0;                           // 0x100775d8
static unsigned char bRangeFog = 0;               // 0x100775dc
signed char cPendingFlush = 0;                    // 0x100775dd
static float LinePos[3] = { 0 };                  // 0x100775e0 MoveTo position
static unsigned char bLineStipple = 0;            // 0x100775ec
static unsigned char bStencil = 0;                // 0x100775ed
IDirect3DSurface9 *pRenderTargetSurface = 0;      // 0x100775f0 the target texture's surface (TEXMGR reads it)
static int CachePos = 0;                          // 0x100775f4
sRuntimeInstance       *DrawLists = 0;            // 0x100775f8 the sDrawList chain
sOcclusionQuery *sOcclusionQuery::QuerryList = 0; // 0x100775fc
bool sOcclusionQuery::bAvailable = 0;             // 0x10077600
float BumpEnv[4][6] = { 0 };                      // 0x10077608
int   MaxMipLevel[4] = { 0 };                     // 0x10077668
// 0x100685ac (was "FrameCount"): TexOpMap[63], the last entry of the 64-entry table (env & 0x3f)

// The file-scope .rdata tables (0x10056448-0x1005681b, definition order).  LTCG places this block
// in the object's .rdata list at the last of these definitions, and the list runs in reverse
// order of creation, so they are defined here, before FindDepthFormat (whose function-local
// tables 0x100563d8 precede the block).  DataFormatBytes, ChooseFormat's lists and TexFormats are
// used by TEXMGR_dx.CPP, but sit in this block, after Identity.
static const D3DMATRIX Identity = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };   // 0x10056448
extern const int DataFormatBytes[8] = { 4, 1, 0, 0, 4, 3, 0, 16 };     // 0x10056488 bytes per pixel of a DataFormat
// fallback lists of ChooseFormat (0x100564a8-0x1005677b)
extern const D3DFORMAT ListR5G6B5[15] = { (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x19, (D3DFORMAT)0x1e, (D3DFORMAT)0x1a, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x15, (D3DFORMAT)0x1f, (D3DFORMAT)0x1b, (D3DFORMAT)0x1d, (D3DFORMAT)0x32, (D3DFORMAT)0x33, (D3DFORMAT)0x34, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA4R4G4B4[15] = { (D3DFORMAT)0x1a, (D3DFORMAT)0x15, (D3DFORMAT)0x1d, (D3DFORMAT)0x1f, (D3DFORMAT)0x19, (D3DFORMAT)0x34, (D3DFORMAT)0x33, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x1b, (D3DFORMAT)0x32, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA1R5G5B5[15] = { (D3DFORMAT)0x19, (D3DFORMAT)0x1a, (D3DFORMAT)0x1f, (D3DFORMAT)0x15, (D3DFORMAT)0x1d, (D3DFORMAT)0x34, (D3DFORMAT)0x33, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x1b, (D3DFORMAT)0x32, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListL8[15] = { (D3DFORMAT)0x32, (D3DFORMAT)0x33, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x19, (D3DFORMAT)0x34, (D3DFORMAT)0x1e, (D3DFORMAT)0x1a, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x15, (D3DFORMAT)0x1f, (D3DFORMAT)0x1b, (D3DFORMAT)0x1d, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListR8G8B8[15] = { (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x15, (D3DFORMAT)0x1f, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x19, (D3DFORMAT)0x1e, (D3DFORMAT)0x1a, (D3DFORMAT)0x1b, (D3DFORMAT)0x1d, (D3DFORMAT)0x32, (D3DFORMAT)0x33, (D3DFORMAT)0x34, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA8R8G8B8[15] = { (D3DFORMAT)0x15, (D3DFORMAT)0x1a, (D3DFORMAT)0x1d, (D3DFORMAT)0x1f, (D3DFORMAT)0x19, (D3DFORMAT)0x33, (D3DFORMAT)0x34, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x1b, (D3DFORMAT)0x32, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA8L8[15] = { (D3DFORMAT)0x33, (D3DFORMAT)0x15, (D3DFORMAT)0x1d, (D3DFORMAT)0x34, (D3DFORMAT)0x1a, (D3DFORMAT)0x1f, (D3DFORMAT)0x19, (D3DFORMAT)0x32, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x1b, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA4L4[15] = { (D3DFORMAT)0x34, (D3DFORMAT)0x33, (D3DFORMAT)0x1a, (D3DFORMAT)0x1d, (D3DFORMAT)0x15, (D3DFORMAT)0x1f, (D3DFORMAT)0x19, (D3DFORMAT)0x32, (D3DFORMAT)0x1b, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x14, (D3DFORMAT)0x16, (D3DFORMAT)0x1c };
extern const D3DFORMAT ListA8[15] = { (D3DFORMAT)0x1c, (D3DFORMAT)0x33, (D3DFORMAT)0x1d, (D3DFORMAT)0x15, (D3DFORMAT)0x34, (D3DFORMAT)0x1a, (D3DFORMAT)0x1f, (D3DFORMAT)0x19, (D3DFORMAT)0x32, (D3DFORMAT)0x1b, (D3DFORMAT)0x17, (D3DFORMAT)0x18, (D3DFORMAT)0x1e, (D3DFORMAT)0x14, (D3DFORMAT)0x16 };
extern const D3DFORMAT ListR32F[8] = { D3DFMT_R32F, D3DFMT_G32R32F, D3DFMT_A32B32G32R32F, D3DFMT_R16F, D3DFMT_G16R16F, D3DFMT_A16B16G16R16F, D3DFMT_G16R16, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListG32R32F[6] = { D3DFMT_G32R32F, D3DFMT_A32B32G32R32F, D3DFMT_G16R16F, D3DFMT_A16B16G16R16F, D3DFMT_G16R16, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListA32B32G32R32F[3] = { D3DFMT_A32B32G32R32F, D3DFMT_A16B16G16R16F, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListR16F[8] = { D3DFMT_R16F, D3DFMT_G16R16F, D3DFMT_A16B16G16R16F, D3DFMT_R32F, D3DFMT_G32R32F, D3DFMT_A32B32G32R32F, D3DFMT_G16R16, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListG16R16F[6] = { D3DFMT_G16R16F, D3DFMT_A16B16G16R16F, D3DFMT_G32R32F, D3DFMT_A32B32G32R32F, D3DFMT_G16R16, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListA16B16G16R16F[3] = { D3DFMT_A16B16G16R16F, D3DFMT_A32B32G32R32F, D3DFMT_A16B16G16R16 };
extern const D3DFORMAT ListV8U8[4] = { D3DFMT_V8U8, D3DFMT_V16U16, D3DFMT_Q8W8V8U8, D3DFMT_Q16W16V16U16 };
extern const D3DFORMAT ListV16U16[4] = { D3DFMT_V16U16, D3DFMT_Q16W16V16U16, D3DFMT_V8U8, D3DFMT_Q8W8V8U8 };
extern const D3DFORMAT ListQ8W8V8U8[2] = { D3DFMT_Q8W8V8U8, D3DFMT_Q16W16V16U16 };
extern const D3DFORMAT ListQ16W16V16U16[2] = { D3DFMT_Q16W16V16U16, D3DFMT_Q8W8V8U8 };
extern const D3DFORMAT TexFormats[39] = {   // 0x10056780
    D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5, D3DFMT_X4R4G4B4, D3DFMT_A4R4G4B4, D3DFMT_R8G8B8,
    D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_A2B10G10R10, D3DFMT_R3G3B2, D3DFMT_A8R3G3B2, D3DFMT_L8,
    D3DFMT_A8L8, D3DFMT_A4L4, D3DFMT_A8, D3DFMT_D16_LOCKABLE, D3DFMT_D16, D3DFMT_D15S1, D3DFMT_D24X8,
    D3DFMT_D24X4S4, D3DFMT_D24S8, D3DFMT_D24FS8, D3DFMT_D32, D3DFMT_D32F_LOCKABLE,   // kfinal: 18-20 fixed
    D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT3, D3DFMT_DXT4, D3DFMT_DXT5,
    D3DFMT_R32F, D3DFMT_G32R32F, D3DFMT_A32B32G32R32F, D3DFMT_R16F, D3DFMT_G16R16F, D3DFMT_A16B16G16R16F,
    D3DFMT_V8U8, D3DFMT_Q8W8V8U8, D3DFMT_V16U16, D3DFMT_Q16W16V16U16
};
#line 66    // FITTED (layout): keeps the __LINE__ values of the EngAllocs below (not original source)

// The primitive batcher (DrawBitmap, DrawPrimitive, lines): one dynamic vertex buffer of
// 0x4000 sPoint-sized vertices (FVF 0x452: XYZ, DIFFUSE, SPECULAR, TEX1), filled between
// BeginPrimitives and FlushPrimitives.
















PixelShaderMode sMaterial::PSMode = (PixelShaderMode)1;   // 0x10068150 (.data: the main block below is in definition order, codegen-recipes item 21)
static char Banner[] = "  3D-GDS Engine\n@Nicu Dumitrache";   // 0x10068154 (.data)
// The built-in font (Object.cpp sCamera::WriteText): 180 rows of 32 pixels and the x of each glyph
unsigned int FontBits[180] = {          // 0x10068178
    0x5428e310, 0x542954a0, 0x41fd44a0, 0x405144c0, 0x4050e358, 0x41fc5065, 0x405150a5, 0x00a150a5,
    0x40a0e118, 0x00000000, 0x61120000, 0x91210000, 0x90211420, 0xa0408820, 0xc040bef8, 0x28408820,
    0x10211420, 0x18210001, 0xe4120001, 0x00000002, 0x0009c271, 0x000a268a, 0x00122a08, 0x00122208,
    0x78222210, 0x00422210, 0x00422220, 0x00822242, 0x0281c2f9, 0x00000000, 0xc11e73e7, 0x23108848,
    0x23208048, 0x253cb088, 0xc522c887, 0x29028888, 0x2f828908, 0x21228908, 0xc11c7107, 0x00000000,
    0x1c000007, 0xa2908108, 0xa2910080, 0xa2023c40, 0x26040021, 0x9a023c42, 0x82910082, 0xa2908100,
    0x1c200002, 0x00000000, 0x038087c3, 0x8c414424, 0x90214428, 0x96914428, 0x291227e8, 0x2923e428,
    0x27c22428, 0x10141424, 0x0fe417c3, 0x00000000, 0x8f8fdf1c, 0x48481022, 0x28281041, 0x08281040,
    0x082fde47, 0x08281041, 0x28281041, 0x48481022, 0x8f8fd01c, 0x00000000, 0x41414140, 0x41414240,
    0x41414440, 0x41414840, 0x7f415040, 0x41416840, 0x41514440, 0x41514240, 0x414e417e, 0x00000000,
    0x41411c7c, 0x63612242, 0x63514142, 0x55514142, 0x5549417c, 0x55454140, 0x55454140, 0x49432240,
    0x49411c40, 0x00000000, 0x38fc79fd, 0x44828421, 0x82828421, 0x82828021, 0x82fc7821, 0x82880421,
    0x9a848421, 0x44848420, 0x3a827820, 0x00000000, 0x05050850, 0x05051448, 0x04891488, 0x04889485,
    0x0488a282, 0x0450a285, 0x0450a288, 0x88204108, 0x70204110, 0x00000000, 0x505fba0e, 0x88812202,
    0x88822102, 0x05022102, 0x02042082, 0x02082042, 0x82082042, 0x82102022, 0x421fb82e, 0x00000000,
    0x20001000, 0x50001000, 0x50039631, 0x5004594a, 0x88005142, 0x0003d142, 0x00045142, 0x0004d94a,
    0x03f35631, 0x00000000, 0x200c0412, 0x20100400, 0xa738d592, 0x68913652, 0x28911452, 0x2f911452,
    0x2810f452, 0x28901452, 0xe7111454, 0x0000e000, 0x82000000, 0x82000000, 0x8ab32c72, 0x92ccb28b,
    0xa288a28a, 0xe288a28a, 0x9288a28a, 0x9288a28b, 0x8a88a272, 0x00000002, 0x00000400, 0x00000400,
    0xc6a9ce88, 0x29b22488, 0x28a20488, 0x28a1c488, 0x28a02488, 0x27a22488, 0xc0a1c678, 0x00800000,
    0x00000000, 0x00000000, 0x45114517, 0x45112910, 0x28aa28a0, 0x28aa10a1, 0x28aa28a2, 0x10442842,
    0x10444447, 0x00000080, 0x00808000, 0x02a15000, 0xc4902000, 0x84900000, 0x988c0000, 0x188c0000,
    0x04900000, 0x04900000, 0xc2a00000, 0x00000000,
};
unsigned char FontX[] = {               // 0x10068448
    0x01, 0x03, 0x07, 0x0f, 0x15, 0x1f, 0x27, 0x29, 0x2e, 0x32, 0x38, 0x3e, 0x41, 0x46, 0x48, 0x4e,
    0x54, 0x58, 0x5e, 0x64, 0x6a, 0x70, 0x76, 0x7c, 0x82, 0x88, 0x8a, 0x8d, 0x92, 0x97, 0x9c, 0xa2,
    0xad, 0xb5, 0xbc, 0xc4, 0xcc, 0xd3, 0xd9, 0xe1, 0xe9, 0xeb, 0xf1, 0xf9, 0x01, 0x09, 0x11, 0x19,
    0x20, 0x28, 0x30, 0x37, 0x3f, 0x47, 0x4f, 0x5b, 0x63, 0x6b, 0x72, 0x76, 0x7c, 0x80, 0x86, 0x8d,
    0x8d, 0x93, 0x99, 0x9e, 0xa4, 0xaa, 0xaf, 0xb5, 0xbb, 0xbd, 0xc0, 0xc6, 0xc8, 0xd2, 0xd8, 0xde,
    0xe4, 0xea, 0xee, 0xf4, 0xf8, 0x01, 0x07, 0x11, 0x17, 0x1d, 0x23, 0x28, 0x2a, 0x2f, 0x35
};  unsigned char sCamera::ColorBits = 16, sCamera::DepthBits = 16, sCamera::ColorMask = 0xf; float sPointSpriteGeometry::fMaxPointSize = 1.0f;   // 0x100684a7.. 0x100684ac
int TexOpMap[64] = { 0, 0, 0, 0, 0, 4, 2, 7, 8, 13, 10, 24, 24, 25, 23 };   // 0x100684b0 D3DTOP_ of each RGBAOp (.data)
static unsigned char bDepthTest = 1; /* 0x100685b0 */ static int StripNext[4] = { 1, 2, 0, 1 };     // 0x100685b4 (Strip* below)
D3DPRESENT_PARAMETERS  PresentParams = { 4, 4 };   // 0x100685c4
static DWORD ArgSource[5] = {                 // 0x100685fc RGBASource -> D3DTA_ (SetStageState)
    D3DTA_TEXTURE, D3DTA_TFACTOR, D3DTA_DIFFUSE, D3DTA_CURRENT, D3DTA_SPECULAR };
float sCamera::MaxColor = 1.0f; /* 0x10068610 */ int nCullMode = D3DCULL_NONE; /* 0x10068614 */ unsigned char bZWriteEnabled = 1;   // 0x10068618
static DWORD LineColor = 0xffffffff;          // 0x1006861c colour kept between BeginLines/EndLines
static int FuncMap[9] = { 4, 3, 6, 4, 2, 7, 5, 8, 1 };   // 0x10068620 Func -> D3DCMPFUNC
static int CurZFunc = D3DCMP_LESSEQUAL;       // 0x10068644
static int CurSrcBlend = D3DBLEND_SRCALPHA;   // 0x10068648
static int CurDstBlend = D3DBLEND_INVSRCALPHA;   // 0x1006864c
static int CurBlendOp = D3DBLENDOP_ADD;       // 0x10068650
static int CurFillMode = D3DFILL_SOLID;       // 0x10068654
static int CurAlphaFunc = D3DCMP_GREATER;     // 0x10068658
static unsigned int CurAlphaRef = 0xd;        // 0x1006865c
float LineWidth = 1.0f; /* 0x10068660 */ int LinePattern = 0x1ffff;                // 0x10068664
static int ScanPos = -1;                    // 0x10068668
DWORD FVFTexCount[8] = { D3DFVF_TEX1, D3DFVF_TEX2, D3DFVF_TEX3, D3DFVF_TEX4,
                         D3DFVF_TEX5, D3DFVF_TEX6, D3DFVF_TEX7, D3DFVF_TEX8 };   // 0x1006866c
DWORD FVFTexFormat[3] = { D3DFVF_TEXTUREFORMAT2, D3DFVF_TEXTUREFORMAT3, D3DFVF_TEXTUREFORMAT4 };  // 0x1006868c
static DWORD BumpEnvTSS[6] = { D3DTSS_BUMPENVMAT00, D3DTSS_BUMPENVMAT01, D3DTSS_BUMPENVMAT10,
                               D3DTSS_BUMPENVMAT11, D3DTSS_BUMPENVLSCALE, D3DTSS_BUMPENVLOFFSET };  // 0x10068698

// ---------------------------------------------------------------------------
// FUNCTION: KERNEL 0x10010a70
unsigned int BufferSwap()
{
    if (sInput::Input && sInput::Input->keys['N'] == 1.0f && sInput::Input->keys['I'] == 1.0f &&
        sInput::Input->keys['C'] == 1.0f && sCamera::activeCamera)
        sCamera::activeCamera->WriteText(0, 100, 0, Banner, 0xa0ff60ff, -1);
    return PresentFrame();
}

// FUNCTION: KERNEL 0x10010ac0
int Log2(int n)
{
    *(float *)&n = (float)n;
    n = n * 2 - 0x7f000000;
    return ((unsigned char *)&n)[3];
}

// FUNCTION: KERNEL 0x10010ae0 sDrawList::`vector deleting destructor'
#ifndef KERNEL_MSAA     // the functional build compiles it in MultiSample.cpp (KernelImpl_D3D.h MS_STATIC)
// FUNCTION: KERNEL 0x10010b30
int SetAntiAliasing(unsigned char samples, bool windowed)
{
    AntiAlias = D3DMULTISAMPLE_NONE;
    if (samples) {
        if (samples > 16)
            samples = 16;
        IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
        if (!d3d)
            return 0;
        D3DDISPLAYMODE mode;
        d3d->GetAdapterDisplayMode(0, &mode);
        while (samples) {
            if (d3d->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, mode.Format, !windowed,
                                                (D3DMULTISAMPLE_TYPE)samples, 0) == D3D_OK)
                break;
            samples--;
        }
        AntiAlias = (D3DMULTISAMPLE_TYPE)samples;
        d3d->Release();
    }
    return samples;
}
#endif
// FUNCTION: KERNEL 0x10010bc0
D3DFORMAT FindDepthFormat(int bpp, D3DFORMAT target, bool stencil, D3DRESOURCETYPE rtype)
{
    // depth formats by bpp, without/with stencil (emitted in reverse order of declaration)
    static const D3DFORMAT DepthFormats32[2][7] = {   // 0x10056410
        { D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D15S1 },
        { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16, D3DFMT_D16_LOCKABLE } };
    static const D3DFORMAT DepthFormats16[2][7] = {   // 0x100563d8
        { D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D24X8 },
        { D3DFMT_D15S1, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D32, D3DFMT_D24X8 } };
    const D3DFORMAT *f = (bpp > 16 ? DepthFormats32 : DepthFormats16)[stencil];
    for (int i = 0; i < 7; i++)
        if (!pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, D3DUSAGE_DEPTHSTENCIL, rtype, f[i]) &&
            !pD3D->CheckDepthStencilMatch(0, D3DDEVTYPE_HAL, DesktopMode.Format, target, f[i]))
            return f[i];
    return D3DFMT_UNKNOWN;
}

// colour bits of a format (TEXMGR's tables), and its alpha bits
// FITTED: forced inline helper chosen to reproduce Init3DEngine's code
static __forceinline int ColorBitsOf(D3DFORMAT f, unsigned char &alpha)
{
    for (unsigned int i = 0; i < 39; i++)
        if (TexFormats[i] == f) {
            alpha = FormatAlphaBits[i];
            return FormatColorBits[i];
        }
    alpha = 0;
    return 0;
}

// Creates the Direct3D 9 device for the game window: the first back-buffer format the HAL accepts
// (32- or 16-bit list), a matching depth/stencil format, hardware vertex processing when the card
// has T&L and vertex shaders (mixed with T&L only, else software), immediate presentation (no
// vsync), then reads the capabilities into the engine's globals (texture units, max texture size,
// DXT support, anisotropy, pixel shaders, occlusion queries, point sprites) and resets the render
// states.  `version` must be 0x100.  (bForcePow2 tests caps | flag, which is never zero: as in
// the original, non-power-of-two textures are never forced to powers of two here.)
// FUNCTION: KERNEL 0x10010c40
bool Init3DEngine(int width, int height, int bpp, bool fullscreen, int hwnd, bool stencil, unsigned int version)
{
    // back buffer formats tried, by bpp
    static const D3DFORMAT BackFormats32[8] = {   // 0x100563b8
        D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_R8G8B8, D3DFMT_R5G6B5, D3DFMT_A1R5G5B5,
        D3DFMT_X1R5G5B5, D3DFMT_A4R4G4B4, D3DFMT_X4R4G4B4 };
    static const D3DFORMAT BackFormats16[8] = {   // 0x10056398
        D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5, D3DFMT_X4R4G4B4, D3DFMT_A4R4G4B4,
        D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_R8G8B8 };
    if (version != 0x100) {
        if (WriteMessage)
            WriteMessage("Incompatible 3D engine version");
        return false;
    }
    const D3DFORMAT *formats = bpp > 16 ? BackFormats32 : BackFormats16;
    pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!pD3D)
        return false;
    pD3D->GetDeviceCaps(0, D3DDEVTYPE_HAL, &DeviceCaps);
    memset(&PresentParams, 0, sizeof(PresentParams));
    PresentParams.BackBufferCount = 1;
    PresentParams.EnableAutoDepthStencil = TRUE;
    PresentParams.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    PresentParams.SwapEffect = AntiAlias ? D3DSWAPEFFECT_DISCARD : D3DSWAPEFFECT_COPY;
    if (!AntiAlias)
        PresentParams.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    PresentParams.hDeviceWindow = (HWND)hwnd;
    PresentParams.Windowed = !fullscreen;
    PresentParams.BackBufferWidth = width;
    PresentParams.BackBufferHeight = height;
    PresentParams.MultiSampleType = AntiAlias;
    pD3D->GetAdapterDisplayMode(0, &DesktopMode);
    int i;
    for (i = 0; i < 8; i++) {
        PresentParams.BackBufferFormat = formats[i];
        if (!pD3D->CheckDeviceType(0, D3DDEVTYPE_HAL, DesktopMode.Format, PresentParams.BackBufferFormat, !fullscreen))
            break;
    }
    if (i == 8)
        goto fail;
    PresentParams.AutoDepthStencilFormat = FindDepthFormat(bpp, PresentParams.BackBufferFormat, stencil, D3DRTYPE_SURFACE);
    if (DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
        VertexProcessing = (DeviceCaps.VertexShaderVersion & 0xffff) ? D3DCREATE_HARDWARE_VERTEXPROCESSING
                                                                     : D3DCREATE_MIXED_VERTEXPROCESSING;
    else
        VertexProcessing = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    if (pD3D->CreateDevice(0, D3DDEVTYPE_HAL, (HWND)hwnd, VertexProcessing, &PresentParams, &pD3DDevice)) {
fail:
        if (pD3D)
            pD3D->Release();
        pD3D = 0;
        return false;
    }
    sTextureManager::NumTMU = DeviceCaps.MaxSimultaneousTextures;
    if (DeviceCaps.MaxSimultaneousTextures >= 4)
        sTextureManager::NumTMU = 4;
    sTexture::maxdimensions = DeviceCaps.MaxTextureWidth;
    if (DeviceCaps.MaxTextureWidth >= DeviceCaps.MaxTextureHeight)
        sTexture::maxdimensions = DeviceCaps.MaxTextureHeight;
    if (!pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, 0, D3DRTYPE_TEXTURE, D3DFMT_DXT1)) {
        sTextureManager::bGenericCompression = true;
        sTextureManager::bS3TCCompression = false;
    }
    sTexture::bCubeMapAvailable = (DeviceCaps.TextureCaps & D3DPTEXTURECAPS_CUBEMAP) != 0;
    sCamera::bReflectionTexGen = true;
    unsigned int k;
    sCamera::ColorBits = ColorBitsOf(PresentParams.BackBufferFormat, sCamera::AlphaBits);
    for (k = 0; k < 39; k++)
        if (TexFormats[k] == PresentParams.AutoDepthStencilFormat) {
            sCamera::DepthBits = FormatDepthBits[k];
            sCamera::StencilBits = FormatStencilBits[k];
            goto depth_done;
        }
    sCamera::DepthBits = 0;
    sCamera::StencilBits = 0;
depth_done:
    sMaterial::TexEnvCaps = (((DeviceCaps.TextureOpCaps & 0x18) != 0) << 1 | (DeviceCaps.TextureOpCaps & 0xa) != 0) << 1 |
                            (DeviceCaps.TextureOpCaps & 7) != 0;
    if (DeviceCaps.RasterCaps & D3DPRASTERCAPS_MIPMAPLODBIAS)
        sMaterial::fMaxLODBias = (float)Log2(sTexture::maxdimensions);
    else
        sMaterial::fMaxLODBias = 0;
    if (DeviceCaps.TextureOpCaps & D3DTEXOPCAPS_LERP)
        TexOpMap[9] = D3DTOP_LERP;
    sGeometry::bVertexWeighting = false;
    if (DeviceCaps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC) {
        unsigned int a = DeviceCaps.MaxAnisotropy;
        if (a <= 2)
            a = 2;
        sTexture::MaxMaxAnisotropy = (float)a;
        sTexture::CrtMaxAnisotropy = 2.0f;
    }
    sTexture::b3DTexAvailable = (DeviceCaps.TextureCaps & D3DPTEXTURECAPS_VOLUMEMAP) != 0;
    bTexAddrClamp = (DeviceCaps.TextureAddressCaps & D3DPTADDRESSCAPS_CLAMP) != 0;
    bBlendFunc = false;
    InitRenderStates(true);
    pD3DDevice->Clear(0, 0, D3DCLEAR_TARGET, 0, 0, 0);
    pD3DDevice->Present(0, 0, 0, 0);
    pD3DDevice->Clear(0, 0, D3DCLEAR_TARGET, 0, 0, 0);
    sVertexProgram::bAvailable = true;
    sPixelShader::bAvailable = (DeviceCaps.PixelShaderVersion & 0xffff) != 0;
    sTexture::bAutoMipMap = (DeviceCaps.Caps2 & D3DCAPS2_CANAUTOGENMIPMAP) != 0;
    FogModeState = 0x8c;
    sOcclusionQuery::bAvailable = pD3DDevice->CreateQuery(D3DQUERYTYPE_OCCLUSION, 0) != D3DERR_NOTAVAILABLE;
    sPointSpriteGeometry::bVertexSizeAvailable = (DeviceCaps.FVFCaps & D3DFVFCAPS_PSIZE) != 0;
    sPointSpriteGeometry::fMaxPointSize = DeviceCaps.MaxPointSize;
    sTexture::bProjectedBumpEnv = (DeviceCaps.TextureCaps & D3DPTEXTURECAPS_NOPROJECTEDBUMPENV) == 0;
    sTexture::bForcePow2 = !(DeviceCaps.TextureCaps | D3DPTEXTURECAPS_NONPOW2CONDITIONAL);
    TexOpMap[63] = D3DTOP_DISABLE;
    return true;
}

// FUNCTION: KERNEL 0x100110d0
void Close3DEngine()
{
    if (VSCode)
        VSCode->Release();
    VSCode = 0;
    Tex.Init();
    if (sCamera::font.textures[0])
        delete sCamera::font.textures[0];
    sCamera::font.textures[0] = 0;
    if (sTexture::globallist) {
        if (WriteMessage)
            WriteMessage("ERROR: Not all textures deleted before Close3DEngine()");
        while (sTexture::globallist) {
            if (sTexture::globallist->name)
                WriteMessage(sTexture::globallist->name);
            if (!sTexture::globallist)
                break;
            delete sTexture::globallist;
        }
    }
    for (sVertexProgram *vp = sVertexProgram::VertexProgramsList; vp; vp = (sVertexProgram *)vp->next)
        vp->Unload();
    for (sPixelShader *ps = sPixelShader::PixelShadersList; ps; ps = (sPixelShader *)ps->next)
        ps->Unload();
    if (CurStreamSource == PrimVB) {
        CurStreamSource = 0;
        pD3DDevice->SetStreamSource(0, 0, 0, 0);
    }
    STAB_DO(if (PrimVB) PrimVB->Release()) STAB_ORIG(PrimVB->Release())     // KRN-01: PrimVB is 0 after a failed reset
    MS_CLOSE() pD3DDevice->Release();
    pD3DDevice = 0;
    pD3D->Release();
    pD3D = 0;
}

// FUNCTION: KERNEL 0x100111f0
unsigned int GetEngineCaps(EngineCaps what)
{
    static char VSVersion[32];                // 0x10077bb8 (.bss locals after the dynamic objects: kernel.md)
    static char PSVersion[32];                // 0x10077b98

    if (!pD3DDevice)
        return 0xffffffff;
    switch (what) {
    case 0:
        return sTextureManager::NumTMU;
    case 1:
        return 1;
    case 2:
        if (!sVertexProgram::bAvailable)
            return (unsigned int)"";
        if (DeviceCaps.VertexShaderVersion & 0xffff) {
            sprintf(VSVersion, "vs.%u.%u", D3DSHADER_VERSION_MAJOR(DeviceCaps.VertexShaderVersion),
                    (unsigned char)DeviceCaps.VertexShaderVersion);
            return (unsigned int)VSVersion;
        }
        sprintf(VSVersion, "vs.2.s");
        return (unsigned int)VSVersion;
    case 3:
        if (!sPixelShader::bAvailable)
            return (unsigned int)"";
        sprintf(PSVersion, "ps.%u.%u", ((unsigned char *)&DeviceCaps.PixelShaderVersion)[1],
                ((unsigned char *)&DeviceCaps.PixelShaderVersion)[0]);
        return (unsigned int)PSVersion;
    case 4:
        return 0;
    case 5:
        return (DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;
    }
    return 0xffffffff;
}

// FUNCTION: KERNEL 0x100112d0
void SetViewport(int, int)
{
    for (sCamera *c = sCamera::camlist; c; c = (sCamera *)c->next)
        c->SetParameters(*(float *)((char *)c + 0xb4), *(float *)((char *)c + 0xb8), *(float *)((char *)c + 0xbc),
                         *(float *)((char *)c + 0xc0), c->zFar, c->zNear, c->_unk_0xe4,
                         *(float *)((char *)c + 0xec), 0, 0);
}

// FUNCTION: KERNEL 0x10011330
void GetViewport(int &w, int &h)
{
    w = PresentParams.BackBufferWidth;
    h = PresentParams.BackBufferHeight;
}

// Resets the device (lost device, new present parameters): the D3DPOOL_DEFAULT resources are
// released and created again.  2: done, 0: failed.
// FUNCTION: KERNEL 0x10011350
int ResetDevice()
{
    if (CurStreamSource == PrimVB) {
        CurStreamSource = 0;
        pD3DDevice->SetStreamSource(0, 0, 0, 0);
    }
    STAB_DO(if (PrimVB) PrimVB->Release()) STAB_ORIG(PrimVB->Release())     // KRN-01: a second reset after a failed one
    PrimVB = 0;
    sTexture *t;
    for (t = sTexture::globallist; t; t = (sTexture *)t->next)
        if (TEX_KIND(t) == 6 || TEX_KIND(t) == 3) {
            sTexData *d = (sTexData *)t->data;
            if (d->tex)
                d->tex->Release();
            if (d->depthSurf)
                d->depthSurf->Release();
            if (d->depthTex)
                d->depthTex->Release();
            d->tex = 0;
            d->depthTex = 0;
            STAB_DO(d->depthSurf = 0)     // A2-CPK-01: not released again by the next reset after a failed one
            t->renderTarget = false;
        }
    sDrawList *dl;
    for (dl = (sDrawList *)DrawLists; dl; dl = (sDrawList *)dl->next)
        if (dl->remap)
            { STAB_DO(if (dl->vb) { dl->vb->Release(); dl->vb = 0; }) STAB_ORIG(dl->vb->Release()) }     // KRN-01: no stale vb (released again by the next reset)
    sOcclusionQuery *q;
    for (q = sOcclusionQuery::QuerryList; q; q = (sOcclusionQuery *)q->next) {
        if (q->query)
            ((IDirect3DQuery9 *)q->query)->Release();
        q->query = 0;
    }
    MS_BEFORE_RESET() if (pD3DDevice->Reset(&PresentParams) >= 0) {
        MS_AFTER_RESET() InitRenderStates(false);
        for (t = sTexture::globallist; t; t = (sTexture *)t->next)
            if (TEX_KIND(t) == 6 || TEX_KIND(t) == 3)
                t->Load();
        for (dl = (sDrawList *)DrawLists; dl; dl = (sDrawList *)dl->next)
            if (dl->remap) {
                void *p;
                STAB_DO(if (pD3DDevice->CreateVertexBuffer(dl->stride * dl->numVertices, dl->usage, dl->fvf, D3DPOOL_DEFAULT, &dl->vb, 0) < 0) { dl->vb = 0; continue; }) STAB_ORIG(pD3DDevice->CreateVertexBuffer(dl->stride * dl->numVertices, dl->usage, dl->fvf, D3DPOOL_DEFAULT, &dl->vb, 0))     // KRN-07
                STAB_DO(if (dl->vb->Lock(0, 0, &p, 0) < 0) continue) STAB_ORIG(dl->vb->Lock(0, 0, &p, 0))     // KRN-07
                memset(p, 0, dl->stride * dl->numVertices);
                dl->vb->Unlock();
            }
        for (q = sOcclusionQuery::QuerryList; q; q = (sOcclusionQuery *)q->next)
            q->Create();
        return 2;
    }
    return 0;
}

// FUNCTION: KERNEL 0x10011520
void SetSwapInterval(int n)
{
    if (n)
        PresentParams.PresentationInterval = (1 << (n - 1)) & DeviceCaps.PresentationIntervals;
    else
        PresentParams.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    ResetDevice();
}

// FUNCTION: KERNEL 0x10011560
void SetSwapTarget(SwapTgt tgt, int x, int y, int w, int h)
{
    SwapTarget = tgt;
    SetRect(&SwapDstRect, x, y, w + x, y + STAB_FIX_SEL(FixKernelControllers, h, w));     // K-Controllers (4) (B, FixKernelControllers): the bottom is y + h
}

// FUNCTION: KERNEL 0x10011590
void SetSwapSource(SwapSrc src, int x, int y, int w, int h)
{
    SwapSource = src;
    SetRect(&SwapSrcRect, x, y, w + x, y + STAB_FIX_SEL(FixKernelControllers, h, w));     // K-Controllers (4) (B, FixKernelControllers): the bottom is y + h
}

// KRN-70 (B, FixDeviceResetRetry): the end of PresentFrame with the fix.  The original waits while the device is lost
// (GetMessage, one message at a time), then returns ResetDevice()'s result once: 2 after a successful reset, 0
// after a failed one.  2 is not a quit: sh3.exe's "RequestQuit" (SH3/Game.cpp 0x402a60) only sets g_bSceneDirty
// and g_bQuitGame, i.e. one forced scene update, SetupAllSlots and the interior screens set up again
// (PageInterior), the refresh after a reset.  A failed reset (0) let the game run on with a broken device,
// retrying once per frame, with the simulation going on unseen.  Here:
//   * device lost: wait as the original; a WM_QUIT that arrives meanwhile is put back and the frame ends (1), so
//     the main loop sees it (the original swallowed it and went on waiting);
//   * device ready to be reset: reset it; success returns 2 as the original (the refresh).  A failed reset is
//     retried every 100 ms with the messages pumped (the game waits as while lost); when the device is lost
//     again in between it waits again, which restarts the count;
//   * resets failing for 10 s, or another error than lost / not reset (D3DERR_DRIVERINTERNALERROR: the device
//     must be created anew): the device cannot be recovered.  From then on PresentFrame returns 3 at once (no
//     more waiting); sh3.exe's WinMain closes the game normally on 3 and says why (Main.cpp).  An original
//     sh3.exe ignores 3 (it tests for 2), as it ignored 0.
static const DWORD RECOVER_GIVE_UP_MS = 10000;
static bool s_bDeviceGone = false;      // KRN-70: given up on the device
static unsigned int RecoverDevice()
{
    if (s_bDeviceGone)
        return 3;
    bool failing = false;
    DWORD failStart = 0;
    for (;;) {
        if (!pD3DDevice)            // a message handled below closed the engine (WM_CLOSE: Close3DEngine)
            return 1;
        HRESULT hr = pD3DDevice->TestCooperativeLevel();
        if (hr == D3D_OK)
            return 1;
        MSG msg;
        if (hr == D3DERR_DEVICELOST) {
            failing = false;
            if (GetMessageA(&msg, 0, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            } else {
                PostQuitMessage((int)msg.wParam);
                return 1;
            }
            continue;
        }
        if (hr == D3DERR_DEVICENOTRESET) {
            if (ResetDevice() == 2)
                return 2;
            DWORD now = GetTickCount();
            if (!failing) {
                failing = true;
                failStart = now;
            } else if (now - failStart >= RECOVER_GIVE_UP_MS)
                hr = E_FAIL;
        }
        if (hr != D3DERR_DEVICENOTRESET) {
            if (WriteMessage)
                WriteMessage("KRN-70: the Direct3D device could not be restored; the game is closed");
            s_bDeviceGone = true;
            return 3;
        }
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage((int)msg.wParam);
                return 1;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        Sleep(100);
    }
}

// Ends the frame: presents it and counts the next one (BufferSwap's tail).
// FUNCTION: KERNEL 0x100115c0
unsigned int PresentFrame()
{
    if (!SwapSource)
        SetRect(&SwapSrcRect, 0, 0, PresentParams.BackBufferWidth, PresentParams.BackBufferHeight);
    switch (SwapTarget) {
    case 0: SwapDstRect = SwapSrcRect; break;
    case 1: GetClientRect(PresentParams.hDeviceWindow, &SwapDstRect); break;
    }
    sObject::sFrame++;
    sCamera::FrameFaces = 0;
    sCamera::FrameVertices = 0;
    sCamera::FrameObjects = 0;
    sCamera::FrameRenderControllers = 0;
    if (bInScene) {
        pD3DDevice->EndScene();
        bInScene = false;
    }
    MS_PRESENT() pD3DDevice->Present(&SwapSrcRect, &SwapDstRect, 0, 0);
    if (STAB_FIX(FixDeviceResetRetry))
        return RecoverDevice();     // KRN-70
    while (pD3DDevice->TestCooperativeLevel() == D3DERR_DEVICELOST) {
        MSG msg;
        if (GetMessageA(&msg, 0, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    if (pD3DDevice->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
        return ResetDevice();
    return 1;
}

// Per-stage texture state (the RGBA functions of sMaterial::SetTexEnvFunction).  A stage's
// state is one 64-bit word of eight fields (colour op, arg1, arg2, arg0, then the same for
// alpha), each FieldBits wide; sMaterial +0x60 keeps one per stage, +0x80 the texture factor,
// +0x90 the LOD bias.




// the D3DTOP_ of an op field, with its scale bits
#define STAGE_OP(type) { \
    DWORD op = TexOpMap[env & 0x3f]; \
    if ((env & 0x1000000) && op == D3DTOP_MODULATE) \
        op = D3DTOP_MODULATE2X; \
    else if ((env & 0x2000000) && op == D3DTOP_MODULATE) \
        op = D3DTOP_MODULATE4X; \
    if ((env & 0x3000000) && op == D3DTOP_ADDSIGNED) \
        op = D3DTOP_ADDSIGNED2X; \
    pD3DDevice->SetTextureStageState(stage, type, op); \
}

// FUNCTION: KERNEL 0x10011710
void SetStageState(int stage, sMaterial *m, unsigned __int64 func, unsigned __int64 mask)
{
    static unsigned __int64 EnvPresets[5] = {     // 0x10069510 the RGBAFunc presets 0..4
        0xcc0500284c05i64, 0xccc600280c09i64, 0xcc0500a80c49i64, 0xcc0600284c06i64, 0xcc0600284c07i64 };
    static unsigned __int64 FieldMask[8] = {      // 0x100694d0
        0x300003f, 0x300f, 0xc0f, 0x30f, 0x300003f, 0x300f, 0xc0f, 0x30f };
    static signed char FieldBits[8] = { 6, 4, 4, 18, 6, 4, 4, 18 };    // 0x100694c8
    static char ArgShift[8] = { 0, 12, 10, 8, 0, 12, 10, 8 };          // 0x100694c0 modifier position
    static DWORD ArgModifier[4] = {               // 0x100694b0
        D3DTA_ALPHAREPLICATE, D3DTA_ALPHAREPLICATE | D3DTA_COMPLEMENT, 0, D3DTA_COMPLEMENT };
    static DWORD TSSType[7] = {                   // 0x10069494 the state of fields 1..7
        D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_COLORARG0, D3DTSS_COLORARG0,
        D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2, D3DTSS_ALPHAARG0 };
    float *bias = (float *)((char *)m + 0x90);
    if (bias[stage] != StageLodBias[stage]) {
        StageLodBias[stage] = bias[stage];
        pD3DDevice->SetSamplerState(stage, D3DSAMP_MIPMAPLODBIAS, *(DWORD *)&StageLodBias[stage]);
    }
    unsigned __int64 env = func;
    if ((env & 0x3f) < 5)
        env = EnvPresets[env & 0x3f];
    unsigned __int64 diff = (StageEnv[stage] ^ env) & mask;
    if (diff) {
        StageEnv[stage] = (~mask & (StageEnv[stage] ^ env)) ^ env;
        for (int i = 0; diff; i++) {
            if (diff & FieldMask[i]) {
                switch (i) {
                default: {
                    int v = (DWORD)env & (DWORD)FieldMask[i];
                    pD3DDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)TSSType[i - 1],
                                                     ArgModifier[v >> ArgShift[i]] | ArgSource[STAB_SEL((v & 0xf) > 4 ? 3 : (v & 0xf), v & 0xf)]);     // GE-22: source codes 5..15 read past ArgSource[5] (now D3DTA_CURRENT)
                    break;
                }
                case 4:
                    STAGE_OP(D3DTSS_ALPHAOP);
                    break;
                case 0:
                    STAGE_OP(D3DTSS_COLOROP);
                    break;
                }
            }
            env >>= FieldBits[i];
            diff = (diff & ~FieldMask[i]) >> FieldBits[i];
        }
    }
    DWORD tf = ((DWORD *)((char *)m + 0x80))[stage];
    if (tf && tf != StageTFactor[0]) {
        StageTFactor[0] = tf;
        pD3DDevice->SetRenderState(D3DRS_TEXTUREFACTOR, tf << 24 | tf >> 8);
    }
}

// Draws one batch of a geometry's draw list (LTCG: b in esi).
// FUNCTION: KERNEL 0x100119c0
void DrawBatch(sDrawBatch *b)
{
    if (!bInScene) {
        pD3DDevice->BeginScene();
        bInScene = true;
    }
    if (CurStreamSource != b->dl->vb) {
        CurStreamSource = b->dl->vb;
        pD3DDevice->SetStreamSource(0, CurStreamSource, 0, b->dl->stride);
    }
    if (b->dl->ib && CurIndices != b->dl->ib) {
        CurIndices = b->dl->ib;
        pD3DDevice->SetIndices(CurIndices);
    }
    if (CurFVF != b->dl->fvf) {
        CurFVF = b->dl->fvf;
        pD3DDevice->SetFVF(CurFVF);
    }
    IDirect3DVertexShader9 *vs = 0;
    if (sVertexProgram::activeprogram)
        vs = (IDirect3DVertexShader9 *)sVertexProgram::activeprogram->shader;
    if (CurVertexShader != vs) {
        CurVertexShader = vs;
        pD3DDevice->SetVertexShader(vs);
    }
    unsigned char sw = (unsigned char)(b->dl->usage >> 4 & 1);
    if (sw != bSoftwareVP) {
        bSoftwareVP = sw;
        pD3DDevice->SetSoftwareVertexProcessing(sw);
    }
    if (b->dl->ib) {
        if (b->primCount) {
            if (b->dl->rebased)     // K-CreateDrawList16: batch-relative indices
                pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, b->startVertex, 0, b->numVertices, b->startIndex, b->primCount);
            else
            pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, b->startVertex, b->numVertices, b->startIndex, b->primCount);
            sCamera::FrameFaces += b->primCount;
            sCamera::FrameVertices += (unsigned int)(b->primCount * b->numVertices) / (unsigned int)b->totalPrims;
        }
    } else {
        pD3DDevice->DrawPrimitive(D3DPT_POINTLIST, b->startVertex, b->primCount);
        sCamera::FrameVertices += b->primCount;
    }
}

// Opens a batch of primitives of the given type in the dynamic vertex buffer (LTCG: type in esi).
// (Locks with DISCARD when the buffer starts over, NOOVERWRITE when appending.)
// FUNCTION: KERNEL 0x10011b30
void BeginPrimitives(D3DPRIMITIVETYPE type)
{
    if (!bInScene) {
        pD3DDevice->BeginScene();
        bInScene = true;
    }
    // A2-CPK-16: the scratch block is taken on the first batch, while memory is plentiful, not when a reset has
    // just failed (the vertex writers have no NULL path; a malloc that fails here is retried on the next batch)
    static float *s_PrimScratch = 0;
    STAB_DO(if (!s_PrimScratch) s_PrimScratch = (float *)malloc(0x4000 * 15 * sizeof(float)))
    STAB_DO(if (!PrimVB) { PrimLock = s_PrimScratch; PrimType = type; PrimCount = 0; return; }) if (!PrimBase)     // KRN-01: no dynamic vertex buffer (failed reset): the vertices go to a scratch block, nothing is drawn
        PrimVB->Lock(0, 0, (void **)&PrimLock, D3DLOCK_DISCARD);
    else
        PrimVB->Lock(PrimBase * 0x3c, (0x4000 - PrimBase) * 0x3c, (void **)&PrimLock, D3DLOCK_NOOVERWRITE);
    PrimType = type;
    PrimCount = 0;
}

// FUNCTION: KERNEL 0x10011bc0
void FlushPrimitives()
{
    unsigned int n;
    STAB_DO(if (!PrimVB) { PrimLock = 0; PrimCount = 0; return; }) PrimVB->Unlock();     // KRN-01
    PrimLock = 0;
    if (PrimCount) {
        switch (PrimType) {
        case D3DPT_LINELIST:
            n = PrimCount >> 1;
            break;
        case D3DPT_LINESTRIP:
            n = PrimCount - 1;
            break;
        case D3DPT_TRIANGLELIST:
            n = PrimCount / 3;
            break;
        case D3DPT_TRIANGLESTRIP:
            n = PrimCount - 2;
            break;
        }
        if (n) {
            if (CurStreamSource != PrimVB) {
                CurStreamSource = PrimVB;
                pD3DDevice->SetStreamSource(0, PrimVB, 0, 0x3c);
            }
            if (CurFVF != 0x452) {
                CurFVF = 0x452;
                pD3DDevice->SetFVF(0x452);
            }
            IDirect3DVertexShader9 *vs = 0;
            if (sVertexProgram::activeprogram)
                vs = (IDirect3DVertexShader9 *)sVertexProgram::activeprogram->shader;
            if (CurVertexShader != vs) {
                CurVertexShader = vs;
                pD3DDevice->SetVertexShader(vs);
            }
            if (bSoftwareVP) {
                bSoftwareVP = 0;
                pD3DDevice->SetSoftwareVertexProcessing(0);
            }
            pD3DDevice->DrawPrimitive(PrimType, PrimBase, n);
        }
        PrimBase += PrimCount;
        if (PrimBase >= 0x3ff6)
            PrimBase = 0;
    }
}










struct sUV { float u, v; };

// ---------------------------------------------------------------------------
// Materials
// ---------------------------------------------------------------------------
#define MATF(m, type, off)  (*(type *)((char *)(m) + (off)))
#define TEX_ACTIVE(i)       (((sTexture **)((char *)&Tex + 4))[i])   // the texture of each stage
#define TEX_ENABLED         (*(sTexture **)&Tex)















// Makes a material current for drawing: flushes pending immediate primitives, then sets the
// material's colours, blending, alpha test, culling, texture stages (textures, combiners,
// addressing, filtering, texture-coordinate generation) on the device, sending only changed
// states.
// FUNCTION: KERNEL 0x10011d10
void ActivateMaterial(sMaterial *m, bool)
{
    int i;
    static D3DCOLORVALUE TmpColor = { 0, 0, 0, 1.0f };   // 0x10069484
    if (m) {
        MATF(m, bool, 0xa6) = true;
        if (bPrimPending) {
            FlushPrimitives();
            bPrimPending = false;
        }
        IDirect3DPixelShader9 *ps = 0;
        sPixelShader *s = MATF(m, sPixelShader *, 0xa0);
        if (sMaterial::PSMode == 1 || !s)
            s = sMaterial::pGlobalPixelShader;
        if (s) {
            s->Load();
            ps = *(IDirect3DPixelShader9 **)((char *)s + 0x30);
        }
        if (ps != CurPixelShader) {
            CurPixelShader = ps;
            pD3DDevice->SetPixelShader(ps);
        }
        for (i = sTextureManager::NumTMU - 1; i >= 0; i--) {
            if (m->textures[i])
                break;
            if (TEX_ACTIVE(i) && TEX_ENABLED)
                Tex.MakeActive(0, i);
        }
        if (i + 1 < sTextureManager::NumTMU && !ps)
            SetStageState(i + 1, m, 0x3f0000003fi64, 0x3f0000003fi64);
        for (; i >= 0; i--) {
            sTexture *t = m->textures[i];
            if (t)
                t->_unk_0x51 = true;
            if (t != TEX_ACTIVE(i) && t != TEX_ENABLED)
                Tex.MakeActive(t, i);
            unsigned __int64 mask, env;
            if (m->textures[i]) {
                if (ps)
                    mask = 0;
                else
                    mask = 0x33fffff03ffffffi64;
            } else
                mask = 0xc03ff000c03ffi64;
            if (m->textures[i])
                env = MATF(m, unsigned __int64, 0x60 + i * 8);
            else
                env = 0xc6000800c6i64;
            SetStageState(i, m, env, mask);
        }
        if (m->_unk_0xa7 != bAlphaTest) {
            bAlphaTest = m->_unk_0xa7;
            pD3DDevice->SetRenderState(D3DRS_ALPHATESTENABLE, bAlphaTest);
        }
        if (bLighting) {
            bool changed = false;
            if (m->color != MatColor) {
                Material.Ambient = *(D3DCOLORVALUE *)&m->colorQ;
                Material.Diffuse = *(D3DCOLORVALUE *)&m->colorQ;
                Material.Diffuse.a *= sCamera::fGlobalTransparencyFactor;
                changed = true;
                MatColor = m->color;
            }
            if (MATF(m, float, 0x44) != MatSpecular ||
                (MATF(m, float, 0x44) > 0.01f && ((MATF(m, unsigned int, 0x3c) ^ MatSpecColor) & 0xffffff00))) {
                MatSpecColor = MATF(m, unsigned int, 0x3c);
                ColorToVector(MatSpecColor, *(float (*)[3])&TmpColor, false);
                MatSpecular = MATF(m, float, 0x44);
                float k = MatSpecular * (1.0f / 255);
                TmpColor.r *= k;
                TmpColor.g *= k;
                TmpColor.b *= k;
                Material.Specular = TmpColor;
                if (MatSpecular <= 0.01f)
                    Material.Power = 0;
                else
                    Material.Power = MatPower * 128.0f;
                changed = true;
            }
            if (MATF(m, float, 0x48) != MatPower) {
                MatPower = MATF(m, float, 0x48);
                Material.Power = MatPower * 128.0f;
                changed = true;
            }
            if (MatSpecular > 0.01f && bLocalViewer != ((MATF(m, unsigned int, 0x3c) & 0xff) == 1)) {
                bLocalViewer = !bLocalViewer;
                pD3DDevice->SetRenderState(D3DRS_LOCALVIEWER, bLocalViewer);
            }
            if (MATF(m, float, 0x4c) != MatEmissive ||
                (MATF(m, float, 0x4c) > 0.01f && ((MATF(m, unsigned int, 0x40) ^ MatEmisColor) & 0xffffff00))) {
                MatEmisColor = MATF(m, unsigned int, 0x40);
                ColorToVector(MatEmisColor, *(float (*)[3])&TmpColor, false);
                MatEmissive = MATF(m, float, 0x4c);
                float k = MatEmissive * (1.0f / 255);
                TmpColor.r *= k;
                TmpColor.g *= k;
                TmpColor.b *= k;
                Material.Emissive = TmpColor;
                changed = true;
            }
            if (changed)
                pD3DDevice->SetMaterial(&Material);
        }
        unsigned char blend = (m->_unk_0xa4 || bBlendFunc) ? 1 : 0;
        if (blend != bAlphaBlend) {
            bAlphaBlend = blend;
            pD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, bAlphaBlend);
        }
    } else {
        for (i = 0; i < sTextureManager::NumTMU; i++)
            if (TEX_ACTIVE(i) && TEX_ENABLED)
                Tex.MakeActive(0, i);
    }
    ActiveMaterial = m;
}

// ---------------------------------------------------------------------------
// sCamera: render state
// ---------------------------------------------------------------------------













static inline void SetRS(D3DRENDERSTATETYPE s, DWORD v)
{
    pD3DDevice->SetRenderState(s, v);
}

// FUNCTION: KERNEL 0x10012270
bool sCamera::SetColorMask(unsigned char mask)
{
    DWORD d3d = 0;
    if (mask & 8)
        d3d = 1;
    if (mask & 4)
        d3d |= 2;
    if (mask & 2)
        d3d |= 4;
    if (mask & 3)
        d3d |= 8;
    pD3DDevice->SetRenderState(D3DRS_COLORWRITEENABLE, d3d);
    ColorMask = mask;
    return true;
}

// FUNCTION: KERNEL 0x100122c0
void sCamera::EnableCulling(bool on, bool front)
{
    int mode = on ? (front ? D3DCULL_CCW : D3DCULL_CW) : D3DCULL_NONE;
    if (mode != nCullMode) {
        nCullMode = mode;
        pD3DDevice->SetRenderState(D3DRS_CULLMODE, mode);
    }
}

// FUNCTION: KERNEL 0x10012300 cAnswer::AcceptConnexion (= sCamera::SetClipPlane by ICF)
bool sCamera::SetClipPlane(double *)
{
    return true;
}

// FUNCTION: KERNEL 0x10012310
void sCamera::EnableDepthWrite(bool on)
{
    if (bZWriteEnabled != (unsigned char)on) {
        bZWriteEnabled = on;
        pD3DDevice->SetRenderState(D3DRS_ZWRITEENABLE, on);
    }
}

// FUNCTION: KERNEL 0x10012340
void sCamera::AutoNormalizeNormals(bool on)
{
    if (bNormalize != (unsigned char)on) {
        bNormalize = on;
        pD3DDevice->SetRenderState(D3DRS_NORMALIZENORMALS, on);
    }
}

// FUNCTION: KERNEL 0x10012370
void sCamera::SetGlobalTransparencyFactor(float f)
{
    Material.Diffuse.a = (float)(MatColor & 0xff) * f * (1.0f / 256);
    if (fGlobalTransparencyFactor != f)
        pD3DDevice->SetMaterial(&Material);
    fGlobalTransparencyFactor = f;
}

// ---------------------------------------------------------------------------
// sCamera: the scene walk (LowRender) and the geometry drawers
// ---------------------------------------------------------------------------






// Point-sprite render states of a geometry; other geometries get the defaults once.
// FUNCTION: KERNEL 0x100123e0
void SetPointSpriteStates(sGeometry *g)
{
    static sPointSpriteGeometry Default;      // 0x10077bd8
    static bool bDefault = false;             // 0x10077b94 the defaults are set
    if (g->GetClassID() == 0x1f)
        bDefault = false;
    else {
        if (bDefault)
            return;
        bDefault = true;
        g = &Default;
    }
    sPointSpriteGeometry *p = (sPointSpriteGeometry *)g;
    pD3DDevice->SetRenderState(D3DRS_POINTSIZE, *(DWORD *)&p->minSize);
    pD3DDevice->SetRenderState(D3DRS_POINTSPRITEENABLE, (g->materials && g->materials[0]->textures[0]) ? TRUE : FALSE);
    if (p->_unk_0xac[1] == 0 && p->_unk_0xac[2] == 0 && p->_unk_0xac[3] == 0) {
        pD3DDevice->SetRenderState(D3DRS_POINTSCALEENABLE, FALSE);
        return;
    }
    pD3DDevice->SetRenderState(D3DRS_POINTSCALEENABLE, TRUE);
    pD3DDevice->SetRenderState(D3DRS_POINTSIZE_MIN, *(DWORD *)&p->sizeScale);
    pD3DDevice->SetRenderState(D3DRS_POINTSIZE_MAX, *(DWORD *)&p->maxSize);
    pD3DDevice->SetRenderState(D3DRS_POINTSCALE_A, *(DWORD *)&p->_unk_0xac[1]);
    pD3DDevice->SetRenderState(D3DRS_POINTSCALE_B, *(DWORD *)&p->_unk_0xac[2]);
    pD3DDevice->SetRenderState(D3DRS_POINTSCALE_C, *(DWORD *)&p->_unk_0xac[3]);
}

// Texture coordinate generation of a stage





static D3DXMATRIX TexGenPlaneMatrices[4];     // 0x100778d0 the generation planes, one per column (name recovered by hash (cl-data-order), not attested: its bucket orders the dynamic group TexFlipMatrix, this, TexGenMatrix)
static D3DXMATRIX TexGenMatrix[4];            // 0x100779d0 the texture matrix of each stage

// Switches the generation of the coordinates on (bit 1 S, 2 T, 4 R, 8 Q) on or off for a stage,
// with planes (one Quat per coordinate) and a texture transform tr / translation t.
// FUNCTION: KERNEL 0x100125d0
bool sCamera::EnableTexGen(unsigned char stage, unsigned char on, unsigned char off, TexGenMode mode, Quat *planes,
                           Transform3D *tr, Quat *t)
{
    static DWORD TexGenTCI[5] = {                 // 0x10069470 D3DTSS_TCI_ of each TexGenMode
        D3DTSS_TCI_CAMERASPACENORMAL, D3DTSS_TCI_CAMERASPACENORMAL, D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR,
        D3DTSS_TCI_CAMERASPACEPOSITION, D3DTSS_TCI_CAMERASPACEPOSITION };
    if (stage > sTextureManager::NumTMU - 1 || (off & on))
        return false;
    unsigned int bit = 1 << stage;
    if (on) {
        TexCoordTCI[stage] = TexGenTCI[mode] | TexCoordIndex[stage];
        pD3DDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, TexCoordTCI[stage]);
        TexGenMask &= ~bit;
        D3DXMatrixIdentity(&TexGenPlaneMatrices[stage]);
        switch (mode) {
        case 4:
            TexGenMask |= bit;
            break;
        case 0:
            TexGenEye[stage] |= 3;
            TexGenPlaneMatrices[stage]._22 = 0.5f;
            TexGenPlaneMatrices[stage]._11 = 0.5f;
            TexGenPlaneMatrices[stage]._42 = 0.5f;
            TexGenPlaneMatrices[stage]._41 = 0.5f;
            break;
        case 1:
        case 2:
            TexGenEye[stage] |= 7;
            break;
        }
    } else if (off) {
        TexCoordTCI[stage] = TexCoordIndex[stage];
        pD3DDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, TexCoordTCI[stage]);
        TexGenMask &= ~bit;
    }
    int i = 0;
    for (int k = 1; (on | off) >= k; k <<= 1, i++) {
        if ((k & on) && (mode != 2 || bReflectionTexGen)) {
            TexGenCoords[stage] |= k;
            if (planes && (mode == 4 || mode == 3)) {
                TexGenEye[stage] |= k;
                TexGenPlaneMatrices[stage].m[0][i] = planes[i].x;
                TexGenPlaneMatrices[stage].m[1][i] = planes[i].y;
                TexGenPlaneMatrices[stage].m[2][i] = planes[i].z;
                TexGenPlaneMatrices[stage].m[3][i] = planes[i].w;
            }
        } else if (k & TexGenCoords[stage] & off) {
            TexGenEye[stage] &= ~k;
            TexGenCoords[stage] ^= k;
        }
    }
    DWORD flags = 0;
    if ((tr && t) || (TexGenCoords[stage] & 8))
        flags = ((TexGenCoords[stage] & 0xc) == 0xc ? D3DTTFF_COUNT4 : D3DTTFF_COUNT3) | D3DTTFF_PROJECTED;
    else if (tr || TexGenEye[stage] || (TexGenMask & bit))
        flags = (TexGenCoords[stage] & 4 | 8) >> 2;
    if (sVertexProgram::activeprogram)
        flags &= D3DTTFF_PROJECTED;
    if (flags != TexXformFlags[stage]) {
        TexXformFlags[stage] = flags;
        pD3DDevice->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, flags);
    }
    D3DXMATRIX *m = &TexGenMatrix[stage];
    if (tr) {
        m->_11 = tr->m[0][0];
        m->_12 = tr->m[1][0];
        m->_13 = tr->m[2][0];
        m->_14 = t ? t->x : 0;
        m->_21 = tr->m[0][1];
        m->_22 = tr->m[1][1];
        m->_23 = tr->m[2][1];
        m->_24 = t ? t->y : 0;
        m->_31 = tr->m[0][2];
        m->_32 = tr->m[1][2];
        m->_33 = tr->m[2][2];
        m->_34 = t ? t->z : 0;
        m->_41 = tr->t[0];
        m->_42 = tr->t[1];
        m->_43 = tr->t[2];
        m->_44 = t ? t->w : 0;
        if (TexGenEye[stage]) {
            D3DXMATRIX r;
            D3DXMatrixMultiply(&r, &TexGenPlaneMatrices[stage], m);
            *m = r;
        }
        if (!TexGenCoords[stage]) {
            m->_31 = m->_41;
            m->_32 = m->_42;
            m->_33 = m->_43;
            m->_34 = m->_44;
            goto flip;
        }
    } else if (TexGenEye[stage])
        *m = TexGenPlaneMatrices[stage];
    else {
        D3DXMatrixIdentity(m);
        return true;
    }
    m->_31 *= -1.0f;
    m->_32 *= -1.0f;
    m->_33 *= -1.0f;
flip:
    m->_34 = -m->_34;
    if (flags == (D3DTTFF_COUNT3 | D3DTTFF_PROJECTED)) {
        m->_13 = m->_14;
        m->_23 = m->_24;
        m->_33 = m->_34;
        m->_43 = m->_44;
    }
    pD3DDevice->SetTransform((D3DTRANSFORMSTATETYPE)(stage + D3DTS_TEXTURE0), m);
    return true;
}

// FUNCTION: KERNEL 0x10012a90
bool sCamera::LoadModelViewMatrix(Transform3D *tr)
{
    if (tr) {
        D3DXMATRIX m;
        m._11 = tr->m[0][0];
        m._12 = tr->m[1][0];
        m._13 = tr->m[2][0];
        m._14 = 0;
        m._21 = tr->m[0][1];
        m._22 = tr->m[1][1];
        m._23 = tr->m[2][1];
        m._24 = 0;
        m._31 = tr->m[0][2];
        m._32 = tr->m[1][2];
        m._33 = tr->m[2][2];
        m._34 = 0;
        m._41 = tr->t[0];
        m._42 = tr->t[1];
        m._43 = tr->t[2];
        m._44 = 1.0f;
        pD3DDevice->SetTransform(D3DTS_WORLD, &m);
        if (TexGenMask) {
            int i = D3DTS_TEXTURE0;
            D3DXMATRIX *g = TexGenMatrix;
            for (int k = TexGenMask; k; k >>= 1, g++, i++)
                if (k & 1) {
                    // the inverse of the world transform (z mirrored), then the stage's generation
                    D3DXMATRIX t;
                    float z = tr->m[0][2] * tr->t[0] + tr->m[1][2] * tr->t[1] + tr->m[2][2] * tr->t[2];
                    float x = tr->m[0][0] * tr->t[0] + tr->m[1][0] * tr->t[1] + tr->m[2][0] * tr->t[2];
                    float y = tr->m[0][1] * tr->t[0] + tr->m[1][1] * tr->t[1] + tr->m[2][1] * tr->t[2];
                    t._11 = tr->m[0][0];
                    t._12 = tr->m[0][1];
                    t._13 = -tr->m[0][2];
                    t._14 = 0;
                    t._21 = tr->m[1][0];
                    t._22 = tr->m[1][1];
                    t._23 = -tr->m[1][2];
                    t._24 = 0;
                    t._31 = tr->m[2][0];
                    t._32 = tr->m[2][1];
                    t._33 = -tr->m[2][2];
                    t._34 = 0;
                    t._41 = -x;
                    t._42 = -y;
                    t._43 = z;
                    t._44 = 1.0f;
                    D3DXMatrixMultiply(&t, &t, g);
                    pD3DDevice->SetTransform((D3DTRANSFORMSTATETYPE)i, &t);
                }
        }
        bWorldIdentity = true;
        return true;
    }
    pD3DDevice->SetTransform(D3DTS_WORLD, &Identity);
    bWorldIdentity = true;
    return true;
}

void DrawFace(sMaterial *m, sGeometry *g, int face);

// a cached render state, set when it changes
#define CACHED_RS(cache, state, value) \
    if ((cache) != (value)) { (cache) = (value); pD3DDevice->SetRenderState(state, (cache)); }
// switches a light's device slot off (ActivateLight(l, false, ...))
#define LIGHT_OFF(l) { \
    sLight *l_ = (l); \
    if (l_) { \
        int s_ = l_->slot; \
        if (s_ != -1 && LightSlots[s_].light == l_ && LightSlots[s_].enabled) { \
            if (LightSlots[s_].index < 8) \
                pD3DDevice->LightEnable(LightSlots[s_].index, FALSE); \
            else \
                pD3DDevice->SetRenderState(D3DRS_AMBIENT, 0); \
            LightSlots[s_].enabled = false; \
        } \
    } }

// Renders obj (in this camera's frame) and, by flags, its children (1) and its siblings (2).
// The lights met on the way stay on for the subtree below them.
// FUNCTION: KERNEL 0x10012c90
void sCamera::LowRender(sObject *obj, int flags)
{
    static int RenderDepth = 0;               // 0x10077b90 recursion depth (`= 0` local: first after Tex)
    static bool bObjectLit;                   // 0x10077ca4 a light affects the object being drawn
    int i;
    unsigned char firstLight = (unsigned char)nLights;
    RenderDepth++;
    if (STAB_SEL((obj->_unk_0xae & 1) && obj->IsKindOf(0xb) && nLights < 20, (obj->_unk_0xae & 1) && obj->IsKindOf(0xb))) {     // GE-01: lights[20] (the 21st wrote nLights)
        lights[nLights] = (sLight *)obj;
        nLights++;
    }
    sGeometry *g = obj->geometry;
    if (g && obj->visible) {
        Transform3D tr;
        float v[3];
        RelativeTransform(tr, obj->world, world);
        TransformPoint(tr, g->center, v);
        bWorldIdentity = false;
        if (obj->_unk_0xa0)
            CACHED_RS(bZWriteEnabled, D3DRS_ZWRITEENABLE, 1);
        if (sortmode || (PointInsideEqPolyhedron(planes, 6, v, g->radius) &&
                         _unk_0xf0 * g->radius > _unk_0x1d8 * _unk_0x100 * GEO_MINRENDERDIM(g) * v[2])) {
            FrameObjects++;
            obj->_unk_0xb0 = 1;
            if (!sortmode)
                for (i = 0; i < g->numMaterials; i++)
                    if (g->materials[i]->_unk_0xa4) {
                        SortObject(obj, ((obj->_unk_0xb1 & 8) ? tr.t[2] : v[2]) + OBJ_SORTBIAS(obj), 0,
                                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
                        goto children;
                    }
            if (obj->Render(this, &tr, true) && (g->numFaces || GEO_DRAWLIST(g))) {
                bObjectLit = false;
                bVertexNormals = TexGenCoords[0] != 0;
                for (i = 1; i < sTextureManager::NumTMU; i++)
                    bVertexNormals = bVertexNormals || TexGenCoords[i];
                if (!(g->_unk_0xa5 & 4))
                    for (i = 0; i < nLights; i++) {
                        if (lights[i]->visible) {
                            bool on = lights[i]->Affect(obj);
                            ActivateLight(lights[i], on, &LightTable, &world, sObject::sFrame);
                            if (on && lights[i]->GetClassID() != 0xd)
                                bVertexNormals = true;
                            bObjectLit = bObjectLit || on;
                        } else
                            LIGHT_OFF(lights[i]);
                    }
                LoadModelViewMatrix(&tr);
                bWorldIdentity = false;
                CACHED_RS(bLighting, D3DRS_LIGHTING, bObjectLit);
                unsigned char cv = (GEO_DIFFUSE(g) && bObjectLit) ? 1 : 0;
                if (cv != bColorVertex) {
                    bColorVertex = cv;
                    pD3DDevice->SetRenderState(D3DRS_COLORVERTEX, cv);
                    if (!bColorVertex)
                        Vtx.diffuse = 0xff;
                }
                bool blend = bBlendFunc;
                if (!bObjectLit && !GEO_DIFFUSE(g)) {
                    unsigned int col = QuatToColor(_unk_0x160);
                    Vtx.diffuse = col << 24 | col >> 8;
                    if (_unk_0x160.w < 0.99f)
                        bBlendFunc = true;
                }
                if (GEO_DRAWLIST(g)) {
                    sDrawListEntry *e = GEO_DRAWLIST(g)->e;
                    // mirrored transform: (row 0 x row 1) . row 2 < 0
                    float n[3];
                    n[0] = tr.m[1][2] * tr.m[0][1] - tr.m[1][1] * tr.m[0][2];
                    n[1] = tr.m[1][0] * tr.m[0][2] - tr.m[1][2] * tr.m[0][0];
                    n[2] = tr.m[1][1] * tr.m[0][0] - tr.m[1][0] * tr.m[0][1];
                    bool front = (g->_unk_0xa5 >> 3 & 1) ^ (tr.m[2][2] * n[2] + tr.m[2][1] * n[1] + tr.m[2][0] * n[0] < 0);
                    SetPointSpriteStates(g);
                    for (i = 0; i < GEO_DRAWLIST(g)->count; i++, e++) {
                        sMaterial *m = g->materials[e->material];
                        int zwrite = m->_unk_0xa4 ? (obj->_unk_0xb1 >> 1 & 1) : 1;
                        CACHED_RS(bZWriteEnabled, D3DRS_ZWRITEENABLE, (unsigned char)zwrite);
                        if (m != ActiveMaterial)
                            ActivateMaterial(m, false);
                        int cull = !m->_unk_0xa5 ? (front ? D3DCULL_CCW : D3DCULL_CW) : D3DCULL_NONE;
                        if (cull != nCullMode) {
                            nCullMode = cull;
                            pD3DDevice->SetRenderState(D3DRS_CULLMODE, cull);
                        }
                        DrawBatch(e->batch);
                    }
                } else if (GEO_STRIPS(g))
                    RenderStripList(obj, tr);
                else {
                    // the eye in the object's frame
                    FrameFaces += g->numFaces;
                    v[2] = tr.m[0][2] * tr.t[0] + tr.m[1][2] * tr.t[1] + tr.m[2][2] * tr.t[2];
                    v[0] = tr.m[0][0] * tr.t[0] + tr.m[1][0] * tr.t[1] + tr.m[2][0] * tr.t[2];
                    v[1] = tr.m[0][1] * tr.t[0] + tr.m[1][1] * tr.t[1] + tr.m[2][1] * tr.t[2];
                    CACHED_RS(nCullMode, D3DRS_CULLMODE, D3DCULL_NONE);
                    CACHED_RS(bZWriteEnabled, D3DRS_ZWRITEENABLE, 1);
                    FrameVertices += g->numFaces * 3;
                    for (i = 0; i < g->numFaces; i++) {
                        sMaterial *m = g->materials[g->faceFlags[i]];
                        if (!m->_unk_0xa4 && (m->_unk_0xa5 || !(v[1] * GEO_FACEPLANES(g)[i][1] + v[2] * GEO_FACEPLANES(g)[i][2] + v[0] * GEO_FACEPLANES(g)[i][0] > GEO_FACEPLANES(g)[i][3])))
                            DrawFace(m, g, i);
                    }
                    if (bPrimPending) {
                        FlushPrimitives();
                        bPrimPending = false;
                    }
                    if (sortmode) {
                        // transparent faces: the back faces first
                        CACHED_RS(bZWriteEnabled, D3DRS_ZWRITEENABLE, obj->_unk_0xb1 >> 1 & 1);
                        for (i = 0; i < g->numFaces; i++) {
                            sMaterial *m = g->materials[g->faceFlags[i]];
                                if (m->_unk_0xa4 && m->_unk_0xa5 && v[1] * GEO_FACEPLANES(g)[i][1] + v[2] * GEO_FACEPLANES(g)[i][2] + v[0] * GEO_FACEPLANES(g)[i][0] > GEO_FACEPLANES(g)[i][3])
                                DrawFace(m, g, i);
                        }
                        for (i = 0; i < g->numFaces; i++) {
                            sMaterial *m = g->materials[g->faceFlags[i]];
                                if (m->_unk_0xa4 && v[1] * GEO_FACEPLANES(g)[i][1] + v[2] * GEO_FACEPLANES(g)[i][2] + v[0] * GEO_FACEPLANES(g)[i][0] <= GEO_FACEPLANES(g)[i][3])
                                DrawFace(m, g, i);
                        }
                    }
                    if (bPrimPending) {
                        FlushPrimitives();
                        bPrimPending = false;
                    }
                }
                bBlendFunc = blend;
            }
            obj->AfterRender(this, &tr, true);
        } else {
            obj->Render(this, &tr, false);
            obj->AfterRender(this, &tr, false);
        }
    }
children:
    bWorldIdentity = false;
    if (obj->child && (flags & 1) && !(obj->_unk_0xb1 & 1))
        LowRender(obj->child, 3);
    if (!(obj->_unk_0xae & 2) && nLights != firstLight) {
        nLights--;
        LIGHT_OFF(lights[nLights]);
    }
    if (flags & 2)
        for (sObject *o = obj->sibling; o; o = o->sibling)
            LowRender(o, 1);
    if (!--RenderDepth || (flags & 2))
        while (nLights > firstLight) {
            nLights--;
            LIGHT_OFF(lights[nLights]);
        }
}

// Draws one face with the batcher (LTCG: m in eax, g in ebx).
// FUNCTION: KERNEL 0x10013640
void DrawFace(sMaterial *m, sGeometry *g, int face)
{
    if (m != ActiveMaterial)
        ActivateMaterial(m, true);
    if (!bPrimPending) {
        BeginPrimitives(D3DPT_TRIANGLELIST);
        bPrimPending = true;
    }
    int *v = g->faceIndices[face];
    bool tc0 = m->textures[0] && GEO_TCINDEX(g)[0] && !TexGenCoords[0];
    bool tc1 = m->textures[1] && GEO_TCINDEX(g)[1] && !TexGenCoords[1];
    for (int k = 0; k < 3; k++) {
        if (GEO_DIFFUSE(g)) {
            unsigned char *c = GEO_DIFFUSE(g) + v[k] * 4;
            ((unsigned char *)&Vtx.diffuse)[0] = c[2];
            ((unsigned char *)&Vtx.diffuse)[1] = c[1];
            ((unsigned char *)&Vtx.diffuse)[2] = c[0];
            ((unsigned char *)&Vtx.diffuse)[3] = c[3];
        }
        if (bVertexNormals)
            VectorCopy(Vtx.normal, g->normals[v[k]]);
        if (tc0) {
            int t = GEO_TCINDEX(g)[0][face * 3 + k];
            Vtx.tex[0][0] = GEO_TEXCOORDS(g)[t][0];
            Vtx.tex[0][1] = GEO_TEXCOORDS(g)[t][1];
        }
        if (tc1) {
            int t = GEO_TCINDEX(g)[1][face * 3 + k];
            Vtx.tex[1][0] = GEO_TEXCOORDS(g)[t][0];
            Vtx.tex[1][1] = GEO_TEXCOORDS(g)[t][1];
        }
        VectorCopy(Vtx.pos, g->vertices[v[k]]);
        ((sPrimVertex *)PrimLock)[PrimCount + k] = Vtx;
    }
    PrimCount += 3;
    if (PrimBase + PrimCount >= 0x3ff6) {
        FlushPrimitives();
        BeginPrimitives(PrimType);
    }
}

// the next corner of a strip triangle, by the parity of the triangle and the previous corner

// puts vertex idx (face * 3 + corner) of g into the batcher
#define STRIP_VERTEX(idx) { \
    int v_ = ((int *)g->faceIndices)[idx]; \
    STRIP_VERTEX_V(idx, v_) \
}
#define STRIP_VERTEX_V(idx, v_) { \
    unsigned char *c_ = GEO_DIFFUSE(g); \
    if (c_) { \
        ((unsigned char *)&Vtx.diffuse)[0] = c_[v_ * 4 + 2]; \
        ((unsigned char *)&Vtx.diffuse)[1] = c_[v_ * 4 + 1]; \
        ((unsigned char *)&Vtx.diffuse)[2] = c_[v_ * 4]; \
        ((unsigned char *)&Vtx.diffuse)[3] = c_[v_ * 4 + 3]; \
    } \
    if (bVertexNormals) \
        VectorCopy(Vtx.normal, g->normals[v_]); \
    if (tc0) { \
        float *t_ = GEO_TEXCOORDS(g)[GEO_TCINDEX(g)[0][idx]]; \
        Vtx.tex[0][0] = t_[0]; \
        Vtx.tex[0][1] = t_[1]; \
    } \
    if (tc1) { \
        float *t_ = GEO_TEXCOORDS(g)[GEO_TCINDEX(g)[1][idx]]; \
        Vtx.tex[1][0] = t_[0]; \
        Vtx.tex[1][1] = t_[1]; \
    } \
    VectorCopy(Vtx.pos, g->vertices[v_]); \
    ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx; \
}

// Draws a geometry from its strip list (CreateStrips): per material a count of strips, each a
// count of {face, corner} entries; single faces go through DrawFace.
// FUNCTION: KERNEL 0x100139d0
void sCamera::RenderStripList(sObject *obj, Transform3D &tr)
{
    sGeometry *g = obj->geometry;
    if (!GEO_STRIPS(g))
        return;
    // the eye in the object's frame
    float v[3];
    v[2] = tr.m[2][2] * tr.t[2] + tr.m[1][2] * tr.t[1] + tr.m[0][2] * tr.t[0];
    v[0] = tr.m[2][0] * tr.t[2] + tr.m[1][0] * tr.t[1] + tr.m[0][0] * tr.t[0];
    v[1] = tr.m[2][1] * tr.t[2] + tr.m[1][1] * tr.t[1] + tr.m[0][1] * tr.t[0];
    FrameFaces += g->numFaces;
    unsigned char *s = GEO_STRIPS(g) + 1;
    CACHED_RS(nCullMode, D3DRS_CULLMODE, D3DCULL_NONE);
    for (int i = 0; i < GEO_STRIPS(g)[0]; i++) {
        sMaterial *m = g->materials[*s];
        int zwrite = m->_unk_0xa4 ? (obj->_unk_0xb1 >> 1 & 1) : 1;
        CACHED_RS(bZWriteEnabled, D3DRS_ZWRITEENABLE, (unsigned char)zwrite);
        int nStrips = *(unsigned short *)(s + 1);
        s += 3;
        if (m != ActiveMaterial)
            ActivateMaterial(m, false);
        bool tc0 = m->textures[0] && GEO_TCINDEX(g)[0] && !TexGenCoords[0];
        bool tc1 = m->textures[1] && GEO_TCINDEX(g)[1] && !TexGenCoords[1] && sTextureManager::NumTMU > 1;
        for (int j = 0; j < nStrips; j++) {
            int n = *s++;
            FrameVertices += n + 2;
            bool first = true;
            bool back = false;
            if (n == 1) {
                int face = *(unsigned short *)s;
                if (m->_unk_0xa5 || v[1] * GEO_FACEPLANES(g)[face][1] + v[2] * GEO_FACEPLANES(g)[face][2] +
                                    v[0] * GEO_FACEPLANES(g)[face][0] <= GEO_FACEPLANES(g)[face][3])
                    DrawFace(m, g, face);
                s += 3;
                continue;
            }
            if (PrimBase + n >= 0x3ff6)
                PrimBase = 0;
            for (int k = 0; k < n; k++) {
                int face = *(unsigned short *)s;
                int corner = s[2];
                if (!m->_unk_0xa5)
                    back = v[1] * GEO_FACEPLANES(g)[face][1] + v[2] * GEO_FACEPLANES(g)[face][2] +
                           v[0] * GEO_FACEPLANES(g)[face][0] > GEO_FACEPLANES(g)[face][3];
                s += 3;
                if (first) {
                    if (back)
                        continue;
                    // a new strip: the first two corners of the triangle
                    if (k)
                        corner = StripNext[(k & 1) + corner];
                    int v0 = ((int *)g->faceIndices)[face * 3 + corner];
                    BeginPrimitives(D3DPT_TRIANGLESTRIP);
                    STRIP_VERTEX_V(face * 3 + corner, v0);
                    corner = StripNext[(k & 1) + corner];
                    STRIP_VERTEX(face * 3 + corner);
                    corner = StripNext[(k & 1) + corner];
                    first = false;
                } else if (back) {
                    first = true;
                    FlushPrimitives();
                    continue;
                }
                STRIP_VERTEX(face * 3 + corner);
            }
            if (!first)
                FlushPrimitives();
        }
        if (bPrimPending) {
            FlushPrimitives();
            bPrimPending = false;
        }
    }
}

// FUNCTION: KERNEL 0x10014030
void sCamera::SetActive()
{
    D3DVIEWPORT9 vp;
    vp.X = viewportLeft;
    vp.Y = PresentParams.BackBufferHeight - viewportBottom;
    vp.Width = viewportRight - viewportLeft;
    vp.Height = viewportBottom - viewportTop;
    vp.MinZ = 0;
    vp.MaxZ = 1.0f;
    pD3DDevice->SetViewport(&vp);
    D3DMATRIX proj;
    proj._11 = *(float *)((char *)this + 0xf0);
    proj._12 = 0;
    proj._13 = 0;
    proj._14 = 0;
    proj._21 = 0;
    proj._22 = *(float *)((char *)this + 0xf4);
    proj._23 = 0;
    proj._24 = 0;
    proj._31 = _unk_0xd8;
    proj._32 = _unk_0xdc;
    proj._33 = *(float *)((char *)this + 0xf8);
    proj._34 = 1.0f;
    proj._41 = 0;
    proj._42 = 0;
    proj._43 = *(float *)((char *)this + 0xfc);
    proj._44 = 0;
    pD3DDevice->SetTransform(D3DTS_PROJECTION, &proj);
    if (activeCamera && activeCamera != this) {
        for (int i = 0; i < *(int *)((char *)activeCamera + 0x15c); i++) {
            sLight *l = ((sLight **)((char *)activeCamera + 0x10c))[i];
            if (l) {
                int s = l->slot;
                if (s != -1 && LightSlots[s].light == l && LightSlots[s].enabled) {
                    if (LightSlots[s].index < 8)
                        pD3DDevice->LightEnable(LightSlots[s].index, FALSE);
                    else
                        pD3DDevice->SetRenderState(D3DRS_AMBIENT, 0);
                    LightSlots[s].enabled = false;
                }
            }
        }
    }
    activeCamera = this;
    UpdateLights();
}

// FUNCTION: KERNEL 0x100141f0
void sCamera::SetZRange(float n, float f)
{
    float a = (f + 1.0f) * 0.5f;
    float b = (a * zFar - zNear * ((n + 1.0f) * 0.5f)) / (zFar - zNear);
    *(float *)((char *)this + 0xf8) = b;
    *(float *)((char *)this + 0xfc) = (a - b) * zFar;
}

// FUNCTION: KERNEL 0x10014250
void sCamera::ClearViewport(int flags, unsigned int color, float z, unsigned int stencil)
{
    if (flags) {
        unsigned int f = flags & 1;
        if (flags & 2)
            f |= 2;
        if (flags & 4)
            f |= 4;
        if (bZWriteEnabled != 1) {
            bZWriteEnabled = 1;
            pD3DDevice->SetRenderState(D3DRS_ZWRITEENABLE, 1);
        }
        pD3DDevice->Clear(0, 0, f, color << 24 | color >> 8, z, stencil);
    }
}

// FUNCTION: KERNEL 0x100142d0
void sCamera::ClearViewport(int flags, unsigned int color, unsigned int stencil)
{
    ClearViewport(flags, color, 1.0f, stencil);
}

// FUNCTION: KERNEL 0x100142f0
bool sCamera::ProjectToViewport(float *out, float (&p)[3])
{
    if (p[2] < zNear || p[2] > zFar)
        return false;
    float k = 1.0f;
    if (p[2] > 0)
        k = 1.0f / p[2];
    out[0] = k * p[0];
    out[1] = k * p[1];
    out[0] = (*(float *)((char *)this + 0xf0) * out[0] + _unk_0xd8 + 1.0f) * (float)(viewportRight - viewportLeft) * 0.5f;
    out[1] = (*(float *)((char *)this + 0xf4) * out[1] + _unk_0xdc + 1.0f) * (float)(viewportBottom - viewportTop) * 0.5f;
    return true;
}

// Fog: type 0 none, 1 linear (zmin..zmax), 2 exponential, 3 exponential squared (density).  The
// engine's colours are RGBA (0xRRGGBBAA); D3D wants ARGB, hence the byte rotation.  Each state is
// sent to the device only when it changes.
// FUNCTION: KERNEL 0x100143c0
void sCamera::SetFog(int type, unsigned int color, float zmin, float zmax, float density)
{
    static int FogModeMap[4] = { D3DFOG_NONE, D3DFOG_LINEAR, D3DFOG_EXP, D3DFOG_EXP2 };  // 0x10069460
    if (type != fogtype)
        pD3DDevice->SetRenderState(D3DRS_FOGENABLE, type != 0);
    if (type) {
        int mode = FogModeMap[type];
        if (FogMode != mode) {
            FogMode = mode;
            pD3DDevice->SetRenderState((D3DRENDERSTATETYPE)FogModeState, mode);
        }
        if (fogDensity != density) {
            pD3DDevice->SetRenderState(D3DRS_FOGDENSITY, *(DWORD *)&density);
            fogDensity = density;
        }
        if (fogZmin != zmin) {
            pD3DDevice->SetRenderState(D3DRS_FOGSTART, *(DWORD *)&zmin);
            fogZmin = zmin;
        }
        if (fogZmax != zmax) {
            pD3DDevice->SetRenderState(D3DRS_FOGEND, *(DWORD *)&zmax);
            fogZmax = zmax;
        }
        if (fogcolor != color) {
            pD3DDevice->SetRenderState(D3DRS_FOGCOLOR, color << 24 | color >> 8);
            fogcolor = color;
        }
    }
    fogtype = type;
}

// FUNCTION: KERNEL 0x10014500
void sCamera::EnableRangeFog(bool on)
{
    if (bRangeFog != (unsigned char)on) {
        bRangeFog = on;
        pD3DDevice->SetRenderState(D3DRS_RANGEFOGENABLE, on);
    }
}

// FUNCTION: KERNEL 0x10014530
void sCamera::EnableSpecular(bool on, float)
{
    bSpecularEnabled = on;
    SetRS(D3DRS_SPECULARENABLE, on);
}





// FUNCTION: KERNEL 0x10014550
void sCamera::BeginDB(sMaterial *m)
{
    if (!bWorldIdentity)
        pD3DDevice->SetTransform(D3DTS_WORLD, &Identity);
    if (m != ActiveMaterial)
        ActivateMaterial(m, false);
    if (bLighting) {
        bLighting = 0;
        pD3DDevice->SetRenderState(D3DRS_LIGHTING, 0);
    }
    if (bColorVertex) {
        bColorVertex = 0;
        pD3DDevice->SetRenderState(D3DRS_COLORVERTEX, 0);
        if (!bColorVertex)
            Vtx.diffuse = 0xff;
    }
    if (nCullMode != D3DCULL_NONE) {
        nCullMode = D3DCULL_NONE;
        pD3DDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    }
    cPendingFlush = -cPendingFlush;
    if (!bNoFlush)
        BeginPrimitives(D3DPT_TRIANGLELIST);   // always a list: the original passes 4, not cPendingFlush
}

// FUNCTION: KERNEL 0x10014630
void sCamera::BeginDrawPrimitive(sMaterial *m, int type, bool noflush)
{
    *(sMaterial **)((char *)this + 0x1d0) = m;
    cPendingFlush = -(signed char)type;
    bNoFlush = noflush;
    nActiveStages = 0;
    for (int i = 0; i < sTextureManager::NumTMU; i++)
        if (m->textures[i])
            nActiveStages = (signed char)(i + 1);
}

// FUNCTION: KERNEL 0x10014690
void sCamera::EndDrawPrimitive()
{
    if (cPendingFlush > 0 && !bNoFlush)
        FlushPrimitives();
    cPendingFlush = 0;
}

// FUNCTION: KERNEL 0x10015350
void sCamera::EnableDepthTest(bool on)
{
    if ((unsigned char)on != bDepthTest) {
        bDepthTest = on;
        pD3DDevice->SetRenderState(D3DRS_ZENABLE, on ? D3DZB_TRUE : D3DZB_FALSE);
    }
}

// FUNCTION: KERNEL 0x10015380
void sCamera::SetDepthBufferFunction(Func f)
{
    int d = FuncMap[f];
    if (CurZFunc != d) {
        CurZFunc = d;
        pD3DDevice->SetRenderState(D3DRS_ZFUNC, d);
    }
}

// FUNCTION: KERNEL 0x100153b0
void sCamera::SetBlendFunction(BlendFunc src, BlendFunc dst)
{
    static int BlendMap[16] = { 0, 1, 2, 3, 4, 9, 10, 5, 6, 7, 8, 11, 14, 15, 14, 15 };   // 0x10069420
    int d = src ? BlendMap[src] : D3DBLEND_SRCALPHA;
    if (d != CurSrcBlend) {
        CurSrcBlend = d;
        pD3DDevice->SetRenderState(D3DRS_SRCBLEND, d);
    }
    d = dst ? BlendMap[dst] : D3DBLEND_INVSRCALPHA;
    if (d != CurDstBlend) {
        CurDstBlend = d;
        pD3DDevice->SetRenderState(D3DRS_DESTBLEND, d);
    }
    bBlendFunc = src && dst;
    unsigned char blend = ((ActiveMaterial && ActiveMaterial->_unk_0xa4) || bBlendFunc) ? 1 : 0;
    if (blend != bAlphaBlend) {
        bAlphaBlend = blend;
        pD3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
    }
}

// FUNCTION: KERNEL 0x10015480
void sCamera::SetBlendEquation(BlendEquation e)
{
    static int BlendOpMap[6] = { 1, 2, 3, 4, 5, 0 };              // 0x10069408 BlendEquation -> D3DBLENDOP
    int d = BlendOpMap[e];
    if (d != CurBlendOp) {
        CurBlendOp = d;
        pD3DDevice->SetRenderState(D3DRS_BLENDOP, d);
    }
}

// FUNCTION: KERNEL 0x100154b0
void sCamera::SetBlendConstantColor(Quat &c)
{
    unsigned int col = QuatToColor(c);
    pD3DDevice->SetRenderState(D3DRS_BLENDFACTOR, col << 24 | col >> 8);
}

// FUNCTION: KERNEL 0x100154e0
void sCamera::SetRenderMode(RenderMode m)
{
    static int FillModeMap[3] = { D3DFILL_SOLID, D3DFILL_WIREFRAME, D3DFILL_POINT };   // 0x100693fc
    int d = FillModeMap[m];
    if (CurFillMode != d) {
        CurFillMode = d;
        pD3DDevice->SetRenderState(D3DRS_FILLMODE, d);
    }
}

// FUNCTION: KERNEL 0x10015510
void sCamera::EnableStencil(bool on)
{
    bStencil = on;
    pD3DDevice->SetRenderState(D3DRS_STENCILENABLE, on);
}

// FUNCTION: KERNEL 0x10015530
void sCamera::SetStencilMask(unsigned int mask)
{
    dwStencilMask = mask;
    SetRS(D3DRS_STENCILWRITEMASK, mask);
}

// FUNCTION: KERNEL 0x10015550
void sCamera::SetStencilFunc(Func f, unsigned int ref, unsigned int mask)
{
    if (!f)
        f = (Func)7;
    StencilFunc = f;
    pD3DDevice->SetRenderState(D3DRS_STENCILFUNC, FuncMap[f]);
    StencilRef = ref;
    pD3DDevice->SetRenderState(D3DRS_STENCILREF, ref);
    StencilMaskR = mask;
    pD3DDevice->SetRenderState(D3DRS_STENCILMASK, mask);
}

// FUNCTION: KERNEL 0x100155c0
void sCamera::SetStencilOp(StencilOp fail, StencilOp zfail, StencilOp pass)
{
    static const int StencilOpMap[6] = { 1, 2, 3, 4, 5, 6 };      // 0x10056308
    StencilFail = fail;
    pD3DDevice->SetRenderState(D3DRS_STENCILFAIL, StencilOpMap[fail]);
    StencilZFail = zfail;
    pD3DDevice->SetRenderState(D3DRS_STENCILZFAIL, StencilOpMap[zfail]);
    StencilPass = pass;
    pD3DDevice->SetRenderState(D3DRS_STENCILPASS, StencilOpMap[pass]);
}

// FITTED (layout): these lines stand where the decomp had a static FastFtoi copy (now one
// header inline in KernelImpl.h); they keep the file's later __LINE__ values.
//
//
//
//

// FUNCTION: KERNEL 0x10015630
void sCamera::SetAlphaFunc(Func f, float ref)
{
    if (!f) {
        f = (Func)6;
        ref = 0.05f;
    }
    int d = FuncMap[f];
    if (d != CurAlphaFunc) {
        CurAlphaFunc = d;
        pD3DDevice->SetRenderState(D3DRS_ALPHAFUNC, d);
    }
    if (FastFtoi(ref * 255.0f) != CurAlphaRef) {
        CurAlphaRef = FastFtoi(ref * 255.0f);
        pD3DDevice->SetRenderState(D3DRS_ALPHAREF, CurAlphaRef);
    }
}

// FUNCTION: KERNEL 0x100156c0
void sCamera::SetLineStyle(float, int, bool stipple)
{
    bLineStipple = stipple;
}

// FUNCTION: KERNEL 0x10015960
void sCamera::SetDepthBufferBias(float bias, float slope)
{
    pD3DDevice->SetRenderState(D3DRS_DEPTHBIAS, *(DWORD *)&bias);
    pD3DDevice->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, *(DWORD *)&slope);
}

// ---------------------------------------------------------------------------
// sCamera: immediate primitives (the batcher's vertex template, FVF 0x452)
// ---------------------------------------------------------------------------

#define LineX LinePos[0]
#define LineY LinePos[1]
#define LineZ LinePos[2]

static sMaterial LineMaterial(0xfffffffe, 0, 0, 0, 0, 0, 0, 0);   // 0x10077ad0

#define CAMF(type, off)     (*(type *)((char *)this + (off)))
#define CAM_MATERIAL        CAMF(sMaterial *, 0x1d0)

// A textured (or plain) rectangle in screen coordinates: two triangles of the batcher.
// FUNCTION: KERNEL 0x100146b0
void sCamera::DrawBitmap(float x, float y, float w, float h, float z, float r, float g, float b, float a,
                         float u, float v, float du, float dv)
{
    sMaterial *m = CAM_MATERIAL;
    if (!m || (!m->textures[0] && (w == -1.0f || h == -1.0f)))
        return;
    if (abs(cPendingFlush) != 4 || bNoFlush)
        return;
    if (!sortmode && z != -1.0f && m->_unk_0xa4) {
        SortObject(0, z, m, x, y, w, h, r, g, b, a, u, v, du, dv);
        return;
    }
    if (cPendingFlush < 0)
        BeginDB(m);
    sTexture *t = CAM_MATERIAL->textures[0];
    if (t) {
        if (w <= 0)
            w = (float)t->width * du;
        if (h <= 0)
            h = (float)t->height * dv;
    }
    if (zNear * 1.0015f > z)
        z = zNear * 1.0015f;
    float sx = z * _unk_0xe4;
    float sy = z * CAMF(float, 0xe8);
    Quat c;
    c.x = r;
    c.y = g;
    c.z = b;
    float px = x - 1.0f + x;
    y = y + y + 1.0f;
    float rc[4];          // x0, y0, x1, y1 of the quad
    rc[0] = (px * CAMF(float, 0x100) - 1.0f - _unk_0xd8) * sx;
    rc[1] = (y * CAMF(float, 0x104) - 1.0f - _unk_0xdc) * sy;
    rc[2] = ((w + w + px) * CAMF(float, 0x100) - 1.0f - _unk_0xd8) * sx;
    rc[3] = ((y - (h + h)) * CAMF(float, 0x104) - 1.0f - _unk_0xdc) * sy;
    c.w = a * CAM_MATERIAL->colorQ.w;
    if (!CAM_MATERIAL->textures[0]) {
        c.x = r * CAM_MATERIAL->colorQ.x;
        c.y = g * CAM_MATERIAL->colorQ.y;
        c.z = b * CAM_MATERIAL->colorQ.z;
    }
    unsigned int col = QuatToColor(c);
    Vtx.diffuse = col << 24 | col >> 8;
#define BITMAP_VERTEX(k, px_, py_, tu, tv) \
    Vtx.tex[0][0] = Vtx.tex[1][0] = tu; \
    Vtx.tex[0][1] = Vtx.tex[1][1] = tv; \
    Vtx.pos[0] = px_; \
    Vtx.pos[1] = py_; \
    Vtx.pos[2] = z; \
    ((sPrimVertex *)PrimLock)[PrimCount + k] = Vtx;
    Vtx.tex[0][0] = Vtx.tex[1][0] = u;
    Vtx.tex[0][1] = Vtx.tex[1][1] = v;
    Vtx.pos[0] = rc[0];
    Vtx.pos[1] = rc[1];
    Vtx.pos[2] = z;
    sPrimVertex first = Vtx;
    ((sPrimVertex *)PrimLock)[PrimCount] = first;
    BITMAP_VERTEX(1, rc[0], rc[3], u, v + dv);
    BITMAP_VERTEX(2, rc[2], rc[3], u + du, v + dv);
    ((sPrimVertex *)PrimLock)[PrimCount + 3] = first;
    ((sPrimVertex *)PrimLock)[PrimCount + 4] = Vtx;
    BITMAP_VERTEX(5, rc[2], rc[1], u + du, v);
    PrimCount += 6;
    FrameFaces += 2;
    FrameVertices += 6;
    if (PrimBase + PrimCount >= 0x3ff6) {
        FlushPrimitives();
        BeginPrimitives(PrimType);
    }
}

// FUNCTION: KERNEL 0x10014b90
void sCamera::DrawPrimitive(sPoint **pts, bool screen)
{
    if (cPendingFlush < 0)
        BeginDB(CAM_MATERIAL);
    int n = 0;
    if (bNoFlush) {
        if (pts[0]) {
            while (pts[++n])
                ;
            if (n > 0x3ff6)
                return;
        }
        if (PrimBase + n >= 0x3ff6)
            PrimBase = 0;
        BeginPrimitives(D3DPT_TRIANGLESTRIP);
        FrameVertices += n;
    } else {
        n = cPendingFlush;
        FrameVertices += n * 3 - 6;
    }
    FrameFaces += n - 2;
    sPrimVertex first;
    for (int i = 0; i < n; i++) {
        unsigned int col = QuatToColor(*(Quat *)&pts[i]->r);
        Vtx.diffuse = col << 24 | col >> 8;
        for (int k = 0; k < nActiveStages; k++) {
            ((sUV *)Vtx.tex)[k] = ((sUV *)&pts[i]->u)[k];
        }
        if (screen) {
            float z = zNear * 1.0015f;
            if (!(z > pts[i]->z))
                z = pts[i]->z;
            float t = (pts[i]->y + 0.5f) * CAMF(float, 0x104);
            float y = ((t + t - 1.0f) - _unk_0xdc) * CAMF(float, 0xe8) * z;
            t = (pts[i]->x - 0.5f) * CAMF(float, 0x100);
            Vtx.pos[0] = ((t + t - 1.0f) - _unk_0xd8) * _unk_0xe4 * z;
            Vtx.pos[1] = y;
            Vtx.pos[2] = z;
        } else {
            sPoint *p = pts[i];
            Vtx.pos[0] = p->x;
            Vtx.pos[1] = p->y;
            Vtx.pos[2] = p->z;
        }
        ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx;
        if (cPendingFlush == 4 && !bNoFlush) {
            if (i == 0)
                first = Vtx;
            else if (i == 2) {
                ((sPrimVertex *)PrimLock)[PrimCount++] = first;
                ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx;
            }
        }
    }
    if (bNoFlush) {
        FlushPrimitives();
        return;
    }
    if (PrimCount + PrimBase >= 0x3ff6) {
        FlushPrimitives();
        BeginPrimitives(PrimType);
    }
}

// FUNCTION: KERNEL 0x10014e40
void sCamera::BeginLines(bool strip)
{
    if (bLighting) {
        bLighting = 0;
        pD3DDevice->SetRenderState(D3DRS_LIGHTING, 0);
    }
    if (bColorVertex) {
        bColorVertex = 0;
        pD3DDevice->SetRenderState(D3DRS_COLORVERTEX, 0);
        if (!bColorVertex)
            Vtx.diffuse = 0xff;
    }
    if (ActiveMaterial != &LineMaterial)
        ActivateMaterial(&LineMaterial, true);
    if (!bWorldIdentity)
        pD3DDevice->SetTransform(D3DTS_WORLD, &Identity);
    if (!strip) {
        BeginPrimitives(D3DPT_LINELIST);
        Vtx.diffuse = LineColor;
    }
    bNoFlush = strip;
    bLineStrip = 0;
    if (bLineStipple)
        pD3DDevice->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, 1);
}

// FUNCTION: KERNEL 0x10014f30
void sCamera::EndLines()
{
    if (!bNoFlush || bLineStrip)
        FlushPrimitives();
    LineColor = Vtx.diffuse;
    if (bLineStipple)
        pD3DDevice->SetRenderState(D3DRS_ANTIALIASEDLINEENABLE, 0);
}

// FUNCTION: KERNEL 0x10014f70
void sCamera::MoveTo2D(float x, float y, unsigned int color)
{
    if (bNoFlush) {
        if (bLineStrip)
            FlushPrimitives();
        bLineStrip = 1;
        BeginPrimitives(D3DPT_LINESTRIP);
        LineTo2D(x, y, color);
        return;
    }
    LineX = x;
    LineY = y;
    if (color)
        Vtx.diffuse = color << 24 | color >> 8;
}

// FUNCTION: KERNEL 0x10014ff0
void sCamera::MoveTo3D(float (&p)[3], unsigned int color)
{
    if (bNoFlush) {
        if (bLineStrip)
            FlushPrimitives();
        bLineStrip = 1;
        BeginPrimitives(D3DPT_LINESTRIP);
        LineTo3D(p, color);
        return;
    }
    LineX = p[0];
    LineY = p[1];
    LineZ = p[2];
    if (color)
        Vtx.diffuse = color << 24 | color >> 8;
}

// FUNCTION: KERNEL 0x10015070
void sCamera::LineTo2D(float x, float y, unsigned int color)
{
    float z = zNear * 1.0015f;
    if (!bNoFlush) {
        float py = (((LineY + 1.0f + LineY + 1.0f) * CAMF(float, 0x104) - 1.0f) - _unk_0xdc) * CAMF(float, 0xe8) * z;
        Vtx.pos[0] = (((LineX + LineX) * CAMF(float, 0x100) - 1.0f) - _unk_0xd8) * _unk_0xe4 * z;
        Vtx.pos[1] = py;
        Vtx.pos[2] = z;
        ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx;
        MoveTo2D(x, y, color);
        FrameVertices++;
    }
    if (color)
        Vtx.diffuse = color << 24 | color >> 8;
    float py = (((y + 1.0f + y + 1.0f) * CAMF(float, 0x104) - 1.0f) - _unk_0xdc) * CAMF(float, 0xe8) * z;
    Vtx.pos[0] = (((x + x) * CAMF(float, 0x100) - 1.0f) - _unk_0xd8) * _unk_0xe4 * z;
    Vtx.pos[1] = py;
    Vtx.pos[2] = z;
    ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx;
    FrameVertices++;
    if (PrimBase + PrimCount >= 0x3ff6 && PrimCount > 1) {
        FlushPrimitives();
        BeginPrimitives(PrimType);
        if (bNoFlush)
            ((sPrimVertex *)PrimLock)[PrimCount++] = Vtx;
    }
}

// FUNCTION: KERNEL 0x10015230
void sCamera::LineTo3D(float (&p)[3], unsigned int color)
{
    if (!bNoFlush) {
        Vtx.pos[0] = LineX;
        Vtx.pos[2] = LineZ;
        Vtx.pos[1] = LineY;
        ((sPrimVertex *)PrimLock)[PrimCount] = Vtx;
        PrimCount++;
        MoveTo3D(p, color);
        FrameVertices++;
    }
    if (color)
        Vtx.diffuse = color << 24 | color >> 8;
    Vtx.pos[0] = p[0];
    Vtx.pos[1] = p[1];
    Vtx.pos[2] = p[2];
    ((sPrimVertex *)PrimLock)[PrimCount] = Vtx;
    PrimCount++;
    FrameVertices++;
    if (PrimBase + PrimCount >= 0x3ff6 && PrimCount > 1) {
        FlushPrimitives();
        BeginPrimitives(PrimType);
        if (bNoFlush) {
            ((sPrimVertex *)PrimLock)[PrimCount] = Vtx;
            PrimCount++;
        }
    }
}

// Render-to-texture state






// Renders into the render-target texture t (level, cube face) with the viewport x, y, w, h.
// FUNCTION: KERNEL 0x100156d0
void sCamera::SetRenderTarget(sTexture *t, int level, int face, float x, float y, float w, float h, float aspect)
{
    STAB_RET(!t || !t->data) if (pRenderTargetSurface)     // K-SetRenderTarget: a NULL texture slot
        return;
    for (int i = 0; i < sTextureManager::NumTMU; i++)
        if (TextureStages[i].tex == ((sTexData *)t->data)->tex && TEX_ACTIVE(i) && TEX_ENABLED)
            Tex.MakeActive(0, i);
    if (STAB_SEL(t && TEX_KIND(t) == 6 && ((sTexData *)t->data)->tex, t && TEX_KIND(t) == 6)) {     // K-SetRenderTarget: a target whose creation failed (KRN-07)
        pD3DDevice->GetRenderTarget(0, &SavedTarget);
        pD3DDevice->GetDepthStencilSurface(&SavedDepth);
        sTexData *d = (sTexData *)t->data;
        if (t->type == 2)
            ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)face, level, &pRenderTargetSurface);
        else
            ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(level, &pRenderTargetSurface);
        pD3DDevice->SetRenderTarget(0, pRenderTargetSurface);
        pD3DDevice->SetDepthStencilSurface(d->depthSurf);
        SavedWidth = PresentParams.BackBufferWidth;
        SavedHeight = PresentParams.BackBufferHeight;
        PresentParams.BackBufferWidth = t->width;
        PresentParams.BackBufferHeight = t->height;
        SavedParams[0] = CAMF(float, 0xb4);
        SavedParams[1] = CAMF(float, 0xb8);
        SavedParams[2] = CAMF(float, 0xbc);
        SavedParams[3] = CAMF(float, 0xc0);
        SavedParams[4] = CAMF(float, 0xec);
        SetParameters(x, y, w, h, zFar, zNear, _unk_0xe4, aspect, _unk_0xd8, _unk_0xdc);
        SavedCamera = activeCamera;
        SetActive();
    }
}

// FUNCTION: KERNEL 0x10015880
void sCamera::ReleaseRenderTarget()
{
    if (pRenderTargetSurface) {
        pD3DDevice->SetRenderTarget(0, SavedTarget);
        pD3DDevice->SetDepthStencilSurface(SavedDepth);
        pRenderTargetSurface->Release();
        SavedTarget->Release();
        SavedDepth->Release();
        PresentParams.BackBufferHeight = SavedHeight;
        PresentParams.BackBufferWidth = SavedWidth;
        SetParameters(SavedParams[0], SavedParams[1], SavedParams[2], SavedParams[3], zFar, zNear, _unk_0xe4,
                      SavedParams[4], _unk_0xd8, _unk_0xdc);
        if (SavedCamera)
            SavedCamera->SetActive();
        pRenderTargetSurface = 0;
    }
}

// ---------------------------------------------------------------------------
// Data of this half
// ---------------------------------------------------------------------------
// vertex-cache optimiser (16-entry FIFO model)
struct sCacheVertex                         // 0x22 bytes
{
    unsigned char  count;                   // faces still using the vertex
    unsigned char  inCache;
    unsigned short face[16];

    sCacheVertex() { count = 0; inCache = 0; }
};
struct sTri { unsigned short v[3]; };

// (sVertexProgram::Load's message, VSErrorText, is a function-local static: .data 0x100693f8)


// ---------------------------------------------------------------------------
// FUNCTION: KERNEL 0x100159a0
// Emit one triangle: push its vertices through the cache model, drop it from their face lists.
void AddFace(unsigned short *indices, unsigned int face, int *remaining, int base)
{
    int pos = CachePos;
    unsigned short *tri = &indices[face * 3];
    unsigned short *p = tri;
    for (int k = 3; k; k--, p++) {
        int v = *p - base;
        if (!CacheVerts[v].inCache) {
            if (Cache[pos] != -1)
                CacheVerts[Cache[pos]].inCache = 0;
            Cache[pos] = v;
            pos++;
            CacheVerts[v].inCache = 1;
            if (pos >= 16)
                pos = 0;
        }
        for (int j = 0; j < CacheVerts[v].count; j++) {
            if (CacheVerts[v].face[j] == face) {
                CacheVerts[v].count--;
                CacheVerts[v].face[j] = CacheVerts[v].face[CacheVerts[v].count];
                j--;
            }
        }
    }
    FaceDone[face] = 1;
    *OutTri++ = *(sTri *)tri;
    (*remaining)--;
    CachePos = pos;
    CacheMisses = 0;
}

// FUNCTION: KERNEL 0x10015ac0
// Reorder a triangle list for the post-transform vertex cache (LTCG: nVerts in eax).
void OptimizeIndices(int nVerts, unsigned short *indices, int count, int base)
{
    int nFaces = count / 3;
    int remaining = nFaces;
    OutBuf = new(__FILE__, __LINE__) unsigned short[count];
    OutTri = (sTri *)OutBuf;
    CacheVerts = new(__FILE__, __LINE__) sCacheVertex[nVerts];
    FaceDone = new(__FILE__, __LINE__) unsigned char[nFaces];
    CacheMisses = 16;
    CachePos = 0;
    ScanPos = -1;
    for (int i = 0; i < count; i++) {
        if (CacheVerts[indices[i] - base].count < 16) {
            CacheVerts[indices[i] - base].face[CacheVerts[indices[i] - base].count] = i / 3;
            CacheVerts[indices[i] - base].count++;
        }
    }
    memset(Cache, -1, sizeof(Cache));
    memset(FaceDone, 0, nFaces);
    while (remaining) {
        if (CacheMisses == 16) {
            ScanPos = CachePos;
            int j;
            for (j = 0; j < nFaces && FaceDone[j]; j++)
                ;
            AddFace(indices, j, &remaining, base);
        }
        if (Cache[ScanPos] != -1)
            while (CacheVerts[Cache[ScanPos]].count)
                AddFace(indices, CacheVerts[Cache[ScanPos]].face[0], &remaining, base);
        CacheMisses++;
        if (++ScanPos >= 16)
            ScanPos = 0;
    }
    memcpy(indices, OutBuf, count * 2);
    delete[] FaceDone;
    delete[] CacheVerts;
    delete[] OutBuf;
}

// FUNCTION: KERNEL 0x10015e50
void sGeometry::CreateDrawList(bool dynamic, bool withNormals, bool c, bool optimize)
{
    unsigned short hashTab[0x400][8];
    unsigned char hashCount[0x400];
    unsigned char vtx[0x80];

    if (source && !GEO_DRAWLIST(source))
        source->CreateDrawList(dynamic, withNormals, c, optimize);
    if (source) {
        GEO_DRAWLIST(this) = GEO_DRAWLIST(source);
        return;
    }
    if (!numVertices)
        return;
    DeleteDrawList();

    int i, n = 0, prev = -1;
    for (i = 0; i < numFaces; i++)
        if (prev != faceFlags[i]) {
            prev = faceFlags[i];
            n++;
        }
    // K-CreateDrawList16: with the fixes on, a geometry of more than 65536 (de-duplicated) vertices no longer
    // wraps its 16-bit indices.  The indices are collected as ints in the original's pass (one batch per run of a
    // material, the original's "Geometry too big." at 0xffff vertices); only when that pass ends above 65536
    // vertices (where the original wraps) it is redone with a batch split (same material) before a batch could
    // hold more than 65536 vertices, and the indices are written relative to each batch's startVertex (DrawBatch
    // passes that as the BaseVertexIndex); otherwise they are written as before (absolute).  The dedupe table holds ints with the original's quirk at index 0xffff (that vertex is
    // not shared, the table's empty marker), and OptimizeIndices runs on each batch after the loop instead of at
    // the next batch (it reads only its own batch), so a geometry that fits 16 bits gets the same draw list.
    const bool stab = StabOn() != 0;
    int nEntries = stab ? n + numFaces * 3 / 65533 + 1 : n;
    sDrawListHeader *hdr = (sDrawListHeader *)new(__FILE__, __LINE__) char[nEntries * 5 + 1];
    hdr->count = 0;
    int *idx32 = 0;
    int (*hash32)[8] = 0;
    sDrawBatch **blist = 0;
    int nb = 0;
    if (stab) {
        idx32 = new(__FILE__, __LINE__) int[numFaces * 3];
        hash32 = (int (*)[8])new(__FILE__, __LINE__) int[0x400 * 8];
        blist = new(__FILE__, __LINE__) sDrawBatch *[nEntries];
    }
    sDrawList *dl = new(__FILE__, __LINE__) sDrawList(&DrawLists);
    dl->stride = 12;
    dl->fvf = D3DFVF_XYZ;
    if (withNormals) {
        dl->fvf = D3DFVF_XYZ | D3DFVF_NORMAL;
        dl->stride = 24;
    }
    if (GEO_DIFFUSE(this)) {
        dl->fvf |= D3DFVF_DIFFUSE;
        dl->stride += 4;
    }
    if (GEO_SPECULAR(this)) {
        dl->fvf |= D3DFVF_SPECULAR;
        dl->stride += 4;
    }
    int last;
    for (last = sTextureManager::NumTMU - 1; last >= 0 && !GEO_TCINDEX(this)[last]; last--)
        ;
    if (dynamic && last > 1)
        last = 1;
    if (last >= 0) {
        dl->fvf |= FVFTexCount[last];
        dl->stride += GEO_TCDIM(this) * (last + 1) * 4;
        for (int s = 0; s <= last; s++)
            dl->fvf |= FVFTexFormat[GEO_TCDIM(this) - 2] << (s * 2 + 16);
    }
    unsigned char *vbuf = new(__FILE__, __LINE__) unsigned char[numFaces * dl->stride * 3];
    unsigned short *indices = new(__FILE__, __LINE__) unsigned short[numFaces * 3];
    bool *used = 0;
    if (dynamic) {
        used = new(__FILE__, __LINE__) bool[numFaces * 3];
        if (used)
            memset(used, 0, numFaces * 3);
    }

    int nv = 0;
    int mat = -1;
    sDrawBatch *batch;
    bool splitPass = false;     // K-CreateDrawList16: the second pass, only for a geometry above 65536 vertices
restart:
    for (i = 0; i < numFaces; i++) {
        // K-CreateDrawList16: a face adds at most 3 vertices; split before a batch passes 65536
        bool split = splitPass && mat == faceFlags[i] && nv - batch->startVertex > 0x10000 - 3 && nb < nEntries;
        if (mat != faceFlags[i] || split) {
            if (nv) {
                batch->numVertices = nv - batch->startVertex;
                if (!stab && optimize)     // (with the fixes on: after the loop, GE-21 there)
                    OptimizeIndices(nv - batch->startVertex, indices + batch->startIndex,
                                    i * 3 - batch->startIndex, batch->startVertex);
            }
            sDrawBatch *b = (sDrawBatch *)new(__FILE__, __LINE__) char[sizeof(sDrawBatch)];
            b->dl = dl;
            dl->refcount++;
            b->firstIndex = i * 3;
            b->startIndex = i * 3;
            b->totalPrims = 0;
            b->primCount = 0;
            b->startVertex = nv;
            mat = faceFlags[i];
            hdr->e[hdr->count].material = (unsigned char)mat;
            hdr->e[hdr->count].batch = b;
            hdr->count++;
            if (stab) {
                blist[nb++] = b;
                memset(hash32, 0xff, 0x400 * 8 * sizeof(int));
            } else
            memset(hashTab, 0xff, sizeof(hashTab));
            batch = b;
            memset(hashCount, 0, sizeof(hashCount));
        }
        batch->primCount++;
        batch->totalPrims++;
        for (int k = 0; k < 3; k++) {
            int v = faceIndices[i][k];
            unsigned char *p = vtx;
            VectorCopy(*(float (*)[3])p, vertices[v]);
            p += 12;
            if (withNormals) {
                VectorCopy(*(float (*)[3])p, normals[v]);
                p += 12;
            }
            if (GEO_DIFFUSE(this)) {
                unsigned char *c = GEO_DIFFUSE(this) + v * 4;
                p[0] = c[2];
                p[1] = c[1];
                p[2] = c[0];
                p[3] = c[3];
                p += 4;
            }
            if (GEO_SPECULAR(this)) {
                unsigned char *c = GEO_SPECULAR(this) + v * 4;
                p[0] = c[2];
                p[1] = c[1];
                p[2] = c[0];
                p[3] = c[3];
                p += 4;
            }
            int tcsize = GEO_TCDIM(this) * 4;
            for (int s = 0; s <= last; s++) {
                if (GEO_TCINDEX(this)[s])
                    memcpy(p, (char *)texCoords + GEO_TCINDEX(this)[s][i * 3 + k] * 8, tcsize);
                else
                    memset(p, 0, tcsize);
                p += tcsize;
            }

            int idx = nv;
            int h = 0;
            for (int j = 0; j < dl->stride; j++)
                h += vtx[j];
            h &= 0x3ff;
            for (int e = 0; e < 8; e++) {
                if (stab) {
                    if (hash32[h][e] == -1)
                        break;
                    if (!memcmp(vtx, vbuf + hash32[h][e] * dl->stride, dl->stride)) {
                        idx = hash32[h][e];
                        break;
                    }
                    continue;
                }
                if (hashTab[h][e] == 0xffff)
                    break;
                if (!memcmp(vtx, vbuf + hashTab[h][e] * dl->stride, dl->stride)) {
                    idx = hashTab[h][e];
                    break;
                }
            }
            if (stab)
                idx32[i * 3 + k] = idx;
            else
            indices[i * 3 + k] = (unsigned short)idx;
            if (idx == nv) {
                memcpy(vbuf + nv * dl->stride, vtx, dl->stride);
                nv++;
                if (!splitPass && nv == 0xffff && WriteMessage)     // (with the fixes on: in the first pass, as the original)
                    WriteMessage("Fatal Error: Geometry too big.");
                unsigned char slot = hashCount[h];
                hashCount[h] = (slot + 1) & 7;
                if (stab)
                    hash32[h][slot] = idx == 0xffff ? -1 : idx;     // the original's 0xffff entry reads as empty
                else
                hashTab[h][slot] = (unsigned short)idx;
                if (dynamic)
                    used[i * 3 + k] = true;
            }
        }
    }
    if (stab && !splitPass && nv > 0x10000) {     // K-CreateDrawList16: the original would wrap: redo with batch splits
        for (int bi = 0; bi < nb; bi++) {
            delete[] (char *)blist[bi];
            dl->refcount--;
        }
        hdr->count = 0;
        nb = 0;
        nv = 0;
        mat = -1;
        if (used)
            memset(used, 0, numFaces * 3);
        splitPass = true;
        goto restart;
    }
    batch->numVertices = nv - batch->startVertex;
    if (!stab && optimize)
        OptimizeIndices(nv - batch->startVertex, indices + batch->startIndex,
                        i * 3 - batch->startIndex, batch->startVertex);
    if (stab) {     // K-CreateDrawList16: the 16-bit indices, absolute or batch-relative; OptimizeIndices (GE-21)
        dl->rebased = nv > 0x10000;
        for (int bi = 0; bi < nb; bi++) {
            sDrawBatch *bt = blist[bi];
            int first = bt->startIndex, end = bi + 1 < nb ? blist[bi + 1]->startIndex : numFaces * 3;
            int base = dl->rebased ? bt->startVertex : 0;
            for (int j = first; j < end; j++)
                indices[j] = (unsigned short)(idx32[j] - base);
            if (optimize && (end - first) / 3 <= 65536)     // GE-21: face numbers i / 3 < 65536 fit OptimizeIndices' 16 bits
                OptimizeIndices(bt->numVertices, indices + first, end - first, dl->rebased ? 0 : bt->startVertex);
        }
        if (dl->rebased && WriteMessage)
            WriteMessage("Geometry above 65536 vertices: drawn with per-batch base vertices.");
        delete[] blist;
        delete[] (int *)hash32;
        delete[] idx32;
    }

    dl->usage = (VertexProcessing == D3DCREATE_MIXED_VERTEXPROCESSING && (_unk_0xa5 & 0x10))
                ? D3DUSAGE_SOFTWAREPROCESSING : 0;
    if (dynamic) {
        dl->usage |= D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY;
        pD3DDevice->CreateVertexBuffer(dl->stride * nv, dl->usage, dl->fvf, D3DPOOL_DEFAULT, &dl->vb, 0);
        dl->remap = new(__FILE__, __LINE__) int[nv];
        int r = 0;
        for (i = 0; i < numFaces; i++) {
            if (used[i * 3])
                dl->remap[r++] = i * 4;
            if (used[i * 3 + 1])
                dl->remap[r++] = i * 4 + 1;
            if (used[i * 3 + 2])
                dl->remap[r++] = i * 4 + 2;
        }
    } else {
        dl->usage |= D3DUSAGE_WRITEONLY;
        pD3DDevice->CreateVertexBuffer(dl->stride * nv, dl->usage, dl->fvf, D3DPOOL_MANAGED, &dl->vb, 0);
    }
    void *ptr;
    STAB_DO(if (!dl->vb || dl->vb->Lock(0, 0, &ptr, 0) < 0) ptr = 0) STAB_ORIG(dl->vb->Lock(0, 0, &ptr, 0))     // KRN-07: CreateVertexBuffer / Lock failed
    STAB_DO(if (ptr) { memcpy(ptr, vbuf, dl->stride * nv); dl->vb->Unlock(); }) STAB_ORIG(memcpy(ptr, vbuf, dl->stride * nv))
    STAB_ORIG(dl->vb->Unlock())
    pD3DDevice->CreateIndexBuffer(numFaces * 6, (dl->usage & D3DUSAGE_SOFTWAREPROCESSING) | D3DUSAGE_WRITEONLY,
                                  D3DFMT_INDEX16, D3DPOOL_MANAGED, &dl->ib, 0);
    STAB_DO(if (!dl->ib || dl->ib->Lock(0, 0, &ptr, 0) < 0) ptr = 0) STAB_ORIG(dl->ib->Lock(0, 0, &ptr, 0))     // KRN-07
    STAB_DO(if (ptr) { memcpy(ptr, indices, numFaces * 6); dl->ib->Unlock(); }) STAB_ORIG(memcpy(ptr, indices, numFaces * 6))
    STAB_ORIG(dl->ib->Unlock())
    dl->numVertices = nv;
    delete[] used;
    delete[] indices;
    delete[] vbuf;
    GEO_DRAWLIST(this) = hdr;
}

// FUNCTION: KERNEL 0x10016820
void sGeometry::DeleteDrawList()
{
    if (GEO_DRAWLIST(this)) {
        sDrawListEntry *e = GEO_DRAWLIST(this)->e;
        for (int i = 0; i < GEO_DRAWLIST(this)->count; i++, e++) {
            sDrawBatch *b = e->batch;
            if (CurStreamSource == b->dl->vb) {
                CurStreamSource = 0;
                pD3DDevice->SetStreamSource(0, 0, 0, 0);
            }
            if (CurIndices == b->dl->ib) {
                CurIndices = 0;
                pD3DDevice->SetIndices(0);
            }
            b->dl->DeleteMe();
            delete[] b;
        }
        delete[] GEO_DRAWLIST(this);
        GEO_DRAWLIST(this) = 0;
    }
}

// FUNCTION: KERNEL 0x10016970
void sGeometry::UpdateDrawList(unsigned int, unsigned int, bool)
{
    if (!GEO_DRAWLIST(this))
        return;
    sDrawBatch *b = GEO_DRAWLIST(this)->e[0].batch;
    if (!b->dl->remap)
        return;
    unsigned int fvf = b->dl->fvf;
    unsigned char *p;
    STAB_DO(if (!b->dl->vb || b->dl->vb->Lock(0, 0, (void **)&p, D3DLOCK_DISCARD) < 0) return) STAB_ORIG(b->dl->vb->Lock(0, 0, (void **)&p, D3DLOCK_DISCARD))     // KRN-01 / KRN-07: no vertex buffer
    for (unsigned int i = 0; i < b->dl->numVertices; i++) {
        int code = b->dl->remap[i];
        int vtx = code & 3, face = code >> 2;
        int v = faceIndices[face][vtx];
        int corner = face * 3 + vtx;
        *(sVec3 *)p = *(sVec3 *)vertices[v];
        p += 12;
        if (fvf & D3DFVF_NORMAL) {
            *(sVec3 *)p = *(sVec3 *)normals[v];
            p += 12;
        }
        if (fvf & D3DFVF_DIFFUSE) {
            unsigned char *d = p;
            p += 4;
            unsigned char *c = GEO_DIFFUSE(this) + v * 4;
            d[0] = c[2];
            d[1] = c[1];
            d[2] = c[0];
            d[3] = c[3];
        }
        if (fvf & D3DFVF_SPECULAR) {
            unsigned char *d = p;
            p += 4;
            unsigned char *c = GEO_SPECULAR(this) + v * 4;
            d[0] = c[2];
            d[1] = c[1];
            d[2] = c[0];
            d[3] = c[3];
        }
        float *tc = (float *)texCoords;
        if (fvf & D3DFVF_TEX1) {
            int dim = GEO_TCDIM(this);
            float *s = &tc[GEO_TCINDEX(this)[0][corner] * dim];
            float *d = (float *)p;
            d[0] = s[0];
            d[1] = s[1];
            if (dim > 2)
                d[2] = s[2];
            if (dim > 3)
                d[3] = s[3];
            p += GEO_TCDIM(this) * 4;
        } else if (fvf & D3DFVF_TEX2) {
            if (!GEO_TCINDEX(this)[0])
                memset(p, 0, GEO_TCDIM(this) * 4);
            else {
                int dim = GEO_TCDIM(this);
                float *s = &tc[GEO_TCINDEX(this)[0][corner] * dim];
                float *d = (float *)p;
                d[0] = s[0];
                d[1] = s[1];
                if (dim > 2)
                    d[2] = s[2];
                if (dim > 3)
                    d[3] = s[3];
            }
            int dim = GEO_TCDIM(this);
            float *s = &tc[GEO_TCINDEX(this)[1][corner] * dim];
            float *d = (float *)(p + dim * 4);
            d[0] = s[0];
            d[1] = s[1];
            if (dim > 2)
                d[2] = s[2];
            if (dim > 3)
                d[3] = s[3];
            p += GEO_TCDIM(this) * 8;
        }
    }
    b->dl->vb->Unlock();
}

// FUNCTION: KERNEL 0x10016c00
void sGeometry::SetDrawListRange(unsigned char entry, int first, int count)
{
    sDrawListHeader *hdr = GEO_DRAWLIST(this);
    if (hdr && entry < hdr->count) {
        sDrawBatch *b = hdr->e[entry].batch;
        if (first < 0)
            first = 0;
        if (b->dl->ib)
            b->startIndex = b->firstIndex + first * 3;
        else
            b->startVertex = b->firstIndex + first;
        int n = b->totalPrims;
        if (count >= 0 && count < n)
            n = count;
        b->primCount = n;
    }
}

// ---------------------------------------------------------------------------
// Vertex programs and pixel shaders
// ---------------------------------------------------------------------------
#line 1686
// FUNCTION: KERNEL 0x10016c60
void sVertexProgram::Load()
{
    static char *VSErrorText = "CreateVertexShader Error";    // 0x100693f8
    if (loaded || !bAvailable)
        return;
    ID3DXBuffer *errors = 0;
    EngFree(errorText);
    errorText = 0;
    if (VSCode)
        VSCode->Release();
    VSCode = 0;
    if (D3DXAssembleShader((char *)code, codeSize, 0, 0, 0, &VSCode, &errors)) {
        errorText = new(__FILE__, __LINE__) char[strlen(STAB_SEL(errors ? (char *)errors->GetBufferPointer() : "D3DXAssembleShader failed", (char *)errors->GetBufferPointer())) + 1];     // GE-20: D3DX may leave errors NULL
        strcpy(errorText, STAB_SEL(errors ? (char *)errors->GetBufferPointer() : "D3DXAssembleShader failed", (char *)errors->GetBufferPointer()));
    } else {
        pD3DDevice->CreateVertexShader((DWORD *)VSCode->GetBufferPointer(), (IDirect3DVertexShader9 **)&shader);
        if (!shader) {
            errorText = new(__FILE__, __LINE__) char[strlen(VSErrorText) + 1];
            strcpy(errorText, VSErrorText);
        }
        VSCode->Release();
        VSCode = 0;
    }
    if (errors)
        errors->Release();
    loaded = true;
}

// FUNCTION: KERNEL 0x10016dc0
void sVertexProgram::Unload()
{
    if (bAvailable && shader) {
        if (CurVertexShader == shader) {
            CurVertexShader = 0;
            pD3DDevice->SetVertexShader(0);
        }
        ((IDirect3DVertexShader9 *)shader)->Release();
    }
    if (activeprogram == this)
        activeprogram = 0;
    delete[] errorText;
    errorText = 0;
    loaded = false;
    shader = 0;
}

// FUNCTION: KERNEL 0x10016e70
void sVertexProgram::Enable()
{
    if (bAvailable) {
        Load();
        if (!errorText)
            activeprogram = this;
    }
}

// FUNCTION: KERNEL 0x10016e90
void sVertexProgram::Disable()
{
    activeprogram = 0;
}

// FUNCTION: KERNEL 0x10016ea0
void sVertexProgram::LoadVParameters(VParamClass, VParamType type, int start, int count, void *data)
{
    if (bAvailable) {
        switch (type) {
        case 0:
            pD3DDevice->SetVertexShaderConstantF(start, (float *)data, count);
            break;
        case 1:
            pD3DDevice->SetVertexShaderConstantB(start, (BOOL *)data, count);
            break;
        case 2:
            pD3DDevice->SetVertexShaderConstantI(start, (int *)data, count);
            break;
        }
    }
}

// FUNCTION: KERNEL 0x10016f20
void sPixelShader::Unload()
{
    if (bAvailable && PS_SHADER(this)) {
        if (CurPixelShader == PS_SHADER(this)) {
            CurPixelShader = 0;
            pD3DDevice->SetPixelShader(0);
        }
        PS_SHADER(this)->Release();
    }
    if (sMaterial::pGlobalPixelShader == this)
        sMaterial::pGlobalPixelShader = 0;
    delete[] PS_ERROR(this);
    PS_ERROR(this) = 0;
    PS_LOADED(this) = false;
    PS_SHADER(this) = 0;
}

// FUNCTION: KERNEL 0x10016fd0
void sPixelShader::Load()
{
    if (!bAvailable || PS_LOADED(this))
        return;
    ID3DXBuffer *errors = 0, *shader = 0;
    EngFree(PS_ERROR(this));
    PS_ERROR(this) = 0;
    if (D3DXAssembleShader(PS_CODE(this), PS_SIZE(this), 0, 0, 0, &shader, &errors)) {
        PS_ERROR(this) = new(__FILE__, __LINE__) char[strlen(STAB_SEL(errors ? (char *)errors->GetBufferPointer() : "D3DXAssembleShader failed", (char *)errors->GetBufferPointer())) + 1];     // GE-20
        strcpy(PS_ERROR(this), STAB_SEL(errors ? (char *)errors->GetBufferPointer() : "D3DXAssembleShader failed", (char *)errors->GetBufferPointer()));
    } else
        pD3DDevice->CreatePixelShader((DWORD *)shader->GetBufferPointer(), &PS_SHADER(this));
    if (errors)
        errors->Release();
    if (shader)
        shader->Release();
    PS_LOADED(this) = true;
}

// FUNCTION: KERNEL 0x100170e0
void sPixelShader::LoadVParameters(VParamClass, VParamType type, int start, int count, void *data)
{
    if (bAvailable) {
        switch (type) {
        case 0:
            pD3DDevice->SetPixelShaderConstantF(start, (float *)data, count);
            break;
        case 1:
            pD3DDevice->SetPixelShaderConstantB(start, (BOOL *)data, count);
            break;
        case 2:
            pD3DDevice->SetPixelShaderConstantI(start, (int *)data, count);
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// Occlusion queries
// ---------------------------------------------------------------------------
#define OQ(q) ((IDirect3DQuery9 *)(q)->query)

// FUNCTION: KERNEL 0x10017160
void sOcclusionQuery::StopCounter()
{
    if (query) {
        OQ(this)->Issue(D3DISSUE_END);
        Poll();
    }
}

// FUNCTION: KERNEL 0x100171b0
unsigned int sOcclusionQuery::Poll()
{
    if (!query)
        return 0;
    DWORD n;
    HRESULT hr = OQ(this)->GetData(&n, 4, D3DGETDATA_FLUSH);
    unsigned int r;
    if (hr == S_OK)
        r = n;
    else
        r = (hr == S_FALSE) ? 0xffffffff : 0;
    return result = MS_QUERY_RESULT(this, r);
}

// FUNCTION: KERNEL 0x100171f0
void sOcclusionQuery::StartCounter()
{
    if (query)
        { OQ(this)->Issue(D3DISSUE_BEGIN); MS_QUERY_BEGIN(this) }
}

// FUNCTION: KERNEL 0x10017200
void sOcclusionQuery::Delete()
{
    if (query)
        OQ(this)->Release();
    query = 0;
}

// FUNCTION: KERNEL 0x10017220
void sOcclusionQuery::Create()
{
    if (pD3DDevice && bAvailable)
        pD3DDevice->CreateQuery(D3DQUERYTYPE_OCCLUSION, (IDirect3DQuery9 **)&query);
}

// ---------------------------------------------------------------------------
// Point sprites
// ---------------------------------------------------------------------------
// FUNCTION: KERNEL 0x10017250
void sPointSpriteGeometry::CreateDrawList(bool dynamic, bool withNormals, bool c, bool optimize)
{
    if (source && !GEO_DRAWLIST(source))
        source->CreateDrawList(dynamic, withNormals, c, optimize);
    if (source) {
        GEO_DRAWLIST(this) = GEO_DRAWLIST(source);
        return;
    }
    if (!numVertices)
        return;
    DeleteDrawList();
    sDrawBatch *b = (sDrawBatch *)new(__FILE__, __LINE__) char[sizeof(sDrawBatch)];
    b->startIndex = 0;
    b->firstIndex = 0;
    b->startVertex = 0;
    b->numVertices = numVertices;
    b->primCount = b->totalPrims = numVertices;
    b->dl = new(__FILE__, __LINE__) sDrawList(&DrawLists);
    b->dl->stride = 12;
    b->dl->fvf = D3DFVF_XYZ;
    if (normals) {
        b->dl->fvf |= D3DFVF_NORMAL;
        b->dl->stride += 12;
    }
    if (PSG_SIZES(this)) {
        b->dl->fvf |= D3DFVF_PSIZE;
        b->dl->stride += 4;
    }
    if (GEO_DIFFUSE(this)) {
        b->dl->fvf |= D3DFVF_DIFFUSE;
        b->dl->stride += 4;
    }
    if (GEO_SPECULAR(this)) {
        b->dl->fvf |= D3DFVF_SPECULAR;
        b->dl->stride += 4;
    }
    int sets = numTexCoords / numVertices;
    if (sets > 0) {
        b->dl->fvf |= FVFTexCount[sets - 1];
        b->dl->stride += GEO_TCDIM(this) * sets * 4;
        for (int s = 0; s < sets; s++)
            b->dl->fvf |= FVFTexFormat[GEO_TCDIM(this) - 2] << (s * 2 + 16);
    }
    b->dl->usage = (VertexProcessing == D3DCREATE_MIXED_VERTEXPROCESSING && (_unk_0xa5 & 0x10))
                   ? D3DUSAGE_SOFTWAREPROCESSING : 0;
    if (dynamic) {
        b->dl->usage |= D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY;
        pD3DDevice->CreateVertexBuffer(b->dl->stride * numVertices, b->dl->usage, b->dl->fvf,
                                       D3DPOOL_DEFAULT, &b->dl->vb, 0);
        b->dl->remap = new(__FILE__, __LINE__) int[1];
    } else {
        b->dl->usage |= D3DUSAGE_WRITEONLY;
        pD3DDevice->CreateVertexBuffer(b->dl->stride * numVertices, b->dl->usage, b->dl->fvf,
                                       D3DPOOL_MANAGED, &b->dl->vb, 0);
    }
    b->dl->numVertices = numVertices;
    GEO_DRAWLIST(this) = (sDrawListHeader *)new(__FILE__, __LINE__) char[6];
    GEO_DRAWLIST(this)->count = 1;
    GEO_DRAWLIST(this)->e[0].material = 0;
    GEO_DRAWLIST(this)->e[0].batch = b;
    UpdateDrawList(0, numVertices, false);
}

// FUNCTION: KERNEL 0x100174f0
void sPointSpriteGeometry::UpdateDrawList(unsigned int first, unsigned int count, bool discard)
{
    if (!GEO_DRAWLIST(this))
        return;
    sDrawBatch *b = GEO_DRAWLIST(this)->e[0].batch;
    unsigned char *p;
    STAB_RET(!b->dl->vb) STAB_DO(if (b->dl->vb->Lock(b->dl->stride * first, b->dl->stride * count, (void **)&p,     // KRN-07: no vertex buffer
                    b->dl->remap ? (discard ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE) : 0) < 0) return)     // A2-CPK-16: the Lock failed, p is not set
    STAB_ORIG(b->dl->vb->Lock(b->dl->stride * first, b->dl->stride * count, (void **)&p,
                    b->dl->remap ? (discard ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE) : 0))
    unsigned int end = first + count;
    if (end > (unsigned int)numVertices)
        end = numVertices;
    for (int i = first; i < (int)end; i++) {
        *(sVec3 *)p = *(sVec3 *)vertices[i];
        p += 12;
        if (normals) {
            *(sVec3 *)p = *(sVec3 *)normals[i];
            p += 12;
        }
        if (PSG_SIZES(this)) {
            *(float *)p = PSG_SIZES(this)[i];
            p += 4;
        }
        if (GEO_DIFFUSE(this)) {
            unsigned char *c = GEO_DIFFUSE(this) + i * 4;
            unsigned char *d = p;
            p += 4;
            d[0] = c[2];
            d[1] = c[1];
            d[2] = c[0];
            d[3] = c[3];
        }
        if (GEO_SPECULAR(this)) {
            unsigned char *c = GEO_SPECULAR(this) + i * 4;
            unsigned char *d = p;
            p += 4;
            d[0] = c[2];
            d[1] = c[1];
            d[2] = c[0];
            d[3] = c[3];
        }
        for (int t = numVertices; t <= numTexCoords; t += numVertices, p += GEO_TCDIM(this) * 4) {
            int dim = GEO_TCDIM(this);
            float *s = &((float *)texCoords)[(t - numVertices + i) * dim];
            float *d = (float *)p;
            d[0] = s[0];
            d[1] = s[1];
            if (dim > 2)
                d[2] = s[2];
            if (dim > 3)
                d[3] = s[3];
        }
    }
    b->dl->vb->Unlock();
}

// ---------------------------------------------------------------------------
// sMaterial stage statics
// ---------------------------------------------------------------------------
// FUNCTION: KERNEL 0x100176e0
void sMaterial::SetBumpEnvParams(int stage, float m00, float m01, float m10, float m11, float scale, float offset)
{
    float v[6] = { m00, m01, m10, m11, scale, offset };
    for (int i = 0; i < 6; i++)
        if (BumpEnv[stage][i] != v[i]) {
            pD3DDevice->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)BumpEnvTSS[i], *(DWORD *)&v[i]);
            BumpEnv[stage][i] = v[i];
        }
}

// FUNCTION: KERNEL 0x10017770
void sMaterial::SetMaxMipMapLevel(int stage, int level)
{
    if (MaxMipLevel[stage] != level) {
        MaxMipLevel[stage] = level;
        pD3DDevice->SetSamplerState(stage, D3DSAMP_MAXMIPLEVEL, level);
    }
}

// FUNCTION: KERNEL 0x100177a0
void sMaterial::MapTexCoord(int stage, unsigned int index)
{
    if (TexCoordIndex[stage] != index) {
        TexCoordTCI[stage] = (TexCoordTCI[stage] ^ TexCoordIndex[stage]) | index;
        TexCoordIndex[stage] = index;
        pD3DDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, TexCoordTCI[stage]);
    }
}

// ---------------------------------------------------------------------------
// The render-state reset (0x100177f0, Init3DEngine and the device reset call it).  The state
// caches it resets are defined above; the ones only it touches are here.
// ---------------------------------------------------------------------------
#define PrimColor ((int *)&Vtx)             // 0x10077350
#define PrimColorW Vtx.normal[2]            // 0x10077364
#define PrimDiffuse (*(int *)&Vtx.diffuse)  // 0x10077368
D3DXMATRIX TexFlipMatrix;                   // 0x10077890
#define TSSMask StageLodBias
#define TSSCur StageTFactor
#define TSSOps ((DWORD (*)[2])StageEnv)


#define State_775d4 TexGenMask
#define TexMatrix TexGenMatrix
#define StencilMask StencilMaskR
#define State_6861c LineColor

// Puts the device and the engine's shadow copies of every render, texture-stage and sampler
// state into a known default (after device creation or reset), so that the "send only when
// changed" logic of the setters starts from the truth.
// FUNCTION: KERNEL 0x100177f0
void InitRenderStates(bool reset)
{
    int i;
    if (reset) {
        memset(Vtx.tex, 0, sizeof(Vtx.tex));
        memset(TexGenCoords, 0, sizeof(TexGenCoords));
        memset(TexGenEye, 0, sizeof(TexGenEye));
        State_775d4 = 0;
        for (i = 0; i < 4; i++) {
            TexCoordTCI[i] = i;
            TexXformFlags[i] = 0;
            TexCoordIndex[i] = i;
        }
        LinePos[0] = 0;
        LinePos[1] = 0;
        LinePos[2] = 0;
        State_6861c = -1;
        LineWidth = 1.0f;
        LinePattern = 0x1ffff;
        bLineStipple = 0;
        sCamera::bSpecularEnabled = false;
        PrimColor[0] = 0;
        PrimColor[1] = 0;
        PrimColor[2] = 0;
        PrimColor[3] = 0;
        PrimColor[4] = 0;
        PrimColorW = -1.0f;
        PrimDiffuse = -1;
        bDepthTest = 1;
        CurZFunc = D3DCMP_LESSEQUAL;
        CurSrcBlend = D3DBLEND_SRCALPHA;
        CurDstBlend = D3DBLEND_INVSRCALPHA;
        CurBlendOp = D3DBLENDOP_ADD;
        nCullMode = D3DCULL_NONE;
        CurAlphaFunc = D3DCMP_GREATER;
        CurAlphaRef = 0xd;
        bLighting = 0;
        sCamera::dwStencilMask = 0xffffffff;
        sCamera::ColorMask = 0xf;
        CurFillMode = D3DFILL_SOLID;
        bStencil = 0;
        StencilFunc = 7;
        StencilRef = 0;
        StencilMask = 0xffffffff;
        StencilFail = 0;
        StencilZFail = 0;
        StencilPass = 0;
        sCamera::activeCamera = 0;
        sCamera::fogtype = 0;
        sCamera::fogcolor = 0;
        sCamera::fogZmin = 0;
        sCamera::fogZmax = 1.0f;
        sCamera::fogDensity = 1.0f;
        FogMode = 0;
        bRangeFog = 0;
        D3DXMatrixIdentity(&TexFlipMatrix);
        TexFlipMatrix._22 = -1.0f;
        memset(BumpEnv, 0, sizeof(BumpEnv));
        for (i = 0; i < 4; i++)
            MaxMipLevel[i] = 0;
        sCamera::fGlobalTransparencyFactor = 1.0f;
        bNormalize = 0;
        SwapTarget = (SwapTgt)0;
        SwapSource = (SwapSrc)0;
        LightParam *lp = (LightParam *)&sLight::lParam;
        lp[0] = (LightParam)0;
        lp[1] = (LightParam)0;
        lp[2] = (LightParam)0;
        lp[3] = (LightParam)1;
    } else {
        for (i = 0; i < sTextureManager::NumTMU; i++) {
            if (TexCoordTCI[i] != i)
                pD3DDevice->SetTextureStageState(i, D3DTSS_TEXCOORDINDEX, TexCoordTCI[i]);
            if (TexXformFlags[i]) {
                pD3DDevice->SetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, TexXformFlags[i]);
                pD3DDevice->SetTransform((D3DTRANSFORMSTATETYPE)(D3DTS_TEXTURE0 + i), &TexMatrix[i]);
            }
        }
        if (sCamera::bSpecularEnabled)
            pD3DDevice->SetRenderState(D3DRS_SPECULARENABLE, TRUE);
        sCamera::SetColorMask(sCamera::ColorMask);
        pD3DDevice->SetRenderState(D3DRS_STENCILWRITEMASK, sCamera::dwStencilMask);
        pD3DDevice->SetRenderState(D3DRS_FILLMODE, CurFillMode);
        pD3DDevice->SetRenderState(D3DRS_STENCILENABLE, bStencil);
        int f = StencilFunc;
        unsigned int ref = StencilRef, smask = StencilMask;
        if (!f)
            f = 7;
        StencilFunc = f;
        pD3DDevice->SetRenderState(D3DRS_STENCILFUNC, FuncMap[f]);
        StencilRef = ref;
        pD3DDevice->SetRenderState(D3DRS_STENCILREF, ref);
        StencilMask = smask;
        pD3DDevice->SetRenderState(D3DRS_STENCILMASK, smask);
        sCamera::SetStencilOp((StencilOp)StencilFail, (StencilOp)StencilZFail, (StencilOp)StencilPass);
        pD3DDevice->SetRenderState(D3DRS_ZFUNC, CurZFunc);
        if (sCamera::activeCamera)
            sCamera::activeCamera->SetActive();
        pD3DDevice->SetRenderState((D3DRENDERSTATETYPE)FogModeState, FogMode);
        pD3DDevice->SetRenderState(D3DRS_RANGEFOGENABLE, bRangeFog);
        pD3DDevice->SetRenderState(D3DRS_FOGDENSITY, *(DWORD *)&sCamera::fogDensity);
        pD3DDevice->SetRenderState(D3DRS_FOGSTART, *(DWORD *)&sCamera::fogZmin);
        pD3DDevice->SetRenderState(D3DRS_FOGEND, *(DWORD *)&sCamera::fogZmax);
        unsigned int c = sCamera::fogcolor;
        pD3DDevice->SetRenderState(D3DRS_FOGCOLOR, c << 24 | c >> 8);
        pD3DDevice->SetRenderState(D3DRS_BLENDOP, CurBlendOp);
        pD3DDevice->SetRenderState(D3DRS_NORMALIZENORMALS, bNormalize);
        if (!bDepthTest)
            pD3DDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        for (int s = 0; s < 4; s++)
            for (i = 0; i < 6; i++)
                pD3DDevice->SetTextureStageState(s, (D3DTEXTURESTAGESTATETYPE)BumpEnvTSS[i], *(DWORD *)&BumpEnv[s][i]);
        for (i = 0; i < 4; i++)
            pD3DDevice->SetSamplerState(i, D3DSAMP_MAXMIPLEVEL, MaxMipLevel[i]);
    }
    for (i = 0; i < 4; i++) {
        TSSCur[i] = -1;
        TSSOps[i][0] = 0x28cc3f;
        TSSOps[i][1] = 0xcc3f;
    }
    memset(TSSMask, 0, sizeof(TSSMask));
    TSSOps[0][0] = 0x28cc05;
    TSSOps[0][1] = 0xcc06;
    static D3DCOLORVALUE DefMatColor = { 0, 0, 0, 1.0f };   // 0x100693e8 (.data)
    Material.Ambient = DefMatColor;
    Material.Diffuse = DefMatColor;
    Material.Specular = DefMatColor;
    Material.Emissive = DefMatColor;
    Material.Power = 0;
    bColorVertex = 0;
    bAlphaBlend = 0;
    State_775cc = 0;
    State_775c8 = 0;
    MatEmissive = 0;
    MatPower = 0;
    MatSpecular = 0;
    bAlphaTest = 0;
    bLocalViewer = 0;
    bZWriteEnabled = 1;
    bWorldIdentity = false;
    MatSpecColor = 0;
    MatEmisColor = 0;
    MatColor = 0;
    pD3DDevice->SetMaterial(&Material);
    ActiveMaterial = 0;
    CurStreamSource = 0;
    CurIndices = 0;
    CurFVF = 0;
    CurVertexShader = 0;
    CurPixelShader = 0;
    bInScene = false;
    pD3DDevice->SetRenderState(D3DRS_SRCBLEND, CurSrcBlend);
    pD3DDevice->SetRenderState(D3DRS_DESTBLEND, CurDstBlend);
    pD3DDevice->SetRenderState(D3DRS_CULLMODE, nCullMode);
    pD3DDevice->SetRenderState(D3DRS_ALPHAFUNC, CurAlphaFunc);
    pD3DDevice->SetRenderState(D3DRS_ALPHAREF, CurAlphaRef);
    pD3DDevice->SetRenderState(D3DRS_LIGHTING, bLighting);
    pD3DDevice->SetRenderState(D3DRS_DITHERENABLE, TRUE);
    pD3DDevice->SetRenderState(D3DRS_COLORVERTEX, FALSE);
    pD3DDevice->SetRenderState(D3DRS_LOCALVIEWER, FALSE);
    SetViewport(0, 0);
    for (i = 0; i < sTextureManager::NumTMU; i++)
        if (TEX_ACTIVE(i) && TEX_ENABLED)   // the stage slots are an array at +4 (was read as a pointer: crash)
            Tex.MakeActive(0, i);
    for (i = 0; i < sTextureManager::NumTMU; i++) {
        TextureStages[i].tex = 0;
        TextureStages[i].depthTex = 0;
        TextureStages[i].depthSurf = 0;
        TextureStages[i].minFilter = D3DTEXF_POINT;
        TextureStages[i].mipFilter = D3DTEXF_NONE;
        TextureStages[i].magFilter = D3DTEXF_POINT;
        TextureStages[i].addressU = D3DTADDRESS_WRAP;
        TextureStages[i].addressV = D3DTADDRESS_WRAP;
        TextureStages[i].anisotropy = 1.0f;
        TextureStages[i].autoMip = false;
    }
    ResetLightSlots(&LightTable);
    pD3DDevice->CreateVertexBuffer(0xf0000, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
                                   D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX4,
                                   D3DPOOL_DEFAULT, &PrimVB, 0);
    PrimCount = 0;
    PrimBase = 0;
    sVertexProgram::activeprogram = 0;
    sMaterial::PSMode = (PixelShaderMode)0;
    sMaterial::pGlobalPixelShader = 0;
    bSoftwareVP = 0;
    pRenderTargetSurface = 0;
}
