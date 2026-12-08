#pragma once

#include <windows.h>
#include <string>

class HotkeyManager
{
public:
    static constexpr int kToggleHotkeyId = 1;

    bool Register(HWND window, UINT modifiers, UINT virtualKey, std::wstring& error);
    void Unregister();

    bool IsRegistered() const noexcept { return registered_; }
    UINT Modifiers() const noexcept { return modifiers_; }
    UINT VirtualKey() const noexcept { return virtualKey_; }

    static bool IsModifierKey(UINT virtualKey) noexcept;
    static bool IsAcceptable(UINT modifiers, UINT virtualKey) noexcept;
    static std::wstring Format(UINT modifiers, UINT virtualKey);

private:
    HWND window_ = nullptr;
    UINT modifiers_ = 0;
    UINT virtualKey_ = 0;
    bool registered_ = false;
};
