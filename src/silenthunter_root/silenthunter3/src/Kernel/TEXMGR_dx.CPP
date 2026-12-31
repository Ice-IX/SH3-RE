// TEXMGR_dx.CPP - Kernel.dll's texture manager (__FILE__ ".\TEXMGR_dx.CPP"), 0x100194f0-0x1001bd5f
// (see the notes at the end of the file).
#define KERNEL_NO_INPUT
#define KERNEL_NO_ANSWER
#define KERNEL_NO_LIGHTS
#define KERNEL_GLI_IMAGE
#include <stdlib.h>
#include <string.h>
#include "KernelImpl_D3D.h"
#include "LoadTimes.h"                // [Debug] LoadTimeLog: the time of each TGA texture

#include "../ModApi/ModFilterHooks.h"   // SH3F_TEXTURE_LOAD (the mod API, 0.13; nothing without it). Statics, data tables: at the end of the file
extern PixelFormat DefPixelFormat; extern D3DFORMAT TexFormatTable[45];
void GrabScreen(IDirect3DSurface9 *dst, int dx, int dy, int x, int y, int w, int h);
void UploadSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, int fmt, unsigned char *src, int stride);
int ScaleImage(int fmt, int w, int h, unsigned char *src, int nw, int nh, unsigned char *dst);
D3DFORMAT ChooseFormat(D3DFORMAT fmt, DWORD usage, bool uncompressed, D3DRESOURCETYPE rtype); static D3DFORMAT SH3ModTextureFormat(sTexture *t, D3DFORMAT f, int type);
// bits per pixel of a device format (1.4b inlines it in Load/ReadSurface/WriteSurface)
static __forceinline int BitsPerPixel(D3DFORMAT f) { for (unsigned int i = 0; i < 39; i++) if (TexFormats[i] == f) return FormatColorBits[i]; return 0; }
// FUNCTION: KERNEL 0x10019530
gliGenericImage::~gliGenericImage()
{
    EngFree(cmap);
    EngFree(pixels);
}
// FUNCTION: KERNEL 0x100195e0 gliGenericImage::operator= (= sTextureManager::operator= by ICF)

// FUNCTION: KERNEL 0x10019610
sTexture::sTexture(char *n, char *d, MatFlag flags, TexFormat tf, int w, int h, DataFormat df, TexType tt,
                   int dep, sRuntimeInstance **list, bool load)
    : sRefTarget(list)
{
    matFlags = flags;
    type = tt;
    if (tt == 2)
        depth = 6;
    else if (tt == 0)
        depth = 1;
    else
        depth = dep;
    texFormat = df != 6
        ? (TexFormat)(tf & ~0x40)
        : tf;
    dataSize = 0;
    if (n) {
        name = new(__FILE__, __LINE__) char[strlen(n) + 1];
        strcpy(name, n);
    }
    pixels = d;
    dataFormat = df;
    width = w;
    height = h;
    used = false;
    data = 0;
    renderTarget = true;
    if (dep) {
        renderTarget = false;
        data = new(__FILE__, __LINE__) sTexData;
        if (load) {
            ActivateMaterial(0, false);
            Load();
        }
    }
}
// FUNCTION: KERNEL 0x10019770 sTexture::`vector deleting destructor'
// (the dtor is a header inline: Kernel.h's DLL view)

