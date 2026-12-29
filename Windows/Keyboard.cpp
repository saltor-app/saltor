#include "Keyboard.h"
#include <utility>

namespace saltor {
namespace {
thread_local Keyboard* active;
bool held(int vk) noexcept { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

WORD heldModifiers() noexcept {
    if (held(VK_RMENU)) return 0; // AltGr can synthesize Ctrl + Alt.
    WORD mask = 0;
    if (held(VK_CONTROL)) mask |= MOD_CONTROL;
    if (held(VK_LMENU)) mask |= MOD_ALT;
    if (held(VK_SHIFT)) mask |= MOD_SHIFT;
    if (held(VK_LWIN) || held(VK_RWIN)) mask |= MOD_WIN;
    return mask;
}
}

bool Keyboard::start(Settings initial) {
    settings.store(initial, std::memory_order_relaxed);
    std::promise<bool> model, hookReady;
    auto ready = model.get_future(), installed = hookReady.get_future();
    worker = std::thread(&Keyboard::runWorker, this, std::move(model));
    if (!ready.get()) return false;
    listener = std::thread(&Keyboard::runListener, this, std::move(hookReady));
    return installed.get();
}

Keyboard::~Keyboard() {
    if (listener.joinable()) {
        if (const DWORD id = listenerId.load(std::memory_order_acquire))
            PostThreadMessageW(id, WM_QUIT, 0, 0);
        listener.join();
    }
    {
        std::lock_guard lock(mutex);
        stopping = true;
        if (busy) activeRequest.cancel();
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
            wake.wait(lock, [&] { return stopping || hasJob || released; });
            if (stopping) break;
            const bool run = std::exchange(hasJob, false);
            const unsigned up = std::exchange(released, 0u);
            lock.unlock();
            for (auto d : {Direction::left, Direction::right})
                if (up & (1u << static_cast<int>(d))) fields.release(d);
            if (!run) continue;
            const auto outcome = activeRequest.expired() ? Status::timeout : fields.move(activeRequest);
            lock.lock();
            result = outcome;
            hasResult = true;
            busy = false;
            lock.unlock();
            done.notify_one();
        }
    }
    CoUninitialize();
}

Status Keyboard::move(Direction d, bool japaneseOnly, bool repeat) {
    const Focus focus = Focus::current();
    if (!focus.field) return Status::unsupported;
    const auto deadline = Clock::now() + timeout;
    std::unique_lock lock(mutex);
    if (busy) return Status::timeout;
    activeRequest.focus = focus;
    activeRequest.direction = d;
    activeRequest.japaneseOnly = japaneseOnly;
    activeRequest.repeat = repeat;
    activeRequest.deadline = deadline;
    activeRequest.phase.store(Request::Phase::pending, std::memory_order_release);
    busy = true;
    hasJob = true;
    hasResult = false;
    wake.notify_one();
    if (done.wait_until(lock, deadline, [&] { return hasResult; })) return result;
    return activeRequest.cancel() ? Status::timeout : Status::uncertain;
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
    if (HWND dialog = editor.load(); dialog && GetForegroundWindow() == dialog) {
        const WORD modifiers = heldModifiers();
        if (modifiers && key.capture()) {
            PostMessageW(dialog, shortcutCaptured, modifiers, 0);
            return true;
        }
        return key.down(false, [](bool) { return Status::skipped; });
    }
    Settings config{};
    return key.down([&] {
        config = settings.load(std::memory_order_relaxed);
        return config.enabled && config.matches(heldModifiers());
    }, [&](bool repeat) {
        const auto outcome = move(d, config.japaneseOnly, repeat);
        status.store(outcome, std::memory_order_relaxed);
        return outcome;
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
    listenerId.store(GetCurrentThreadId(), std::memory_order_release);
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    HHOOK listenerHook = SetWindowsHookExW(WH_KEYBOARD_LL, hook, GetModuleHandleW(nullptr), 0);
    started.set_value(listenerHook != nullptr);
    if (!listenerHook) return;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) DispatchMessageW(&msg);
    UnhookWindowsHookEx(listenerHook);
}
}
