#include "MainWindow.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <optional>
#include <vector>

#include "Win32Util.h"
#include "resource.h"

namespace {

constexpr int kArmingCountdownMs = 3000;
constexpr UINT_PTR kUiTimerId = 1;
constexpr UINT kUiTimerIntervalMs = 100;

// Runs faster than this repaint the click counter at most once per second;
// slower runs repaint after every completed click.
constexpr double kFastIntervalSeconds = 1.0;
constexpr auto kFastRunDetailPeriod = std::chrono::milliseconds(1000);

constexpr int kMargin = 16;
constexpr int kColumnLabelWidth = 84;
constexpr int kColumnControl = kMargin + kColumnLabelWidth;
constexpr int kEditWidth = 76;
constexpr int kWindowWidthDip = 360;
constexpr int kWindowHeightDip = 270;

std::wstring FormatPoint(const POINT& point)
{
    wchar_t buffer[64]{};
    swprintf_s(buffer, ARRAYSIZE(buffer), L"(%ld, %ld)", point.x, point.y);
    return buffer;
}

std::wstring FormatCount(uint64_t count)
{
    wchar_t buffer[64]{};
    swprintf_s(buffer, ARRAYSIZE(buffer), L"%llu", static_cast<unsigned long long>(count));
    return buffer;
}

std::wstring DescribeEngineError(DWORD error)
{
    if (error == ERROR_INVALID_FUNCTION) {
        return L"输入事件被系统拦截，目标程序可能以管理员权限运行。";
    }
    if (error == ERROR_ACCESS_DENIED) {
        return L"访问被拒绝，请尝试以管理员身份运行本程序。";
    }
    return win32::FormatWin32Error(error);
}

bool IsChecked(HWND control)
{
    return SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void SetChecked(HWND control, bool checked)
{
    SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

} // namespace

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    MainWindow* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self != nullptr) {
        return self->HandleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

int MainWindow::Run(HINSTANCE instance, const AppSettings& settings)
{
    instance_ = instance;
    settings_ = settings;

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = &MainWindow::WndProc;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    windowClass.lpszClassName = kClassName;
    windowClass.hIconSm = windowClass.hIcon;

    if (RegisterClassExW(&windowClass) == 0) {
        MessageBoxW(nullptr, L"注册窗口类失败。", kWindowTitle, MB_ICONERROR | MB_OK);
        return 1;
    }

    const UINT dpi = GetDpiForSystem();
    RECT windowRect{0, 0, win32::ScaleDip(kWindowWidthDip, dpi), win32::ScaleDip(kWindowHeightDip, dpi)};
    AdjustWindowRectExForDpi(&windowRect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             FALSE, WS_EX_CONTROLPARENT, dpi);

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int width = windowRect.right - windowRect.left;
    const int height = windowRect.bottom - windowRect.top;
    const int x = workArea.left + ((workArea.right - workArea.left) - width) / 2;
    const int y = workArea.top + ((workArea.bottom - workArea.top) - height) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_CONTROLPARENT, kClassName, kWindowTitle,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        x, y, width, height, nullptr, nullptr, instance, this);
    if (hwnd == nullptr) {
        MessageBoxW(nullptr, L"创建窗口失败。", kWindowTitle, MB_ICONERROR | MB_OK);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);

    if (!startupWarning_.empty()) {
        MessageBoxW(hwnd, startupWarning_.c_str(), kWindowTitle, MB_ICONWARNING | MB_OK);
        startupWarning_.clear();
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        const bool captured = capturingHotkey_;
        if (!captured && IsDialogMessageW(hwnd, &message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

LRESULT MainWindow::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        if (!CreateControls()) {
            return -1;
        }
        dpi_ = GetDpiForWindow(hwnd_);
        RecreateFonts();
        LayoutControls();
        RefreshControls();
        ApplyTopmost();
        RegisterConfiguredHotkey();
        return 0;

    case WM_DPICHANGED: {
        dpi_ = HIWORD(wParam);
        const auto* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        RecreateFonts();
        LayoutControls();
        return 0;
    }

    case WM_TIMER:
        if (wParam == kUiTimerId) {
            HandleUiTimer();
            return 0;
        }
        break;

    case WM_HOTKEY:
        if (wParam == HotkeyManager::kToggleHotkeyId && !capturingHotkey_) {
            switch (state_) {
            case UiState::Idle:
                StartClicking();
                break;
            case UiState::Arming:
                CancelArming();
                break;
            case UiState::Running:
                StopClicking();
                break;
            }
            return 0;
        }
        break;

    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        if (id == kIdStartStop && notification == BN_CLICKED) {
            ToggleStartStop();
            return 0;
        }
        if (id == kIdHotkeyChange && notification == BN_CLICKED) {
            BeginHotkeyCapture();
            return 0;
        }
        if (id == kIdTopmost && notification == BN_CLICKED) {
            settings_.topmost = IsChecked(topmost_);
            ApplyTopmost();
            SaveSettings();
            return 0;
        }
        if (id == kIdLockCursor && notification == BN_CLICKED) {
            settings_.lockCursor = IsChecked(lockCursor_);
            SaveSettings();
            return 0;
        }
        break;
    }

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (capturingHotkey_) {
            const UINT virtualKey = static_cast<UINT>(wParam);
            if (virtualKey == VK_ESCAPE) {
                EndHotkeyCapture(false, 0, 0);
                return 0;
            }
            // Keep Alt+F4 working as a normal close instead of binding it.
            if (virtualKey == VK_F4 && (GetKeyState(VK_MENU) & 0x8000) != 0) {
                PostMessageW(hwnd_, WM_CLOSE, 0, 0);
                return 0;
            }
            if (HotkeyManager::IsModifierKey(virtualKey)) {
                return 0;
            }

            UINT modifiers = 0;
            if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                modifiers |= MOD_CONTROL;
            }
            if ((GetKeyState(VK_MENU) & 0x8000) != 0) {
                modifiers |= MOD_ALT;
            }
            if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
                modifiers |= MOD_SHIFT;
            }
            if (((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) != 0) {
                modifiers |= MOD_WIN;
            }

            if (!HotkeyManager::IsAcceptable(modifiers, virtualKey)) {
                MessageBeep(MB_ICONWARNING);
                SetWindowTextW(status_, L"该按键需与 Ctrl/Alt/Shift/Win 组合使用，Esc 取消");
                return 0;
            }

            EndHotkeyCapture(true, modifiers, virtualKey);
            return 0;
        }
        break;

    case WM_SYSCOMMAND:
        if (capturingHotkey_ && (wParam & 0xFFF0) == SC_CLOSE) {
            EndHotkeyCapture(false, 0, 0);
            return 0;
        }
        break;

    case WM_CLOSE:
        CancelArming();
        StopClicking();
        SaveSettings();
        KillTimer(hwnd_, kUiTimerId);
        hotkey_.Unregister();
        DestroyWindow(hwnd_);
        return 0;

    case WM_ENDSESSION:
        if (wParam != FALSE) {
            engine_.Stop();
            hotkey_.Unregister();
        }
        return 0;

    case WM_DESTROY:
        if (fontNormal_ != nullptr) {
            DeleteObject(fontNormal_);
            fontNormal_ = nullptr;
        }
        if (fontBold_ != nullptr) {
            DeleteObject(fontBold_);
            fontBold_ = nullptr;
        }
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

HWND MainWindow::CreateStatic(const wchar_t* text, int id)
{
    return CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                           0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
}

HWND MainWindow::CreateButton(const wchar_t* text, int id, DWORD style)
{
    return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                           0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
}

bool MainWindow::CreateControls()
{
    frequencyLabel_ = CreateStatic(L"点击间隔", kIdFrequencyLabel);
    frequencyEdit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                     0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdFrequencyEdit)), instance_, nullptr);
    frequencyUnit_ = CreateStatic(L"秒/次", kIdFrequencyUnit);
    frequencyHint_ = CreateStatic(L"范围 0.01 ~ 6000 秒，保留 2 位小数", kIdFrequencyHint);

