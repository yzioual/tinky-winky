#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>

int wmain(void)
{
    HANDLE mutex = CreateMutexW(NULL, TRUE, L"Global\\winky_single_instance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        return 0;
    }

    const wchar_t* logPath = L"C:\\ProgramData\\winky.log";

    for (;;) {
        SYSTEMTIME t;
        GetLocalTime(&t);

        FILE* f = _wfopen(logPath, L"a, ccs=UTF-8");
        if (f) {
            fwprintf(f, L"[%02d.%02d.%04d %02d:%02d:%02d] winky heartbeat\n",
                     t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute, t.wSecond);
            fclose(f);
        }
        Sleep(2000);
    }
}