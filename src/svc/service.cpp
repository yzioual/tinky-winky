#include <cstdlib>
#include <iostream>
#include <windows.h>
#include <libloaderapi.h>
#include <strsafe.h>
#include <winbase.h>
#include <TlHelp32.h>
#include <processthreadsapi.h>
#include <wtsapi32.h>
#include <security.h>
#include <windows.h>
#include <strsafe.h>
#include <wtsapi32.h>
#include <security.h>
#include <TlHelp32.h>

#include <cstdlib>
#include <iostream>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "wtsapi32.lib")

#define SVC_NAME L"tinky"
#define WINKY_EXE  L"winkey.exe"

static SERVICE_STATUS        g_status;
static SERVICE_STATUS_HANDLE g_statusHandle = NULL;
static HANDLE                g_stopEvent    = NULL;
static PROCESS_INFORMATION   g_winky = {};
static STARTUPINFOW          g_StartupInfo = {};
static BOOL                  g_winkyRunning = FALSE;

class Service
{
    public:
        static int Install(void) {
            WCHAR path[MAX_PATH];

            if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) {
                std::cerr << "Failed to get module file name\n";
                return EXIT_FAILURE;
            }

            SC_HANDLE scm = OpenSCManagerW(
                nullptr, 
                nullptr, 
                SC_MANAGER_CREATE_SERVICE
            );

            if (!scm) {
                fwprintf(
                    stderr, 
                    L"OpenSCManager failed (%lu)\n",
                    GetLastError()
                ); 
                return 1;
            }

            SC_HANDLE svc = CreateServiceW(
                scm,
                SVC_NAME,
                SVC_NAME,
                SERVICE_ALL_ACCESS,
                SERVICE_WIN32_OWN_PROCESS,
                SERVICE_DEMAND_START,
                SERVICE_ERROR_NORMAL,
                path,
                NULL, NULL, NULL,            // load-order group / tag / dependencies: none
                NULL,                        // account: NULL => LocalSystem
                NULL);                       // password: none needed for LocalSystem
            

            if (!svc) {
                 DWORD e = GetLastError();
                if (e == ERROR_SERVICE_EXISTS)
                    fwprintf(stderr, L"Service {%ls} already exists.\n", SVC_NAME);
                else
                    fwprintf(stderr, L"CreateService failed (%lu)\n", e);
                CloseServiceHandle(scm);
                return 1;
            }

