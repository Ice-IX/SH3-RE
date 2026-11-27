// movietex.cpp - movietex.act (__FILE__ .\movietex.cpp), see movietex.h and re/docs/movietex.md
#include <windows.h>
#include <vfw.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../property/property.h"
#include "bink.h"
void *__cdecl operator new(unsigned int size, char const *file, int line);
void __cdecl operator delete(void *p);
void __cdecl operator delete[](void *p);   // the inline operators are defined further down: see movietex.md
#include "movietex.h"
// tables built by the first movietex::Action call (EngAlloc lines: 23-30, 199, 219, 227, 354-361)
static bool s_bInitTables = true;
static unsigned char s_Alpha[256];      // sqrt(luminance), ALPHA_LUMINANCE_SQRT
static unsigned short s_Expand[256];    // two 4-bit channels -> two 8-bit channels
movietexClass movietexRuntimeClass;      // defined before its ctor: the implicit dtor (~CRuntimeProps) is compiled first
inline void *__cdecl operator new(unsigned int, void *p) { return p; }  // the class ctor references EngAlloc itself (IAT order)
// FUNCTION: MOVIETEX 0x10001100
movietexClass::movietexClass()
{
    ExportClass("movietex", "movietex Action Controller.", (RuntimeCategory)1004,
        new(EngAlloc(sizeof(CAllocStrProp), __FILE__, __LINE__)) CAllocStrProp("AVIFileName", "Name of the AVI movie, with no path (extension is optional)", &((movietex *)0)->m_pszFileName,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("FPS", "int", "Frames per second", &((movietex *)0)->m_nFPS, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("PlayMode", "enum{PRELOAD_PLAY_LOOP, PRELOAD_PLAY_REVERSE, NO_PRELOAD_LOOP, NO_PRELOAD_SEQUENTIAL}", "Loop or forward/backward play", &((movietex *)0)->m_nPlayMode, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("AlphaMode", "enum{ALPHA_CONSTANT, ALPHA_LUMINANCE}", "How to generate alpha channel", &((movietex *)0)->m_nAlphaMode, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("Alpha", "int", "alpha channel constant value (0..255=opaque)", &((movietex *)0)->m_nAlpha, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("StartDelay", "float", "Delay before start (sec)", &((movietex *)0)->m_fStartDelay, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("ReverseDelay", "float", "Delay before reverse (sec)", &((movietex *)0)->m_fReverseDelay, 4,
        new(EngAlloc(sizeof(CCopyProp), __FILE__, __LINE__)) CCopyProp("TexUnit", "enum{TEXTURE0, TEXTURE1}", "Texture unit", &((movietex *)0)->m_nTexUnit, 4, NULL)))))))));
}
inline void *__cdecl operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
inline void *__cdecl operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }  // dead, see movietex.md (.reloc, ICF)
// FUNCTION: MOVIETEX 0x10001360
sRuntimeClass *movietex::GetRuntimeClass()
{
    return &movietexRuntimeClass;
}
// Defaults: 20 fps, PRELOAD_PLAY_LOOP, opaque constant alpha, unit 0; AVIFileInit per instance.
// FUNCTION: MOVIETEX 0x10001370
movietex::movietex(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_pszFileName = NULL;
    m_nFPS = 20;
    m_nPlayMode = PRELOAD_PLAY_LOOP;
    m_nAlphaMode = ALPHA_CONSTANT;
    m_fReverseDelay = 0;
    m_fStartDelay = 0;
    m_pFrames = NULL;
    m_nFrame = 0;
    m_nHeight = 0;
    m_nWidth = 0;
    m_fTime = 0;
    m_pBuffer = NULL;
    m_nStep = 1;
    AVIFileInit();
    m_pGetFrame = NULL;
    m_hBink = NULL;
    m_pBinkBuffer = NULL;
    m_nTexUnit = 0;
    m_nAlpha = 255;
    m_bSkipFrames = true;
}
// Clone: copies the settings only; file name, frames and decoder state start empty.
// FUNCTION: MOVIETEX 0x100013f0
movietex::movietex(movietex &other) : sController(other)
{
    m_pszFileName = NULL;
    m_nFPS = other.m_nFPS;
    m_nPlayMode = other.m_nPlayMode;
    m_nAlphaMode = other.m_nAlphaMode;
    m_fStartDelay = other.m_fStartDelay;
    m_fReverseDelay = other.m_fReverseDelay;
    m_pFrames = NULL;
    m_nFrame = 0;
    m_nHeight = 0;
    m_nWidth = 0;
    m_fTime = 0;
    m_pBuffer = NULL;
    m_nStep = 1;
    AVIFileInit();
    m_pGetFrame = NULL;
    m_hBink = NULL;
    m_pBinkBuffer = NULL;
    m_nTexUnit = 0;
    m_nAlpha = 255;
    m_bSkipFrames = true;
}
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 90
inline void __cdecl operator delete(void *p) { EngFree(p); }   // before the CAnimatedTextureClass ??_G (in place); delete[] is at the end
// FUNCTION: MOVIETEX 0x10001bb0
movietex::~movietex()
{   // a decoder is still open only in the NO_PRELOAD modes (PRELOAD closes it after decoding)
    delete m_pszFileName;
    delete[] m_pFrames;
    delete[] m_pBuffer;
    if ((m_nPlayMode == NO_PRELOAD_LOOP || m_nPlayMode == NO_PRELOAD_SEQUENTIAL) && m_pGetFrame)
        AVIStreamGetFrameClose(m_pGetFrame);
    if ((m_nPlayMode == NO_PRELOAD_LOOP || m_nPlayMode == NO_PRELOAD_SEQUENTIAL) && m_hBink)
        BinkClose(m_hBink);
    if (m_pBinkBuffer)
        delete[] (char *)m_pBinkBuffer;
    AVIFileExit();
}

