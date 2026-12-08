#pragma once

#include <windows.h>
#include <string>

namespace win32 {

std::wstring FormatWin32Error(DWORD error);
int ScaleDip(int dip, UINT dpi) noexcept;

} // namespace win32