// FUNCTION: KERNEL 0x100197b0
void sTexture::Release()
{
    sTexData *d = (sTexData *)data;
    for (int i = 0; i < sTextureManager::NumTMU; i++)
        if (Tex.active[i] == this)
            Tex.SetActive(0, i);
    if (d) {
        if (d->tex)
            d->tex->Release();
        if (d->depthSurf)
            d->depthSurf->Release();
        if (d->depthTex)
            d->depthTex->Release();
        d->tex = 0;
        d->depthTex = 0;
        STAB_DO(d->depthSurf = 0)     // A2-CPK-01: no stale surface for a later Release / ResetDevice
    }
    renderTarget = false;
}
// FUNCTION: KERNEL 0x10019840 (a vertical-cross cube face and its mips: level 1 at skip, then w * bytes)
void UploadMipChain(sTexture *t, int face, int bytes, int fmt, int skip, unsigned char *src, int w, int h)
{
    IDirect3DBaseTexture9 *tex = ((sTexData *)t->data)->tex;
    int w0 = w;
    for (int level = 0;; level++) {
        IDirect3DSurface9 *s = 0;
        if (t->type == 2)
            ((IDirect3DCubeTexture9 *)tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)face, level, &s);
        else
            ((IDirect3DTexture9 *)tex)->GetSurfaceLevel(level, &s);
        UploadSurface(s, 0, 0, w, h, fmt, src, w0);
        s->Release();
        if (w == 1 && h == 1)
            break;
        if (level) src += w * bytes; else src += skip;
        // next mip level: halve each dimension down to 1
        w = w == 1 ? 1 : w >> 1;
        h = h == 1 ? 1 : h >> 1;
    }
}
// A2-CPK-02 (fixes on): a creation that failed in sTexture::Load leaves no render target behind, so Update calls
// Load again instead of GetSurfaceLevel on NULL, and a texture or depth buffer that was created is released (the
// next Load would overwrite the pointers).
static void StabLoadFailed(sTexture *t)
{
    sTexData *d = (sTexData *)t->data;
    if (d->tex) { d->tex->Release(); d->tex = 0; }
    if (d->depthSurf) { d->depthSurf->Release(); d->depthSurf = 0; }
    if (d->depthTex) { d->depthTex->Release(); d->depthTex = 0; }
    t->renderTarget = false;
}
// FUNCTION: KERNEL 0x10019910 (creates the device texture; DataFormat 2: TGA image, 3: screen copy, 6: render target)
bool sTexture::Load()
{
    static D3DFORMAT TexFormatTable[45] = { (D3DFORMAT)0x0, (D3DFORMAT)0x17, (D3DFORMAT)0x17, (D3DFORMAT)0x1a, (D3DFORMAT)0x19, (D3DFORMAT)0x1a, (D3DFORMAT)0x1c, (D3DFORMAT)0x32, (D3DFORMAT)0x14, (D3DFORMAT)0x15, (D3DFORMAT)0x33, (D3DFORMAT)0x34, (D3DFORMAT)0x17, (D3DFORMAT)0x72, (D3DFORMAT)0x73, (D3DFORMAT)0x74, (D3DFORMAT)0x6f, (D3DFORMAT)0x70, (D3DFORMAT)0x71, (D3DFORMAT)0x3c, (D3DFORMAT)0x3f, (D3DFORMAT)0x40, (D3DFORMAT)0x6e, (D3DFORMAT)0x31545844, (D3DFORMAT)0x31545844, (D3DFORMAT)0x33545844, (D3DFORMAT)0x31545844, (D3DFORMAT)0x33545844, (D3DFORMAT)0x35545844, (D3DFORMAT)0x31545844, (D3DFORMAT)0x31545844, (D3DFORMAT)0x35545844, (D3DFORMAT)0x35545844, (D3DFORMAT)0x33545844, (D3DFORMAT)0x17, (D3DFORMAT)0x72, (D3DFORMAT)0x73, (D3DFORMAT)0x74, (D3DFORMAT)0x6f, (D3DFORMAT)0x70, (D3DFORMAT)0x71, (D3DFORMAT)0x3c, (D3DFORMAT)0x3f, (D3DFORMAT)0x40, (D3DFORMAT)0x6e };   // [compressed * 22 + TexFormat & 0x3f] (0x1006958c)
    int dfmt = dataFormat;
    sTexData *d = (sTexData *)data;
    if (renderTarget == true) return true;
    LONGLONG ltT0 = g_krnLtOn && dataFormat == 2 ? LtNow() : 0;     // [Debug] LoadTimeLog (LoadTimes.h)
    if (sCamera::DepthBits != 16) {
        TexFormatTable[34] = D3DFMT_A8R8G8B8;
        TexFormatTable[12] = D3DFMT_A8R8G8B8;
    }
    if (!*(void * volatile *)&pixels && dataFormat != 3 && dataFormat != 6) return false;   // pixels read afresh here (volatile), as 1.4b
    int fi = texFormat & 0x3f;
    int tf = texFormat;
    if (!sTextureManager::bGenericCompression || dataFormat == 3 || dataFormat == 6)
        tf = fi;
    D3DFORMAT fmt;
    if (fi > 0 && fi <= 22)
        fmt = TexFormatTable[(tf >> 7) * 22 + fi];
    else if (matFlags & 1)
        fmt = TexFormatTable[(tf >> 7) * 22 + 5];
    else
        fmt = TexFormatTable[(tf >> 7) * 22 + 2];
    unsigned int flags = matFlags;
    if (!sTexture::bAutoMipMap && (flags & 0x104) == 0x104) flags &= ~0x104;
    unsigned int *buf;
    bool cross;
    if (dataFormat == 6) {
        renderTarget = true;
        width = ValidDim(width);
        height = ValidDim(height);
        DWORD usage = D3DUSAGE_RENDERTARGET;
        if ((flags & 0x104) == 0x104)
            usage = D3DUSAGE_RENDERTARGET | D3DUSAGE_AUTOGENMIPMAP;
        D3DFORMAT f = ChooseFormat(fmt, usage, false, type == 2 ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE);
        if (!f && (usage & D3DUSAGE_AUTOGENMIPMAP)) {
            flags &= ~0x104;
            usage = D3DUSAGE_RENDERTARGET;
            f = ChooseFormat(fmt, usage, false, type == 2 ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE);
        }
        IDirect3DSurface9 *s; STAB_DO(s = 0)     // KRN-07: no surface when the creation failed
        if (type == 2) {
            pD3DDevice->CreateCubeTexture(width, ~(flags >> 2) & 1, usage, f, D3DPOOL_DEFAULT, (IDirect3DCubeTexture9 **)&d->tex, 0);
            STAB_DO(if (d->tex) ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, 0, &s)) STAB_ORIG(((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, 0, &s))     // KRN-07
        } else {
            pD3DDevice->CreateTexture(width, height, ~(flags >> 2) & 1, usage, f, D3DPOOL_DEFAULT, (IDirect3DTexture9 **)&d->tex, 0);
            STAB_DO(if (d->tex) ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s)) STAB_ORIG(((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s))     // KRN-07
        }
        if ((texFormat & 0x40) || fi == 12) {
            D3DFORMAT z = FindDepthFormat(sCamera::ColorBits, f, sCamera::StencilBits != 0, D3DRTYPE_TEXTURE);
            if (z) {
                pD3DDevice->CreateTexture(width, height, 1, D3DUSAGE_DEPTHSTENCIL, z, D3DPOOL_DEFAULT, &d->depthTex, 0);
                if (d->depthTex) d->depthTex->GetSurfaceLevel(0, &d->depthSurf);
            } else if ((z = FindDepthFormat(sCamera::ColorBits, f, sCamera::StencilBits != 0, D3DRTYPE_SURFACE)) != 0)
                pD3DDevice->CreateDepthStencilSurface(width, height, z, D3DMULTISAMPLE_NONE, 0, TRUE, &d->depthSurf, 0);
        }
        D3DSURFACE_DESC desc;
        STAB_DO(if (!s) { StabLoadFailed(this); dataSize = 0; goto done; }) s->GetDesc(&desc);     // KRN-07: CreateTexture failed (VRAM, format): no texture, Load returns false; A2-CPK-02: not a render target
        dataSize = depth * BitsPerPixel(desc.Format) * desc.Height * desc.Width >> 3;
        s->Release();
        if (flags & 4) dataSize = dataSize * 4 / 3;
        if (d->depthSurf) {
            d->depthSurf->GetDesc(&desc);
            dataSize += BitsPerPixel(desc.Format) * desc.Height * desc.Width >> 3;
        }
        goto done;
    }
    if (dataFormat == 2) {
        gliGenericImage *img = gliReadTGA((char *)pixels);
        if (!img) goto done;
        // the image's size replaces the requested one
        int n = (width = img->width) * (height = img->height);
        buf = (unsigned int *)img->pixels;
        switch (img->format) {
        case 1:
            // 8-bit grey: expanded to opaque 32-bit pixels when the texture is colour keyed (flags 0x40, the key test needs all three channels),
            // otherwise kept as 8-bit data (DataFormat 1).
            if (flags & 0x40) {
                dfmt = 0;
                buf = new(__FILE__, __LINE__) unsigned int[n];
                for (int i = 0; i < n; i++)
                    buf[i] = img->pixels[i] * 0x10101 + 0xff000000;
            } else dfmt = 1;
            break;
        case 0: dfmt = 0; break;
        case 2:
            if (flags & 0x40) {
                dfmt = 0;
                // opaque 32-bit pixels
                buf = new(__FILE__, __LINE__) unsigned int[n];
                unsigned int *p = buf;
                for (int i = 0; i < n * 3; i += 3)
                    *p++ = ((0xff00 + img->pixels[i + 2]) * 256 + img->pixels[i + 1]) * 256 + img->pixels[i];
            } else dfmt = 5;
            break;
        case 3: {
            dfmt = 0;
            buf = new(__FILE__, __LINE__) unsigned int[n];
            unsigned char *p = (unsigned char *)buf;
            for (int i = 0; i < n; i++, p += 4) {
                unsigned char *c = img->cmap + STAB_SEL(img->pixels[i] < img->cmapEntries ? img->pixels[i] : img->cmapEntries - 1, img->pixels[i]) * 3;     // K-gliReadTGA: a palette index past the colour map
                *(unsigned short *)p = *(unsigned short *)c;
                p[2] = c[2];
                p[3] = 0xff;
            }
            break;
        }
        }
        if (buf == (unsigned int *)img->pixels)
            img->pixels = 0;
        delete img;
        int h = height, dep = depth;
        int rows = h / dep;
        int r3 = rows * 2 / 3;
        cross = (flags & 4) && width == 1 << Log2(width) && r3 == 1 << Log2(r3) && rows % 3 == 0;
        int w = width;
        int maxd = sTexture::maxdimensions;
        if (w != 1 << Log2(w) || (!cross && rows != 1 << Log2(rows)) || w > maxd || rows > maxd ||
            (!sTextureManager::bGenericCompression && (texFormat & 0x80) && rows + w >= 0x100)) {
            int nh = h;
            int nw = ValidDim(w);
            if (cross) {
                if (nh * 2 > dep * sTexture::maxdimensions * 3)
                    do
                        nh >>= 1;
                    while (nh * 2 > depth * sTexture::maxdimensions * 3);
            } else
                nh = ValidDim(rows) * dep;
            if (!sTextureManager::bGenericCompression && (texFormat & 0x80)) {
                if (nw >= 0x80)
                    nw >>= 1;
                if (nh / dep >= 0x80)
                    nh >>= 1;
            }
            if (w != nw || h != nh)
                ScaleImage(dfmt, w, h, (unsigned char *)buf, nw, nh, 0);
            width = nw;
            height = nh;
        }
    } else {
        int h = height;
        int r3 = h * 2 / 3;
        cross = (flags & 4) && width == 1 << Log2(width) && r3 == 1 << Log2(r3) && h % 3 == 0;
        width = ValidDim(width);
        height = depth * height;
        buf = (unsigned int *)pixels;
    }
    if (cross)
        height = height * 2 / 3;
    height = ValidDim(height / depth);
    renderTarget = true;
    if (type != 2 || width == height) {
        int bytes = DataFormatBytes[dfmt];
        if ((flags & 0x40) && (dfmt == 0 || dfmt == 4)) {
            unsigned int *p = buf;
            unsigned int key = *p & 0xffffff;
            unsigned int n = width * depth * height;
            if (cross)
                n = n * 3 / 2;
            for (; n > 0; n--, p++)
                if ((*p & 0xffffff) == key)
                    *p = key;
            if (fmt == D3DFMT_R8G8B8 || fmt == D3DFMT_R5G6B5)
                fmt = D3DFMT_A1R5G5B5;
            else if (fmt == D3DFMT_L8)
                fmt = D3DFMT_A4L4;
        }
        int slice = width * bytes * height;
        int total = depth * slice;
        if (type == 1 && !sTexture::b3DTexAvailable) {
            depth = 1;
            type = 0;
        }
        DWORD usage = 0;
        D3DPOOL pool = D3DPOOL_MANAGED;
        D3DFORMAT f;
        if (dataFormat == 3) {
            f = PresentParams.BackBufferFormat;
            usage = D3DUSAGE_RENDERTARGET;
            pool = D3DPOOL_DEFAULT;
        } else {    // (the mod API's SH3F_TEXTURE_LOAD: not for render targets)
            f = ChooseFormat(fmt, 0, width < 4 || height < 4, D3DRTYPE_TEXTURE); SH3MOD_TEXTURE_FORMAT(this, f, type) }
        if ((flags & 0x104) == 0x104) {
            if (pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, D3DUSAGE_AUTOGENMIPMAP,
                                        type == 2 ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE, f) == D3D_OK)
                usage = D3DUSAGE_AUTOGENMIPMAP;
            else
                flags &= ~0x104;
        }
        IDirect3DSurface9 *s; STAB_DO(s = 0)     // KRN-07: no surface when the creation failed
        if (type == 2) {
            pD3DDevice->CreateCubeTexture(width, ~(flags >> 2) & 1, usage, f, pool, (IDirect3DCubeTexture9 **)&d->tex, 0);
            STAB_DO(if (d->tex) ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, 0, &s)) STAB_ORIG(((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, 0, &s))     // KRN-07
        } else {
            pD3DDevice->CreateTexture(width, height, ~(flags >> 2) & 1, usage, f, pool, (IDirect3DTexture9 **)&d->tex, 0);
            STAB_DO(if (d->tex) ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s)) STAB_ORIG(((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s))     // KRN-07
        }
        D3DSURFACE_DESC desc;
        STAB_DO(if (!s) { if ((void *)buf != pixels) EngFree(buf); StabLoadFailed(this); dataSize = 0; goto done; }) s->GetDesc(&desc);     // KRN-07: CreateTexture failed (VRAM, format): no texture, Load returns false; A2-CPK-02: not a render target
        dataSize = depth * BitsPerPixel(desc.Format) * desc.Height * desc.Width >> 3;
        s->Release();
        int mip = flags & 4;
        if (mip)
            dataSize = dataSize * 4 / 3;
        unsigned char *src = (unsigned char *)buf;
        int off = 0;
        for (int i = 0; i < depth; i++, off += slice, src += slice) {
            if (mip) {
                if (cross) {
                    UploadMipChain(this, i, bytes, dfmt, (off >> 1) + total, src, width, height);
                    continue;
                } else if (dataFormat != 3) {
                    if (type == 2)
                        ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)i, 0, &s);
                    else
                        ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s);
                    UploadSurface(s, 0, 0, width, height, dfmt, src, 0);
                    D3DXFilterTexture(d->tex, 0, 0, D3DX_FILTER_BOX);
                } else {
                    int w = width, h = height;
                    for (int level = 0;; level++) {
                        if (type == 2)
                            ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)i, level, &s);
                        else
                            ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(level, &s);
                        GrabScreen(s, 0, 0, 0, 0, w, h);
                        s->Release();
                        if (w == 1) { if (h == 1) break; } else w >>= 1;
                        if (h != 1)
                            h >>= 1;
                    }
                    continue;
                }
            } else {
                if (type == 2)
                    ((IDirect3DCubeTexture9 *)d->tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)i, 0, &s);
                else
                    ((IDirect3DTexture9 *)d->tex)->GetSurfaceLevel(0, &s);
                if (dataFormat == 3)
                    GrabScreen(s, 0, 0, 0, 0, width, height);
                else
                    UploadSurface(s, 0, 0, width, height, dfmt, src, 0);
            }
            s->Release();
        }
    }
    if ((void *)buf != pixels)
        EngFree(buf);
