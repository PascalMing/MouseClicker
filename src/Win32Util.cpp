#include "Win32Util.h"

#include <cwchar>

namespace win32 {

std::wstring FormatWin32Error(DWORD error)
{
    wchar_t* buffer = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD language = MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT);
    const DWORD length = FormatMessageW(flags, nullptr, error, language,
                                        reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);

    std::wstring message;
    if (length != 0 && buffer != nullptr) {
        message.assign(buffer, length);
        while (!message.empty() &&
               (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ')) {
            message.pop_back();
        }
    }
    if (buffer != nullptr) {
        LocalFree(buffer);
    }

    if (message.empty()) {
        wchar_t fallback[64]{};
        swprintf_s(fallback, ARRAYSIZE(fallback), L"错误代码 %lu", static_cast<unsigned long>(error));
        message = fallback;
    }
    return message;
}

int ScaleDip(int dip, UINT dpi) noexcept
{
    return MulDiv(dip, static_cast<int>(dpi), 96);
}

} // namespace win32