    hotkeyLabel_ = CreateStatic(L"启停热键", kIdHotkeyLabel);
    hotkeyDisplay_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_READONLY,
                                     0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdHotkeyDisplay)), instance_, nullptr);
    hotkeyChange_ = CreateButton(L"更改…", kIdHotkeyChange, BS_PUSHBUTTON);

    lockCursor_ = CreateButton(L"启动时锁定鼠标位置", kIdLockCursor, BS_AUTOCHECKBOX);
    topmost_ = CreateButton(L"窗口置顶显示", kIdTopmost, BS_AUTOCHECKBOX);

    status_ = CreateStatic(L"", kIdStatus);
    detail_ = CreateStatic(L"", kIdDetail);
    startStop_ = CreateButton(L"开始", kIdStartStop, BS_PUSHBUTTON);

    const std::vector<HWND> controls = {frequencyLabel_, frequencyEdit_, frequencyUnit_, frequencyHint_,
                                        hotkeyLabel_, hotkeyDisplay_, hotkeyChange_,
                                        lockCursor_, topmost_, status_, detail_, startStop_};
    for (const HWND control : controls) {
        if (control == nullptr) {
            return false;
        }
    }

    SetWindowTextW(frequencyEdit_, SettingsStore::FormatInterval(settings_.intervalSeconds).c_str());
    SetChecked(lockCursor_, settings_.lockCursor);
    SetChecked(topmost_, settings_.topmost);
    return true;
}

