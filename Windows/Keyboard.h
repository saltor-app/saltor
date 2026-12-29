#pragma once

#include "Press.h"
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>

namespace saltor {
// UI Automation calls may wait on another application's message loop. Keep
// them off both our UI thread and the low-level hook, with one request in flight.
class Keyboard {
    static constexpr auto timeout = std::chrono::milliseconds(55);
    std::thread worker, listener;
    std::atomic<DWORD> listenerId{0};
    std::mutex mutex;
    std::condition_variable wake, done;
    bool stopping = false;
    bool busy = false;
    bool hasJob = false;
    bool hasResult = false;
    unsigned released = 0;
    Request activeRequest{};
    Status result = Status::ready;
    std::atomic<Settings> settings{Settings{}};
    std::atomic<HWND> editor{nullptr};
    Press arrows[2];

    void runWorker(std::promise<bool> started);
    void runListener(std::promise<bool> started);
    Status move(Direction direction, bool japaneseOnly, bool repeat);
    bool handle(Direction direction, bool up);
    static LRESULT CALLBACK hook(int code, WPARAM w, LPARAM l);

public:
    static constexpr UINT shortcutCaptured = WM_APP + 2;
    void setEditor(HWND window) { editor.store(window); }
    std::atomic<Status> status{Status::ready};
    bool start(Settings initial);
    void update(Settings value) { settings.store(value, std::memory_order_relaxed); }
    ~Keyboard();
};
}
