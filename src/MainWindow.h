#pragma once

#include <windows.h>

#include <chrono>
#include <optional>
#include <string>

#include "ClickerEngine.h"
#include "HotkeyManager.h"
#include "Settings.h"

class MainWindow
{
public:
    static constexpr wchar_t kClassName[] = L"MouseClickerMainWindow";
    static constexpr wchar_t kWindowTitle[] = L"鼠标连点器";

    int Run(HINSTANCE instance, const AppSettings& settings);

private:
    enum class UiState
    {
        Idle,
        Arming,
        Running,
    };

    enum ControlId : int
    {
        kIdFrequencyLabel = 100,
        kIdFrequencyEdit,
        kIdFrequencyUnit,
        kIdFrequencyHint,
        kIdHotkeyLabel,
        kIdHotkeyDisplay,
        kIdHotkeyChange,
        kIdLockCursor,
        kIdTopmost,
        kIdStatus,
        kIdDetail,
        kIdStartStop,
    };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool CreateControls();
    void LayoutControls();
    void RecreateFonts();
    void SetFonts();
    HWND CreateStatic(const wchar_t* text, int id);
    HWND CreateButton(const wchar_t* text, int id, DWORD style);

    void RefreshControls();
    void SyncUiTimer();
    void HandleUiTimer();
    void UpdateStatusText();
    void UpdateDetailText();
    void UpdateRunDetail();

    bool ReadInterval(double& seconds, bool showError);
    void ToggleStartStop();
    void BeginArming();
    void CancelArming();
    void StartClicking();
    void StopClicking();
    void FailStart(const std::wstring& message);
    void DetectWorkerExit();

    void BeginHotkeyCapture();
    void EndHotkeyCapture(bool apply, UINT modifiers, UINT virtualKey);
    void RegisterConfiguredHotkey();

    void ApplyTopmost();
    void SaveSettings();
    std::wstring StateText() const;

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;

    HWND frequencyLabel_ = nullptr;
    HWND frequencyEdit_ = nullptr;
    HWND frequencyUnit_ = nullptr;
    HWND frequencyHint_ = nullptr;
    HWND hotkeyLabel_ = nullptr;
    HWND hotkeyDisplay_ = nullptr;
    HWND hotkeyChange_ = nullptr;
    HWND lockCursor_ = nullptr;
    HWND topmost_ = nullptr;
    HWND status_ = nullptr;
    HWND detail_ = nullptr;
    HWND startStop_ = nullptr;

    HFONT fontNormal_ = nullptr;
    HFONT fontBold_ = nullptr;

    AppSettings settings_;
    ClickerEngine engine_;
    HotkeyManager hotkey_;

    UiState state_ = UiState::Idle;
    bool capturingHotkey_ = false;

    std::chrono::steady_clock::time_point armingDeadline_{};
    std::wstring lastEngineError_;
    std::wstring startupWarning_;

    POINT activeLockPoint_{};
    bool hasActiveLockPoint_ = false;

    // Repaint bookkeeping for the running click counter.
    double runIntervalSeconds_ = 0.0;
    uint64_t shownClickCount_ = 0;
    std::chrono::steady_clock::time_point detailUpdatedAt_{};

    // Result of the previous run, kept so the UI can show it after stopping.
    uint64_t lastRunCount_ = 0;
    bool hasLastRun_ = false;
    POINT lastLockPoint_{};
    bool hasLastLockPoint_ = false;

    // Previous hotkey kept for rollback when a rebind fails.
    UINT previousHotkeyModifiers_ = 0;
    UINT previousHotkeyVirtualKey_ = VK_F11;
};
