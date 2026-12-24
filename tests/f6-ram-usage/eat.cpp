// Allocates and touches this many MB, prints "ready", and frees it after this many seconds, or at once when stopped.
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
int main(int, char** argv)
{
    const SIZE_T bytes = static_cast<SIZE_T>(std::atoi(argv[1])) << 20;
    auto* p = static_cast<unsigned long long*>(VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!p) return 1;
    unsigned long long x = 88172645463325252ull; // Random contents, so that Windows can't compress them.
    for (SIZE_T i = 0; i < bytes / 8; ++i) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; p[i] = x; }
    puts("ready"); fflush(stdout);
    Sleep(1000 * std::atoi(argv[2]));
}
