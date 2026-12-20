// Windowless.cpp - Intro.dll, third object (0x100011f0-0x10002498; name not attested, the sample's
// windowless.cpp): the movie player.  It is the DirectX 9 SDK sample VMR9\Windowless (a VMR9
// windowless-mode player, with ..\inc\vmrutil.h) cut down for the game: no window, menu, dialog,
// title or message box of its own; the game's window is subclassed while a movie plays
// (PlayIntroMovie), the video is drawn into its client area, a key (ESC / SPACE) or a left click
// ends the movie, and the movie's end (EC_COMPLETE) closes it.  The sample's code, comments and
// names are kept where Intro.dll has them (re/archive/docs/intro.md lists what was removed).
#include "Windowless_pch.h"         // dshow.h, stdio.h, tchar.h, atlbase.h, d3d9.h, vmr9.h (/Yu)
#include "../Stability/Stability.h"
#include "windowless.h"
#include "vmrutil.h"

// atlconv.h / atlcomcli.h inlines emitted by this TU (precompiled-header inlines: IL at the TU end):
// FUNCTION: INTRO 0x100015b0 AtlW2AHelper
// FUNCTION: INTRO 0x10001880 ATL::CComPtrBase<T>::~CComPtrBase (one body for every T: ICF)
// vmrutil.h (graph-building helpers defined in the header):
// FUNCTION: INTRO 0x100011f0 VerifyVMR9
// FUNCTION: INTRO 0x10001230 GetUnconnectedPin
// FUNCTION: INTRO 0x10001690 IsWindowsMediaFile
// FUNCTION: INTRO 0x10001890 RenderFileToVMR9

// An application can advertise the existence of its filter graph
// by registering the graph with a global Running Object Table (ROT).
// The GraphEdit application can detect and remotely view the running
// filter graph, allowing you to 'spy' on the graph with GraphEdit.
//
// To enable registration in this sample, define REGISTER_FILTERGRAPH.
#define REGISTER_FILTERGRAPH

// Global data
intptr_t  g_lOldWndProc=0;              // the game window's own window procedure while a movie plays (X3: pointer-sized)
HWND      ghApp=0;                      // the game window
HMENU     ghMenu=0;
HINSTANCE ghInst=0;
TCHAR     g_szFileName[MAX_PATH]={0};
BOOL      g_bAudioOnly=FALSE;
LONG      g_lVolume=VOLUME_FULL;
DWORD     g_dwGraphRegister=0;
PLAYSTATE g_psCurrent=Stopped;
double    g_PlaybackRate=1.0;
RECT      g_rcDest={0};
BOOL      g_bPlaying=TRUE;             // the message loop of PlayMovieInWindow runs while set
BOOL      g_bPlaying2=TRUE;             // set and cleared with g_bPlaying, never read

// DirectShow interfaces
IGraphBuilder *pGB = NULL;
IMediaControl *pMC = NULL;
IMediaEventEx *pME = NULL;
IBasicAudio   *pBA = NULL;
IMediaSeeking *pMS = NULL;
IMediaPosition *pMP = NULL;
IVideoFrameStep *pFS = NULL;

// VMR9 interfaces
IVMRWindowlessControl9 *pWC = NULL;

// UI-50 (B, [Stability] FixIntroVideoWindow, default 1): the .wmv intros are built with RenderFile, which uses the
// windowless VMR9 already in the graph when it can connect.  When it cannot (a D3D9 wrapper such as DXVK, whose
// device lacks IDirect3DVideoDevice9: the user's DXVK log, 2026-12-19), DirectShow adds a windowed video renderer
// that this player never gives an owner, so the movie plays in a separate "ActiveMovie Window".  With the switch,
// such a renderer's window becomes a borderless child filling the game window's client area, and its keyboard and
// mouse messages go to the game window (ESC / SPACE / a click still end the movie).  The VMR9 path is unchanged.
STAB_SWITCH(FixIntroVideoWindow, 1)
IVideoWindow *g_pStabVW = NULL;     // the fallback renderer's window (UI-50), or NULL

