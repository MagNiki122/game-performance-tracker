// A harmless program that the tests copy under other names. It is not a game: it only waits.
//   stand-in <seconds> [--deny | --ignore]   --deny: nobody may open this process. --ignore: ignores Ctrl+C.
//   stand-in --open <process id>             Opens and reads that process, to prove api-trace notices it.
#include <windows.h>
#include <sddl.h>
#include <cstdlib>
#include <cwchar>
#pragma comment(lib, "advapi32.lib")

int wmain(int argc, wchar_t** argv)
{
    if (argc > 2 && !wcscmp(argv[1], L"--open"))
    {
        HANDLE process = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, _wtoi(argv[2]));
        char buffer[16];
        SIZE_T count = 0;
        const BOOL ok = ReadProcessMemory(process, GetModuleHandleW(L"ntdll.dll"), buffer, sizeof(buffer), &count);
        return ok ? 0 : 1;
    }
    if (argc > 2 && !wcscmp(argv[2], L"--ignore"))
        SetConsoleCtrlHandler(nullptr, TRUE);
    if (argc > 2 && !wcscmp(argv[2], L"--deny"))
    {
        PSECURITY_DESCRIPTOR sd = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(D;;GA;;;WD)", SDDL_REVISION_1, &sd, nullptr)
            || !SetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, sd))
            return 9;
    }
    Sleep(1000 * (argc > 1 ? _wtoi(argv[1]) : 30));
    return 0;
}
