#include "ClickerEngine.h"

#include <mmsystem.h>

#include <algorithm>
#include <cmath>

#include "Settings.h"
#include "Win32Util.h"

namespace {

constexpr UINT kTimerResolutionMs = 1;

// A worker that is more than this many periods late (for example after the
// machine resumed from sleep) restarts its schedule instead of bursting.
constexpr auto kMaxScheduleLag = std::chrono::milliseconds(50);

} // namespace

ClickerEngine::~ClickerEngine()
{
    Stop();
}

bool ClickerEngine::Start(const ClickConfig& config, std::wstring& error)
{
    if (running_.load(std::memory_order_acquire)) {
        error = L"连点已在运行。";
        return false;
    }

    ReclaimFinishedWorker();

    if (!(config.clicksPerSecond > 0.0) || !std::isfinite(config.clicksPerSecond)) {
        error = L"点击频率无效。";
        return false;
    }

    stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (stopEvent_ == nullptr) {
        error = L"创建停止事件失败：" + win32::FormatWin32Error(GetLastError());
        return false;
    }

    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (timer_ == nullptr) {
        // Fall back to a regular waitable timer and raise the system timer
        // resolution for the duration of the run.
        timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    if (timer_ == nullptr) {
        const DWORD lastError = GetLastError();
        CloseHandle(stopEvent_);
        stopEvent_ = nullptr;
        error = L"创建定时器失败：" + win32::FormatWin32Error(lastError);
        return false;
    }

    if (timerPeriodActive_ == false) {
        if (timeBeginPeriod(kTimerResolutionMs) == TIMERR_NOERROR) {
            timerPeriodActive_ = true;
        }
    }

    clickCount_.store(0, std::memory_order_relaxed);
    lastError_.store(ERROR_SUCCESS, std::memory_order_relaxed);
    stopRequested_.store(false, std::memory_order_relaxed);
    running_.store(true, std::memory_order_release);

    try {
        worker_ = std::thread(&ClickerEngine::WorkerMain, this, config);
    } catch (const std::exception&) {
        running_.store(false, std::memory_order_release);
        ReleaseTimingResources();
        error = L"创建连点线程失败。";
        return false;
    }

    return true;
}

void ClickerEngine::Stop()
{
    stopRequested_.store(true, std::memory_order_release);
    if (stopEvent_ != nullptr) {
        SetEvent(stopEvent_);
    }

    if (worker_.joinable()) {
        worker_.join();
    }

    running_.store(false, std::memory_order_release);
    ReleaseTimingResources();
}

void ClickerEngine::ReclaimFinishedWorker()
{
    if (worker_.joinable()) {
        worker_.join();
    }
    ReleaseTimingResources();
}

void ClickerEngine::ReleaseTimingResources() noexcept
{
    if (timer_ != nullptr) {
        CloseHandle(timer_);
        timer_ = nullptr;
    }
    if (stopEvent_ != nullptr) {
        CloseHandle(stopEvent_);
        stopEvent_ = nullptr;
    }
    if (timerPeriodActive_) {
        timeEndPeriod(kTimerResolutionMs);
        timerPeriodActive_ = false;
    }
}

void ClickerEngine::WorkerMain(ClickConfig config)
{
    SetThreadDescription(GetCurrentThread(), L"MouseClicker worker");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    const double hertz = std::clamp(config.clicksPerSecond, kMinFrequencyHz, kMaxFrequencyHz);
    const auto period = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / hertz));
    const auto safePeriod = std::max(period, Clock::duration(1));

    auto next = Clock::now(); // The first click happens immediately.

    while (!stopRequested_.load(std::memory_order_acquire)) {
        if (!ClickOnce(config)) {
            lastError_.store(GetLastError(), std::memory_order_relaxed);
            break;
        }
        clickCount_.fetch_add(1, std::memory_order_relaxed);

        next += safePeriod;
        const auto now = Clock::now();
        if (now - next > kMaxScheduleLag) {
            next = now;
        }

        if (!WaitUntil(next)) {
            break;
        }
    }

    running_.store(false, std::memory_order_release);
}

bool ClickerEngine::ClickOnce(const ClickConfig& config) noexcept
{
    if (config.lockedPoint.has_value()) {
        if (SetCursorPos(config.lockedPoint->x, config.lockedPoint->y) == FALSE) {
            return false;
        }
    }

    INPUT inputs[2]{};
    inputs[0].type = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;

    SetLastError(ERROR_SUCCESS);
    const UINT sent = SendInput(ARRAYSIZE(inputs), inputs, sizeof(INPUT));
    if (sent != ARRAYSIZE(inputs)) {
        if (GetLastError() == ERROR_SUCCESS) {
            SetLastError(ERROR_INVALID_FUNCTION); // Input blocked, e.g. by UIPI.
        }
        return false;
    }
    return true;
}

bool ClickerEngine::WaitUntil(Clock::time_point deadline) noexcept
{
    const auto remaining = deadline - Clock::now();
    if (remaining <= Clock::duration::zero()) {
        return !stopRequested_.load(std::memory_order_acquire);
    }

    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(remaining);
    LARGE_INTEGER dueTime{};
    dueTime.QuadPart = -std::max<LONGLONG>(static_cast<LONGLONG>(milliseconds.count()) * 10000LL, 1LL);

    if (SetWaitableTimer(timer_, &dueTime, 0, nullptr, nullptr, FALSE) == FALSE) {
        Sleep(static_cast<DWORD>(std::max<LONGLONG>(milliseconds.count(), 0)));
        return !stopRequested_.load(std::memory_order_acquire);
    }

    HANDLE handles[2] = { stopEvent_, timer_ };
    const DWORD result = WaitForMultipleObjects(ARRAYSIZE(handles), handles, FALSE, INFINITE);
    if (result == WAIT_FAILED) {
        // Never spin at 100% CPU on a broken wait.
        return false;
    }
    return result != WAIT_OBJECT_0;
}
