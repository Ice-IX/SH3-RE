// MiniDumper.cpp - crash handler (Utils.dll 0x10002fe0-0x10003892): writes a minidump
// next to the executable and offers to mail it through MAPI.  Based on the MiniDumper
// sample of the "Post-Mortem Debugging Your Application with Minidumps" article, with a
// report dialog (resource 0x84, MiniDumper.rc).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <mbstring.h>
#include <dbghelp.h>
#include <mapi.h>
#include "UtilsMisc.h"
#include "resource.h"

extern HINSTANCE g_hInstance;      // Utils.cpp

typedef BOOL (WINAPI *MINIDUMPWRITEDUMP)(HANDLE hProcess, DWORD dwPid, HANDLE hFile, MINIDUMP_TYPE DumpType,
                                         CONST PMINIDUMP_EXCEPTION_INFORMATION ExceptionParam,
                                         CONST PMINIDUMP_USER_STREAM_INFORMATION UserStreamParam,
                                         CONST PMINIDUMP_CALLBACK_INFORMATION CallbackParam);

char g_szLabelVersion[] = "\r\rLABEL VERSION: ";

// FUNCTION: UTILS 0x10002fe0
BOOL CALLBACK MiniDumpCallback(PVOID param, CONST PMINIDUMP_CALLBACK_INPUT input, PMINIDUMP_CALLBACK_OUTPUT output)
{
    if (input->CallbackType == ModuleCallback)
        output->ModuleWriteFlags = ModuleWriteCvRecord;
    return TRUE;
}

MINIDUMP_CALLBACK_INFORMATION g_MiniDumpCallback = { MiniDumpCallback, 0 };
// External linkage: the original emits the pointer (.rdata 0x10009604, in front of this
// object's strings); a plain `char *const` has internal linkage and is dropped.
extern char *const g_pszLabelVersion = g_szLabelVersion;

static char s_szAppName[0x40];        // InitMiniDumper's name: dump file "<name>.dmp", message box title
static char s_szComments[0x800];      // the user's text from the report dialog + label
static char s_szEmail[0x80];          // report recipient
static char s_szLabel[0x40];          // build label

// Optional ini next to the executable: [MiniDumpReport] Email= and Label= override the
// built-in recipient and label shown in the report dialog.
#define CRASH_REPORT_CFG "CrashReport.cfg"

// The crash-report dialog: centred on the desktop, prefilled from CrashReport.cfg; OK
// stores the comments (with the label appended) and the e-mail address.
// FUNCTION: UTILS 0x10003000
static INT_PTR CALLBACK ReportDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_INITDIALOG:
    {
        RECT rc[2];     // [0] desktop client area, [1] dialog (an array: the original's stack order)
        GetClientRect(GetDesktopWindow(), &rc[0]);
        GetWindowRect(hDlg, &rc[1]);
        SetWindowPos(hDlg, NULL, (rc[0].left + rc[0].right - (rc[1].right - rc[1].left)) / 2,
                     (rc[0].top + rc[0].bottom - (rc[1].bottom - rc[1].top)) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        char szCfg[MAX_PATH] = "";
        char szModule[MAX_PATH] = "";
        char *pFile;
        GetModuleFileNameA(NULL, szModule, MAX_PATH);
        if (GetFullPathNameA(szModule, MAX_PATH, szCfg, &pFile))
        {
            *pFile = 0;
            if (strlen(szCfg) + sizeof(CRASH_REPORT_CFG) < MAX_PATH)
                strcat(szCfg, CRASH_REPORT_CFG);
            else
                szCfg[0] = 0;
        }
        else
            szCfg[0] = 0;
        GetPrivateProfileStringA("MiniDumpReport", "Email", "dpologea@ubisoft.ro", s_szEmail,
                                 sizeof(s_szEmail) - 1 - strlen(g_szLabelVersion), szCfg);
        GetPrivateProfileStringA("MiniDumpReport", "Label", "Unknown", s_szLabel, sizeof(s_szLabel), szCfg);
        SetWindowTextA(GetDlgItem(hDlg, IDC_EMAIL), s_szEmail);
        SetWindowTextA(GetDlgItem(hDlg, IDC_COMMENTS), "Replace this text with your comments!");
        SetWindowTextA(GetDlgItem(hDlg, IDC_LABEL), s_szLabel);
        break;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDOK:
            SendMessageA(GetDlgItem(hDlg, IDC_COMMENTS), WM_GETTEXT, sizeof(s_szComments), (LPARAM)s_szComments);
            strcat(s_szComments, g_szLabelVersion);
            strcat(s_szComments, s_szLabel);
            GetWindowTextA(GetDlgItem(hDlg, IDC_EMAIL), s_szEmail, sizeof(s_szEmail) - 1);
            EndDialog(hDlg, IDOK);
            break;
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            break;
        }
        break;
    }
    return FALSE;
}

