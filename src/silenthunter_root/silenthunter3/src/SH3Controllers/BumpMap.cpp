// BumpMap.cpp - "BumpMap" (SH3Controllers.act).  Render controller with a vertex program and a
// pixel shader (dot3 bump mapping).
#include <math.h>
#include "BumpMap.h"

char *g_BumpMapVS =
    "vs.1.1\n"
    "def\tc8, 1, 0.5f, 0, 2\n"
    "dcl_position v0\n"
    "dcl_normal v1\n"
    "dcl_texcoord0 v2\n"
    "dcl_texcoord1 v3\n"
    "dcl_color v4\n"
    "m4x4\t\tr0, v0, c0\n"
    "mov\t\toPos, r0\n"
    "mad\t\toFog, -r0.w, c7.x, c7.y\n"
    "dp3\t\tr1.x, v1, v1\n"
    "rsq\t\tr1.x, r1.x\n"
    "mul\t\tr1, v1, r1.x\n"
    "mad\t\tr0, v4, c8.w, -c8.x\n"
    "mul\t\tr2,\tr1.zxyw, r0.yzxw\n"
    "mad\t\tr2, r1.yzxw, -r0.zxyw, r2\n"
    "m3x3\t\tr0, c4, r0\n"
    "mad\t\tr2, r0, -c4.w, r0\n"
    "mad\t\tr0, r0, c4.w, r2.zyxw\n"
    "mad\t\toD0, r0, c8.y, c8.y\n"
    "dp3\t\tr0.y, c5, r1\n"
    "mov\t\tr0.w, c5.w\n"
    "lit\t\tr0.z, r0.yyww\n"
    "mul\t\toD1, c6, r0.zzzz\n"
    "mov\t\toT0, v2\n"
    "mov\t\toT1, v3\n";
char *g_BumpMapPS =
    "ps.1.1\n"
    "tex\t\t\t\t\t\tt0\n"
    "tex\t\t\t\t\t\tt1\n"
    "dp3_x4\t\t\t\tr0, t1_bias, v0_bias\n"
    "mad\t\t\t\t\t\tr1.rgb, -r0, c2, c0\n"
    "mad\t\t\t\t\t\tr0, r0, c1, c0\n"
    "cnd_x2\t\t\t\tr0.rgb, r0.a, r0, r1\n"
    "mul\t\t\t\t\t\tr1, v1, t0.a\n"
    "mad\t\t\t\t\t\tr0.rgb, t0, r0, r1\n"
    "+mov\t\t\t\t\tr0.a, t0.a\n";
sPixelShader g_BumpMapPixelShader("BumpMapPixelShader", (unsigned char *)g_BumpMapPS, strlen(g_BumpMapPS), 0);
sVertexProgram g_BumpMapVertexProgram("BumpMapVertexProgram", (unsigned char *)g_BumpMapVS, strlen(g_BumpMapVS), 0);

