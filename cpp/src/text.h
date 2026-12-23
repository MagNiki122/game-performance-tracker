#pragma once

#include <string>
#include <string_view>

// Text inside the program is UTF-8. Windows functions use UTF-16, which is what std::wstring holds.
std::string toUtf8(const std::wstring& wide);

// Compares names the way Windows compares file names, so É and é match too.
bool sameIgnoringCase(std::string_view a, std::string_view b);
