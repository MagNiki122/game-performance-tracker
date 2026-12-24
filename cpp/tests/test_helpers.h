#pragma once

#include <filesystem>
#include <string>

// Tests throw this from their platform to end the tracker, which otherwise runs until Ctrl+C.
struct EndOfTest
{
};

// The exit code in a Result when the tracker was still running at the end of the test.
inline constexpr int stillRunning = -1;

struct Result
{
    int exitCode;
    std::string out;
    std::string err;
};

// Counts and prints one test. The result is shown only if the test failed.
void check(const std::string& name, bool ok, const Result& result);

void runCpuUsageTests();
void runGameListTests(const std::filesystem::path& folder);
void runGameDetectionTests(const std::filesystem::path& folder);
void runRamUsageTests();
