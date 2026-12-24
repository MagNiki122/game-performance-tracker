// Runs all the automated tests. Started with --stand-in, this program instead pretends to be a
// game: it does nothing for a while, then closes. See game_detection_tests.cpp.

#include "test_helpers.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

namespace
{

namespace fs = std::filesystem;

int passed = 0;
int failed = 0;
bool finished = false;

// Runs whenever the program exits. If the code being tested ended the program partway through,
// even with exit code 0, this makes the run fail.
void failIfUnfinished()
{
    if (finished)
        return;
    std::cout << "FAIL  the program ended before the tests finished" << std::endl;
    std::_Exit(1);
}

} // namespace

void check(const std::string& name, bool ok, const Result& result)
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << std::endl;
    if (ok)
    {
        ++passed;
        return;
    }
    ++failed;
    std::cout << "      exit code: " << result.exitCode << "\n      output: " << result.out
              << "\n      errors: " << result.err << '\n';
}

int main(int argumentCount, char* arguments[])
{
    if (argumentCount > 1 && std::string_view(arguments[1]) == "--stand-in")
    {
        std::this_thread::sleep_for(std::chrono::seconds(30)); // The tests normally end it sooner.
        return 0;
    }

    if (std::atexit(failIfUnfinished) != 0)
    {
        std::cout << "FAIL  the tests couldn't start\n";
        return 1;
    }

    // The process ID keeps two test runs at the same time apart. The letters \u00E9 and \u65E5 check
    // that paths with non-English characters work (F2 E7).
    const fs::path folder = fs::temp_directory_path() / std::format(L"tracker-tests-\u00E9\u65E5-{}", GetCurrentProcessId());
    try
    {
        fs::create_directories(folder);
        runGameListTests(folder);
        runCpuUsageTests();
        runRamUsageTests();
        runGameDetectionTests(folder);
    }
    catch (const std::exception& error)
    {
        std::cout << "FAIL  the tests couldn't finish: " << error.what() << '\n';
        ++failed;
    }

    std::error_code ignored;
    fs::remove_all(folder, ignored);

    finished = true;
    std::cout << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