done:
    d->addressU = d->addressV = (flags & 0x20) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP;
    DWORD filter = (flags & 8) ? D3DTEXF_LINEAR : D3DTEXF_POINT;
    d->magFilter = filter;
    d->anisotropy = sTexture::CrtMaxAnisotropy;
    d->mipFilter = (flags & 4) ? filter : D3DTEXF_NONE;
    if (sTexture::CrtMaxAnisotropy > 1.0f && sTexture::MaxMaxAnisotropy > 1.0f && (flags & 0x80))
        d->minFilter = D3DTEXF_ANISOTROPIC;
    else
        d->minFilter = filter;
    d->autoMip = (flags & 0x104) != 0;
    STAB_DO(if (!d->tex) d->autoMip = false)     // A2-CPK-02: no GenerateMipSubLevels on a texture that was not created
    if (ltT0)
        KrnLtFile(LT_TEXTURE, name, dataSize, LtNow() - ltT0, 0);
    return dataSize != 0;
}

// FUNCTION: KERNEL 0x1001a610
void sTexture::Update(int x, int y, int w, int h, int sx, int sy, int stride, int level, int face)
{
    if (!renderTarget) {
        Load();
        return;
    }
    IDirect3DSurface9 *s = 0;
    STAB_RET(!((sTexData *)data)->tex)     // A2-CPK-02: the creation failed
    if (dataFormat == 0 || dataFormat == 1 || dataFormat == 3 || dataFormat == 4 || dataFormat == 5) {
        if (type == 2)
            ((IDirect3DCubeTexture9 *)((sTexData *)data)->tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)face, level, &s);
        else
            ((IDirect3DTexture9 *)((sTexData *)data)->tex)->GetSurfaceLevel(level, &s);

        if (dataFormat != 3)
            UploadSurface(s, x, y, w, h, dataFormat,
                          (unsigned char *)pixels + (sy * stride + sx) * DataFormatBytes[dataFormat], stride);
        else
            GrabScreen(s, x, y, sx, sy, w, h);
        s->Release();
    }
}

