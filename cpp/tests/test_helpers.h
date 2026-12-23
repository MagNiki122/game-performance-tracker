#pragma once

#include <filesystem>
#include <string>

struct Result
{
    int exitCode;
    std::string out;
    std::string err;
};

// Counts and prints one test. The result is shown only if the test failed.
void check(const std::string& name, bool ok, const Result& result);

void runGameListTests(const std::filesystem::path& folder);
void runGameDetectionTests(const std::filesystem::path& folder);