void MainWindow::RecreateFonts()
{
    const int height = -MulDiv(9, static_cast<int>(dpi_), 72);
    if (fontNormal_ != nullptr) {
        DeleteObject(fontNormal_);
    }
    if (fontBold_ != nullptr) {
        DeleteObject(fontBold_);
    }

    fontNormal_ = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    fontBold_ = CreateFontW(height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    SetFonts();
}

void MainWindow::SetFonts()
{
    const std::vector<HWND> normal = {frequencyLabel_, frequencyEdit_, frequencyUnit_, frequencyHint_,
                                      hotkeyLabel_, hotkeyDisplay_, hotkeyChange_,
                                      lockCursor_, topmost_, detail_, startStop_};
    for (const HWND control : normal) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontNormal_), TRUE);
    }
    if (status_ != nullptr && fontBold_ != nullptr) {
        SendMessageW(status_, WM_SETFONT, reinterpret_cast<WPARAM>(fontBold_), TRUE);
    }
}

void MainWindow::LayoutControls()
{
    auto dip = [this](int value) { return win32::ScaleDip(value, dpi_); };

    const int labelWidth = dip(kColumnLabelWidth);
    const int controlX = dip(kColumnControl);
    const int editWidth = dip(kEditWidth);
    const int rowHeight = dip(22);
    const int editHeight = dip(25);
    const int contentRight = dip(kWindowWidthDip - kMargin);

    // Frequency row.
    MoveWindow(frequencyLabel_, dip(kMargin), dip(18), labelWidth, rowHeight, TRUE);
    MoveWindow(frequencyEdit_, controlX, dip(16), editWidth, editHeight, TRUE);
    MoveWindow(frequencyUnit_, controlX + editWidth + dip(12), dip(18), dip(60), rowHeight, TRUE);
    MoveWindow(frequencyHint_, controlX, dip(45), dip(240), dip(18), TRUE);

    // Hotkey row.
    MoveWindow(hotkeyLabel_, dip(kMargin), dip(78), labelWidth, rowHeight, TRUE);
    MoveWindow(hotkeyDisplay_, controlX, dip(76), editWidth, editHeight, TRUE);
    MoveWindow(hotkeyChange_, controlX + editWidth + dip(12), dip(76), dip(64), editHeight, TRUE);

    // Options.
    MoveWindow(lockCursor_, dip(kMargin), dip(114), dip(260), rowHeight, TRUE);
    MoveWindow(topmost_, dip(kMargin), dip(138), dip(200), rowHeight, TRUE);

    // Status.
    const int statusTop = dip(172);
    MoveWindow(status_, dip(kMargin), statusTop, contentRight - dip(kMargin), dip(20), TRUE);
    MoveWindow(detail_, dip(kMargin), statusTop + dip(24), contentRight - dip(kMargin), dip(18), TRUE);

    // Primary action.
    const int buttonTop = dip(kWindowHeightDip - kMargin - 34);
    MoveWindow(startStop_, dip(kMargin), buttonTop, contentRight - dip(kMargin), dip(34), TRUE);
}

