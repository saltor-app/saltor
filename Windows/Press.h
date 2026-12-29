#pragma once
#include "Field.h"

namespace saltor {
struct Settings {
    bool enabled = true;
    bool japaneseOnly = true;
    bool alt = false;
    bool matches(bool ctrlDown, bool altDown, bool shiftDown, bool winDown) const {
        return enabled && ctrlDown && alt == altDown && !shiftDown && !winDown;
    }
};

// An arrow's first keydown owns its repeats and keyup, even if Ctrl is released.
class Press {
    enum class State { idle, passing, moving, stopped } state = State::idle;
public:
    template<class Move>
    bool down(bool matches, Move move) {
        if (state == State::passing) return false;
        if (state == State::stopped) return true;
        const bool repeat = state == State::moving;
        auto result = matches ? move(repeat) : Status::skipped;
        if (result == Status::moved) state = State::moving;
        else if (repeat || result == Status::uncertain || result == Status::changed) state = State::stopped;
        else state = State::passing;
        return state != State::passing;
    }

    bool up() {
        bool owned = state == State::moving || state == State::stopped;
        state = State::idle;
        return owned;
    }
};
}
