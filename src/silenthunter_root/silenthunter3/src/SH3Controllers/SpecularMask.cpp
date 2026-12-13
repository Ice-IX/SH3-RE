// SpecularMask.cpp - "SpecularMask" (SH3Controllers.act, __FILE__ .\SpecularMask.cpp; EngAlloc line
// 48 must stay).  The scalar deleting destructor is ICF-folded (0x10010ba0).
#include "SpecularMask.h"

char *g_SpecularPS =
    "ps.1.1\n"
    "tex\t\t\t\t\t\tt0\n"
    "mul\t\t\t\t\t\tr0, t0, v0\n"
    "mad\t\t\t\t\t\tr0.rgb, t0.a, v1, r0\n"
    "+mov\t\t\t\t\tr0.a, v0.a\n";

// FITTED: gives the "SpecularPixelShader" its local vtable copy (imported constructor, then the
// local vptr; the ??_G calls the imported destructor), as LodCamera / LabelIniFile
class LocalPixelShader : public sPixelShader
{
public:
    LocalPixelShader(char *name, unsigned char *code, unsigned int size, bool b) : sPixelShader(name, code, size, b) {}
};

SpecularMaskClass g_SpecularMaskClass;

// FUNCTION: SH3CONTROLLERS 0x10011410
sRuntimeClass *SpecularMask::GetRuntimeClass() { return &g_SpecularMaskClass; }

// FUNCTION: SH3CONTROLLERS 0x10011420
void SpecularMask::Action(float dt)
{
    sMaterial *mat = (sMaterial *)target;
    if (mat->textures[0]) {
        mat->textures[0]->_unk_0x38 &= ~1;
        mat->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2, (RGBAOp)0,
                               (RGBAScale)0, (RGBAFunc)6, (RGBASource)3, (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        sPixelShader *ps = (sPixelShader *)sPixelShader::PixelShadersList->FindByName("SpecularPixelShader");
        if (!ps)
            // "SpecularMask" (category 1004, on a material; no properties): runs once when the
            // material has a texture.  The texture's flag bit 0 at +0x38 is cleared (meaning
            // not known), the material's stage 0 combine mode is set, and the material gets
            // the shared pixel shader "SpecularPixelShader" (created on first use from the
            // text above): colour = texture x diffuse + texture alpha x specular, alpha = the
            // diffuse alpha.  The texture's alpha channel thereby acts as a specular mask
            // (shiny where alpha is high, matte where it is low) instead of transparency.
            // The controller then deletes itself.
            //
            //
            //
            //
            // (These comment lines keep the EngAlloc below on its original line, 48.)
            ps = new(__FILE__, __LINE__) LocalPixelShader("SpecularPixelShader", (unsigned char *)g_SpecularPS, strlen(g_SpecularPS), 0);
        mat->_unk_0xa0 = ps;   // the material's pixel shader
        ps->refcount++;
        mat->Update();
        Remove();
        DeleteMe();
    }
}

// Header (SpecularMask.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x10011350
// SpecularMaskClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10011390
// SpecularMask::GetClassID (folded with SpecularMaskClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x100113a0
// SpecularMask::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x100113d0
// SpecularMask::Clone
// FUNCTION: SH3CONTROLLERS 0x100114f0
// LocalPixelShader::`scalar deleting destructor'
// FUNCTION: SH3CONTROLLERS 0x10014620
//   dynamic initializer ($E1)