// FtoB: byte of round(f).  Defined at the end of the file: its 2^23 constant follows the
// constants of CAnimatedTexture::Action in .rdata, i.e. it was compiled after that code
// (re/docs/movietex.md, data order).
static inline unsigned char FtoB(float f);


// floor(log2(f)) of a positive float: the exponent byte after removing the bias
static inline int Log2(float f)
{
    *(unsigned int *)&f = *(unsigned int *)&f * 2 - 0x7f000000;
    return ((unsigned char *)&f)[3];
}

// Action(0) opens the movie (AVI through Video for Windows, or Bink for a .bik name) and
// creates the texture "<AVIFileName>" in the material's texture slot TexUnit, or shares the
// texture of another movietex playing the same file.  The PRELOAD modes decode up to 60
// frames into ARGB4444 (m_pFrames) and close the movie; the NO_PRELOAD modes decode a frame
// per step into the texture.  Action(dt) advances m_fTime by 1/FPS per frame (plus the start
// and reverse delays) and updates the texture.
// FUNCTION: MOVIETEX 0x10001c30
void movietex::Action(float dt)
{
    sMaterial *mat = (sMaterial *)target;
    int i;
    // (locals at the top as in the original frame: msg and name are not overlapped)
    char msg[128];
    char name[256];
    AVISTREAMINFO info;
    PAVISTREAM pStream;
    bool bBink, ok;
    unsigned int l;     // pixel copy read bytewise (luminance)


    if (s_bInitTables) {
        s_bInitTables = false;
        for (i = 0; i < 256; i++) {
            s_Expand[i] = (((i >> 4) << 8) + (i & 0xf)) << 4;      // nibbles hi, lo -> bytes (hi << 4), (lo << 4)
            s_Alpha[i] = FtoB((float)sqrt(i / 256.0f) * 255.0f);   // 255 * sqrt(i / 256), rounded
        }
    }

    if (dt == 0 && !m_pGetFrame && !m_hBink) {
        if (m_nPlayMode == NO_PRELOAD_SEQUENTIAL)
            m_bSkipFrames = false;
        pStream = NULL;
        m_ppTexture = !m_nTexUnit ? &mat->textures[0] : &mat->textures[1];
        if (!m_pszFileName) {
            sprintf(msg, "Material %s: movietex controller error: no AVI filename", mat->name ? mat->name : "<noname>");
            WriteMessage(msg);
            return;
        }
        for (sMaterial *m = sMaterial::globallist; m && m != mat; m = (sMaterial *)m->next) {   // an earlier material playing the same file: share its texture, stop this controller
            movietex *other = (movietex *)m->controllers->FindByID(0, MOVIETEX_CLASSID, 0);
            if (STAB_SEL(other && other->m_pszFileName && !strcmp(other->m_pszFileName, m_pszFileName), other && !strcmp(other->m_pszFileName, m_pszFileName))) {   // UI-37: a controller without a file name
                sTexture *tex = other->m_nTexUnit ? ((sMaterial *)other->target)->textures[1]
                                                  : ((sMaterial *)other->target)->textures[0];
                if (tex)
                    tex->refcount++;
                if (*m_ppTexture)
                    (*m_ppTexture)->DeleteMe();
                *m_ppTexture = tex;
                Stop();
                return;
            }
        }
        bBink = false;
        name[0] = 0;
        STAB_DO(StabCopy(name, m_pszFileName, sizeof(name) - 4)) STAB_ORIG(strcat(name, m_pszFileName))   // UI-37: name[256] with room for ".avi"
        char *ext = strrchr(m_pszFileName, '.');
        if (!ext)
            strcat(name, ".avi");
        else if (!strcmpi(ext, ".bik"))
            { bBink = true; STAB_DO(if (m_nPlayMode != NO_PRELOAD_LOOP && m_nPlayMode != NO_PRELOAD_SEQUENTIAL) m_nPlayMode = NO_PRELOAD_LOOP) }   // UI-02: Bink has no preload path; stream it
        if (Tex.GetTexture(name))   // a texture of that name exists already: nothing to play
            return;
        if (!bBink)
            ok = AVIStreamOpenFromFile(&pStream, name, 0, 0, 0, NULL) == 0;
        else {
            if (m_nPlayMode == NO_PRELOAD_SEQUENTIAL) {
                BinkSetSoundTrack(0, 0);
                m_hBink = BinkOpen(name, BINKSNDTRACK | BINKNOTHREADEDIO);
            } else {
                BinkSetSoundTrack(0, 0);
                m_hBink = BinkOpen(name, BINKSNDTRACK | BINKNOTHREADEDIO);
            }
            ok = m_hBink != NULL;
        }
        if (ok) {
            if (m_hBink) {
                info.rcFrame.right = m_hBink->Width;
                info.rcFrame.bottom = m_hBink->Height;
                info.dwLength = m_hBink->Frames;
                // 32-bit frame buffer, BinkCopyToBuffer writes it bottom-up
                m_pBinkBuffer = new(__FILE__, __LINE__) char[STAB_SEL(m_hBink->Height * m_hBink->Width * 8, m_hBink->Height * m_hBink->Width * 4)];   // GD-21: the texture (up to W x 2H) is uploaded from this buffer
            } else {
                AVIStreamInfo(pStream, &info, sizeof(info));
                // decompress to 32-bit RGB
                BITMAPINFOHEADER bih = { sizeof(BITMAPINFOHEADER), info.rcFrame.right, info.rcFrame.bottom, 1, 32, BI_RGB };
                m_pGetFrame = AVIStreamGetFrameOpen(pStream, &bih); STAB_DO(AVIStreamRelease(pStream))   // UI-37: the GetFrame object holds its own reference
            }
            if (!m_pGetFrame && !m_hBink)
                return;
            // power-of-two texture; the streaming modes keep the frame height and round the
            // texture height up instead of down
            m_nWidth = 1 << Log2((float)info.rcFrame.right);
            int texHeight = 1 << Log2((float)info.rcFrame.bottom);
            if ((m_nPlayMode == NO_PRELOAD_LOOP || m_nPlayMode == NO_PRELOAD_SEQUENTIAL) && texHeight != info.rcFrame.bottom) {
                texHeight *= 2;
                m_nHeight = info.rcFrame.bottom;
            } else
                m_nHeight = texHeight;
            m_nFrames = info.dwLength;

            m_pBuffer = (unsigned int *)new(__FILE__, __LINE__) char[m_nWidth * texHeight * 4];
            memset(m_pBuffer, 0, m_nWidth * texHeight * 4);
            if (*m_ppTexture)
                (*m_ppTexture)->DeleteMe();
            *m_ppTexture = Tex.AddTexture(name, (char *)m_pBuffer, (MatFlag)8, (TexFormat)(m_nAlphaMode == ALPHA_CONSTANT && m_nAlpha == 255 ? 2 : 5), m_nWidth, texHeight, (DataFormat)0, (TexType)0, 1, true);  // format 2 when opaque, 5 when an alpha channel is needed (Kernel TexFormat values)
            (*m_ppTexture)->refcount++;
            if (m_nPlayMode != NO_PRELOAD_LOOP && m_nPlayMode != NO_PRELOAD_SEQUENTIAL && !bBink) {
                m_nFrames = (unsigned int)m_nFrames < 60 ? m_nFrames : 60;   // preloading keeps at most 60 frames
                m_pFrames = new(__FILE__, __LINE__) unsigned short[m_nWidth * m_nFrames * m_nHeight];
                for (int f = 0; f < m_nFrames; f++) {
                    unsigned int *src = NULL;
                    if (m_hBink && m_pBinkBuffer) {
                        BinkGoto(m_hBink, f + 1, 0);
                        BinkDoFrame(m_hBink);
                        BinkCopyToBuffer(m_hBink, m_pBinkBuffer, -(S32)m_hBink->Width * 4, m_hBink->Height, 0, 0, BINKSURFACE32RA | BINKCOPYALL);
                        src = (unsigned int *)m_pBinkBuffer + (info.rcFrame.bottom - 1) * info.rcFrame.right;
                        BinkWait(m_hBink);
                    }
                    if (m_pGetFrame) { BITMAPINFOHEADER *bi = (BITMAPINFOHEADER *)AVIStreamGetFrame(m_pGetFrame, f); STAB_DO(if (!bi) { memset(m_pFrames + m_nHeight * m_nWidth * f, 0, m_nHeight * m_nWidth * 2); continue; })   /* UI-37: a frame that fails to decode is black */
                        src = (unsigned int *)(bi + 1) + (info.rcFrame.bottom - 1) * info.rcFrame.right; }
                    unsigned short *dst = m_pFrames + m_nHeight * m_nWidth * f;
                    for (int y = 0; y < m_nHeight; y++, src -= info.rcFrame.right + m_nWidth) {   // source rows bottom-up; each row cropped to the texture width
                        switch (m_nAlphaMode) {
                        case ALPHA_CONSTANT: {
                            unsigned short a = (unsigned short)((m_nAlpha & 0xf0) << 8);
                            for (int x = 0; x < m_nWidth; x++, src++) {
                                unsigned int c = *src; c += ((~c & 0xf0f0f0) + 0xf0f0f0) >> 5 & 0x080808;   // +8 per channel unless its high nibble is 0xF: round to 4 bits without overflow; then pack ARGB4444
                                *dst++ = a + ((c >> 12) & 0xf00) + ((c >> 8) & 0xf0) + ((c >> 4) & 0xf);
                            }
                            break;
                        }
                        case ALPHA_LUMINANCE:   // alpha = B/4 + G/2 + R/4
                            for (int x = 0; x < m_nWidth; x++, src++) {
                                unsigned int c = *src; l = c; unsigned char *b = (unsigned char *)&l;
                                c += ((~c & 0xf0f0f0) + 0xf0f0f0) >> 5 & 0x080808; unsigned char a = (b[0] >> 2) + (b[1] >> 1) + (b[2] >> 2);
                                *dst++ = ((a >> 4) << 12) + ((c >> 12) & 0xf00) + ((c >> 8) & 0xf0) + ((c >> 4) & 0xf);
                            }
                            break;
                        case ALPHA_LUMINANCE_SQRT:
                            for (int x = 0; x < m_nWidth; x++, src++) {
                                unsigned int c = *src, l = c; unsigned char *b = (unsigned char *)&l;
                                c += ((~c & 0xf0f0f0) + 0xf0f0f0) >> 5 & 0x080808; unsigned short a = s_Alpha[(b[0] >> 2) + (b[1] >> 1) + (b[2] >> 2)];
                                *dst++ = ((a >> 4) << 12) + ((c >> 12) & 0xf00) + ((c >> 8) & 0xf0) + ((c >> 4) & 0xf);
                            }
                            break;
                        }
                    }
                }
                if (m_pGetFrame) AVIStreamGetFrameClose(m_pGetFrame);
                if (m_hBink) BinkClose(m_hBink);
            } else { delete[] m_pBuffer; m_pBuffer = NULL; }
        } else WriteMessage(name);
    } else {
        if (m_hBink) BinkService(m_hBink);
        if (!m_pGetFrame && !m_hBink) return;
        if (dt != 0 && !(*m_ppTexture)->_unk_0x51) return;   // texture flag +0x51 (meaning not established; plausibly "used recently") gates the update
        m_fTime -= dt;
        if (m_fTime <= 0) {
            do {   // one frame per 1/FPS seconds; several when the frame time was long (catch-up)
                switch (m_nPlayMode) {
                case NO_PRELOAD_LOOP:
                    if (m_nFrame == m_nFrames - 1) m_fTime += m_fReverseDelay;
                    else if (m_nFrame == m_nFrames) m_nFrame = 0;
                    if (m_nFrame == 0) m_fTime += m_fStartDelay;
                    if (m_hBink && m_pBinkBuffer) {
                        BinkGoto(m_hBink, m_nFrame + 1, 0);
                        BinkDoFrame(m_hBink);
                        BinkCopyToBuffer(m_hBink, m_pBinkBuffer, -(S32)m_hBink->Width * 4, m_hBink->Height, 0, 0, BINKSURFACE32RA | BINKCOPYALL);
                        (*m_ppTexture)->SetData((char *)m_pBinkBuffer, (DataFormat)0);
                        BinkWait(m_hBink);
                    }
                    if (m_pGetFrame) { STAB_DO(BITMAPINFOHEADER *bi_ = (BITMAPINFOHEADER *)AVIStreamGetFrame(m_pGetFrame, m_nFrame); if (bi_) (*m_ppTexture)->SetData((char *)(bi_ + 1), (DataFormat)0)) STAB_ORIG((*m_ppTexture)->SetData((char *)((BITMAPINFOHEADER *)AVIStreamGetFrame(m_pGetFrame, m_nFrame) + 1), (DataFormat)0)) }   // UI-37: no frame
                    break;
                case NO_PRELOAD_SEQUENTIAL:
                    if (m_nFrame == 0) { m_fTime += m_fStartDelay; BinkGoto(m_hBink, 1, 0); }
                    if (m_hBink && m_pBinkBuffer && (unsigned int)m_nFrame < (unsigned int)m_nFrames && !BinkWait(m_hBink)) {
                        BinkDoFrame(m_hBink); BinkService(m_hBink);
                        BinkCopyToBuffer(m_hBink, m_pBinkBuffer, -(S32)m_hBink->Width * 4, m_hBink->Height, 0, 0, BINKSURFACE32RA | BINKCOPYALL);
                        (*m_ppTexture)->SetData((char *)m_pBinkBuffer, (DataFormat)0);
                        BinkNextFrame(m_hBink); BinkService(m_hBink); m_nFrame++;
                    }
                    if (m_pGetFrame) { STAB_DO(BITMAPINFOHEADER *bi_ = (BITMAPINFOHEADER *)AVIStreamGetFrame(m_pGetFrame, m_nFrame); if (bi_) (*m_ppTexture)->SetData((char *)(bi_ + 1), (DataFormat)0)) STAB_ORIG((*m_ppTexture)->SetData((char *)((BITMAPINFOHEADER *)AVIStreamGetFrame(m_pGetFrame, m_nFrame) + 1), (DataFormat)0)) }   // UI-37: no frame
                    break;
                case PRELOAD_PLAY_LOOP:
                    if (m_nFrame == m_nFrames - 1) m_fTime += m_fReverseDelay;
                    else if (m_nFrame == m_nFrames) m_nFrame = 0;
                    if (m_nFrame == 0) m_fTime += m_fStartDelay;
                    break;
                case PRELOAD_PLAY_REVERSE:
                    if (m_nFrame == m_nFrames - 1) { m_nStep = -1; m_fTime += m_fReverseDelay; }
                    else if (m_nFrame == 0) { m_nStep = 1; m_fTime += m_fStartDelay; }
                    break;
                }
                m_fTime += 1.0f / m_nFPS;
                if (!m_bSkipFrames && m_fTime < 0) m_fTime = 1e-7f;   // NO_PRELOAD_SEQUENTIAL: never skip, at most one frame per call
                if (m_nPlayMode != NO_PRELOAD_SEQUENTIAL) m_nFrame += m_nStep;
            } while (m_fTime <= 0);
            if (m_nPlayMode == NO_PRELOAD_LOOP || m_nPlayMode == NO_PRELOAD_SEQUENTIAL) {   // streamed frame: patch the alpha byte in place
                if (m_nAlphaMode >= ALPHA_LUMINANCE || m_nAlpha != 255) {
                    unsigned int *p = (unsigned int *)(*m_ppTexture)->pixels;
                    unsigned int *end = p + m_nHeight * m_nWidth;
                    unsigned int a = m_nAlpha << 24;
                    if (m_nAlphaMode == ALPHA_LUMINANCE) {
                        for (; p < end; p++) {
                            l = *p; unsigned char *b = (unsigned char *)&l;
                            ((unsigned char *)p)[3] = (b[0] >> 2) + (b[1] >> 1) + (b[2] >> 2); }
                    } else if (m_nAlphaMode == ALPHA_LUMINANCE_SQRT) {
                        for (; p < end; p++) {
                            l = *p; unsigned char *b = (unsigned char *)&l;
                            ((unsigned char *)p)[3] = s_Alpha[(b[0] >> 2) + (b[1] >> 1) + (b[2] >> 2)]; }
                    } else
                        for (; p < end; p++) *p |= a;
                }
            } else {   // preloaded: expand the ARGB4444 frame to ARGB8888
                unsigned short *src = m_pFrames + (m_nFrame - m_nStep) * m_nHeight * m_nWidth;
                unsigned int *dst = m_pBuffer;
                for (int y = 0; y < m_nHeight; y++)
                    for (unsigned int *end = dst + m_nWidth; dst < end; dst++, src++) *dst = (s_Expand[*src >> 8] << 16) + s_Expand[*src & 0xff];
            }
            (*m_ppTexture)->Update(0, 0, m_nWidth, m_nHeight, 0, 0, m_nWidth, 0, 0);
        }
    }
}
CAnimatedTextureClass AnimatedTextureClass("AnimatedTexture");  // before the ctor: ??_G then compiles in place after it

