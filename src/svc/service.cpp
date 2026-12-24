#include <cstdlib>
#include <iostream>
#include <cstring>
#include <windows.h>
#include <libloaderapi.h>

#define SVC_NAME L"tinky"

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

        static int runAsService(const char **av) {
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
};