// UI-50: is any input pin of the filter connected?
static BOOL StabFilterConnected(IBaseFilter *pFilter)
{
    IEnumPins *pEnum = 0;
    IPin *pPin = 0;
    BOOL connected = FALSE;
    if (!pFilter || FAILED(pFilter->EnumPins(&pEnum)))
        return FALSE;
    while (!connected && pEnum->Next(1, &pPin, NULL) == S_OK)
    {
        PIN_DIRECTION dir;
        IPin *pTo = 0;
        if (SUCCEEDED(pPin->QueryDirection(&dir)) && dir == PINDIR_INPUT && SUCCEEDED(pPin->ConnectedTo(&pTo)))
        {
            pTo->Release();
            connected = TRUE;
        }
        pPin->Release();
    }
    pEnum->Release();
    return connected;
}

// UI-50: the fallback renderer's window placed over the game window's client area
static void StabPlaceVideoWindow(void)
{
    if (!g_pStabVW)
        return;
    RECT rc;
    GetClientRect(ghApp, &rc);
    g_pStabVW->SetWindowPosition(0, 0, rc.right - rc.left, rc.bottom - rc.top);
}

// UI-50: after the graph is built: when the VMR9 did not get the video, adopt the renderer that did
static void StabAdoptVideoWindow(IBaseFilter *pVmr)
{
    if (!STAB_FIX(FixIntroVideoWindow) || StabFilterConnected(pVmr))
        return;
    IVideoWindow *pVW = 0;
    if (FAILED(pGB->QueryInterface(IID_IVideoWindow, (void **)&pVW)))
        return;
    long visible = 0;
    if (FAILED(pVW->get_Visible(&visible)))     // E_NOINTERFACE: no renderer with a window (audio only, EVR)
    {
        pVW->Release();
        return;
    }
    pVW->put_Owner((OAHWND)ghApp);
    pVW->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
    pVW->put_MessageDrain((OAHWND)ghApp);
    g_pStabVW = pVW;
    StabPlaceVideoWindow();
    pVW->put_Visible(OATRUE);
}

// UI-50: before the graph is released (an owned video window must be hidden and given back first)
static void StabReleaseVideoWindow(void)
{
    if (!g_pStabVW)
        return;
    g_pStabVW->put_Visible(OAFALSE);
    g_pStabVW->put_MessageDrain((OAHWND)NULL);
    g_pStabVW->put_Owner((OAHWND)NULL);
    g_pStabVW->Release();
    g_pStabVW = NULL;
}

const int AUDIO=1, VIDEO=2; // Used for enabling playback menu items


