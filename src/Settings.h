#pragma once

#include <windows.h>
#include <string>

// The click interval is persisted in seconds ("seconds per click") with at
// most two decimals, which is the same precision the edit box shows; that is
// what keeps a saved value identical after a restart. Anything more precise
// than that is rounded to the same grid on input. The engine still works in
// hertz. The range 0.01 ~ 6000 seconds mirrors 100 ~ 1/6000 Hz.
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
    // Accepts any number of decimals and snaps the result to kIntervalDecimals;
    // only values outside the supported range are rejected.
    static bool ParseInterval(const std::wstring& text, double& value);
    static std::wstring FormatInterval(double seconds);

    // Rounds to the stored precision; used when deriving an interval from
    // other sources (e.g. the legacy hertz key).
    static double RoundInterval(double seconds) noexcept;

private:
    static std::wstring SettingsPath();
    static bool ParseDecimal(const std::wstring& text, double& value);
    static std::wstring FormatDecimal(double value);

    // Legacy "FrequencyHz" support, kept so settings written by older builds
    // still load with the same visible interval.
    static bool IsValidFrequency(double value) noexcept;
    static bool ParseFrequency(const std::wstring& text, double& value);
    static std::wstring FormatFrequency(double value);
};