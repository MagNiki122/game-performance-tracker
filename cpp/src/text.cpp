#include "text.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <string_view>

namespace
{

// The text must be shorter than INT_MAX bytes. Bytes that aren't valid UTF-8, such as half of
// a character that was cut in two, become the replacement character U+FFFD.
std::wstring toWide(std::string_view text)
{
    if (text.empty())
        return {};
    const int bytes = static_cast<int>(text.size());
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, nullptr, 0);
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, wide.data(), length);
    return wide;
}

} // namespace

std::string toUtf8(const std::wstring& wide)
{
    if (wide.empty())
        return {};
    const int length = static_cast<int>(wide.size());
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
    std::string text(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, text.data(), bytes, nullptr, nullptr);
    return text;
}

bool sameIgnoringCase(std::string_view a, std::string_view b)
{
    const std::wstring wideA = toWide(a);
    const std::wstring wideB = toWide(b);
    return CompareStringOrdinal(wideA.data(), static_cast<int>(wideA.size()),
                                wideB.data(), static_cast<int>(wideB.size()), TRUE) == CSTR_EQUAL;
}