// FUNCTION: MOVIETEX 0x10001480
sRuntimeClass *CAnimatedTexture::GetRuntimeClass()
{
    return &AnimatedTextureClass;
}

// FUNCTION: MOVIETEX 0x10001490
CAnimatedTextureClass::CAnimatedTextureClass(char *name)
{
    ExportClass(name, "An animated texture object. Only 4 texture vertices are processed", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("XTiles", "int", "Texture tiles on X", &((CAnimatedTexture *)0)->m_nXTiles, 4,
        new(__FILE__, __LINE__) CCopyProp("YTiles", "int", "Texture tiles on Y", &((CAnimatedTexture *)0)->m_nYTiles, 4,
        new(__FILE__, __LINE__) CCopyProp("Tiles_number", "int", "Total number of tiles", &((CAnimatedTexture *)0)->m_nTiles, 4,
        new(__FILE__, __LINE__) CCopyProp("Speed", "float", "Animation speed, in tiles/second", &((CAnimatedTexture *)0)->m_fSpeed, 4,
        new(__FILE__, __LINE__) CCopyProp("PlayMode", "enum{PLAY_LOOP, PLAY_REVERSE}", "Loop or forward/backward play", &((CAnimatedTexture *)0)->m_nPlayMode, 4,
        new(__FILE__, __LINE__) CCopyProp("StartDelay", "float", "Delay before start (sec), used in reverse mode", &((CAnimatedTexture *)0)->m_fStartDelay, 4,
        new(__FILE__, __LINE__) CCopyProp("ReverseDelay", "float", "Delay before reverse (sec), used in reverse mode", &((CAnimatedTexture *)0)->m_fReverseDelay, 4,
        new(__FILE__, __LINE__) CCopyProp("TexUnit", "enum{TEXTURE0, TEXTURE1}", "Texture unit", &((CAnimatedTexture *)0)->m_nTexUnit, 4, NULL)))))))));
}


