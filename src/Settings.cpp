#include "Settings.h"

#include <shlobj.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cwchar>

namespace {

constexpr wchar_t kSection[] = L"General";

// 10^kIntervalDecimals: the grid the interval is stored on.
constexpr double kIntervalScale = 100.0;
static_assert(kIntervalDecimals == 2, "kIntervalScale must match kIntervalDecimals");

constexpr UINT kKnownModifiers = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;

} // namespace

bool SettingsStore::IsValidInterval(double value) noexcept
{
    return std::isfinite(value) && value >= kMinIntervalSeconds && value <= kMaxIntervalSeconds;
}

bool SettingsStore::IsValidFrequency(double value) noexcept
{
    return std::isfinite(value) && value >= kMinFrequencyHz && value <= kMaxFrequencyHz;
}

double SettingsStore::RoundInterval(double seconds) noexcept
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return AppSettings{}.intervalSeconds;
    }
    const double rounded = std::round(seconds * kIntervalScale) / kIntervalScale;
    return std::clamp(rounded, kMinIntervalSeconds, kMaxIntervalSeconds);
}

// Reports the parsed value plus how many decimals the text actually carries,
// so callers can reject input more precise than the settings can keep.
bool SettingsStore::ParseDecimal(const std::wstring& text, double& value, int& decimals)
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

    // Trailing zeros carry no information here: "0.330" is still two decimals.
    decimals = 0;
    const size_t dot = trimmed.find(L'.');
    if (dot != std::wstring::npos) {
        size_t last = trimmed.size() - 1;
        while (last > dot && trimmed[last] == L'0') {
            --last;
        }
        decimals = static_cast<int>(last - dot);
    }

    value = parsed;
    return true;
}

bool SettingsStore::ParseInterval(const std::wstring& text, double& value)
{
    double parsed = 0.0;
    int decimals = 0;
    if (!ParseDecimal(text, parsed, decimals) || decimals > kIntervalDecimals || !IsValidInterval(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

bool SettingsStore::ParseFrequency(const std::wstring& text, double& value)
{
    double parsed = 0.0;
    int decimals = 0;
    if (!ParseDecimal(text, parsed, decimals) || !IsValidFrequency(parsed)) {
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

std::wstring SettingsStore::FormatInterval(double seconds)
{
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return std::wstring();
    }

    wchar_t buffer[64]{};
    swprintf_s(buffer, ARRAYSIZE(buffer), L"%.2f", seconds);

    // Drop decimals that carry no information: "5.00" -> "5", "0.50" -> "0.5".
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

    // IntervalSeconds is authoritative. FrequencyHz is only read from files
    // written by older builds, which had already lost the exact interval.
    wchar_t buffer[128]{};
    GetPrivateProfileStringW(kSection, L"IntervalSeconds", L"", buffer, ARRAYSIZE(buffer), path.c_str());
    double interval = 0.0;
    if (!ParseInterval(buffer, interval)) {
        wchar_t legacy[128]{};
        GetPrivateProfileStringW(kSection, L"FrequencyHz", L"", legacy, ARRAYSIZE(legacy), path.c_str());
        double frequency = 0.0;
        if (ParseFrequency(legacy, frequency) && frequency > 0.0) {
            interval = RoundInterval(1.0 / frequency);
        } else {
            interval = AppSettings{}.intervalSeconds;
        }
    }
    settings.intervalSeconds = interval;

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

    const std::wstring interval = FormatInterval(settings.intervalSeconds);
    bool saved = WritePrivateProfileStringW(kSection, L"IntervalSeconds", interval.c_str(), path.c_str()) != FALSE;

    // Mirror the value as hertz for builds that predate the seconds key.
    const std::wstring frequency = FormatFrequency(1.0 / settings.intervalSeconds);
    saved = WritePrivateProfileStringW(kSection, L"FrequencyHz", frequency.c_str(), path.c_str()) != FALSE && saved;

    saved = WritePrivateProfileStringW(kSection, L"LockCursor", settings.lockCursor ? L"1" : L"0", path.c_str()) != FALSE && saved;
    saved = WritePrivateProfileStringW(kSection, L"Topmost", settings.topmost ? L"1" : L"0", path.c_str()) != FALSE && saved;

    const std::wstring modifiers = std::to_wstring(settings.hotkeyModifiers);
    const std::wstring virtualKey = std::to_wstring(settings.hotkeyVirtualKey);
    saved = WritePrivateProfileStringW(kSection, L"HotkeyModifiers", modifiers.c_str(), path.c_str()) != FALSE && saved;
    saved = WritePrivateProfileStringW(kSection, L"HotkeyVirtualKey", virtualKey.c_str(), path.c_str()) != FALSE && saved;
    return saved;
}