// movietex.h - interface of movietex.act (original name: __FILE__ string in movietex.act; the
// EngAlloc lines 48, 57, 80 and 92 of the inline Clone/CreateInstance bodies must stay).
// movietex: controller playing an AVI/Bink movie into a material texture (exported; sh3.exe
// calls the constructor through the import thunk and allocates 0x94 bytes for it).
// CAnimatedTexture: render controller stepping texture coordinates over tiles (DLL only).
#ifndef MOVIETEX_MOVIETEX_H
#define MOVIETEX_MOVIETEX_H
#include "../Kernel/Kernel.h"
#ifdef MOVIETEX_EXPORTS
#define MOVIETEX_API __declspec(dllexport)
#else
#define MOVIETEX_API
#endif
#define MOVIETEX_CLASSID        0x13D4C399
#define ANIMATEDTEXTURE_CLASSID 0xA72EC4BC
struct IGetFrame; struct BINK;
enum { PRELOAD_PLAY_LOOP, PRELOAD_PLAY_REVERSE, NO_PRELOAD_LOOP, NO_PRELOAD_SEQUENTIAL };   // PlayMode
enum { ALPHA_CONSTANT, ALPHA_LUMINANCE, ALPHA_LUMINANCE_SQRT };                         // AlphaMode
class MOVIETEX_API movietex : public sController
{
public:
    char          *m_pszFileName;   // +0x40  "AVIFileName" (no path, extension optional)
    float          m_fStartDelay;   // +0x44  seconds of pause before frame 0 (each loop)
    float          m_fReverseDelay; // +0x48  seconds of pause at the last frame
    int            m_nFPS;          // +0x4C  =20
    int            m_nFrames;       // +0x50  frame count of the movie (PRELOAD modes: at most 60)
    int            m_nPlayMode;     // +0x54  PRELOAD_PLAY_LOOP ... NO_PRELOAD_SEQUENTIAL
    int            m_nAlphaMode;    // +0x58  ALPHA_CONSTANT ... ALPHA_LUMINANCE_SQRT
    unsigned short *m_pFrames;      // +0x5C  preloaded frames, ARGB4444
    int            m_nFrame;        // +0x60  current frame index
    int            m_nWidth;        // +0x64  texture width (frame width rounded down to a power of two)
    int            m_nHeight;       // +0x68  rows filled per frame (see Action for the rounding)
    float          m_fTime;         // +0x6C  seconds until the next frame
    unsigned int  *m_pBuffer;       // +0x70  texture data (ARGB8888)
    int            m_nStep;         // +0x74  +1 / -1 (PRELOAD_PLAY_REVERSE)
    IGetFrame     *m_pGetFrame;     // +0x78  AVI decompressor
    BINK          *m_hBink;         // +0x7C
    void          *m_pBinkBuffer;   // +0x80  one decoded Bink frame, 32-bit
    int            m_nTexUnit;      // +0x84  material texture slot 0 or 1
    sTexture     **m_ppTexture;     // +0x88  &material->textures[TexUnit]
    int            m_nAlpha;        // +0x8C  =255  constant alpha (ALPHA_CONSTANT), 255 = opaque
    bool           m_bSkipFrames;   // +0x90  =1; cleared in NO_PRELOAD_SEQUENTIAL mode
    movietex(sRuntimeInstance **list, sObject *owner);
    movietex(movietex &other);
    virtual ~movietex();
    virtual unsigned int GetClassID() { return MOVIETEX_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == MOVIETEX_CLASSID || sController::IsKindOf(classID); }
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) movietex(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};
ENG_ASSERT_SIZE(movietex, 0x94);
#ifdef MOVIETEX_EXPORTS
class movietexClass : public CRuntimeProps {
public:
    movietexClass(); virtual unsigned int GetClassID() { return MOVIETEX_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int) { return new(__FILE__, __LINE__) movietex(list, (sObject *)id0); }
};
class CAnimatedTexture : public sRenderController
{
public:
    int         m_nXTiles;          // +0x40  =1
    int         m_nYTiles;          // +0x44  =1
    int         m_nTiles;           // +0x48  =1
    int         m_nTile;            // +0x4C  tile shown now (-1 after the reset)
    float       m_fSpeed;           // +0x50  tiles/second, =1
    float       m_fTime;            // +0x54  seconds into the period (negative during the start delay)
    float       m_fPeriod;          // +0x58  m_nTiles / m_fSpeed
    int         m_nPlayMode;        // +0x5C  PLAY_LOOP, PLAY_REVERSE
    float       m_fStartDelay;      // +0x60  seconds
    float       m_fReverseDelay;    // +0x64  seconds
    float       m_fDir;             // +0x68  +1 / -1
    int         m_nTexUnit;         // +0x6C
    Transform3D m_TexTransform;     // +0x70  translation = current tile
    CAnimatedTexture(sRuntimeInstance **list);
    virtual unsigned int GetClassID() { return ANIMATEDTEXTURE_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == ANIMATEDTEXTURE_CLASSID || sRenderController::IsKindOf(classID); }
    virtual sRuntimeClass *GetRuntimeClass();
    // the texture coordinates are generated from m_TexTransform (sCamera::EnableTexGen)
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) CAnimatedTexture(*this); }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool);
};
ENG_ASSERT_SIZE(CAnimatedTexture, 0xA4);
class CAnimatedTextureClass : public CRuntimeProps
{
public:
    CAnimatedTextureClass(char *name);
    virtual unsigned int GetClassID() { return ANIMATEDTEXTURE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    { return new(__FILE__, __LINE__) CAnimatedTexture(list); }
};
#endif // MOVIETEX_EXPORTS
#endif // MOVIETEX_MOVIETEX_H