void MainWindow::RefreshControls()
{
    const bool idle = state_ == UiState::Idle;
    EnableWindow(frequencyEdit_, idle);
    EnableWindow(lockCursor_, idle);
    EnableWindow(hotkeyChange_, idle && !capturingHotkey_);

    switch (state_) {
    case UiState::Idle:
        SetWindowTextW(startStop_, (L"开始 (" + HotkeyManager::Format(settings_.hotkeyModifiers, settings_.hotkeyVirtualKey) + L")").c_str());
        break;
    case UiState::Arming:
        SetWindowTextW(startStop_, L"取消启动");
        break;
    case UiState::Running:
        SetWindowTextW(startStop_, L"停止");
        break;
    }

    SetWindowTextW(hotkeyDisplay_,
                   capturingHotkey_ ? L"按下新键…"
                                    : HotkeyManager::Format(settings_.hotkeyModifiers, settings_.hotkeyVirtualKey).c_str());
    UpdateStatusText();
    UpdateDetailText();
    SyncUiTimer();
}

// The UI timer only exists to animate the arming countdown and to watch the
// worker, so it stays off while idle: nothing on screen can change then.
void MainWindow::SyncUiTimer()
{
    if (state_ == UiState::Idle) {
        KillTimer(hwnd_, kUiTimerId);
    } else {
        SetTimer(hwnd_, kUiTimerId, kUiTimerIntervalMs, nullptr);
    }
}

void MainWindow::UpdateStatusText()
{
    std::wstring text;
    if (capturingHotkey_) {
        text = L"请按下新的热键组合，Esc 取消";
    } else {
        switch (state_) {
        case UiState::Idle:
            text = lastEngineError_.empty() ? L"空闲" : L"已停止：" + lastEngineError_;
            break;
        case UiState::Arming: {
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                armingDeadline_ - std::chrono::steady_clock::now());
            const long long seconds = (std::max)(1LL, (static_cast<long long>(remaining.count()) + 999) / 1000);
            text = std::to_wstring(seconds) + L" 秒后开始，请将鼠标移到目标位置";
            break;
        }
        case UiState::Running:
            text = L"运行中";
            break;
        }
    }
    SetWindowTextW(status_, text.c_str());
}

void MainWindow::UpdateDetailText()
{
    std::wstring text;

    if (state_ == UiState::Arming) {
        text = L"锁定坐标：—　已点击：0 次";
    } else if (state_ == UiState::Running) {
        const uint64_t count = engine_.ClickCount();
        if (hasActiveLockPoint_) {
            text = L"锁定坐标：" + FormatPoint(activeLockPoint_) + L"　已点击：" + FormatCount(count) + L" 次";
        } else {
            text = L"跟随鼠标　已点击：" + FormatCount(count) + L" 次";
        }
    } else if (hasLastRun_) {
        if (hasLastLockPoint_) {
            text = L"上次锁定：" + FormatPoint(lastLockPoint_) + L"　上次点击：" + FormatCount(lastRunCount_) + L" 次";
        } else {
            text = L"上次跟随鼠标　上次点击：" + FormatCount(lastRunCount_) + L" 次";
        }
    } else {
        text = L"锁定坐标：—　已点击：0 次";
    }

    SetWindowTextW(detail_, text.c_str());
}