// FUNCTION: SH3CONTROLLERS 0x10003400
CProperty *BumpParamsProps(int ofs)
{
    return
// The properties of one BumpParams block (also used four times by ConfigureBumpMap):
//   LightDirection    parallel light direction in world space, horizontal / vertical angle
//                     in degrees (default 0, 90: straight down)
//   AmbientColor      ambient light colour (default 0x20202080), AmbientScale its scale (1)
//   ParallelColor     parallel light colour (default white), ParallelScale its scale (1)
//   SpecularColor     specular intensity (0), SpecularExponent glossiness (8)
//   BackLightFactor   back light, multiplied with the parallel front light colour (0)
//   Inverse           inverted bump height; UTangent: use the u (else v) tangent vector
// How it renders: texture 0 is an RGB normal map, texture 1 the colour texture.  Action stores
// a per-vertex tangent frame in the vertex colours (geometry +0x64); BeforeRender loads the
// vertex program above (transform, fog, the tangent-space light vector into colour 0, the
// specular term into colour 1) and the pixel shader (dot3 of normal map and light vector,
// mixed between front and back light); the light colours come from the properties or from
// the camera's lights.  Vertex colours and dynamic lighting are disabled while it is active.
        new(__FILE__, __LINE__) CCopyProp("LightDirection", "struct{float HrzAngle; float VerAngle;}", "Parallel light direction in global space (spherical polar coordinates, angles in degrees)", (void *)(ofs + offsetof(BumpParams, m_fHrzAngle)), 8,
        new(__FILE__, __LINE__) CCopyProp("AmbientColor", "color", "Ambient light color", (void *)(ofs + offsetof(BumpParams, m_AmbientColor)), 4,
        new(__FILE__, __LINE__) CCopyProp("AmbientScale", "float", "Ambient light color scale", (void *)(ofs + offsetof(BumpParams, m_fAmbientScale)), 4,
        new(__FILE__, __LINE__) CCopyProp("ParallelColor", "color", "Parallel light color", (void *)(ofs + offsetof(BumpParams, m_ParallelColor)), 4,
        new(__FILE__, __LINE__) CCopyProp("ParallelScale", "float", "Parallel light color scale", (void *)(ofs + offsetof(BumpParams, m_fParallelScale)), 4,
        new(__FILE__, __LINE__) CCopyProp("SpecularColor", "float", "Specular intensity", (void *)(ofs + offsetof(BumpParams, m_fSpecularColor)), 4,
        new(__FILE__, __LINE__) CCopyProp("SpecularExponent", "float", "Specular exponent (glosiness)", (void *)(ofs + offsetof(BumpParams, m_fSpecularExp)), 4,
        new(__FILE__, __LINE__) CCopyProp("BackLightFactor", "float", "Parallel backlight coefficient, multiplied with parallel frontlight color", (void *)(ofs + offsetof(BumpParams, m_fBackLight)), 4,
        new(__FILE__, __LINE__) CCopyProp("Inverse", "bool", "Inverse bump height", (void *)(ofs + offsetof(BumpParams, m_bInverse)), 1,
        new(__FILE__, __LINE__) CCopyProp("UTangent", "bool", "Use <u> or <v> tangent vector", (void *)(ofs + offsetof(BumpParams, m_bUTangent)), 1, 0))))))))));
}
ENG_ASSERT_OFFSET(BumpParams, m_fHrzAngle, 0x0);
ENG_ASSERT_OFFSET(BumpParams, m_AmbientColor, 0x0c);
ENG_ASSERT_OFFSET(BumpParams, m_fAmbientScale, 0x14);
ENG_ASSERT_OFFSET(BumpParams, m_ParallelColor, 0x10);
ENG_ASSERT_OFFSET(BumpParams, m_fParallelScale, 0x18);
ENG_ASSERT_OFFSET(BumpParams, m_fSpecularColor, 0x20);
ENG_ASSERT_OFFSET(BumpParams, m_fSpecularExp, 0x1c);
ENG_ASSERT_OFFSET(BumpParams, m_fBackLight, 0x24);
ENG_ASSERT_OFFSET(BumpParams, m_bInverse, 0x2c);
ENG_ASSERT_OFFSET(BumpParams, m_bUTangent, 0x2d);
ENG_ASSERT_OFFSET(BumpMap, m_Params, 0x40);   // BumpMapClass: BumpParamsProps(offsetof(BumpMap, m_Params))

BumpMapClass g_BumpMapClass;

// FUNCTION: SH3CONTROLLERS 0x100036e0
sRuntimeClass *BumpMap::GetRuntimeClass() { return &g_BumpMapClass; }

// FUNCTION: SH3CONTROLLERS 0x100036f0
void BumpMap::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    if (m_Params.m_bShader) {
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, 0);
        sVertexProgram::Disable();
    } else {
        sGeometry *geo = ((sObject *)target)->geometry;
        geo->geoFlags |= 4;
        *(intptr_t *)&((sObject *)target)->geometry->vertexColors = m_Params.m_nSavedColors;   // X3: the whole pointer
        sCamera::AutoNormalizeNormals(false);
    }
}

// out = rotation part of tr * v (cdecl; name not attested)
// FUNCTION: SH3CONTROLLERS 0x10003730
void RotatePoint(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2];
    out[2] = z; out[0] = x; out[1] = y;
}

// out = tr * v (cdecl; SH3CtlCommon.h)
// FUNCTION: SH3CONTROLLERS 0x10003790
void TransformPoint(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2] + tr->t[0];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2] + tr->t[1];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2] + tr->t[2];
    out[2] = z; out[0] = x; out[1] = y;
}

