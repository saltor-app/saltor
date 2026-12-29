#pragma once

#include "Navigation.h"
#include <windows.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <string>

namespace saltor {
using Clock = std::chrono::steady_clock;

struct Focus {
    HWND foreground = nullptr, field = nullptr;
    DWORD thread = 0, pid = 0;
    static Focus current();
    std::optional<bool> imeOpen() const;
    HRESULT element(IUIAutomation* automation, IUIAutomationCacheRequest* cache,
                    IUIAutomationElement** result) const;
    bool operator==(const Focus&) const = default;
};

enum class Status { ready, moved, unsupported, skipped, ime, changed, timeout, uncertain };

struct Request {
    Focus focus;
    Direction direction;
    bool japaneseOnly;
    bool repeat;
    Clock::time_point deadline;
    // The hook may pass the key on timeout only if it wins the race with commit().
    enum class Phase { pending, writing, cancelled };
    std::atomic<Phase> phase{Phase::pending};

    bool expired() const {
        return phase.load(std::memory_order_acquire) != Phase::pending || Clock::now() >= deadline;
    }
    bool commit();
    bool cancel();
};

class Fields {
    Navigator navigator;
    Microsoft::WRL::ComPtr<IUIAutomation> automation;
    Microsoft::WRL::ComPtr<IUIAutomationCacheRequest> cacheRequest;
    std::wstring nativeScratch, nativeVerify;
    struct Previous {
        Focus focus;
        int nativePosition = -1;
        Microsoft::WRL::ComPtr<IUIAutomationElement> element;
        Microsoft::WRL::ComPtr<IUIAutomationTextRange> caret;
    };
    Previous previous[2];
    Focus blocked;
    Status moveNative(Request&, Previous&, bool rich);
    Status moveAutomation(Request&, Previous&, bool imeOpen);
public:
    Fields();
    explicit operator bool() const { return navigator && automation && cacheRequest; }
    Status move(Request&);
    void release(Direction d) { previous[static_cast<int>(d)] = {}; }
};
}
