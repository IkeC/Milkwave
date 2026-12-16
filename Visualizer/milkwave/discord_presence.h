#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

class DiscordPresence
{
public:
    ~DiscordPresence();
    bool Enabled() const { return enabled_; }
    bool SetEnabled(bool enabled);
    void Update(std::wstring_view preset);
    void Shutdown();

private:
    void Run();

    // Calls from BeatDrop stay on its UI/render thread. Only the worker uses Discord IPC.
    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool enabled_ = false;
    bool quit_ = false;
    unsigned session_ = 0;
    std::chrono::steady_clock::time_point nextSnapshot_{};
    std::string activity_;
};
