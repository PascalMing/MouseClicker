#pragma once

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <thread>

struct ClickConfig
{
    // Matches the app default: one click every 5 seconds.
    double clicksPerSecond = 0.2;
    std::optional<POINT> lockedPoint; // nullopt means follow the current cursor.
};

// Owns the background clicking thread. All public methods are safe to call
// from the UI thread; Start/Stop/IsRunning never run concurrently.
class ClickerEngine
{
public:
    ClickerEngine() = default;
    ~ClickerEngine();

    ClickerEngine(const ClickerEngine&) = delete;
    ClickerEngine& operator=(const ClickerEngine&) = delete;

    // Starts a run. A finished worker from a previous run is reclaimed first.
    bool Start(const ClickConfig& config, std::wstring& error);

    // Stops the worker and joins it. Idempotent.
    void Stop();

    bool IsRunning() const noexcept { return running_.load(std::memory_order_acquire); }
    uint64_t ClickCount() const noexcept { return clickCount_.load(std::memory_order_relaxed); }

    // Returns the first error raised by the worker since the last Start,
    // or ERROR_SUCCESS. Does not clear it; Start clears it for a new run.
    DWORD LastError() const noexcept { return lastError_.load(std::memory_order_relaxed); }

private:
    using Clock = std::chrono::steady_clock;

    void ReclaimFinishedWorker();
    void WorkerMain(ClickConfig config);
    bool ClickOnce(const ClickConfig& config) noexcept;
    bool WaitUntil(Clock::time_point deadline) noexcept;
    void ReleaseTimingResources() noexcept;

    std::thread worker_;
    bool timerPeriodActive_ = false;

    HANDLE stopEvent_ = nullptr;
    HANDLE timer_ = nullptr;

    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    std::atomic<uint64_t> clickCount_{0};
    std::atomic<DWORD> lastError_{ERROR_SUCCESS};
};