// FUNCTION: KERNEL 0x1001a700
void sTexture::UpdateMipMap()
{
    sTexData *d = (sTexData *)data;
    STAB_RET(!d || !d->tex)     // A2-CPK-02: the creation failed
    if (d->autoMip)
        d->tex->GenerateMipSubLevels();
}

void ReadSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, void *dst, PixelFormat *pf);

// FUNCTION: KERNEL 0x1001a720
void sTexture::GetPixels(void *dst, int level, int face, PixelFormat *pf, DataType *dt)
{
    if (!pf)
        pf = &DefPixelFormat;
    else if (*pf == 0)
        *pf = DefPixelFormat;
    else if (*pf == 7)
        *pf = (PixelFormat)5;
    if (dt)
        *dt = DataType_UnsignedByte;
    if (dst) {
        IDirect3DSurface9 *s;
        int cube = type;
        IDirect3DBaseTexture9 *tex = ((sTexData *)data)->tex;
        if (cube == 2)
            ((IDirect3DCubeTexture9 *)tex)->GetCubeMapSurface((D3DCUBEMAP_FACES)face, level, &s);
        else
            ((IDirect3DTexture9 *)tex)->GetSurfaceLevel(level, &s);
        ReadSurface(s, 0, 0, 0x10000, -0x10000, dst, pf);
        s->Release();
    }
}

// A size the device accepts: clamped to maxdimensions, rounded down to a power of two unless
// the texture may keep any size (a plain non-mipmapped clamped texture with no compression).
// FUNCTION: KERNEL 0x1001a7c0
int sTexture::ValidDim(int n)
{
    if (n > maxdimensions)
        n = maxdimensions;
    if (!bForcePow2 && type == 0 && (matFlags & 0x24) == 0x20 && !(texFormat & 0x80))
        return n;
    return 1 << Log2(n);
}

// FUNCTION: KERNEL 0x1001a820
__declspec(noinline) sTexture *sTextureManager::GetTexture(char *n)
{
    for (sTexture *t = sTexture::globallist; t; t = (sTexture *)t->next)
        if (t->name && !_strcmpi(t->name, n))
            return t;
    return 0;
}

// FUNCTION: KERNEL 0x1001a860
sTexture *sTextureManager::AddTexture(char *name, char *path, MatFlag flags, TexFormat tf, int w, int h,
                                      DataFormat df, TexType tt, int dep, bool load)
{
    if (tt == 2 && !sTexture::bCubeMapAvailable)
        return 0;
    if (df == 6 || df == 3) {
        if (!ChooseFormat(D3DFMT_R5G6B5, D3DUSAGE_RENDERTARGET, false, D3DRTYPE_SURFACE))
            return 0;
        if (df == 3 && PresentParams.MultiSampleType)
            return 0;
    }
    if (tf == 12 && pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, D3DUSAGE_DEPTHSTENCIL,
                                            D3DRTYPE_TEXTURE, PresentParams.AutoDepthStencilFormat))
        return 0;
    sTexture *t = GetTexture(name);
    if (!t)
        t = new(__FILE__, __LINE__) sTexture(name, path, flags, tf, w, h, df, tt, dep,
                                             (sRuntimeInstance **)&sTexture::globallist, load);
    return t;
}

// FUNCTION: KERNEL 0x1001a970
void sTextureManager::Init()
{
    for (int i = 0; i < NumTMU; i++)
        Tex.SetActive(0, i);
}

// FUNCTION: KERNEL 0x1001a9b0
// (1.4b always calls it, e.g. SetRenderTarget)
__declspec(noinline) void sTextureManager::MakeActive(sTexture *t, int stage)
{
    sTexData *d;
    if (restoreCallback)
        restoreCallback(t, stage);
    sTexData *c = &TextureStages[stage];
    if (t) {
        d = (sTexData *)t->data;
        IDirect3DBaseTexture9 *bt;
        if ((t->texFormat & 0x3f) == 12)
            bt = d->depthTex;
        else
            bt = d->tex;
        pD3DDevice->SetTexture(stage, bt);
        if (c->minFilter != d->minFilter)
            pD3DDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, d->minFilter);
        if (c->mipFilter != d->mipFilter)
            pD3DDevice->SetSamplerState(stage, D3DSAMP_MIPFILTER, d->mipFilter);
        if (c->magFilter != d->magFilter)
            pD3DDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, d->magFilter);
        if (c->addressU != d->addressU)
            pD3DDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, d->addressU);
        if (c->addressV != d->addressV)
            pD3DDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, d->addressV);
        float aniso = c->anisotropy;
        *c = *d;
        c->tex = bt;
        if ((t->matFlags & 0x80) && aniso != d->anisotropy) {
            float f = d->anisotropy + 8388608.0f;
            pD3DDevice->SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, *(DWORD *)&f & 0x7fffff);
        } else
            c->anisotropy = aniso;
    } else {
        c->tex = 0;
        pD3DDevice->SetTexture(stage, 0);
    }
    active[stage] = t;
}