// FUNCTION: MOVIETEX 0x10001730
CAnimatedTexture::CAnimatedTexture(sRuntimeInstance **list) : sRenderController(list)
{
    m_nXTiles = m_nYTiles = m_nTiles = 1;
    m_fSpeed = 1.0f;
    m_TexTransform.Init(true, true);
    m_nPlayMode = 0;
    m_fStartDelay = m_fReverseDelay = 0;
    m_nTexUnit = 0;
    m_fDir = 1.0f;
}

// Flip-book animation: the texture is a grid of XTiles x YTiles images, Tiles_number of them
// used, shown at Speed tiles per second.  Action(0) resets (time = -StartDelay, period =
// tiles / speed seconds).  PLAY_LOOP wraps around; PLAY_REVERSE runs back and forth, the times
// at the turning points reflected and shifted by the delays (one tile time subtracted so the
// end tiles are not shown twice).  The current tile becomes the translation of the texture
// transform (column / XTiles, row / YTiles).  Needs geometry with at least 4 texture coordinates;
// the object flag +0xb0 (meaning not established) must be set.
// FUNCTION: MOVIETEX 0x100017d0
void CAnimatedTexture::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    sGeometry *geom = obj->geometry;
    if (!geom)
        return;
    if (dt == 0 && m_nTiles > 1) {
        m_fTime = -m_fStartDelay;
        m_nTile = -1;
        if (m_nXTiles <= 0)
            m_nXTiles = 1;
        if (m_nYTiles <= 0)
            m_nYTiles = 1;
        m_fPeriod = m_nTiles / m_fSpeed;
    }
    if (!obj->_unk_0xb0 || geom->numTexCoords < 4)
        return;
    int n = m_nTiles;
    if (n <= 1)
        return;
    if (m_nPlayMode == 0) {
        m_fTime += dt;
        if (m_fTime > m_fPeriod)
            m_fTime -= m_fPeriod;
    } else {
        m_fTime += dt * m_fDir;
        if (m_fDir > 0 && m_fTime > m_fPeriod) {
            m_fDir = -m_fDir;
            m_fTime = m_fPeriod + m_fPeriod - m_fTime + m_fReverseDelay - 1.0f / m_fSpeed;
        } else if (m_fDir < 0 && m_fTime < 0) {
            m_fDir = -m_fDir;
            m_fTime = 1.0f / m_fSpeed - m_fStartDelay - m_fTime;
        }
    }
    int tile = (int)((0 > m_fTime ? 0 : m_fTime) * m_fSpeed);
    if (tile > n - 1)
        tile = n - 1;
    if (tile != m_nTile) {
        m_nTile = tile;
        m_TexTransform.t[0] = (float)(tile % m_nXTiles) / m_nXTiles;
        m_TexTransform.t[1] = (float)(tile / m_nXTiles) / m_nYTiles;
    }
}

