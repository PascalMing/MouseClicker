#pragma once

#include <windows.h>
#include <string>

// The UI takes the interval between clicks in seconds ("seconds per click");
// internally everything still works in hertz. The interval range
// 0.01 ~ 6000 seconds mirrors the frequency range 1/6000 ~ 100 Hz.
constexpr double kMinIntervalSeconds = 0.01;
constexpr double kMaxIntervalSeconds = 6000.0;
constexpr double kMinFrequencyHz = 1.0 / kMaxIntervalSeconds;
constexpr double kMaxFrequencyHz = 1.0 / kMinIntervalSeconds;

struct AppSettings
{
    // Default interval is 5 seconds per click (0.2 Hz).
    double frequencyHz = 0.2;
    bool lockCursor = true;
    bool topmost = false;
    UINT hotkeyModifiers = 0;
    UINT hotkeyVirtualKey = VK_F11;
};

class SettingsStore
{
public:
    AppSettings Load() const;
    bool Save(const AppSettings& settings) const;

    static bool IsValidFrequency(double value) noexcept;
    static bool ParseFrequency(const std::wstring& text, double& value);
    static std::wstring FormatFrequency(double value);

    static bool ParseInterval(const std::wstring& text, double& value);
    static std::wstring FormatInterval(double frequencyHz);

private:
    static std::wstring SettingsPath();
    static bool ParseDecimal(const std::wstring& text, double& value);
    static std::wstring FormatDecimal(double value);
};
