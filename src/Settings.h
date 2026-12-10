#pragma once

#include <windows.h>
#include <string>

// The click interval is persisted in seconds ("seconds per click") with at
// most two decimals, which is the same precision the edit box shows; that is
// what keeps a saved value identical after a restart. The engine still works
// in hertz. The range 0.01 ~ 6000 seconds mirrors 100 ~ 1/6000 Hz.
constexpr double kMinIntervalSeconds = 0.01;
constexpr double kMaxIntervalSeconds = 6000.0;
constexpr double kMinFrequencyHz = 1.0 / kMaxIntervalSeconds;
constexpr double kMaxFrequencyHz = 1.0 / kMinIntervalSeconds;
constexpr int kIntervalDecimals = 2;

struct AppSettings
{
    // Default interval is 5 seconds per click (0.2 Hz).
    double intervalSeconds = 5.0;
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

    static bool IsValidInterval(double value) noexcept;
    static bool ParseInterval(const std::wstring& text, double& value);
    static std::wstring FormatInterval(double seconds);

    // Snaps a value to the stored precision and into the supported range;
    // used when deriving an interval from other sources.
    static double RoundInterval(double seconds) noexcept;

private:
    static std::wstring SettingsPath();
    static bool ParseDecimal(const std::wstring& text, double& value, int& decimals);
    static std::wstring FormatDecimal(double value);

    // Legacy "FrequencyHz" support, kept so settings written by older builds
    // still load with the same visible interval.
    static bool IsValidFrequency(double value) noexcept;
    static bool ParseFrequency(const std::wstring& text, double& value);
    static std::wstring FormatFrequency(double value);
};