            wprintf(L"Service {%ls} installed successfully.\n", SVC_NAME);
            CloseServiceHandle(svc);
            CloseServiceHandle(scm);
            return 0;
        }

        static int runAsService(wchar_t **av) {
            if (std::wcscmp(av[1], L"install") == 0)
                return Install();
            if (std::wcscmp(av[1], L"start") == 0)
                return WithService(
                    SERVICE_START,
                    L"Started",
                    DoStart
                );
            if (std::wcscmp(av[1], L"stop") == 0)
                return WithService(
                    SERVICE_STOP,
                    L"Stopped",
                    DoStop
                );
            if (std::wcscmp(av[1], L"delete") == 0)
                return WithService(
                    DELETE,
                    L"Deleted",
                    DoDelete
                );
            return printUsage(av[0]);
        }

        static int printUsage(const wchar_t *program)
        {
            std::wcerr << L"Usage: " << program
                    << L" <install | start | stop | delete>\n";

            return EXIT_FAILURE;
        }

        static BOOL Report(const wchar_t* api, BOOL succeeded)
        {
            if (!succeeded) 
                fwprintf(
                    stderr,
                    L"%ls failed (%lu)\n",
                    api, 
                    GetLastError()
                );
            return succeeded;
        }

        static BOOL DoStart(SC_HANDLE svc)
        {
            return Report(
                L"StartService", 
                StartServiceW(svc, 0, NULL)
            );
        }

        static BOOL DoStop(SC_HANDLE svc)
        {
            SERVICE_STATUS status;
            return Report(
                L"ControlService", 
                ControlService(svc, SERVICE_CONTROL_STOP, &status)
            );
        }

        static BOOL DoDelete(SC_HANDLE svc)
        {
            return Report(L"DeleteService", DeleteService(svc));
        }

        static int WithService(
            DWORD access,
            const wchar_t *ok,
            BOOL (*action)(SC_HANDLE)
        ) {
            SC_HANDLE scm = OpenSCManagerW(
                NULL, 
                NULL, 
                SC_MANAGER_CONNECT
            );

            if (!scm) {
                fwprintf(
                    stderr, 
                    L"OpenSCManager failed (%lu)\n", 
                    GetLastError()
                );
                return 1;
            }

            SC_HANDLE svc = OpenServiceW(scm, SVC_NAME, access);
            if (!svc) {
                fwprintf(
                    stderr, 
                    L"OpenService failed (%lu)\n", 
                    GetLastError()
                );
                CloseServiceHandle(scm);
                return 1;
            }

            int rc = 0;
            if (action(svc))
                wprintf(
                    L"Service {%ls} %ls successfully.\n", 
                    SVC_NAME, 
                    ok
                );
            else
                rc = 1;

            CloseServiceHandle(svc);
            CloseServiceHandle(scm);
            return rc;
        }

        static BOOL GetExeDir(LPWSTR buf, DWORD cch)
        {
            DWORD n = GetModuleFileNameW(NULL, buf, cch);
            if (n == 0 || n == cch) return FALSE;
            for (DWORD i = n; i > 0; --i) {
                if (buf[i - 1] == L'\\') { buf[i - 1] = L'\0'; return TRUE; }
            }
            return FALSE;
        }
        
        static void ReportStatus(DWORD state, DWORD exitCode, DWORD waitHint)
        {
            static DWORD checkPoint = 1;

            g_status.dwCurrentState     = state;
            g_status.dwWin32ExitCode    = exitCode;
            g_status.dwWaitHint         = waitHint;
            g_status.dwControlsAccepted = (state == SERVICE_START_PENDING) ? 0 : SERVICE_ACCEPT_STOP;

            if (state == SERVICE_RUNNING || state == SERVICE_STOPPED)
                g_status.dwCheckPoint = 0;
            else
                g_status.dwCheckPoint = checkPoint++;

            SetServiceStatus(g_statusHandle, &g_status);
        }

        static BOOL EnableTcbPrivilege()
        {
            HANDLE hTok = NULL;
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, &hTok))
                return FALSE;

            TOKEN_PRIVILEGES tp{};
            tp.PrivilegeCount = 1;
            if (!LookupPrivilegeValueW(NULL, SE_TCB_NAME, &tp.Privileges[0].Luid)) {
                CloseHandle(hTok);
                return FALSE;
            }
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

            BOOL ok = AdjustTokenPrivileges(hTok, FALSE, &tp, sizeof(tp), NULL, NULL);
            BOOL result = ok && (GetLastError() == ERROR_SUCCESS);
            CloseHandle(hTok);
            return result;
        }

        static BOOL GetUserToken(HANDLE* outToken)
        {
            PWTS_SESSION_INFOW sessions = NULL;
            DWORD count = 0;
            if (!WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &count))
                return FALSE;

            for (DWORD i = 0; i < count; i++) {
                if (sessions[i].State == WTSActive || sessions[i].State == WTSConnectQuery) {
                    HANDLE hTok = NULL;
                    if (WTSQueryUserToken(sessions[i].SessionId, &hTok)) {
                        *outToken = hTok;
                        WTSFreeMemory(sessions);
                        return TRUE;
                    }
                }
            }

            WTSFreeMemory(sessions);
            return FALSE;
        }
        
        static void LaunchWinky(void)
        {   
            DebugLog(L"LaunchWinky entered");

            WCHAR dir[MAX_PATH];
            WCHAR cmd[MAX_PATH];
            if (!GetExeDir(dir, MAX_PATH)) {
                DebugLog(L"GetExeDir failed");
                return;
            }
            DebugLog(dir);

            if (FAILED(StringCchPrintfW(cmd, MAX_PATH, L"%s\\%s", dir, WINKY_EXE))) {
                DebugLog(L"StringCchPrintfW failed");
                return;
            }
            DebugLog(cmd);

            if (!EnableTcbPrivilege()) {
                DebugLog(L"EnableTcbPrivilege failed");
                return;
            }
            DebugLog(L"EnableTcbPrivilege OK");

            HANDLE hUserToken = NULL;
            if (!GetUserToken(&hUserToken)) {
                DebugLog(L"GetUserToken failed");
                return;
            }
            DebugLog(L"GetUserToken OK");

            ZeroMemory(&g_StartupInfo, sizeof(g_StartupInfo));
            g_StartupInfo.cb = sizeof(STARTUPINFOW);
            ZeroMemory(&g_winky, sizeof(g_winky));

            BOOL created = CreateProcessAsUserW(
                hUserToken,
                NULL, 
                cmd, 
                NULL, 
                NULL, 
                FALSE, 
                CREATE_NO_WINDOW, 
                NULL, 
                dir, 
                &g_StartupInfo, 
                &g_winky
            );

            if (!created) {
                DWORD err = GetLastError();
                wchar_t buf[128];
                swprintf_s(buf, L"CreateProcessAsUserW failed: %lu", err);
                DebugLog(buf);
                CloseHandle(hUserToken);
                return;
            }

            DebugLog(L"CreateProcessAsUserW OK");
            g_winkyRunning = TRUE;
            CloseHandle(hUserToken);
        }

        static DWORD WINAPI SvcCtrlHandler(DWORD ctrl, DWORD evType, LPVOID evData, LPVOID ctx)
        {
            UNREFERENCED_PARAMETER(evType);
            UNREFERENCED_PARAMETER(evData);
            UNREFERENCED_PARAMETER(ctx);

            switch (ctrl) {
            case SERVICE_CONTROL_STOP:
                ReportStatus(SERVICE_STOP_PENDING, NO_ERROR, 3000);
                if (g_stopEvent) SetEvent(g_stopEvent);
                return NO_ERROR;
            case SERVICE_CONTROL_INTERROGATE:
                return NO_ERROR;
            default:
                return ERROR_CALL_NOT_IMPLEMENTED;
            }
        }

        static void KillWinky(void)
        {
            if (!g_winkyRunning) return;
            if (g_winky.hProcess) {
                TerminateProcess(g_winky.hProcess, 0);
                WaitForSingleObject(g_winky.hProcess, 3000);
                CloseHandle(g_winky.hProcess);
                g_winky.hProcess = NULL;
            }
            if (g_winky.hThread) {
                CloseHandle(g_winky.hThread);
                g_winky.hThread = NULL;
            }
            g_winkyRunning = FALSE;
        }

        static VOID WINAPI SvcMain(DWORD argc, LPWSTR* argv)
        {
            UNREFERENCED_PARAMETER(argc);
            UNREFERENCED_PARAMETER(argv);

            g_statusHandle = RegisterServiceCtrlHandlerExW(SVC_NAME, SvcCtrlHandler, NULL);
            if (!g_statusHandle)
                return;

            ZeroMemory(&g_status, sizeof(g_status));
            g_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;

            ReportStatus(SERVICE_START_PENDING, NO_ERROR, 3000);

            g_stopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
            if (!g_stopEvent) {
                ReportStatus(SERVICE_STOPPED, GetLastError(), 0);
                return;
            }

            LaunchWinky();
            ReportStatus(SERVICE_RUNNING, NO_ERROR, 0);
            WaitForSingleObject(g_stopEvent, INFINITE);
            KillWinky();
            CloseHandle(g_stopEvent);
            ReportStatus(SERVICE_STOPPED, NO_ERROR, 0);
        }

        static void DebugLog(const wchar_t* msg)
        {
            HANDLE hFile = CreateFileW(L"C:\\Users\\user\\Desktop\\tink\\tinky-winky\\debug.log",
                                        GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile != INVALID_HANDLE_VALUE) {
                SetFilePointer(hFile, 0, NULL, FILE_END);
                DWORD written;
                wchar_t line[512];
                SYSTEMTIME st;
                GetSystemTime(&st);
                swprintf_s(line, L"%02d:%02d:%02d.%03d: %s\n",
                        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
                WriteFile(hFile, line, (DWORD)(wcslen(line) * 2), &written, NULL);
                CloseHandle(hFile);
            }
        }
    
};