// FUNCTION: INTRO 0x10002040
HRESULT PlayMovieInWindow(LPTSTR szFile)
{
    USES_CONVERSION;
    WCHAR wFile[MAX_PATH];
    HRESULT hr;

    // Check input string
    if (szFile == NULL)
        return E_POINTER;

    // Clear open dialog remnants before calling RenderFile()
    UpdateWindow(ghApp);

    // Convert filename to wide character string
    wcsncpy(wFile, T2W(szFile), NUMELMS(wFile)-1);
    wFile[MAX_PATH-1] = 0;

    // Get the interface for DirectShow's GraphBuilder
    JIF(CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER,
                         IID_IGraphBuilder, (void **)&pGB));

    if(SUCCEEDED(hr))
    {
        CComPtr <IBaseFilter> pVmr;

        // Create the Video Mixing Renderer and add it to the graph
        JIF(InitializeWindowlessVMR(&pVmr));

        // Render the file programmatically to use the VMR9 as renderer.
        // We pass a pointer to the VMR9 so that it will be used as the
        // video renderer.  Pass TRUE to create an audio renderer also.
        if (FAILED(hr = RenderFileToVMR9(pGB, wFile, pVmr, TRUE)))
            return hr;
        StabAdoptVideoWindow(pVmr);     // UI-50 (FixIntroVideoWindow)

        // QueryInterface for DirectShow interfaces
        JIF(pGB->QueryInterface(IID_IMediaControl, (void **)&pMC));
        JIF(pGB->QueryInterface(IID_IMediaEventEx, (void **)&pME));
        JIF(pGB->QueryInterface(IID_IMediaSeeking, (void **)&pMS));
        JIF(pGB->QueryInterface(IID_IMediaPosition, (void **)&pMP));
        JIF(pGB->QueryInterface(IID_IBasicAudio, (void **)&pBA));

        // Is this an audio-only file (no video component)?
        CheckVisibility();

        // Have the graph signal event via window callbacks for performance
        JIF(pME->SetNotifyWindow((OAHWND)ghApp, WM_GRAPHNOTIFY, 0));

        if (!g_bAudioOnly)
        {
            JIF(InitVideoWindow(1, 1));
            GetFrameStepInterface();
        }

        // Complete initialization
        UpdateWindow(ghApp);
        SetForegroundWindow(ghApp);
        SetFocus(ghApp);

        g_PlaybackRate = 1.0;

#ifdef REGISTER_FILTERGRAPH
        hr = AddGraphToRot(pGB, &g_dwGraphRegister);
        if (FAILED(hr))
        {
            Msg(TEXT("Failed to register filter graph with ROT!  hr=0x%x"), hr);
            g_dwGraphRegister = 0;
        }
#endif

        // Run the graph to play the media file
        JIF(pMC->Run());
        g_psCurrent=Running;

        SetFocus(ghApp);
    }

    // Play: pump the window's messages until the movie is closed (CloseClip clears g_bPlaying)
    g_bPlaying = TRUE;
    while (g_bPlaying)
    {
        MSG msg;

        g_bPlaying2 = TRUE;
        Sleep(100);
        while (PeekMessage(&msg, ghApp, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    return hr;
}


// FUNCTION: INTRO 0x10001310
HRESULT InitVideoWindow(int nMultiplier, int nDivider)
{
    LONG lHeight, lWidth;
    HRESULT hr = S_OK;

    if (!pWC)
        return S_OK;

    // Read the default video size
    hr = pWC->GetNativeVideoSize(&lWidth, &lHeight, NULL, NULL);
    if (hr == E_NOINTERFACE)
        return S_OK;

    // Account for requests of normal, half, or double size
    lWidth  = lWidth  * nMultiplier / nDivider;
    lHeight = lHeight * nMultiplier / nDivider;

    int nTitleHeight  = GetSystemMetrics(SM_CYCAPTION);
    int nBorderWidth  = GetSystemMetrics(SM_CXBORDER);
    int nBorderHeight = GetSystemMetrics(SM_CYBORDER);

    // (the sample resized its window to the video here; the game window keeps its size and the
    // video is stretched over the whole client area)

    GetClientRect(ghApp, &g_rcDest);
    hr = pWC->SetVideoPosition(NULL, &g_rcDest);

    return hr;
}


// FUNCTION: INTRO 0x100013a0
void MoveVideoWindow(void)
{
    HRESULT hr;

    // Track the movement of the container window and resize as needed
    if(pWC)
    {
        GetClientRect(ghApp, &g_rcDest);
        hr = pWC->SetVideoPosition(NULL, &g_rcDest);
    }
}


// FUNCTION: INTRO 0x100013d0
void CheckVisibility(void)
{
    HRESULT hr;

    // Clear the global flag
    g_bAudioOnly = FALSE;

    // Because this sample explicitly loads the VMR9 into the filter graph
    // before rendering a file, the IVMRWindowlessControl interface will exist
    // for all properly rendered files.  As a result, we can't depend on the
    // existence of the pWC interface to determine whether the media file has
    // a video component.  Instead, check the width and height values.
    if (pWC)
    {
        LONG lWidth=0, lHeight=0;

        hr = pWC->GetNativeVideoSize(&lWidth, &lHeight, 0, 0);
        if (hr == E_NOINTERFACE)
        {
            // If this video is encoded with an unsupported codec,
            // we won't see any video, although the audio will work if it is
            // of a supported format.
            g_bAudioOnly = TRUE;
        }

        // If this is an audio-only clip, width and height will be 0.
        if ((lWidth == 0) && (lHeight == 0))
            g_bAudioOnly = TRUE;
    }
    else
    {
        // No windowless control interface, so assume audio only
        g_bAudioOnly = TRUE;
    }

}


// FUNCTION: INTRO 0x10001c50
void CloseClip()
{
    HRESULT hr;

    // Stop media playback
    if(pMC)
        hr = pMC->Stop();

    // Clear global flags
    g_psCurrent = Stopped;
    g_bAudioOnly = TRUE;

    // Free DirectShow interfaces
    CloseInterfaces();

    // Clear file name to allow selection of new file with open dialog
    g_szFileName[0] = L'\0';

    // No current media state
    g_psCurrent = Init;

    // Reset the player window
    RECT rect;
    GetClientRect(ghApp, &rect);
    InvalidateRect(ghApp, &rect, TRUE);

    // End the message loop of PlayMovieInWindow
    g_bPlaying2 = FALSE;
    g_bPlaying = FALSE;
}


// FUNCTION: INTRO 0x10001780
void CloseInterfaces(void)
{
    HRESULT hr;

    // Disable event callbacks
    if (pME)
        hr = pME->SetNotifyWindow((OAHWND)NULL, 0, 0);

#ifdef REGISTER_FILTERGRAPH
    if (g_dwGraphRegister)
    {
        RemoveGraphFromRot(g_dwGraphRegister);
        g_dwGraphRegister = 0;
    }
#endif

    StabReleaseVideoWindow();       // UI-50

    // Release and zero DirectShow interfaces
    SAFE_RELEASE(pME);
    SAFE_RELEASE(pMS);
    SAFE_RELEASE(pMP);
    SAFE_RELEASE(pMC);
    SAFE_RELEASE(pBA);
    SAFE_RELEASE(pWC);
    SAFE_RELEASE(pFS);
    SAFE_RELEASE(pGB);
}


#ifdef REGISTER_FILTERGRAPH

// FUNCTION: INTRO 0x10001450
HRESULT AddGraphToRot(IUnknown *pUnkGraph, DWORD *pdwRegister)
{
    IMoniker * pMoniker;
    IRunningObjectTable *pROT;
    if (FAILED(GetRunningObjectTable(0, &pROT)))
    {
        return E_FAIL;
    }

    WCHAR wsz[128];
    wsprintfW(wsz, L"FilterGraph %08x pid %08x", (DWORD_PTR)pUnkGraph,
              GetCurrentProcessId());

    HRESULT hr = CreateItemMoniker(L"!", wsz, &pMoniker);
    if (SUCCEEDED(hr))
    {
        // Use the ROTFLAGS_REGISTRATIONKEEPSALIVE to ensure a strong reference
        // to the object.  Using this flag will cause the object to remain
        // registered until it is explicitly revoked with the Revoke() method.
        //
        // Not using this flag means that if GraphEdit remotely connects
        // to this graph and then GraphEdit exits, this object registration
        // will be deleted, causing future attempts by GraphEdit to fail until
        // this application is restarted or until the graph is registered again.
        hr = pROT->Register(ROTFLAGS_REGISTRATIONKEEPSALIVE, pUnkGraph,
                            pMoniker, pdwRegister);
        pMoniker->Release();
    }

    pROT->Release();
    return hr;
}

// (inlined into CloseInterfaces)
void RemoveGraphFromRot(DWORD pdwRegister)
{
    IRunningObjectTable *pROT;

    if (SUCCEEDED(GetRunningObjectTable(0, &pROT)))
    {
        pROT->Revoke(pdwRegister);
        pROT->Release();
    }
}

#endif


// FUNCTION: INTRO 0x10001510
void Msg(TCHAR *szFormat, ...)
{
    TCHAR szBuffer[1024];  // Large buffer for long filenames or URLs
    const size_t NUMCHARS = sizeof(szBuffer) / sizeof(szBuffer[0]);
    const int LASTCHAR = NUMCHARS - 1;

    // Format the input string
    va_list pArgs;
    va_start(pArgs, szFormat);

    // Use a bounded buffer size to prevent buffer overruns.  Limit count to
    // character size minus one to allow for a NULL terminating character.
    _vsntprintf(szBuffer, NUMCHARS - 1, szFormat, pArgs);
    va_end(pArgs);

    // Ensure that the formatted string is NULL-terminated
    szBuffer[LASTCHAR] = TEXT('\0');

    // (the sample's message box that showed the text is gone)
}


// Some video renderers support stepping media frame by frame with the
// IVideoFrameStep interface.  See the interface documentation for more
// details on frame stepping.
//
// FUNCTION: INTRO 0x10001560
BOOL GetFrameStepInterface(void)
{
    HRESULT hr;
    IVideoFrameStep *pFSTest = NULL;

    // Get the frame step interface, if supported
    hr = pGB->QueryInterface(__uuidof(IVideoFrameStep), (PVOID *)&pFSTest);
    if (FAILED(hr))
        return FALSE;

    // Check if this decoder can step
    hr = pFSTest->CanStep(0L, NULL);

    if (hr == S_OK)
    {
        pFS = pFSTest;  // Save interface to global variable for later use
        return TRUE;
    }
    else
    {
        pFSTest->Release();
        return FALSE;
    }
}


// FUNCTION: INTRO 0x10001cc0
HRESULT HandleGraphEvent(void)
{
    LONG evCode, evParam1, evParam2;
    HRESULT hr=S_OK;

    // Make sure that we don't access the media event interface
    // after it has already been released.
    if (!pME)
        return S_OK;

    // Process all queued events
    while(SUCCEEDED(pME->GetEvent(&evCode, (LONG_PTR *) &evParam1,
                    (LONG_PTR *) &evParam2, 0)))
    {
        // Free memory associated with callback, since we're not using it
        hr = pME->FreeEventParams(evCode, evParam1, evParam2);

        // If this is the end of the clip, close it (the sample rewound and played on)
        if(STAB_SEL(EC_COMPLETE == evCode || EC_ERRORABORT == evCode || EC_USERABORT == evCode, EC_COMPLETE == evCode))   // UI-40: an aborted graph ends the playback loop too (EC_ERROR_STILLPLAYING plays on, as 1.4b)
        {
            CloseClip();
            break;
        }
    }

    return hr;
}


// The window procedure of the game window while a movie plays.
// FUNCTION: INTRO 0x10001d50
LRESULT CALLBACK WndMainProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch(message)
    {
        case WM_PAINT:
            OnPaint(hWnd);
            break;

        // Paint the background black (the borders of the video)
        case WM_ERASEBKGND:
            {
                RECT rc;
                GetClientRect(hWnd, &rc);
                HBRUSH hbr = CreateSolidBrush(RGB(0,0,0));
                HDC hdc = GetDC(hWnd);
                FillRect(hdc, &rc, hbr);
                ReleaseDC(hWnd, hdc);
                DeleteObject(hbr);
            }
            break;

        case WM_DISPLAYCHANGE:
            if (pWC)
                pWC->DisplayModeChanged();
            break;

        // Resize the video when the window changes
        case WM_MOVE:
        case WM_SIZE:
            if ((hWnd == ghApp) && (!g_bAudioOnly))
                MoveVideoWindow();
            if (hWnd == ghApp)
                StabPlaceVideoWindow();     // UI-50: the adopted fallback window follows the client area
            break;

        case WM_KEYDOWN:

            switch(toupper((int) wParam))
            {
                case VK_ESCAPE:
                case VK_SPACE:
                    CloseClip();
                    break;
            }
            break;

        case WM_LBUTTONDOWN:
            CloseClip();
            break;

        case WM_GRAPHNOTIFY:
            HandleGraphEvent();
            break;

        case WM_CLOSE:
            return 0;

        default:
            return DefWindowProc(hWnd, message, wParam, lParam);

    } // Window msgs handling

    return DefWindowProc(hWnd, message, wParam, lParam);
}


// FUNCTION: INTRO 0x10001eb0
HRESULT InitializeWindowlessVMR(IBaseFilter **ppVmr9)
{
    IBaseFilter* pVmr = NULL;

    if (!ppVmr9)
        return E_POINTER;
    *ppVmr9 = NULL;

    // Create the VMR and add it to the filter graph.
    HRESULT hr = CoCreateInstance(CLSID_VideoMixingRenderer9, NULL,
                     CLSCTX_INPROC, IID_IBaseFilter, (void**)&pVmr);
    if (SUCCEEDED(hr))
    {
        hr = pGB->AddFilter(pVmr, L"Video Mixing Renderer 9");
        if (SUCCEEDED(hr))
        {
            // Set the rendering mode and number of streams
            CComPtr <IVMRFilterConfig9> pConfig;

            JIF(pVmr->QueryInterface(IID_IVMRFilterConfig9, (void**)&pConfig));
            JIF(pConfig->SetRenderingMode(VMR9Mode_Windowless));

            hr = pVmr->QueryInterface(IID_IVMRWindowlessControl9, (void**)&pWC);
            if( SUCCEEDED(hr))
            {
                JIF(pWC->SetVideoClippingWindow(ghApp));
                JIF(pWC->SetBorderColor(RGB(0,0,0)));
            }
        }

        // Don't release the pVmr interface because we are copying it into
        // the caller's ppVmr9 pointer
        *ppVmr9 = pVmr;
    }

    return hr;
}


// FUNCTION: INTRO 0x100015f0
void OnPaint(HWND hwnd)
{
    HRESULT hr;
    PAINTSTRUCT ps;
    HDC         hdc;
    RECT        rcClient;

    GetClientRect(hwnd, &rcClient);
    hdc = BeginPaint(hwnd, &ps);

    if(pWC && !g_bAudioOnly)
    {
        // When using VMR Windowless mode, you must explicitly tell the
        // renderer when to repaint the video in response to WM_PAINT
        // messages.  This is most important when the video is stopped
        // or paused, since the VMR won't be automatically updating the
        // window as the video plays.
        hr = pWC->RepaintVideo(hwnd, hdc);
    }
    else  // No video image. Just paint the whole client area (black).
    {
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH hbr = CreateSolidBrush(RGB(0,0,0));
        HDC hdc = GetDC(hwnd);
        FillRect(hdc, &rc, hbr);
        ReleaseDC(hwnd, hdc);
        DeleteObject(hbr);
    }

    EndPaint(hwnd, &ps);
}


// Plays one movie into hWnd: subclasses the window, starts COM, checks for the VMR9, plays
// (PlayMovieInWindow returns when the movie is closed) and restores the window procedure.
// FUNCTION: INTRO 0x100023d0
long PlayIntroMovie(char *szFile, HINSTANCE hInstance, HWND hWnd)
{
    HRESULT hr;

    if (szFile == NULL)
        return -1;

    // Set initial media state
    g_psCurrent = Init;

    ghApp = hWnd;
    g_lOldWndProc = SetWindowLongPtr(hWnd, GWLP_WNDPROC, (intptr_t)WndMainProc);   // X3: the ...Ptr forms are SetWindowLong / GWL_WNDPROC on x86
    SetFocus(ghApp);

    // Initialize COM
    if(FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
    {
        SetWindowLongPtr(ghApp, GWLP_WNDPROC, g_lOldWndProc);
        return -1;
    }

    // Verify that the VMR9 is present on this system
    if(!VerifyVMR9())
    {
        STAB_DO(CoUninitialize()) SetWindowLongPtr(ghApp, GWLP_WNDPROC, g_lOldWndProc);   // UI-40: balance the CoInitializeEx above
        return 0;
    }

    g_psCurrent = Init;

    // Start playing the media file
    hr = PlayMovieInWindow(szFile);

    // If we couldn't play the clip, clean up
    if (FAILED(hr))
        CloseClip();

    SetWindowLongPtr(ghApp, GWLP_WNDPROC, g_lOldWndProc);

    // Finished with COM
    CoUninitialize();

    return SUCCEEDED(hr) ? 0 : -1;
}
