#include <windows.h>

#include "MainWindow.h"
#include "Settings.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    // Make sure DPI awareness is active even if the embedded manifest is
    // ignored by an unusual host; failure is harmless when already set.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HANDLE singleInstance = CreateMutexW(nullptr, TRUE, L"Local\\MouseClicker.SingleInstance");
    if (singleInstance != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(MainWindow::kClassName, nullptr);
        if (existing != nullptr) {
            if (IsIconic(existing)) {
                ShowWindow(existing, SW_RESTORE);
            }
            SetForegroundWindow(existing);
        }
        CloseHandle(singleInstance);
        return 0;
    }

    const AppSettings settings = SettingsStore().Load();

    MainWindow window;
    const int exitCode = window.Run(instance, settings);

    if (singleInstance != nullptr) {
        ReleaseMutex(singleInstance);
        CloseHandle(singleInstance);
    }
    return exitCode;
}