// FUNCTION: KERNEL 0x1001ab50
void sTextureManager::InitEval()
{
    for (sTexture *t = sTexture::globallist; t; t = (sTexture *)t->next)
        t->used = false;
}

// FUNCTION: KERNEL 0x1001ab70
int sTextureManager::Eval()
{
    int n = 0;
    for (sTexture *t = sTexture::globallist; t; t = (sTexture *)t->next)
        if (t->used)
            n += t->dataSize;
    return (n + 0x200) >> 10;
}


// Copies the rectangle (x, y, w, |h|) of a surface into dst in the PixelFormat *pf; h > 0 reads
// the rows bottom-up (OpenGL order).
// FUNCTION: KERNEL 0x1001aba0
void ReadSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, void *dst, PixelFormat *pf)
{
    // bytes per pixel of the PixelFormats of GetPixels/GetScreenPixels (0x10069554)
    static int PixelFormatBytes[14] = { 1, 1, 1, 1, 1, 3, 4, 2, 1, 3, 4, 2, 4, 1 };
    unsigned char line[0x4000];
    unsigned char *out = (unsigned char *)dst;
    D3DSURFACE_DESC desc;
    s->GetDesc(&desc);
    int bpp = BitsPerPixel(desc.Format) >> 3;
    int dir = h < 0 ? 1 : -1;
    if (w >= (int)desc.Width)
        w = desc.Width;
    h = abs(h) < (int)desc.Height ? abs(h) : desc.Height;


    RECT r;
    r.left = x;
    r.top = desc.Height - y - h;
    r.right = x + w;
    r.bottom = desc.Height - y;
    D3DLOCKED_RECT lr;
    s->LockRect(&lr, &r, D3DLOCK_READONLY);
    if (!lr.pBits)
        return;
    unsigned char *src = dir < 0 ? (unsigned char *)lr.pBits + (h - 1) * lr.Pitch : (unsigned char *)lr.pBits;
    dir *= lr.Pitch;
    unsigned char r8, g8, b8, a8;
    for (int row = h; row > 0; row--) {
        memcpy(line, src, bpp * w);
        src += dir;
        unsigned char *p = line;
        for (int n = w; n > 0; n--) {
            a8 = 0xff;
            switch (desc.Format) {
            case D3DFMT_A8R8G8B8:
                a8 = p[3];
            case D3DFMT_R8G8B8:
            case D3DFMT_X8R8G8B8:
                b8 = p[0];
                g8 = p[1];
                r8 = p[2];
                break;
            case D3DFMT_R5G6B5:
                r8 = p[1] & 0xf8;
                g8 = (*(unsigned short *)p >> 3) & 0xfc;
                b8 = p[0] << 3;
                break;
            case D3DFMT_A1R5G5B5:
                if (!(p[1] & 0x80))
                    a8 = 0;
            case D3DFMT_X1R5G5B5:
                g8 = (p[0] >> 3) & 7;
                b8 = p[0] & 0x1f;
                r8 = p[1] & 0x7c;
                break;
            case D3DFMT_A4R4G4B4:
                a8 = p[1] & 0xf0;
            case D3DFMT_X4R4G4B4:
                b8 = p[0];
                r8 = p[1];
                g8 = b8 & 0xf0;
                b8 <<= 4;
                r8 <<= 4;
                break;
            case D3DFMT_A2B10G10R10:
                r8 = (unsigned char)(*(unsigned int *)p >> 2);
                g8 = (unsigned char)(*(unsigned int *)p >> 12);
                b8 = (unsigned char)(*(unsigned int *)p >> 22);
                a8 = (*(unsigned int *)p >> 30) & 3;
                break;
            case D3DFMT_A8R3G3B2:
                a8 = p[1];
            case D3DFMT_R3G3B2:
                b8 = p[0];
                r8 = b8 & 0xe0;
                g8 = (b8 & 0xfc) << 3;
                b8 <<= 6;
                break;
            case D3DFMT_A8L8:
                a8 = p[1];
            case D3DFMT_L8:
                r8 = p[0];
                b8 = 0;
                g8 = 0;
                break;
            case D3DFMT_A4L4:
                a8 = p[0];
                r8 = a8 << 4;
                a8 &= 0xf0;
                b8 = 0;
                g8 = 0;
                break;
            case D3DFMT_A8:
                a8 = p[0];
                b8 = 0;
                g8 = 0;
                r8 = 0;
                break;
            }
            switch (*pf) {
            case 1:
                *out = r8;
                break;
            case 2:
                *out = g8;
                break;
            case 3:
                *out = b8;
                break;
            case 4:
                *out = a8;
                break;
            case 6:
                out[3] = a8;
            case 5:
                out[0] = r8;
                out[1] = g8;
                out[2] = b8;
                break;
            case 10:
                out[3] = a8;
            case 9:
                out[0] = b8;
                out[1] = g8;
                out[2] = r8;
                break;
            case 11:
                out[1] = a8;
            case 8:
                *out = (unsigned int)(r8 + b8 * 2 + g8) >> 2;
                break;
            }
            p += bpp;
            out += PixelFormatBytes[*pf];
        }
    }
    s->UnlockRect();
}

// FUNCTION: KERNEL 0x1001af30
void GetScreenPixels(int x, int y, int w, int h, void *dst, PixelFormat *pf, DataType *dt)
{
    if (!pf)
        pf = &DefPixelFormat;
    else if (*pf == 0)
        *pf = DefPixelFormat;
    else if (*pf == 7)
        *pf = (PixelFormat)5;
    if (dt)
        *dt = DataType_UnsignedByte;
    if (dst) {
        IDirect3DSurface9 *s = 0;
        pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s);
        ReadSurface(s, x, y, w, h, dst, pf);
        s->Release();
    }
}

// First format of list the device accepts with this usage and resource type, 0 if none.
// FUNCTION: KERNEL 0x1001afc0
D3DFORMAT FirstSupported(const D3DFORMAT *list, int count, DWORD usage, D3DRESOURCETYPE rtype)
{
    D3DFORMAT f = D3DFMT_UNKNOWN;
    for (int i = 0; i < count; i++)
        if (pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, usage, rtype, list[i]) == D3D_OK) {
            f = list[i];
            break;
        }
    return f;
}

