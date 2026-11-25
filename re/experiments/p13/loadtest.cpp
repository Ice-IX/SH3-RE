// Load test of OUR Intro.dll build: LoadLibrary, PlayIntro with no movies (both plays return at once)
// and with a missing file in a hidden window of our own (graph building fails, the window procedure
// is restored), FreeLibrary.
#include <windows.h>
#include <stdio.h>

typedef long (__cdecl *PFN)(char *, char *, HINSTANCE, HWND);

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }

int main(int argc, char **argv)
{
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("LoadLibrary failed %lu\n", GetLastError()); return 1; }
    PFN f = (PFN)GetProcAddress(h, "?PlayIntro@@YAJPAD0PAUHINSTANCE__@@PAUHWND__@@@Z");
    if (!f) { printf("no export\n"); return 1; }
    printf("PlayIntro(NULL, NULL) = %ld\n", f(NULL, NULL, GetModuleHandleA(NULL), NULL));
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = Proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "p13test";
    RegisterClassA(&wc);
    HWND w = CreateWindowA("p13test", "p13", WS_OVERLAPPEDWINDOW, 0, 0, 64, 48, 0, 0, wc.hInstance, 0);
    char missing[] = "E:\\SH3\\build\\p13\\no_such_movie.wmv";
    LONG before = GetWindowLongA(w, GWL_WNDPROC);
    printf("PlayIntro(missing, missing) = %ld\n", f(missing, missing, wc.hInstance, w));
    printf("window procedure restored: %s\n", GetWindowLongA(w, GWL_WNDPROC) == before ? "yes" : "NO");
    if (argc > 2) {
        ShowWindow(w, SW_SHOWNORMAL);
        DWORD t = GetTickCount();
        printf("PlayIntro(%s) = %ld", argv[2], f(argv[2], NULL, wc.hInstance, w));
        printf(" after %lu ms\n", GetTickCount() - t);
        printf("window procedure restored: %s\n", GetWindowLongA(w, GWL_WNDPROC) == before ? "yes" : "NO");
    }
    DestroyWindow(w);
    printf("FreeLibrary = %d\n", FreeLibrary(h));
    return 0;
}
