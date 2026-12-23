// Runs the tracker under a small debugger and logs each call that opens, reads or changes a process or
// thread, however it is reached. Only the tracker is debugged, never the program it looks for.
//   api-trace <log file> <seconds> <program> [arguments]
#include <windows.h>
#include <cstdio>
#include <map>
#include <string>

struct Watched { const char* dll; const char* name; bool foreignOnly; BYTE old; };
static Watched watched[] = {
    {"ntdll", "NtOpenProcess"}, {"ntdll", "NtOpenThread"}, {"ntdll", "NtGetNextProcess"}, {"ntdll", "NtGetNextThread"},
    {"ntdll", "NtReadVirtualMemory"}, {"ntdll", "NtReadVirtualMemoryEx"}, {"ntdll", "NtWriteVirtualMemory"}, {"ntdll", "NtCreateThreadEx"},
    {"ntdll", "NtDuplicateObject"}, {"ntdll", "NtQueueApcThread"}, {"ntdll", "NtSuspendProcess"}, {"ntdll", "NtCreateUserProcess"},
    {"ntdll", "NtAllocateVirtualMemory", true}, {"ntdll", "NtProtectVirtualMemory", true}, {"ntdll", "NtQueryInformationProcess", true},
    {"ntdll", "NtLoadDriver"}, {"kernel32", "CreateToolhelp32Snapshot"}, {"user32", "SetWindowsHookExW"},
};

int wmain(int argc, wchar_t** argv)
{
    FILE* log = _wfopen(argv[1], L"w");
    const ULONGLONG limit = GetTickCount64() + 1000ull * _wtoi(argv[2]);
    std::wstring command;
    for (int i = 3; i < argc; ++i)
        command += (i > 3 ? L" \"" : L"\"") + std::wstring(argv[i]) + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, DEBUG_ONLY_THIS_PROCESS, nullptr, nullptr, &si, &pi))
        return 100;
    std::map<BYTE*, Watched*> points;
    std::map<DWORD, HANDLE> threads;
    std::map<DWORD, BYTE*> stepping;
    const auto put = [&](BYTE* at, BYTE value) { SIZE_T n; WriteProcessMemory(pi.hProcess, at, &value, 1, &n); FlushInstructionCache(pi.hProcess, at, 1); };
    bool started = false;
    for (;;)
    {
        DEBUG_EVENT event;
        if (!WaitForDebugEvent(&event, 100))
        {
            if (GetTickCount64() > limit) { fprintf(log, "TIME LIMIT\n"); TerminateProcess(pi.hProcess, 77); fclose(log); return 77; }
            continue;
        }
        DWORD answer = DBG_CONTINUE;
        const DWORD tid = event.dwThreadId;
        if (event.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) threads[tid] = event.u.CreateProcessInfo.hThread;
        else if (event.dwDebugEventCode == CREATE_THREAD_DEBUG_EVENT) threads[tid] = event.u.CreateThread.hThread;
        else if (event.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT)
        {
            const int code = static_cast<int>(event.u.ExitProcess.dwExitCode);
            fprintf(log, "EXIT %d\n", code);
            fclose(log);
            ContinueDebugEvent(event.dwProcessId, tid, DBG_CONTINUE);
            return code;
        }
        else if (event.dwDebugEventCode == EXCEPTION_DEBUG_EVENT)
        {
            const DWORD code = event.u.Exception.ExceptionRecord.ExceptionCode;
            BYTE* at = static_cast<BYTE*>(event.u.Exception.ExceptionRecord.ExceptionAddress);
            CONTEXT c{};
            c.ContextFlags = CONTEXT_FULL;
            if (code == EXCEPTION_BREAKPOINT && !started)
            {
                started = true; // Windows' own breakpoint, before any of the program's code runs.
                for (Watched& w : watched)
                {
                    HMODULE dll = GetModuleHandleA(w.dll); // System DLLs are at the same address in every process.
                    BYTE* f = dll ? reinterpret_cast<BYTE*>(GetProcAddress(dll, w.name)) : nullptr;
                    SIZE_T n = 0;
                    if (f && ReadProcessMemory(pi.hProcess, f, &w.old, 1, &n) && n == 1) { points[f] = &w; put(f, 0xCC); fprintf(log, "WATCH %s\n", w.name); }
                }
            }
            else if (code == EXCEPTION_BREAKPOINT && points.count(at))
            {
                GetThreadContext(threads[tid], &c);
                const Watched& w = *points[at];
                const LONGLONG target = static_cast<LONGLONG>(w.name == std::string("NtCreateThreadEx") ? c.R9 : c.Rcx);
                if (!w.foreignOnly || target != -1)
                {
                    ULONGLONG id = 0;
                    SIZE_T n;
                    if (w.name == std::string("NtOpenProcess")) ReadProcessMemory(pi.hProcess, reinterpret_cast<void*>(c.R9), &id, 8, &n);
                    fprintf(log, "CALL %llu %s first=%llx target=%llx pid=%llu\n", GetTickCount64(), w.name, c.Rcx, static_cast<ULONGLONG>(target), id);
                    fflush(log);
                }
                put(at, w.old);
                c.Rip = reinterpret_cast<DWORD64>(at);
                c.EFlags |= 0x100;
                SetThreadContext(threads[tid], &c);
                stepping[tid] = at;
            }
            else if (code == EXCEPTION_SINGLE_STEP && stepping.count(tid)) { put(stepping[tid], 0xCC); stepping.erase(tid); }
            else answer = DBG_EXCEPTION_NOT_HANDLED;
        }
        ContinueDebugEvent(event.dwProcessId, tid, answer);
        if (GetTickCount64() > limit) { fprintf(log, "TIME LIMIT\n"); TerminateProcess(pi.hProcess, 77); fclose(log); return 77; }
    }
}