// Fallback lists of ChooseFormat (.rdata 0x100564a8-0x1005677b)
extern const D3DFORMAT ListR5G6B5[15];
extern const D3DFORMAT ListA4R4G4B4[15];
extern const D3DFORMAT ListA1R5G5B5[15];
extern const D3DFORMAT ListL8[15];
extern const D3DFORMAT ListR8G8B8[15];
extern const D3DFORMAT ListA8R8G8B8[15];
extern const D3DFORMAT ListA8L8[15];
extern const D3DFORMAT ListA4L4[15];
extern const D3DFORMAT ListA8[15];
extern const D3DFORMAT ListR32F[8];
extern const D3DFORMAT ListG32R32F[6];
extern const D3DFORMAT ListA32B32G32R32F[3];
extern const D3DFORMAT ListR16F[8];
extern const D3DFORMAT ListG16R16F[6];
extern const D3DFORMAT ListA16B16G16R16F[3];
extern const D3DFORMAT ListV8U8[4];
extern const D3DFORMAT ListV16U16[4];
extern const D3DFORMAT ListQ8W8V8U8[2];
extern const D3DFORMAT ListQ16W16V16U16[2];

// The format to create for fmt: the first one of its fallback list the device supports.
// Compressed formats are kept unless uncompressed (a dimension below 4); float and bump formats
// fall back to other float/bump formats, then to A8R8G8B8.
// FUNCTION: KERNEL 0x1001b010
D3DFORMAT ChooseFormat(D3DFORMAT fmt, DWORD usage, bool uncompressed, D3DRESOURCETYPE rtype)
{
    D3DFORMAT f;
    for (;;) {
        switch (fmt) {
        case D3DFMT_R16F:
            if ((f = FirstSupported(ListR16F, 8, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_V8U8:
            if ((f = FirstSupported(ListV8U8, 4, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_G16R16F;
            break;
        case D3DFMT_Q8W8V8U8:
            if ((f = FirstSupported(ListQ8W8V8U8, 2, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A16B16G16R16F;
            break;
        case D3DFMT_V16U16:
            if ((f = FirstSupported(ListV16U16, 4, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_G16R16F;
            break;
        case D3DFMT_Q16W16V16U16:
            if ((f = FirstSupported(ListQ16W16V16U16, 2, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A16B16G16R16F;
            break;
        case D3DFMT_G16R16F:
            if ((f = FirstSupported(ListG16R16F, 6, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_G32R32F:
            if ((f = FirstSupported(ListG32R32F, 6, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_R32F:
            if ((f = FirstSupported(ListR32F, 8, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_A16B16G16R16F:
            if ((f = FirstSupported(ListA16B16G16R16F, 3, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_A32B32G32R32F:
            if ((f = FirstSupported(ListA32B32G32R32F, 3, usage, rtype)) != 0)
                return f;
            fmt = D3DFMT_A8R8G8B8;
            break;
        case D3DFMT_R5G6B5:
            return FirstSupported(ListR5G6B5, 15, usage, rtype);
        case D3DFMT_A8:
            return FirstSupported(ListA8, 15, usage, rtype);
        case D3DFMT_R8G8B8:
            return FirstSupported(ListR8G8B8, 15, usage, rtype);
        case D3DFMT_A8R8G8B8:
            return FirstSupported(ListA8R8G8B8, 15, usage, rtype);
        case D3DFMT_L8:
            return FirstSupported(ListL8, 15, usage, rtype);
        case D3DFMT_A4L4:
            return FirstSupported(ListA4L4, 15, usage, rtype);
        case D3DFMT_A8L8:
            return FirstSupported(ListA8L8, 15, usage, rtype);
        case D3DFMT_DXT3:
        case D3DFMT_DXT5:
            if (!uncompressed)
                return fmt;
        case D3DFMT_A4R4G4B4:
            return FirstSupported(ListA4R4G4B4, 15, usage, rtype);
        case D3DFMT_DXT1:
            if (!uncompressed)
                return fmt;
        case D3DFMT_A1R5G5B5:
            return FirstSupported(ListA1R5G5B5, 15, usage, rtype);
        default:
            return D3DFMT_UNKNOWN;
        }
    }
}

int WriteSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, int fmt, unsigned char *src, int stride);

// Writes w x h pixels of DataFormat fmt into the surface at (x, y), converting them itself when
// it knows the surface format, through D3DX otherwise.
// FUNCTION: KERNEL 0x1001b4c0
void UploadSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, int fmt, unsigned char *src, int stride)
{
    if (WriteSurface(s, x, y, w, h, fmt, src, stride) >= 0)
        return;
    D3DSURFACE_DESC desc;
    s->GetDesc(&desc);
    D3DFORMAT f = D3DFMT_L8;
    int bytes = 4;
    if (w > stride)
        stride = w;
    unsigned char *p = src;
    switch (fmt) {
    case 0: {
        unsigned char *q = src;
        unsigned char *d = p = new(__FILE__, __LINE__) unsigned char[w * h * 4];
        int n = 0;
        for (; q < src + stride * h * 4; q += 4, d += 4) {
            d[0] = q[2]; d[1] = q[1]; d[2] = q[0]; d[3] = q[3];
            if (++n == w) {
                n = 0; q += (stride - w) * 4;
            }
        }
        stride = w;
    }
    case 4:
        f = D3DFMT_A8R8G8B8;
        break;
    case 5: {
        unsigned char *q = src;
        unsigned char *d = p = new(__FILE__, __LINE__) unsigned char[w * h * 3];
        int n = 0;
        for (; q < src + stride * h * 3; q += 3, d += 3) {
            d[0] = q[2];
            d[1] = q[1];
            d[2] = q[0];
            if (++n == w) {
                n = 0;
                q += (stride - w) * 3;
            }
        }
        stride = w;
        f = D3DFMT_R8G8B8;
        bytes = 3;
        break;
    }
    case 1:
        f = D3DFMT_L8;
        bytes = 1;
        break;
    case 7:
        f = D3DFMT_A32B32G32R32F;
        bytes = 16;
        break;
    }
    RECT dr, sr;
    dr.left = x;
    dr.top = y;
    dr.right = x + w;
    dr.bottom = y + h;
    sr.left = 0;
    sr.top = 0;
    sr.right = w;
    sr.bottom = h;
    D3DXLoadSurfaceFromMemory(s, 0, &dr, p, f, stride * bytes, 0, &sr, D3DX_FILTER_NONE, 0);
    if (p != src)
        EngFree(p);
}

// Converts w x h pixels of DataFormat fmt (0: RGBA, 1: luminance, 4: BGRA, 5: RGB) into the
// surface at (x, y).  0: rectangle outside the surface, -1: surface format not handled.
// FUNCTION: KERNEL 0x1001b6f0
int WriteSurface(IDirect3DSurface9 *s, int x, int y, int w, int h, int fmt, unsigned char *src, int stride)
{
    D3DSURFACE_DESC desc;
    s->GetDesc(&desc);
    if (x < 0 || y < 0 || x + w > (int)desc.Width || y + h > (int)desc.Height)
        return 0;
    if (fmt != 7) {
        switch (desc.Format) {
        case D3DFMT_R8G8B8: case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_A8:
        case D3DFMT_X4R4G4B4: case D3DFMT_L8: case D3DFMT_A8L8: case D3DFMT_A4L4:
        case D3DFMT_V8U8: case D3DFMT_Q8W8V8U8:
            break;
        default:
            return -1;
        }
    }
    D3DLOCKED_RECT lr;
    s->LockRect(&lr, 0, D3DLOCK_NOSYSLOCK);
    int bpp = BitsPerPixel(desc.Format) >> 3;   // unused
    unsigned int r, g, b, a;
    for (int row = 0; row < h; row++) {
        unsigned char *line = (unsigned char *)lr.pBits + (row + y) * lr.Pitch;
        for (int i = x; i < x + w; i++) {
            switch (fmt) {
            case 0:
                r = src[0];
                g = src[1];
                b = src[2];
                a = src[3];
                src += 4;
                break;
            case 4:
                b = src[0];
                g = src[1];
                r = src[2];
                a = src[3];
                src += 4;
                break;
            case 5:
                r = src[0];
                g = src[1];
                b = src[2];
                a = 0xff;
                src += 3;
                break;
            case 1:
                r = g = b = src[0];
                a = 0xff;
                src++;
                break;
            }
            switch (desc.Format) {
            case D3DFMT_X1R5G5B5:
                a = 0;
            case D3DFMT_A1R5G5B5:
                a >>= 7;
                r >>= 3;
                g >>= 3;
                b >>= 3;
                ((unsigned short *)line)[i] = (unsigned short)((((((a << 5) | r) << 5) | g) << 5) | b);
                break;
            case D3DFMT_R5G6B5:
                r >>= 3;
                g >>= 2;
                b >>= 3;
                ((unsigned short *)line)[i] = (unsigned short)((((r << 6) | g) << 5) | b);
                break;
            case D3DFMT_X4R4G4B4:
                a = 0;
            case D3DFMT_A4R4G4B4:
                a >>= 4;
                r >>= 4;
                g >>= 4;
                b >>= 4;
                ((unsigned short *)line)[i] = (unsigned short)((((((a << 4) | r) << 4) | g) << 4) | b);
                break;
            case D3DFMT_L8:
                a = (g * 5 + b * 2 + r * 9) >> 4;
            case D3DFMT_A8:
                line[i] = (unsigned char)a;
                break;
            case D3DFMT_A8R8G8B8:
            case D3DFMT_X8R8G8B8:
                line[i * 4] = (unsigned char)b;
                line[i * 4 + 1] = (unsigned char)g;
                line[i * 4 + 2] = (unsigned char)r;
                line[i * 4 + 3] = (unsigned char)a;
                break;
            case D3DFMT_R8G8B8:
                line[i * 3] = (unsigned char)b;
                line[i * 3 + 1] = (unsigned char)g;
                line[i * 3 + 2] = (unsigned char)r;
                break;
            case D3DFMT_A8L8:
                line[i * 2] = (unsigned char)((g * 5 + b * 2 + r * 9) >> 4);
                line[i * 2 + 1] = (unsigned char)a;
                break;
            case D3DFMT_A4L4:
                line[i] = (unsigned char)((g * 5 + b * 2 + r * 9) >> 8) | (unsigned char)(a & 0xf0);
                break;
            case D3DFMT_V8U8:
                line[i * 2] = (unsigned char)(r + 0x80);
                line[i * 2 + 1] = (unsigned char)(g + 0x80);
                break;
            case D3DFMT_Q8W8V8U8:
                line[i * 4] = (unsigned char)(r + 0x80);
                line[i * 4 + 1] = (unsigned char)(g + 0x80);
                line[i * 4 + 2] = (unsigned char)(b + 0x80);
                line[i * 4 + 3] = (unsigned char)(a + 0x80);
                break;
            }
        }
        if (stride)
            src += DataFormatBytes[fmt] * (stride - w < 0 ? 0 : stride - w);
    }
    s->UnlockRect();
    return 1;
}


// Resamples a w x h image to nw x nh (linear filter) into dst (src when 0).
// FUNCTION: KERNEL 0x1001bb40
int ScaleImage(int fmt, int w, int h, unsigned char *src, int nw, int nh, unsigned char *dst)
{
    // D3DFORMAT of each DataFormat for ScaleImage's scratch surface (0x10069538)
    static D3DFORMAT ScaleFormats[7] = {
        D3DFMT_A8R8G8B8, D3DFMT_L8, D3DFMT_L8, D3DFMT_L8, D3DFMT_A8R8G8B8, D3DFMT_R8G8B8, D3DFMT_A32B32G32R32F
    };
    IDirect3DSurface9 *s;
    pD3DDevice->CreateOffscreenPlainSurface(nw, nh, ScaleFormats[fmt], D3DPOOL_SCRATCH, &s, 0);
    RECT r;
    r.left = 0;
    r.top = 0;
    r.right = w;
    r.bottom = h;
    D3DXLoadSurfaceFromMemory(s, 0, 0, src, ScaleFormats[fmt], DataFormatBytes[fmt] * w, 0, &r, D3DX_FILTER_LINEAR, 0);
    D3DLOCKED_RECT lr;
    s->LockRect(&lr, 0, D3DLOCK_READONLY);
    memcpy(dst ? dst : src, lr.pBits, DataFormatBytes[fmt] * nw * nh);
    s->UnlockRect();
    s->Release();
    return 0;
}

// Copies the rectangle (x, y, w, h) of the render target (the back buffer when no texture is
// the target) into dst at (dx, dy); y counts from the bottom.
// FUNCTION: KERNEL 0x1001bc20
void GrabScreen(IDirect3DSurface9 *dst, int dx, int dy, int x, int y, int w, int h)
{
    IDirect3DSurface9 *src = 0;
    if (pRenderTargetSurface)
        src = pRenderTargetSurface;
    else MS_GRAB_SOURCE(src)    // (functional build with MSAA: the multisampled target, KernelImpl_D3D.h)
        pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &src);
    D3DSURFACE_DESC sd;
    src->GetDesc(&sd);
    if (x + w > 0 && y + h > 0 && x < (int)sd.Width && y < (int)sd.Height) {
        if (x < 0) {
            w = x + w;
            x = 0;
        }
        if (y < 0) {
            h = y + h;
            y = 0;
        }
        if (x + w > (int)sd.Width)
            w = sd.Width - x;
        if (y + h > (int)sd.Height)
            h = sd.Height - y;
        D3DSURFACE_DESC dd;
        dst->GetDesc(&dd);
        RECT sr, dr;
        sr.left = x;
        sr.top = sd.Height - y - h;
        sr.right = x + w;
        sr.bottom = sd.Height - y;
        dr.left = dx;
        dr.top = dd.Height - dy - h;
        dr.right = dx + w;
        dr.bottom = dd.Height - dy;
        pD3DDevice->StretchRect(src, &sr, dst, &dr, D3DTEXF_NONE);
    }
    if (!pRenderTargetSurface)
        src->Release();
}

extern const unsigned char FormatColorBits[39] = {
    16, 16, 16, 16, 16, 24, 32, 32, 32, 8, 16, 8, 16, 8, 8, 16, 16, 16, 32, 32, 32, 32, 32, 32,
    4, 8, 8, 8, 8, 32, 64, 128, 16, 32, 64, 16, 32, 32, 64
};
extern const unsigned char FormatStencilBits[39] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 4, 8, 8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
extern const unsigned char FormatDepthBits[39] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 16, 15, 24, 24, 24, 24, 32, 32,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
extern const unsigned char FormatAlphaBits[39] = {
    0, 0, 1, 0, 4, 0, 0, 8, 2, 0, 8, 0, 8, 4, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 4, 4, 4, 4, 0, 0, 32, 0, 0, 16, 0, 0, 0, 0
};

// Statics (see the notes at the end for their placement)
float sTexture::MaxMaxAnisotropy = 1.0f;
float sTexture::CrtMaxAnisotropy = 1.0f;
bool sTexture::bForcePow2 = true;
PixelFormat DefPixelFormat = (PixelFormat)6;
int sTextureManager::NumTMU = 1;
int sTexture::maxdimensions = 0;                    // 0x10077684
sTexture *sTexture::globallist = 0;                 // 0x10077688
bool sTexture::bCubeMapAvailable = 0;               // 0x1007768c
bool sTexture::b3DTexAvailable = 0;                 // 0x1007768d
bool sTexture::bAutoMipMap = 0;                     // 0x1007768e
bool sTexture::bProjectedBumpEnv = 0;               // 0x1007768f
bool sTextureManager::bGenericCompression = 0;      // 0x1007769c
bool sTextureManager::bS3TCCompression = 0;         // 0x1007769d
sTextureManager Tex;
sTexData TextureStages[4];


// ---------------------------------------------------------------------------------------------
// Notes
// * Object boundaries: TEXMGR_dx's code is 0x100194f0-0x1001bd5f (sTexture's header inlines
//   GetClassID/IsKindOf first, the static GrabScreen last); tga.cpp starts at 0x1001bd60 with
//   std_read, the function-pointer target of gliReadTGA.  The D3D surface helpers 0x1001b6f0,
//   0x1001bb40 and 0x1001bc20 belong here: TEXMGR calls them and their .data (ScaleFormats
//   0x10069538) precedes PixelFormatBytes 0x10069554.
// * Data placement: the .data statics 0x100686b0-0x100686c0 (anisotropy, bForcePow2,
//   DefPixelFormat, NumTMU) sit before the runtime object's bind hash 0x100686c4, and the
//   .rdata tables DataFormatBytes 0x10056488 / the ChooseFormat lists / TexFormats 0x10056780
//   before the runtime block 0x1005681c.  The .rdata tables are defined in OTLENG_dx.CPP, after
//   Identity; the .data statics are defined here.  The bit tables (FormatColorBits ..) are at
//   0x100568f4 in 1.4b, after sTexture's vftable.
// * FirstSupported (0x1001afc0): 1.4b inlines it at the ten `if ((f = ...) != 0)` sites and
//   calls it at the nine `return FirstSupported(...)` sites.

#if defined(SH3MOD_DLL)
// The mod API (step 8 WP7).  SH3F_TEXTURE_LOAD: the format of a texture loaded from an image, after ChooseFormat; a
// format the device cannot make keeps the game's.
static D3DFORMAT SH3ModTextureFormat(sTexture *t, D3DFORMAT f, int type)
{
    SH3CtxTextureLoad ctx = { sizeof(ctx), t->name, t->width, t->height, (sh3u32)f, type == 2 ? 1 : 0 };
    sh3u32 v = (sh3u32)f;
    SH3MOD_FILTER_VALUE(SH3F_TEXTURE_LOAD, &ctx, &v, sizeof(v));
    if (v == (sh3u32)f || !v || !pD3D)
        return f;
    bool dxt = v >= 0x31545844u && v <= 0x35545844u && (v & 0x00ffffffu) == 0x00545844u;   // 'DXT1'..'DXT5'
    if (dxt && ((t->width & 3) || (t->height & 3)))
        return f;
    if (pD3D->CheckDeviceFormat(0, D3DDEVTYPE_HAL, DesktopMode.Format, 0, type == 2 ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE,
                                (D3DFORMAT)v) != D3D_OK)
        return f;
    return (D3DFORMAT)v;
}

// UpdateTexture (sh3.exe's ModGame.cpp): a loaded 2D texture's level 0 written from 0xAARRGGBB rows (top down), the
// smaller levels made again.  0; 1 no such texture; 2 not an A8R8G8B8 / X8R8G8B8 2D texture or not locked; 3 another
// size.
extern "C" __declspec(dllexport) int SH3ModKernelWriteTexture(const char *name, const unsigned int *argb, int w, int h)
{
    sTexture *t = Tex.GetTexture((char *)name);
    if (!t)
        return 1;
    sTexData *d = (sTexData *)t->data;
    if (!d || !d->tex || t->type != 0 || t->dataFormat == 3)
        return 2;
    IDirect3DTexture9 *tx = (IDirect3DTexture9 *)d->tex;
    D3DSURFACE_DESC desc;
    if (tx->GetLevelDesc(0, &desc) != D3D_OK || (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8))
        return 2;
    if ((int)desc.Width != w || (int)desc.Height != h)
        return 3;
    D3DLOCKED_RECT lr;
    if (tx->LockRect(0, &lr, 0, 0) != D3D_OK)
        return 2;
    for (int y = 0; y < h; y++)
        memcpy((unsigned char *)lr.pBits + y * lr.Pitch, argb + y * w, w * 4);
    tx->UnlockRect(0);
    if (tx->GetLevelCount() > 1)
        D3DXFilterTexture(tx, 0, 0, D3DX_FILTER_BOX);
    return 0;
}
#endif
