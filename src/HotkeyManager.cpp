#include "HotkeyManager.h"

#include <cwchar>

#include "Win32Util.h"

namespace {

const wchar_t* KeyName(UINT virtualKey)
{
    switch (virtualKey) {
    case VK_SPACE: return L"Space";
    case VK_TAB: return L"Tab";
    case VK_RETURN: return L"Enter";
    case VK_ESCAPE: return L"Esc";
    case VK_BACK: return L"Backspace";
    case VK_INSERT: return L"Insert";
    case VK_DELETE: return L"Delete";
    case VK_HOME: return L"Home";
    case VK_END: return L"End";
    case VK_PRIOR: return L"PageUp";
    case VK_NEXT: return L"PageDown";
    case VK_LEFT: return L"Left";
    case VK_RIGHT: return L"Right";
    case VK_UP: return L"Up";
    case VK_DOWN: return L"Down";
    case VK_SNAPSHOT: return L"PrintScreen";
    case VK_PAUSE: return L"Pause";
    case VK_SCROLL: return L"ScrollLock";
    case VK_CAPITAL: return L"CapsLock";
    case VK_NUMLOCK: return L"NumLock";
    case VK_ADD: return L"Num+";
    case VK_SUBTRACT: return L"Num-";
    case VK_MULTIPLY: return L"Num*";
    case VK_DIVIDE: return L"Num/";
    case VK_DECIMAL: return L"Num.";
    default: return nullptr;
    }
}

std::wstring FunctionKeyName(UINT virtualKey)
{
    std::wstring name = L"F";
    name += std::to_wstring(virtualKey - VK_F1 + 1);
    return name;
}

} // namespace

bool HotkeyManager::IsModifierKey(UINT virtualKey) noexcept
{
    switch (virtualKey) {
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:
    case VK_LWIN:
    case VK_RWIN:
        return true;
    default:
        return false;
    }
}

bool HotkeyManager::IsAcceptable(UINT modifiers, UINT virtualKey) noexcept
{
    if (virtualKey == 0 || virtualKey > 0xFF) {
        return false;
    }
    if (IsModifierKey(virtualKey)) {
        return false;
    }
    if (virtualKey == VK_PACKET || virtualKey == VK_PROCESSKEY) {
        return false;
    }
    if (modifiers == 0) {
        // Only function keys may be used without a modifier.
        return virtualKey >= VK_F1 && virtualKey <= VK_F24;
    }
    return true;
}

std::wstring HotkeyManager::Format(UINT modifiers, UINT virtualKey)
{
    std::wstring text;
    auto append = [&text](const std::wstring& part) {
        if (!text.empty()) {
            text.push_back(L'+');
        }
        text += part;
    };

    if ((modifiers & MOD_CONTROL) != 0) {
        append(L"Ctrl");
    }
    if ((modifiers & MOD_ALT) != 0) {
        append(L"Alt");
    }
    if ((modifiers & MOD_SHIFT) != 0) {
        append(L"Shift");
    }
    if ((modifiers & MOD_WIN) != 0) {
        append(L"Win");
    }

    if (virtualKey >= VK_F1 && virtualKey <= VK_F24) {
        append(FunctionKeyName(virtualKey));
    } else if ((virtualKey >= L'A' && virtualKey <= L'Z') || (virtualKey >= L'0' && virtualKey <= L'9')) {
        append(std::wstring(1, static_cast<wchar_t>(virtualKey)));
    } else {
        const wchar_t* name = KeyName(virtualKey);
        if (name != nullptr) {
            append(name);
        } else {
            wchar_t buffer[16]{};
            swprintf_s(buffer, ARRAYSIZE(buffer), L"0x%02X", virtualKey);
            append(buffer);
        }
    }

    return text;
}

bool HotkeyManager::Register(HWND window, UINT modifiers, UINT virtualKey, std::wstring& error)
{
    Unregister();

    if (window == nullptr || !IsAcceptable(modifiers, virtualKey)) {
        error = L"该组合键不能用作启停热键。";
        return false;
    }

    if (::RegisterHotKey(window, kToggleHotkeyId, modifiers | MOD_NOREPEAT, virtualKey) == FALSE) {
        error = win32::FormatWin32Error(GetLastError());
        return false;
    }

    window_ = window;
    modifiers_ = modifiers;
    virtualKey_ = virtualKey;
    registered_ = true;
    return true;
}

void HotkeyManager::Unregister()
{
    if (registered_ && window_ != nullptr) {
        UnregisterHotKey(window_, kToggleHotkeyId);
    }
    registered_ = false;
    window_ = nullptr;
    modifiers_ = 0;
    virtualKey_ = 0;
}