// Render hooks: texture-coordinate generation mode 4 with the tile transform on TexUnit while the
// object is drawn, switched off afterwards.
// FUNCTION: MOVIETEX 0x10001980
bool CAnimatedTexture::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (b && ((sObject *)target)->geometry->numTexCoords >= 4 && m_nTiles > 1)
        sCamera::EnableTexGen((unsigned char)m_nTexUnit, 0, 0, (TexGenMode)4, NULL, &m_TexTransform, NULL);
    return true;
}

// FUNCTION: MOVIETEX 0x100019c0
void CAnimatedTexture::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (b && ((sObject *)target)->geometry->numTexCoords >= 4 && m_nTiles > 1)
        sCamera::EnableTexGen((unsigned char)m_nTexUnit, 0, 0, (TexGenMode)4, NULL, NULL, NULL);
}

// Adding 2^23 puts round(f) into the low mantissa bits (valid for 0 <= f < 2^23).
static inline unsigned char FtoB(float f)
{
    f += 8388608.0f;
    return *(unsigned char *)&f;
}

// defined last: ~movietex and Action wait for it and are compiled at the end of the object, after
// the generated functions (as in the original)
inline void __cdecl operator delete[](void *p) { EngFree(p); }

// Compiler-generated and header-inline members.
// FUNCTION: MOVIETEX 0x10001000
// unsigned int movietex::GetClassID()
// FUNCTION: MOVIETEX 0x10001010
// bool movietex::IsKindOf(unsigned int)
// FUNCTION: MOVIETEX 0x10001040
// movietex &movietex::operator=(const movietex &)
// FUNCTION: MOVIETEX 0x10001710
// CAnimatedTextureClass::`scalar deleting destructor' (movietexClass's identical one is folded into it)
// FUNCTION: MOVIETEX 0x10001790
// unsigned int CAnimatedTexture::GetClassID()
// FUNCTION: MOVIETEX 0x100017a0
// bool CAnimatedTexture::IsKindOf(unsigned int)
// FUNCTION: MOVIETEX 0x10001a00
// CCopyProp::`scalar deleting destructor' (local vftable of the imported class)
// FUNCTION: MOVIETEX 0x10001a20
// CAllocStrProp::`scalar deleting destructor'
// FUNCTION: MOVIETEX 0x10001a40
// sRuntimeInstance *movietex::Clone()
// FUNCTION: MOVIETEX 0x10001a70
// sRuntimeInstance *movietexClass::CreateInstance(sRuntimeInstance **, unsigned int, unsigned int)
// FUNCTION: MOVIETEX 0x10001ab0
// sRuntimeInstance *CAnimatedTexture::Clone()
// FUNCTION: MOVIETEX 0x10001ae0
// CAnimatedTexture::CAnimatedTexture(CAnimatedTexture &)
// FUNCTION: MOVIETEX 0x10001b60
// CAnimatedTexture::`scalar deleting destructor'
// FUNCTION: MOVIETEX 0x10001b80
// sRuntimeInstance *CAnimatedTextureClass::CreateInstance(sRuntimeInstance **, unsigned int, unsigned int)
// FUNCTION: MOVIETEX 0x100028b0
// movietex::`vector deleting destructor'
// FUNCTION: MOVIETEX 0x10002d30
// dynamic initializer of movietexRuntimeClass
// FUNCTION: MOVIETEX 0x10002d50
// dynamic initializer of AnimatedTextureClass
// FUNCTION: MOVIETEX 0x10002d70
// atexit destructor of movietexRuntimeClass
// FUNCTION: MOVIETEX 0x10002d80
// atexit destructor of AnimatedTextureClass
