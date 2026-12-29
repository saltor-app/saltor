#pragma once
#include "Field.h"
#include <atomic>
#include <type_traits>

namespace saltor {
struct Settings {
    bool enabled = true;
    bool japaneseOnly = true;
    bool alt = false;
    bool reserved = false; // Keep sizeof(Settings) == 4 so std::atomic<Settings> is lock-free.
    constexpr bool matches(bool ctrlDown, bool altDown, bool shiftDown, bool winDown) const noexcept {
        return enabled && ctrlDown && alt == altDown && !shiftDown && !winDown;
    }
};
static_assert(std::atomic<Settings>::is_always_lock_free);

// An arrow's first keydown owns its repeats and keyup, even if Ctrl is released.
class Press {
    enum class State { idle, passing, moving, stopped } state = State::idle;
public:
    template<class Match, class Move>
    bool down(Match&& matches, Move&& move) {
        if (state == State::passing) return false;
        if (state == State::stopped) return true;
        const bool repeat = state == State::moving;
        bool matched;
        if constexpr (std::is_invocable_r_v<bool, Match>) matched = matches();
        else matched = static_cast<bool>(matches);
        auto result = matched ? move(repeat) : Status::skipped;
        if (result == Status::moved) state = State::moving;
        else if (repeat || result == Status::uncertain || result == Status::changed) state = State::stopped;
        else state = State::passing;
        return state != State::passing;
    }

    bool up() noexcept {
        const bool owned = state == State::moving || state == State::stopped;
        state = State::idle;
        return owned;
    }
};
}
