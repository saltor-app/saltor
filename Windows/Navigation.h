#pragma once

#include <memory>
#include <optional>
#include <string_view>

extern "C" {
#include "Segmenter.h"
}

namespace saltor {
enum class Direction { left, right };

// The anchor is the selection endpoint in the requested direction. All offsets
// are UTF-16 code units, even if a UI Automation provider counts glyphs.
struct Window {
    std::wstring_view text;
    int anchor;
    bool selected = false;
    bool clippedLeft = false;
    bool clippedRight = false;
};

class Navigator {
    std::unique_ptr<SaltorPredictor, decltype(&saltor_destroy)> model{saltor_create(), saltor_destroy};
public:
    explicit operator bool() const { return model != nullptr; }
    std::optional<int> target(Window window, Direction direction, bool japaneseOnly) const;
};
}