// FUNCTION: SH3CONTROLLERS 0x10003810
BumpMap::BumpMap(sRuntimeInstance **list, uintptr_t id) : sRenderController(list) {
    m_Params.m_fHrzAngle = 0; m_Params.m_fVerAngle = 90.0f; m_Params.m_fLightDirZ = 10.0f; m_Params.m_bInverse = false; m_bTangentsBuilt = false; m_Params.m_fSpecularColor = 0; m_Params.m_fBackLight = 0; m_Params.m_fAmbientScale = 1.0f; m_Params.m_fParallelScale = 1.0f;
    m_Params.m_bUTangent = true; m_Params.m_AmbientColor = 0x20202080; m_Params.m_ParallelColor = 0xFFFFFFFF; m_Params.m_fSpecularExp = 8.0f; m_Params.m_bShader = true;
}
// FUNCTION: SH3CONTROLLERS 0x100038c0
BumpMap::BumpMap(BumpMap &other) : sRenderController(other) {
    m_Params.m_fHrzAngle = other.m_Params.m_fHrzAngle; m_Params.m_fVerAngle = other.m_Params.m_fVerAngle; m_Params.m_fLightDirZ = other.m_Params.m_fLightDirZ; m_Params.m_bInverse = other.m_Params.m_bInverse; m_Params.m_bUTangent = other.m_Params.m_bUTangent; m_bTangentsBuilt = false;
    m_Params.m_AmbientColor = other.m_Params.m_AmbientColor; m_Params.m_ParallelColor = other.m_Params.m_ParallelColor; m_Params.m_fSpecularColor = other.m_Params.m_fSpecularColor; m_Params.m_fSpecularExp = other.m_Params.m_fSpecularExp;
    m_Params.m_fBackLight = other.m_Params.m_fBackLight; m_Params.m_fAmbientScale = other.m_Params.m_fAmbientScale; m_Params.m_fParallelScale = other.m_Params.m_fParallelScale; m_Params.m_bShader = other.m_Params.m_bShader;
}

