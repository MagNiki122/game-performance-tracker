#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// Closes a handle from Windows when it goes out of scope, on every path out of a function.
// Only for functions that return INVALID_HANDLE_VALUE when they fail, such as CreateFileW.
// Others, such as CreateEventW, return NULL instead, which this class would treat as open.
class WindowsHandle
{
public:
    explicit WindowsHandle(HANDLE handle) : handle_(handle) {}
    ~WindowsHandle()
    {
        if (isOpen())
            CloseHandle(handle_);
    }
    WindowsHandle(const WindowsHandle&) = delete;
    WindowsHandle& operator=(const WindowsHandle&) = delete;

    bool isOpen() const { return handle_ != INVALID_HANDLE_VALUE; }
    HANDLE get() const { return handle_; }

private:
    HANDLE handle_;
};
