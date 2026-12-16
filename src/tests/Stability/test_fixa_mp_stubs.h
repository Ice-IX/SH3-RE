// test_fixa_mp_stubs.h -- the functions Client.cpp, SessionInfo.cpp and Replay.cpp call from other modules (Kernel,
// MessageNet, the GameService library, Multiplayer TUs not linked), bound by /alternatename to stubs that answer 0
// and pop the callee's argument bytes (thiscall), so the class registrations at start-up run.  EngAlloc / EngFree
// (the engine's operator new / delete) are malloc / free.  test_fixa_mp.cpp's tests reach only SPlayerId's empty
// destructor and Trace (cdecl) among them.
#include <stdlib.h>

extern "C" {
__declspec(naked) void mp_stub_ret0() { __asm { xor eax, eax } __asm { ret } }
__declspec(naked) void mp_stub_ret4() { __asm { xor eax, eax } __asm { ret 4 } }
__declspec(naked) void mp_stub_ret8() { __asm { xor eax, eax } __asm { ret 8 } }
__declspec(naked) void mp_stub_ret12() { __asm { xor eax, eax } __asm { ret 12 } }
__declspec(naked) void mp_stub_ret16() { __asm { xor eax, eax } __asm { ret 16 } }
static void *__cdecl mp_eng_alloc(unsigned int n, const char *, int) { return malloc(n ? n : 1); }
static void __cdecl mp_eng_free(void *p) { free(p); }
void *g_mp_imp_0 = (void *)mp_stub_ret0;
void *g_mp_imp_4 = (void *)mp_stub_ret4;
void *g_mp_imp_16 = (void *)mp_stub_ret16;
void *g_mp_imp_alloc = (void *)mp_eng_alloc;
void *g_mp_imp_free = (void *)mp_eng_free;
}

#pragma comment(linker, "/alternatename:??0CGSBitStream@@QAE@XZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:??1CGSBitStream@@QAE@XZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:??1CSessionDesc@@QAE@XZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:??1SPlayerId@@QAE@XZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?Clone@sRuntimeInstance@@UAEPAU1@XZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?CreateGameClient@@YAFPAPAVIGSClient@@@Z=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?GetData@CRuntimeProps@@UAEPADPAUsRuntimeInstance@@HPAH@Z=_mp_stub_ret12")
#pragma comment(linker, "/alternatename:?GetData@sRuntimeInstance@@UAEPADHPAH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?GetInfo@CRuntimeProps@@UAEPADXZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?Load@CRuntimeProps@@UAEHPAUsRuntimeInstance@@PADH@Z=_mp_stub_ret12")
#pragma comment(linker, "/alternatename:?Load@sRuntimeInstance@@UAEHPADH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?Message@sVirtual@@UAEHHII@Z=_mp_stub_ret12")
#pragma comment(linker, "/alternatename:?ReadByte@CGSBitStream@@QAE_NPAE@Z=_mp_stub_ret4")
#pragma comment(linker, "/alternatename:?ReadInt@CGSBitStream@@QAE_NPAI@Z=_mp_stub_ret4")
#pragma comment(linker, "/alternatename:?ReadString@CGSBitStream@@QAE_NPADH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?ReleaseGameClient@@YAFPAVIGSClient@@@Z=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?SetReadBuffer@CGSBitStream@@QAEXPADH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?SetWriteBuffer@CGSBitStream@@QAEXPADH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?StabMasterMutex@@YAPAXXZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?StabMpLog@@YAXPBDZZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?SweepSubObjects@sAutoList@@UAEPAU1@PAUsVirtual@@I@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:?Trace@@YAXPBDZZ=_mp_stub_ret0")
#pragma comment(linker, "/alternatename:?WriteByte@CGSBitStream@@QAE_NE@Z=_mp_stub_ret4")
#pragma comment(linker, "/alternatename:?WriteInt@CGSBitStream@@QAE_NI@Z=_mp_stub_ret4")
#pragma comment(linker, "/alternatename:?WriteString@CGSBitStream@@QAE_NPADH@Z=_mp_stub_ret8")
#pragma comment(linker, "/alternatename:__imp_??0CRuntimeProps@@QAE@XZ=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_??0sRuntimeInstance@@QAE@PAPAU0@@Z=_g_mp_imp_4")
#pragma comment(linker, "/alternatename:__imp_??1CRuntimeProps@@UAE@XZ=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_??1sRuntimeInstance@@UAE@XZ=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_g_mp_imp_alloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_g_mp_imp_free")
#pragma comment(linker, "/alternatename:__imp_?ExportClass@CRuntimeProps@@QAEXPAD0W4RuntimeCategory@@PAVCProperty@@@Z=_g_mp_imp_16")
#pragma comment(linker, "/alternatename:__imp_?GetDefaultIDManager@MsgNet@@YAPAV?$TIDManager@VIBaseObject@MsgNet@@@1@XZ=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_?GetDefaultMessenger@MsgNet@@YAPAVIMessenger@1@XZ=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_?GetMessageDest@MsgNet@@YAGG@Z=_g_mp_imp_0")
#pragma comment(linker, "/alternatename:__imp_?IsKindOf@sAutoList@@UAE_NI@Z=_g_mp_imp_4")
#pragma comment(linker, "/alternatename:__imp_?IsKindOf@sVirtual@@UAE_NI@Z=_g_mp_imp_4")
