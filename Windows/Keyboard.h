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
    struct Job {
        Request request;
        std::promise<Status> reply;
        Job(Direction d, bool japaneseOnly, bool repeat)
            : request{Focus::current(), d, japaneseOnly, repeat, Clock::now() + std::chrono::milliseconds(55)} {}
    };
    std::thread worker, listener;
    DWORD listenerId = 0;
    std::mutex mutex;
    std::condition_variable wake;
    bool stopping = false;
    bool busy = false;
    unsigned released = 0;
    std::shared_ptr<Job> pending;
    std::atomic<Settings> settings{Settings{}};
    Press arrows[2];

    void runWorker(std::promise<bool> started);
    void runListener(std::promise<bool> started);
    Status move(Direction direction, bool japaneseOnly, bool repeat);
    bool handle(Direction direction, bool up);
    static LRESULT CALLBACK hook(int code, WPARAM w, LPARAM l);

public:
    std::atomic<Status> status{Status::ready};
    bool start(Settings initial);
    void update(Settings value) { settings = value; }
    ~Keyboard();
};
}
