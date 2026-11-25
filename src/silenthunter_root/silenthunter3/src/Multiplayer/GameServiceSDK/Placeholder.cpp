// Placeholder.cpp - FITTED (not recovered source), for the functional from-source build only
// (re/tools/dll_recipes.py 'multiplayer'; docs/dll-rebuild/P12.md).  No annotations: the byte-level
// layouts neither compile nor splice it.
//
// The original's ubi.com SDK code (stubbed by GSLobbyStub.cpp, Q10 c) is the only caller of 16 of its
// imports from MSVCR71 and WS2_32, DLLs the image still needs, and of four functions of the written
// sources (the allocator callback GSRealloc and GSIniFile.cpp's helpers).  Without the SDK nothing calls
// them and the link drops them, which would change the import set (check_dll.py compares it).  This
// table keeps them: a non-COMDAT data object of the linked object is never discarded, and it refers to
// each function by its import thunk (plain, non-dllimport declarations: link-time constants, no
// dynamic initializer).  Nothing reads the table.
typedef void (*GSKeepFn)();

extern "C" {
// MSVCR71 (cdecl: undecorated names)
void __cdecl atoi();
void __cdecl difftime();
void __cdecl fgets();
void __cdecl gmtime();
void __cdecl remove();
void __cdecl rename();
void __cdecl strtok();
// WS2_32 (stdcall: decorated with the argument bytes of winsock2.h's prototypes)
int __stdcall WSAIoctl(int s, int code, void *in, int inSize, void *out, int outSize, void *ret,
                       void *ov, void *cr);
int __stdcall getpeername(int s, void *name, int *len);
int __stdcall getsockopt(int s, int level, int name, char *val, int *len);
unsigned long __stdcall htonl(unsigned long v);
char *__stdcall inet_ntoa(unsigned long a);         // struct in_addr by value: 4 bytes
unsigned long __stdcall ntohl(unsigned long v);
}

// LobbyRemote.cpp: the SDK's memory callbacks (the SDK took their addresses)
void *__stdcall GSRealloc(void *p, unsigned int size);
// GSIniFile.cpp: the configuration reader's helpers (abort, puts)
bool GSCopyString(char *dst, const char *src, int size);
void GSFatal(const char *text);
bool __stdcall GSParseSection(const char *line, char *name);

extern "C" const GSKeepFn g_GSSdkKeep[] = {
    (GSKeepFn)atoi, (GSKeepFn)difftime, (GSKeepFn)fgets, (GSKeepFn)gmtime, (GSKeepFn)remove,
    (GSKeepFn)rename, (GSKeepFn)strtok,
    (GSKeepFn)WSAIoctl, (GSKeepFn)getpeername, (GSKeepFn)getsockopt, (GSKeepFn)htonl, (GSKeepFn)inet_ntoa,
    (GSKeepFn)ntohl,
    (GSKeepFn)GSRealloc, (GSKeepFn)GSCopyString, (GSKeepFn)GSFatal, (GSKeepFn)GSParseSection,
};
