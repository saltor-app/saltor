#pragma once
#include "Field.h"
#include <atomic>
#include <type_traits>

namespace saltor {
constexpr DWORD modifierMask = MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN;

constexpr WORD shortcutModifiers(DWORD saved, bool legacyAlt) noexcept {
    if (saved && !(saved & ~modifierMask)) return static_cast<WORD>(saved);
    return legacyAlt ? MOD_CONTROL | MOD_ALT : MOD_CONTROL;
}

struct Settings {
    bool enabled = true;
    bool japaneseOnly = true;
    WORD modifiers = MOD_CONTROL;
    constexpr bool matches(WORD held) const noexcept {
        return enabled && held && held == modifiers;
    }
};
static_assert(std::atomic<Settings>::is_always_lock_free);

// An arrow's first keydown owns its repeats and keyup, even if modifiers change.
class Press {
    enum class State { idle, passing, moving, stopped } state = State::idle;
public:
    bool capture() noexcept {
        if (state != State::idle) return false;
        state = State::stopped;
        return true;
    }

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
