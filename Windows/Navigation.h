#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

extern "C" {
#include "Segmenter.h"
}

struct UBreakIterator;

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

constexpr bool isLineBreak(wchar_t c) noexcept {
    return c == L'\n' || c == L'\r' || c == 0x2028 || c == 0x2029;
}

bool containsJapanese(std::wstring_view text) noexcept;

class Navigator {
    struct BreakIteratorDeleter {
        void operator()(UBreakIterator* it) const noexcept;
    };
    std::unique_ptr<SaltorPredictor, decltype(&saltor_destroy)> model{saltor_create(), saltor_destroy};
    std::unique_ptr<UBreakIterator, BreakIteratorDeleter> breakIterator;
    std::string utf8Buffer;
    std::vector<uint32_t> endsBuffer;

    std::optional<int> nextStop(std::wstring_view line, int pos, Direction direction);
public:
    Navigator();
    explicit operator bool() const { return model && breakIterator; }
    std::optional<int> target(Window window, Direction direction, bool japaneseOnly);
};
}
