#include "Keyboard.h"

namespace saltor {
namespace {
thread_local Keyboard* active;
bool held(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
}

bool Keyboard::start(Settings initial) {
    settings = initial;
    std::promise<bool> model, hookReady;
    auto ready = model.get_future(), installed = hookReady.get_future();
    worker = std::thread(&Keyboard::runWorker, this, std::move(model));
    if (!ready.get()) return false;
    listener = std::thread(&Keyboard::runListener, this, std::move(hookReady));
    return installed.get();
}

Keyboard::~Keyboard() {
    if (listener.joinable()) {
        PostThreadMessageW(listenerId, WM_QUIT, 0, 0);
        listener.join();
    }
    {
        std::lock_guard lock(mutex);
        stopping = true;
    }
    wake.notify_one();
    if (worker.joinable()) worker.join();
}

void Keyboard::runWorker(std::promise<bool> started) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        started.set_value(false);
        return;
    }
    {
        Fields fields;
        started.set_value(bool(fields));
        while (fields) {
            std::unique_lock lock(mutex);
            wake.wait(lock, [&] { return stopping || pending || released; });
            if (stopping) break;
            auto job = std::move(pending);
            auto up = std::exchange(released, 0u);
            lock.unlock();
            for (auto d : {Direction::left, Direction::right})
                if (up & (1u << static_cast<int>(d))) fields.release(d);
            if (!job) continue;
            const auto result = job->request.expired() ? Status::timeout : fields.move(job->request);
            lock.lock();
            busy = false;
            job->reply.set_value(result);
        }
    }
    CoUninitialize();
}

Status Keyboard::move(Direction d, bool japaneseOnly, bool repeat) {
    auto job = std::make_shared<Job>(d, japaneseOnly, repeat);
    if (!job->request.focus.field) return Status::unsupported;
    auto reply = job->reply.get_future();
    {
        std::lock_guard lock(mutex);
        if (busy) return Status::timeout;
        busy = true;
        pending = job;
    }
    wake.notify_one();
    if (reply.wait_until(job->request.deadline) == std::future_status::ready) return reply.get();
    return job->request.cancel() ? Status::timeout : Status::uncertain;
}

bool Keyboard::handle(Direction d, bool up) {
    const int index = static_cast<int>(d);
    auto& key = arrows[index];
    if (up) {
        if (!key.up()) return false;
        {
            std::lock_guard lock(mutex);
            released |= 1u << index;
        }
        wake.notify_one();
        return true;
    }
    auto config = settings.load();
    bool matches = config.matches(held(VK_CONTROL), held(VK_MENU), held(VK_SHIFT),
        held(VK_LWIN) || held(VK_RWIN)) && !held(VK_RMENU); // Leave AltGr alone.
    return key.down(matches, [&](bool repeat) {
        auto result = move(d, config.japaneseOnly, repeat);
        status = result;
        return result;
    });
}

LRESULT CALLBACK Keyboard::hook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) {
        const auto& event = *reinterpret_cast<KBDLLHOOKSTRUCT*>(l);
        if ((event.vkCode == VK_LEFT || event.vkCode == VK_RIGHT) && !(event.flags & LLKHF_INJECTED)
            && active->handle(event.vkCode == VK_LEFT ? Direction::left : Direction::right,
                (event.flags & LLKHF_UP) != 0)) return 1;
    }
    return CallNextHookEx(nullptr, code, w, l);
}

void Keyboard::runListener(std::promise<bool> started) {
    active = this;
    listenerId = GetCurrentThreadId();
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    HHOOK listenerHook = SetWindowsHookExW(WH_KEYBOARD_LL, hook, GetModuleHandleW(nullptr), 0);
    started.set_value(listenerHook != nullptr);
    if (!listenerHook) return;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) DispatchMessageW(&msg);
    UnhookWindowsHookEx(listenerHook);
}
}