static inline unsigned char BumpByte(float f) { f += 8388608.0f; return *(unsigned char *)&f; }   // our name (CityLights' FtoB)
// FUNCTION: SH3CONTROLLERS 0x10003930
void BumpMap::Action(float dt)
{
    Transform3D basis(false), unused(false);
    sObject *obj = (sObject *)target; sGeometry *g = obj->geometry;
    if (!m_bTangentsBuilt) {
        if (!g->vertexColors) g->vertexColors = EngAlloc(g->numVertices * 4, __FILE__, __LINE__);
        for (int v = 0; v < g->numVertices; v++) {
            int f;
            for (f = 0; f < g->numFaces; f++)
                if (g->faceIndices[f][0] == v || g->faceIndices[f][1] == v || g->faceIndices[f][2] == v)
                    break;
            if (f == g->numFaces)
                continue;
            unsigned short *ti = g->tcIndex[0] + f * 3;
            float *uv0 = (float *)g->texCoords + ti[0] * 2;
            float *uv1 = (float *)g->texCoords + ti[1] * 2;
            float *uv2 = (float *)g->texCoords + ti[2] * 2;
            float *fn = (float *)g->faces + f * 4;
            basis.m[2][0] = fn[0] * -1.0f;
            basis.m[2][1] = fn[1] * -1.0f;
            basis.m[2][2] = fn[2] * -1.0f;
            float *p0 = g->vertices[g->faceIndices[f][0]];
            float *p1 = g->vertices[g->faceIndices[f][1]];
            basis.m[0][0] = p1[0] - p0[0];
            basis.m[0][1] = p1[1] - p0[1];
            basis.m[0][2] = p1[2] - p0[2];
            Normalize(basis.m[0], basis.m[0]);
            VectorialProduct(basis.m[1], basis.m[2], basis.m[0]);
            p0 = g->vertices[g->faceIndices[f][0]];
            float r0 = basis.m[0][0] * p0[0] + basis.m[0][2] * p0[2], r1 = basis.m[1][0] * p0[0] + basis.m[1][1] * p0[1], r2 = basis.m[2][0] * p0[0] + basis.m[2][1] * p0[1];   // sums in 1.4b's order
            r0 = r0 + basis.m[0][1] * p0[1]; r1 = r1 + basis.m[1][2] * p0[2]; r2 = r2 + basis.m[2][2] * p0[2];
            basis.t[0] = r0 * -1.0f; basis.t[1] = r1 * -1.0f; basis.t[2] = r2 * -1.0f;
            p1 = g->vertices[g->faceIndices[f][1]];   // u1/u2 in double precision, v1/v2 rounded to float (1.4b's precision)
            double u1 = basis.m[0][1] * p1[1] + basis.m[0][0] * p1[0]; u1 = u1 + basis.m[0][2] * p1[2] + basis.t[0];
            float s1 = basis.m[1][0] * p1[0] + basis.m[1][1] * p1[1]; float v1 = s1 + basis.m[1][2] * p1[2] + basis.t[1];
            float *p2 = g->vertices[g->faceIndices[f][2]];
            double u2 = basis.m[0][1] * p2[1] + basis.m[0][0] * p2[0]; u2 = u2 + basis.m[0][2] * p2[2] + basis.t[0];
            float s2 = basis.m[1][0] * p2[0] + basis.m[1][1] * p2[1]; float v2 = s2 + basis.m[1][2] * p2[2] + basis.t[1];
            int k = m_Params.m_bUTangent;
            float d2 = uv2[k] - uv0[k];
            float d1 = uv1[k] - uv0[k];
            float t[3];
            t[0] = (float)(-(u1 * d2 - u2 * d1));    // negated as in 1.4b: an exact cancellation gives -0
            t[1] = v2 * d1 - v1 * d2;
            t[2] = 0;
            if (m_Params.m_bInverse) {
                t[0] *= -1.0f;
                t[1] *= -1.0f;
                t[2] *= -1.0f;
            }
            VectorInverseRotate(t, basis.m, t);
            Normalize(t, t);
            unsigned char *c = (unsigned char *)obj->geometry->vertexColors + v * 4;
            c[0] = BumpByte(t[0] * 126.0f + 128.0f);
            ((unsigned char *)obj->geometry->vertexColors)[v * 4 + 1] = BumpByte(t[1] * 126.0f + 128.0f);
            ((unsigned char *)obj->geometry->vertexColors)[v * 4 + 2] = BumpByte(t[2] * 126.0f + 128.0f);
        }
        g->geoFlags |= 4;
        if (!g->drawList) {
            sGeometry *root = g;
            while (root->source)
                root = root->source;
            void *save = root->vertexColors;
            root->vertexColors = g->vertexColors;
            g->CreateDrawList(false, true, false, true);
            root->vertexColors = save;
        } else
            obj->geometry->UpdateDrawList(0, 0xFFFFFFFF, true);
        for (int i = 0; i < g->numMaterials; i++) {
            g->materials[i]->transparent = 0;
            g->materials[i]->SetTexEnvFunction(1, (RGBAFunc)6, (RGBASource)3, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        }
        m_bTangentsBuilt = true;
    }
    if (m_Params.m_fLightDirZ == 10.0f) {
        float a = m_Params.m_fVerAngle * 0.017453292f;
        volatile float cv = (float)cos(a);   // keeps 1.4b's float rounding on x86 (a float returned in st(0) would otherwise stay unrounded); not needed on x64
        m_Params.m_fVerAngle = (float)sin(a);
        float h = m_Params.m_fHrzAngle * 0.017453292f;
        m_Params.m_fLightDirZ = (float)sin(h) * cv;
        m_Params.m_fHrzAngle = (float)cos(h) * cv;
    }
}

// (Action, above, also converts LightDirection once from its two angles into a unit vector kept
// in the same three floats; m_fLightDirZ == 10 marks "not converted yet".)
// Shader path (m_bShader, always set by the constructors): pixel shader constants c0..c2 = ambient,
// parallel and back light colours (scaled, and multiplied by the colours of the camera's lights
// of class 0xE / 0xD when present; a light of class 0xE also gives the light direction), vertex
// program constants c0..c3 the transform, c4 the light direction in object space, c5 the
// half vector and the specular exponent, c6 the specular colour, c7 the fog range.  Without it
// the vertex colours are just switched off for the draw (restored in AfterRender).
// FUNCTION: SH3CONTROLLERS 0x10003e00
bool BumpMap::BeforeRender(sCamera *cam, Transform3D *tr, bool b)
{
    sObject *obj = (sObject *)target;
    sRuntimeInstance *amb = 0, *par = 0;
    if (m_Params.m_bShader) {
        float pc[3][4];
        ColorToVector(m_Params.m_AmbientColor, *(float (*)[3])pc[0], true);
        pc[0][3] = 0.5f;
        ColorToVector(m_Params.m_ParallelColor, *(float (*)[3])pc[1], true);
        pc[1][3] = 1.0f;
        pc[0][0] *= m_Params.m_fAmbientScale; pc[0][1] *= m_Params.m_fAmbientScale; pc[0][2] *= m_Params.m_fAmbientScale;
        pc[1][0] *= m_Params.m_fParallelScale; pc[1][1] *= m_Params.m_fParallelScale; pc[1][2] *= m_Params.m_fParallelScale;
        int i;
        for (i = 0; i < cam->nLights; i++) {
            sRuntimeInstance *l = cam->lights[i];
            if (l->GetClassID() == 0xE) {
                if (!amb)
                    amb = l;
            } else if (l->GetClassID() == 0xD)
                par = l;
        }
        if (par) {
            pc[0][0] *= ((sLight *)par)->lit[0]; pc[0][1] *= ((sLight *)par)->lit[1]; pc[0][2] *= ((sLight *)par)->lit[2];
        }
        float ld[3];
        if (amb) {
            pc[1][0] *= ((sLight *)amb)->lit[0]; pc[1][1] *= ((sLight *)amb)->lit[1]; pc[1][2] *= ((sLight *)amb)->lit[2];
            float axis[3];
            ((sObject *)amb)->world.GetColumn(axis, 1);
            VectorInverseRotate(ld, obj->world.m, axis);
        } else {
            if (par) {
                pc[1][0] *= ((sLight *)par)->lit[0]; pc[1][1] *= ((sLight *)par)->lit[1]; pc[1][2] *= ((sLight *)par)->lit[2];
            }
            VectorInverseRotate(ld, obj->world.m, *(float (*)[3])&m_Params.m_fHrzAngle);
        }
        float spec[4];
        spec[0] = pc[1][0] * m_Params.m_fSpecularColor;
        spec[1] = pc[1][1] * m_Params.m_fSpecularColor;
        spec[2] = pc[1][2] * m_Params.m_fSpecularColor;
        spec[3] = 0;
        pc[2][3] = 1.0f;
        pc[2][0] = pc[1][0] * m_Params.m_fBackLight; pc[2][1] = pc[1][1] * m_Params.m_fBackLight; pc[2][2] = pc[1][2] * m_Params.m_fBackLight;
        sPixelShader::LoadVParameters((VParamClass)1, (VParamType)0, 0, 3, pc);
        sMaterial::SetGlobalPixelShader((PixelShaderMode)0, &g_BumpMapPixelShader);
        float vc[8][4];
        float s0 = cam->projX, s1 = cam->projY, s2 = cam->projZ;
        vc[0][0] = s0 * tr->m[0][0]; vc[0][1] = s0 * tr->m[0][1]; vc[0][2] = s0 * tr->m[0][2]; vc[0][3] = tr->t[0] * s0;
        vc[1][0] = s1 * tr->m[1][0]; vc[1][1] = s1 * tr->m[1][1]; vc[1][2] = s1 * tr->m[1][2]; vc[1][3] = tr->t[1] * s1;
        vc[2][0] = s2 * tr->m[2][0]; vc[2][1] = s2 * tr->m[2][1]; vc[2][2] = s2 * tr->m[2][2];
        vc[2][3] = s2 * tr->t[2] + cam->projZOffset;
        vc[3][0] = tr->m[2][0]; vc[3][1] = tr->m[2][1]; vc[3][2] = tr->m[2][2]; vc[3][3] = tr->t[2];
        vc[4][0] = ld[0]; vc[4][1] = ld[1]; vc[4][2] = ld[2]; vc[4][3] = (float)m_Params.m_bUTangent;
        float e[3];
        VectorInverseTransform(e, obj->world, cam->world.t);
        Normalize(e, e);
        vc[5][0] = (e[0] + ld[0]) * 0.5f; vc[5][1] = (e[1] + ld[1]) * 0.5f; vc[5][2] = (e[2] + ld[2]) * 0.5f;
        vc[5][3] = m_Params.m_fSpecularExp;
        vc[6][0] = spec[0]; vc[6][1] = spec[1]; vc[6][2] = spec[2]; vc[6][3] = spec[3];
        vc[7][0] = 1.0f / (sCamera::fogZmax - sCamera::fogZmin);
        vc[7][1] = vc[7][0] * sCamera::fogZmax;
        vc[7][2] = 0;
        vc[7][3] = 0;
        sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 8, vc);
        g_BumpMapVertexProgram.Enable();
        return true;
    }
    obj->geometry->geoFlags &= ~4;
    m_Params.m_nSavedColors = (intptr_t)obj->geometry->vertexColors;
    obj->geometry->vertexColors = 0;
    sCamera::AutoNormalizeNormals(true);
    return true;
}

// Header (BumpMap.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x100037f0
// CCopyProp::`scalar deleting destructor' (local vtable copy)
// FUNCTION: SH3CONTROLLERS 0x10003880
// BumpMap::GetClassID (folded with BumpMapClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x10003890
// BumpMap::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x10004250
// BumpMap::Clone
// FUNCTION: SH3CONTROLLERS 0x10004280
// BumpMapClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x10013f30
//   dynamic initializer ($E7)