// The unhandled-exception filter: loads DBGHELP.DLL (the one next to the executable first),
// writes "<exe dir>\<app name>.dmp" (MiniDumpNormal), shows the report dialog and on OK
// mails the dump through Simple MAPI; finally a message box with the outcome.  Returns
// EXCEPTION_EXECUTE_HANDLER (the process ends) only when the dump was written.
// FUNCTION: UTILS 0x100032d0
static LONG WINAPI TopLevelFilter(struct _EXCEPTION_POINTERS *pExceptionInfo)
{
    LONG retval = EXCEPTION_CONTINUE_SEARCH;
    HMODULE hDll = NULL;
    char szDumpPath[MAX_PATH];
    char szDbgHelpPath[MAX_PATH] = "";
    if (GetModuleFileNameA(NULL, szDumpPath, MAX_PATH))
    {
        strcpy(szDbgHelpPath, szDumpPath);
        char *pSlash = (char *)_mbsrchr((unsigned char *)szDbgHelpPath, '\\');
        if (pSlash)
        {
            strcpy(pSlash + 1, "DBGHELP.DLL");
            hDll = LoadLibraryA(szDbgHelpPath);
        }
    }
    if (!hDll)
        hDll = LoadLibraryA("DBGHELP.DLL");

    char *szResult;
    char szScratch[MAX_PATH];
    if (hDll)
    {
        MINIDUMPWRITEDUMP pDump = (MINIDUMPWRITEDUMP)GetProcAddress(hDll, "MiniDumpWriteDump");
        if (pDump)
        {
            if (!szDumpPath[0])
            {
                if (!GetTempPathA(MAX_PATH, szDumpPath))
                    strcpy(szDumpPath, "c:\\temp\\");
            }
            else
            {
                char szModule[MAX_PATH];
                char *pFile;
                strcpy(szModule, szDumpPath);
                if (GetFullPathNameA(szModule, MAX_PATH, szDumpPath, &pFile))
                    *pFile = 0;
            }
            char szFileName[MAX_PATH];
            strcpy(szFileName, s_szAppName);
            strcat(szFileName, ".dmp");
            strcat(szDumpPath, szFileName);

            HANDLE hFile = CreateFileA(szDumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS,
                                       FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile != INVALID_HANDLE_VALUE)
            {
                MINIDUMP_EXCEPTION_INFORMATION ExInfo;
                ExInfo.ThreadId = GetCurrentThreadId();
                ExInfo.ExceptionPointers = pExceptionInfo;
                ExInfo.ClientPointers = FALSE;
                BOOL bOK = pDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, &ExInfo, NULL, NULL);
                if (bOK)
                {
                    sprintf(szScratch, "Saved dump file to '%s'", szDumpPath);
                    retval = EXCEPTION_EXECUTE_HANDLER;
                }
                else
                    sprintf(szScratch, "Failed to save dump file to '%s' (error %d)", szDumpPath, GetLastError());
                szResult = szScratch;
                CloseHandle(hFile);
                if (bOK)
                {
                    switch (DialogBoxParamA(g_hInstance, MAKEINTRESOURCE(IDD_CRASHREPORT), NULL, ReportDlgProc, 0))
                    {
                    case IDOK:
                    {
                        HMODULE hMapi = LoadLibraryA("mapi32.dll");
                        if (hMapi)
                        {
                            LPMAPILOGON pLogon = (LPMAPILOGON)GetProcAddress(hMapi, "MAPILogon");
                            LPMAPILOGOFF pLogoff = (LPMAPILOGOFF)GetProcAddress(hMapi, "MAPILogoff");
                            LPMAPIRESOLVENAME pResolveName = (LPMAPIRESOLVENAME)GetProcAddress(hMapi, "MAPIResolveName");
                            LPMAPISENDMAIL pSendMail = (LPMAPISENDMAIL)GetProcAddress(hMapi, "MAPISendMail");
                            LPMAPIFREEBUFFER pFreeBuffer = (LPMAPIFREEBUFFER)GetProcAddress(hMapi, "MAPIFreeBuffer");
                            if (pLogon && pLogoff && pResolveName && pSendMail && pFreeBuffer)
                            {
                                LHANDLE hSession;
                                ULONG err = pLogon(0, NULL, NULL, MAPI_LOGON_UI, 0, &hSession);
                                if (err == SUCCESS_SUCCESS)
                                {
                                    lpMapiRecipDesc pRecip;
                                    err = pResolveName(hSession, 0, s_szEmail, MAPI_DIALOG, 0, &pRecip);
                                    if (err == SUCCESS_SUCCESS)
                                    {
                                        MapiFileDesc file;
                                        file.ulReserved = 0;
                                        file.flFlags = 0;
                                        file.nPosition = (ULONG)-1;
                                        file.lpszPathName = szDumpPath;
                                        file.lpszFileName = szFileName;
                                        file.lpFileType = NULL;
                                        MapiRecipDesc to;
                                        to.ulReserved = pRecip->ulReserved;
                                        to.ulRecipClass = MAPI_TO;
                                        to.lpszName = pRecip->lpszName;
                                        to.lpszAddress = pRecip->lpszAddress;
                                        to.ulEIDSize = pRecip->ulEIDSize;
                                        to.lpEntryID = pRecip->lpEntryID;
                                        MapiMessage message;
                                        message.ulReserved = 0;
                                        message.lpszSubject = "SH3 Crash Report";
                                        message.lpszNoteText = s_szComments;
                                        message.lpszMessageType = NULL;
                                        message.lpszDateReceived = NULL;
                                        message.lpszConversationID = NULL;
                                        message.flFlags = 0;
                                        message.lpOriginator = NULL;
                                        message.nRecipCount = 1;
                                        message.lpRecips = &to;
                                        message.nFileCount = 1;
                                        message.lpFiles = &file;
                                        err = pSendMail(hSession, 0, &message, 0, 0);
                                        if (err != SUCCESS_SUCCESS)
                                        {
                                            sprintf(szScratch, "MapiSendMail returned %d", err);
                                            szResult = szScratch;
                                        }
                                    }
                                    else
                                    {
                                        sprintf(szScratch, "MAPIResolveName returned %d", err);
                                        szResult = szScratch;
                                    }
                                    pFreeBuffer(pRecip);
                                    pLogoff(hSession, 0, 0, 0);
                                }
                                else
                                {
                                    sprintf(szScratch, "MAPILogon returned %d", err);
                                    szResult = szScratch;
                                }
                            }
                        }
                        break;
                    }
                    case IDCANCEL:
                        break;
                    default:
                        sprintf(szScratch, "DialogBox returned %d (hWndApp=%p, hInstApp=%p)", GetLastError(), (void *)0,
                                g_hInstance);
                        szResult = szScratch;
                        break;
                    }
                }
            }
            else
            {
                sprintf(szScratch, "Failed to create dump file '%s' (error %d)", szDumpPath, GetLastError());
                szResult = szScratch;
            }
        }
        else
            szResult = "DBGHELP.DLL too old";
    }
    else
        szResult = "DBGHELP.DLL not found";
    MessageBoxA(NULL, szResult, s_szAppName, MB_OK);
    return retval;
}

// Installs the crash handler once (later calls return false).
// FUNCTION: UTILS 0x10003830
bool InitMiniDumper(char const *appName)
{
    if (s_szAppName[0])
        return false;
    if (appName)
        strcpy(s_szAppName, appName);
    else
        strcpy(s_szAppName, "Application");
    s_szEmail[sizeof(s_szEmail) - 1] = 0;
    SetUnhandledExceptionFilter(TopLevelFilter);
    return true;
}
