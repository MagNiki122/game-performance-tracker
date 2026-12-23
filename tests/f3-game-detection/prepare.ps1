# Builds what the F3 checks need, in tests/tmp/tools: the stand-in, the call tracer, and two changed
# copies of the program. 'forced' makes Windows' calls fail on demand; 'fast' checks every millisecond.
. "$PSScriptRoot\..\f2-game-list\common.ps1"
$t = "$Tmp\tools"; if (Test-Path $t) { cmd /c rmdir /s /q "$t" }
New-Item -ItemType Directory $t | Out-Null
Enter-Dev amd64
Set-Location $t
$cc = 'cl /nologo /std:c++20 /EHsc /W4 /O2 /MD'
$c1 = Build "$t\stand-in.log" "$cc `"$PSScriptRoot\stand-in.cpp`" /Fe:stand-in.exe"
$c2 = Build "$t\api-trace.log" "$cc /D_CRT_SECURE_NO_WARNINGS `"$PSScriptRoot\api-trace.cpp`" /Fe:api-trace.exe user32.lib"
Check 'stand-in and tracer build' ("$c1$c2" -eq '00') "exits $c1 $c2"
$fake = @'

#include <cstdio>
#include <cstdlib>
#include <cwchar>
// QA_PLAN has one letter per check, and the last one repeats: S, F and N make the snapshot, the first entry
// or a later entry fail; B leaves the name of QA_NAME empty; anything else works normally.
static char qaMode = '.';
static int qaEntries = 0;
static HANDLE qaSnapshot(DWORD flags, DWORD id)
{
    static size_t check = 0;
    const char* plan = std::getenv("QA_PLAN");
    qaMode = plan[check];
    if (plan[check + 1]) ++check;
    qaEntries = 0;
    if (FILE* log = std::fopen(std::getenv("QA_LOG"), "a")) { std::fprintf(log, "%llu %c\n", GetTickCount64(), qaMode); std::fclose(log); }
    if (qaMode == 'S') { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }
    return CreateToolhelp32Snapshot(flags, id);
}
static BOOL qaEntry(BOOL result, PROCESSENTRY32W* entry)
{
    const DWORD error = GetLastError();
    if (result && qaMode == 'B' && !_wcsicmp(entry->szExeFile, _wgetenv(L"QA_NAME"))) entry->szExeFile[0] = 0;
    if (qaMode == 'F' || (qaMode == 'N' && ++qaEntries > 5)) { SetLastError(ERROR_GEN_FAILURE); return FALSE; }
    SetLastError(error);
    return result;
}
static BOOL qaFirst(HANDLE h, PROCESSENTRY32W* e) { return qaEntry(Process32FirstW(h, e), e); }
static BOOL qaNext(HANDLE h, PROCESSENTRY32W* e) { return qaEntry(Process32NextW(h, e), e); }
#define CreateToolhelp32Snapshot qaSnapshot
#define Process32FirstW qaFirst
#define Process32NextW qaNext
'@
function Copy-Changed($name, $file, $from, $to, $flags) {
    New-Item -ItemType Directory "$t\$name" | Out-Null; Copy-Item "$Repo\cpp\src\*" "$t\$name"
    $code = [IO.File]::ReadAllText("$t\$name\$file"); if (-not $code.Contains($from)) { throw "$file changed: $from not found" }
    [IO.File]::WriteAllText("$t\$name\$file", $code.Replace($from, $to))
    Set-Location "$t\$name"
    $c = Build "$t\$name.log" "cl /nologo /std:c++20 /EHsc /D_CRT_SECURE_NO_WARNINGS $flags *.cpp /Fe:..\$name.exe"
    Check "changed copy '$name' builds" ($c -eq 0) "exit $c"
    Set-Location $t
}
Copy-Changed 'forced' 'game_detection.cpp' '#include <tlhelp32.h>' "#include <tlhelp32.h>$fake" '/O2 /MD'
Copy-Changed 'fast' 'tracker.cpp' 'std::chrono::seconds(3)' 'std::chrono::milliseconds(1)' '/O2 /MD'
Copy-Changed 'fast-debug' 'tracker.cpp' 'std::chrono::seconds(3)' 'std::chrono::milliseconds(1)' '/Od /MDd'
"$Fails failures"
