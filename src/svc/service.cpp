#include <cstdlib>
#include <iostream>
#include <cstring>
#include <windows.h>
#include <libloaderapi.h>
#include <strsafe.h>

#pragma comment(lib, "advapi32.lib")

#define SVC_NAME L"tinky"
#define WINKY_EXE  L"winkey.exe"

static SERVICE_STATUS        g_status;
static SERVICE_STATUS_HANDLE g_statusHandle = NULL;
static HANDLE                g_stopEvent    = NULL;
static PROCESS_INFORMATION   g_winky;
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
                    fwprintf(stderr, L"Service {%s} already exists.\n", SVC_NAME);
                else
                    fwprintf(stderr, L"CreateService failed (%lu)\n", e);
                CloseServiceHandle(scm);
                return 1;
            }

            wprintf(L"Service {%s} installed successfully.\n", SVC_NAME);
            CloseServiceHandle(svc);
            CloseServiceHandle(scm);
            return 0;
        }

        static int runAsService(char **av) {
            if (std::strcmp(av[1], "install") == 0)
                return Install();
            if (std::strcmp(av[1], "start") == 0)
                return WithService(
                    SERVICE_START,
                    L"Started",
                    DoStart
                );
            if (std::strcmp(av[1], "stop") == 0)
                return WithService(
                    SERVICE_STOP,
                    L"Stopped",
                    DoStop
                );
            if (std::strcmp(av[1], "delete") == 0)
                return WithService(
                    DELETE,
                    L"Deleted",
                    DoDelete
                );
            return printUsage(av[0]);
        }

        static int printUsage(const char *program)
        {
            std::cerr << "Usage: " << program << " <install | start | stop | delete>\n";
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
                    L"Service {%s} %s successfully.\n", 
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

        static void LaunchWinky(void)
        {   
            WCHAR dir[MAX_PATH];
            WCHAR cmd[MAX_PATH];
            if (!GetExeDir(dir, MAX_PATH)) return;
            if (FAILED(StringCchPrintfW(cmd, MAX_PATH, L"\"%s\\%s\"", dir, WINKY_EXE))) return;

            STARTUPINFOW si;
            ZeroMemory(&si, sizeof(si));
            si.cb = sizeof(si);
            ZeroMemory(&g_winky, sizeof(g_winky));

            // Plain CreateProcess. (tinky-winky would impersonate a SYSTEM
            // token and use CreateProcessAsUser here — intentionally omitted.)
            if (CreateProcessW(
                    NULL,
                    cmd,
                    NULL,
                    NULL,
                    FALSE,
                    CREATE_NO_WINDOW,
                    NULL,
                    dir,
                    &si,
                    &g_winky))
            {
                g_winkyRunning = TRUE;
            }
        }

        static DWORD WINAPI SvcCtrlHandler(DWORD ctrl, DWORD evType, LPVOID evData, LPVOID ctx)
        {
            UNREFERENCED_PARAMETER(evType);
            UNREFERENCED_PARAMETER(evData);
            UNREFERENCED_PARAMETER(ctx);

            switch (ctrl) {
            case SERVICE_CONTROL_STOP:
                ReportStatus(SERVICE_STOP_PENDING, NO_ERROR, 3000);
                SetEvent(g_stopEvent);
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
            TerminateProcess(g_winky.hProcess, 0);
            WaitForSingleObject(g_winky.hProcess, 3000);
            CloseHandle(g_winky.hProcess);
            CloseHandle(g_winky.hThread);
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
    
};