void MainWindow::HandleUiTimer()
{
    // While idle nothing changes, so the last-run summary is left untouched
    // instead of being repainted ten times per second.
    if (state_ == UiState::Idle) {
        return;
    }

    DetectWorkerExit();
    if (state_ == UiState::Idle) {
        // The worker exited; DetectWorkerExit already refreshed the UI.
        return;
    }

    if (state_ == UiState::Arming) {
        if (std::chrono::steady_clock::now() >= armingDeadline_) {
            StartClicking();
        } else {
            UpdateStatusText();
        }
        return;
    }

    UpdateRunDetail();
}

void MainWindow::UpdateRunDetail()
{
    const uint64_t count = engine_.ClickCount();
    if (count == shownClickCount_) {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (runIntervalSeconds_ < kFastIntervalSeconds && now - detailUpdatedAt_ < kFastRunDetailPeriod) {
        // Faster than one click per second: repaint at most once per second.
        return;
    }

    shownClickCount_ = count;
    detailUpdatedAt_ = now;
    UpdateDetailText();
}

bool MainWindow::ReadInterval(double& seconds, bool showError)
{
    wchar_t buffer[64]{};
    GetWindowTextW(frequencyEdit_, buffer, ARRAYSIZE(buffer));
    if (!SettingsStore::ParseInterval(buffer, seconds)) {
        if (showError) {
            MessageBoxW(hwnd_, L"请输入 0.01 ~ 6000 之间的点击间隔（秒/次）。", kWindowTitle, MB_ICONWARNING | MB_OK);
            SetFocus(frequencyEdit_);
            SendMessageW(frequencyEdit_, EM_SETSEL, 0, -1);
        }
        return false;
    }

    // Echo the stored precision back into the box, so the value on screen is
    // exactly the value that gets saved (e.g. typing 0.015 leaves 0.02).
    const std::wstring normalized = SettingsStore::FormatInterval(seconds);
    if (normalized != buffer) {
        SetWindowTextW(frequencyEdit_, normalized.c_str());
    }

    settings_.intervalSeconds = seconds;
    return true;
}

void MainWindow::ToggleStartStop()
{
    switch (state_) {
    case UiState::Idle:
        BeginArming();
        break;
    case UiState::Arming:
        CancelArming();
        break;
    case UiState::Running:
        StopClicking();
        break;
    }
}

void MainWindow::BeginArming()
{
    if (capturingHotkey_) {
        return;
    }
    double interval = 0.0;
    if (!ReadInterval(interval, true)) {
        return;
    }
    SaveSettings();

    lastEngineError_.clear();
    state_ = UiState::Arming;
    armingDeadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(kArmingCountdownMs);
    RefreshControls();
}

void MainWindow::CancelArming()
{
    if (state_ != UiState::Arming) {
        return;
    }
    state_ = UiState::Idle;
    RefreshControls();
}

void MainWindow::StartClicking()
{
    if (state_ == UiState::Running) {
        return;
    }

    double interval = 0.0;
    if (!ReadInterval(interval, true)) {
        CancelArming();
        return;
    }

    ClickConfig config;
    config.clicksPerSecond = 1.0 / interval;

    hasActiveLockPoint_ = false;
    if (IsChecked(lockCursor_)) {
        POINT point{};
        if (GetCursorPos(&point) != FALSE) {
            config.lockedPoint = point;
            activeLockPoint_ = point;
            hasActiveLockPoint_ = true;
        }
    }

    std::wstring error;
    if (!engine_.Start(config, error)) {
        state_ = UiState::Idle;
        lastEngineError_ = error;
        FailStart(error);
        return;
    }

    runIntervalSeconds_ = interval;
    shownClickCount_ = 0;
    detailUpdatedAt_ = std::chrono::steady_clock::now();

    lastEngineError_.clear();
    state_ = UiState::Running;
    SaveSettings();
    RefreshControls();
}

void MainWindow::StopClicking()
{
    if (state_ != UiState::Running) {
        return;
    }
    engine_.Stop();
    lastRunCount_ = engine_.ClickCount();
    lastLockPoint_ = activeLockPoint_;
    hasLastLockPoint_ = hasActiveLockPoint_;
    hasLastRun_ = true;
    state_ = UiState::Idle;
    hasActiveLockPoint_ = false;
    RefreshControls();
}

void MainWindow::FailStart(const std::wstring& message)
{
    MessageBoxW(hwnd_, message.c_str(), kWindowTitle, MB_ICONERROR | MB_OK);
    RefreshControls();
}

void MainWindow::DetectWorkerExit()
{
    if (state_ != UiState::Running || engine_.IsRunning()) {
        return;
    }

    engine_.Stop();
    const DWORD error = engine_.LastError();
    lastRunCount_ = engine_.ClickCount();
    lastLockPoint_ = activeLockPoint_;
    hasLastLockPoint_ = hasActiveLockPoint_;
    hasLastRun_ = true;
    state_ = UiState::Idle;
    hasActiveLockPoint_ = false;

    if (error != ERROR_SUCCESS) {
        lastEngineError_ = DescribeEngineError(error);
        MessageBoxW(hwnd_, (L"连点已自动停止：" + lastEngineError_).c_str(), kWindowTitle, MB_ICONERROR | MB_OK);
    }
    RefreshControls();
}

void MainWindow::BeginHotkeyCapture()
{
    if (capturingHotkey_ || state_ != UiState::Idle) {
        return;
    }

    previousHotkeyModifiers_ = settings_.hotkeyModifiers;
    previousHotkeyVirtualKey_ = settings_.hotkeyVirtualKey;

    hotkey_.Unregister();
    capturingHotkey_ = true;
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    RefreshControls();
}

void MainWindow::EndHotkeyCapture(bool apply, UINT modifiers, UINT virtualKey)
{
    if (!capturingHotkey_) {
        return;
    }
    capturingHotkey_ = false;

    if (!apply) {
        RegisterConfiguredHotkey();
        SetFocus(startStop_);
        RefreshControls();
        return;
    }

    std::wstring error;
    if (hotkey_.Register(hwnd_, modifiers, virtualKey, error)) {
        settings_.hotkeyModifiers = modifiers;
        settings_.hotkeyVirtualKey = virtualKey;
        lastEngineError_.clear();
        SaveSettings();
        SetFocus(startStop_);
    } else {
        MessageBoxW(hwnd_, (L"无法注册该热键：" + error).c_str(), kWindowTitle, MB_ICONWARNING | MB_OK);
        UINT fallbackModifiers = previousHotkeyModifiers_;
        UINT fallbackKey = previousHotkeyVirtualKey_;
        std::wstring ignored;
        hotkey_.Register(hwnd_, fallbackModifiers, fallbackKey, ignored);
        SetFocus(hotkeyChange_);
    }

    RefreshControls();
}

void MainWindow::RegisterConfiguredHotkey()
{
    std::wstring error;
    if (hotkey_.Register(hwnd_, settings_.hotkeyModifiers, settings_.hotkeyVirtualKey, error)) {
        return;
    }

    // Fall back to the built-in default so the tool stays usable.
    std::wstring fallbackError;
    if (hotkey_.Register(hwnd_, 0, VK_F11, fallbackError)) {
        settings_.hotkeyModifiers = 0;
        settings_.hotkeyVirtualKey = VK_F11;
        startupWarning_ = L"已保存的热键无法注册，已恢复为 F11。";
        return;
    }

    startupWarning_ = L"全局热键注册失败（可能被其他程序占用）：" + fallbackError +
                      L"\n仍可使用窗口中的按钮开始或停止。";
}

void MainWindow::ApplyTopmost()
{
    SetWindowPos(hwnd_, settings_.topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void MainWindow::SaveSettings()
{
    SettingsStore().Save(settings_);
}
