#include "Settings.h"

#include <shlobj.h>

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cwchar>

namespace {

constexpr double kMinFrequency = kMinFrequencyHz;
constexpr double kMaxFrequency = kMaxFrequencyHz;
constexpr double kMinInterval = kMinIntervalSeconds;   // seconds per click, i.e. 100 Hz
constexpr double kMaxInterval = kMaxIntervalSeconds;  // seconds per click, i.e. 1/6000 Hz
constexpr wchar_t kSection[] = L"General";

constexpr UINT kKnownModifiers = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;

} // namespace

bool SettingsStore::IsValidFrequency(double value) noexcept
{
    return std::isfinite(value) && value >= kMinFrequency && value <= kMaxFrequency;
}

bool SettingsStore::ParseDecimal(const std::wstring& text, double& value)
{
    const size_t begin = text.find_first_not_of(L" \t\r\n");
    const size_t end = text.find_last_not_of(L" \t\r\n");
    if (begin == std::wstring::npos || end == std::wstring::npos) {
        return false;
    }
    const std::wstring trimmed = text.substr(begin, end - begin + 1);

    bool digitSeen = false;
    bool dotSeen = false;
    for (const wchar_t ch : trimmed) {
        if (ch >= L'0' && ch <= L'9') {
            digitSeen = true;
            continue;
        }
        if (ch == L'.') {
            if (dotSeen) {
                return false;
            }
            dotSeen = true;
            continue;
        }
        return false;
    }
    if (!digitSeen) {
        return false;
    }

    wchar_t* parseEnd = nullptr;
    errno = 0;
    const double parsed = std::wcstod(trimmed.c_str(), &parseEnd);
    if (errno == ERANGE || parseEnd == nullptr || *parseEnd != L'\0') {
        return false;
    }
    value = parsed;
    return true;
}

bool SettingsStore::ParseFrequency(const std::wstring& text, double& value)
{
    double parsed = 0.0;
    if (!ParseDecimal(text, parsed) || !IsValidFrequency(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

bool SettingsStore::ParseInterval(const std::wstring& text, double& value)
{
    double parsed = 0.0;
    if (!ParseDecimal(text, parsed) || parsed < kMinInterval || parsed > kMaxInterval) {
        return false;
    }
    value = parsed;
    return true;
}

std::wstring SettingsStore::FormatDecimal(double value)
{
    wchar_t buffer[64]{};
    swprintf_s(buffer, ARRAYSIZE(buffer), L"%.6f", value);

    std::wstring text = buffer;
    if (text.find(L'.') != std::wstring::npos) {
        while (!text.empty() && text.back() == L'0') {
            text.pop_back();
        }
        if (!text.empty() && text.back() == L'.') {
            text.pop_back();
        }
    }
    return text;
}

std::wstring SettingsStore::FormatFrequency(double value)
{
    return FormatDecimal(value);
}

std::wstring SettingsStore::FormatInterval(double frequencyHz)
{
    if (!(frequencyHz > 0.0) || !std::isfinite(frequencyHz)) {
        return std::wstring();
    }
    return FormatDecimal(1.0 / frequencyHz);
}

std::wstring SettingsStore::SettingsPath()
{
    PWSTR appData = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &appData)) || appData == nullptr) {
        return std::wstring();
    }

    std::wstring directory = appData;
    CoTaskMemFree(appData);

    directory += L"\\MouseClicker";
    CreateDirectoryW(directory.c_str(), nullptr);
    directory += L"\\settings.ini";
    return directory;
}

AppSettings SettingsStore::Load() const
{
    AppSettings settings;
    const std::wstring path = SettingsPath();
    if (path.empty()) {
        return settings;
    }

    wchar_t buffer[128]{};
    GetPrivateProfileStringW(kSection, L"FrequencyHz", L"0.2", buffer, ARRAYSIZE(buffer), path.c_str());
    double frequency = 0.2;
    if (ParseFrequency(buffer, frequency)) {
        settings.frequencyHz = frequency;
    }

    settings.lockCursor = GetPrivateProfileIntW(kSection, L"LockCursor", 1, path.c_str()) != 0;
    settings.topmost = GetPrivateProfileIntW(kSection, L"Topmost", 0, path.c_str()) != 0;

    const UINT modifiers = static_cast<UINT>(GetPrivateProfileIntW(kSection, L"HotkeyModifiers", 0, path.c_str())) & kKnownModifiers;
    const UINT virtualKey = static_cast<UINT>(GetPrivateProfileIntW(kSection, L"HotkeyVirtualKey", VK_F11, path.c_str()));
    if (virtualKey != 0 && virtualKey <= 0xFF) {
        settings.hotkeyModifiers = modifiers;
        settings.hotkeyVirtualKey = virtualKey;
    }

    return settings;
}

bool SettingsStore::Save(const AppSettings& settings) const
{
    const std::wstring path = SettingsPath();
    if (path.empty()) {
        return false;
    }

    const std::wstring frequency = FormatFrequency(settings.frequencyHz);
    bool saved = WritePrivateProfileStringW(kSection, L"FrequencyHz", frequency.c_str(), path.c_str()) != FALSE;
    saved = WritePrivateProfileStringW(kSection, L"LockCursor", settings.lockCursor ? L"1" : L"0", path.c_str()) != FALSE && saved;
    saved = WritePrivateProfileStringW(kSection, L"Topmost", settings.topmost ? L"1" : L"0", path.c_str()) != FALSE && saved;

    const std::wstring modifiers = std::to_wstring(settings.hotkeyModifiers);
    const std::wstring virtualKey = std::to_wstring(settings.hotkeyVirtualKey);
    saved = WritePrivateProfileStringW(kSection, L"HotkeyModifiers", modifiers.c_str(), path.c_str()) != FALSE && saved;
    saved = WritePrivateProfileStringW(kSection, L"HotkeyVirtualKey", virtualKey.c_str(), path.c_str()) != FALSE && saved;
    return saved;
}
