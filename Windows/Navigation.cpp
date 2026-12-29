#include "Navigation.h"
#include <windows.h>
#define UCHAR_TYPE wchar_t
#include <icu.h>

namespace saltor {
namespace {
using Text = std::wstring_view;

enum class Kind { digit, latin, dot, space, isolated, other };

bool isValidUtf16(Text text) noexcept {
    for (size_t i = 0, n = text.size(); i < n; ++i) {
        const wchar_t c = text[i];
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (++i >= n || text[i] < 0xDC00 || text[i] > 0xDFFF) return false;
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            return false;
        }
    }
    return true;
}

Kind kind(Text cluster) noexcept {
    if (cluster.size() == 1) {
        const wchar_t c = cluster[0];
        if ((c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30FA)
            || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF)
            || c == 0x30FC || c == 0x3005) return Kind::other;
        if ((c >= L'0' && c <= L'9') || (c >= L'０' && c <= L'９')) return Kind::digit;
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')
            || (c >= L'ａ' && c <= L'ｚ') || (c >= L'Ａ' && c <= L'Ｚ')) return Kind::latin;
        if (c == L'.' || c == L'．') return Kind::dot;
        if (c == L' ' || c == L'\t' || c == 0x3000) return Kind::space;
        if (c == 0x3001 || c == 0x3002 || c == 0xFF01 || c == 0xFF0C || c == 0xFF1F
            || (c >= 0x300C && c <= 0x300F) || c == 0xFF08 || c == 0xFF09) return Kind::isolated;
    }
    int i = 0;
    const int n = static_cast<int>(cluster.size());
    UChar32 first = 0;
    U16_NEXT(cluster, i, n, first);
    if (u_isUWhiteSpace(first)) return Kind::space;
    if (u_ispunct(first)) return Kind::isolated;
    if (u_hasBinaryProperty(first, UCHAR_EMOJI)) return Kind::isolated;
    while (i < n) {
        UChar32 cp = 0;
        U16_NEXT(cluster, i, n, cp);
        if (u_hasBinaryProperty(cp, UCHAR_EMOJI)) return Kind::isolated;
    }
    return Kind::other;
}

constexpr bool alphanumeric(Kind k) noexcept { return k == Kind::digit || k == Kind::latin; }
}

bool containsJapanese(std::wstring_view text) noexcept {
    for (int i = 0, n = static_cast<int>(text.size()); i < n;) {
        UChar32 c = 0;
        U16_NEXT(text, i, n, c);
        if (c == 0x3005 || (c >= 0x3040 && c <= 0x30FF) || (c >= 0x3400 && c <= 0x4DBF)
            || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF)
            || (c >= 0xFF66 && c <= 0xFF9F) || (c >= 0x20000 && c <= 0x323AF)) return true;
    }
    return false;
}

void Navigator::BreakIteratorDeleter::operator()(UBreakIterator* it) const noexcept {
    if (it) ubrk_close(it);
}

Navigator::Navigator() {
    UErrorCode error = U_ZERO_ERROR;
    UBreakIterator* it = ubrk_open(UBRK_CHARACTER, "ja", nullptr, 0, &error);
    if (U_SUCCESS(error) && it) breakIterator.reset(it);
}

std::optional<int> Navigator::nextStop(Text line, int pos, Direction direction) {
    const int size = static_cast<int>(line.size());
    utf8Buffer.resize(static_cast<size_t>(size) * 3);
    const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.data(), size,
        utf8Buffer.data(), static_cast<int>(utf8Buffer.size()), nullptr, nullptr);
    if (!count) return {};
    endsBuffer.resize(static_cast<size_t>(size));
    const auto n = saltor_ends(model.get(), reinterpret_cast<const uint8_t*>(utf8Buffer.data()),
        static_cast<size_t>(count), endsBuffer.data(), endsBuffer.size());
    if (n <= 0 || n > size || endsBuffer[n - 1] != line.size()) return {};

    // As in Boundaries.swift, stream stops in one pass with 1-cluster lookahead
    // and only allow predicted stops between whole grapheme clusters.
    UBreakIterator* it = breakIterator.get();
    const int start0 = ubrk_first(it);
    const int end0 = ubrk_next(it);
    if (start0 != 0 || end0 == UBRK_DONE) return direction == Direction::left ? 0 : size;

    Kind prev = kind(line.substr(0, end0));
    int currOffset = end0;
    int nextEnd = ubrk_next(it);
    if (nextEnd == UBRK_DONE) return direction == Direction::left ? 0 : size;

    Kind curr = kind(line.substr(currOffset, nextEnd - currOffset));
    int last = 0;
    ptrdiff_t prediction = 0;
    auto shouldStop = [&](Kind previous, Kind current, int offset) noexcept {
        if ((alphanumeric(previous) && alphanumeric(current))
            || (previous == Kind::space && current == Kind::space)) return false;
        if (previous == Kind::other && current == Kind::other) {
            while (prediction < n && endsBuffer[prediction] < static_cast<uint32_t>(offset)) ++prediction;
            return prediction < n && endsBuffer[prediction] == static_cast<uint32_t>(offset);
        }
        return true;
    };

    for (int afterNext; (afterNext = ubrk_next(it)) != UBRK_DONE;) {
        const Kind next = kind(line.substr(nextEnd, afterNext - nextEnd));
        const Kind adjusted = (curr == Kind::dot && prev == Kind::digit && next == Kind::digit)
            ? Kind::latin : curr;
        if (shouldStop(prev, adjusted, currOffset)) {
            if (direction == Direction::left && currOffset >= pos) return last;
            if (direction == Direction::right && currOffset > pos) return currOffset;
            last = currOffset;
        }
        prev = adjusted;
        curr = next;
        currOffset = nextEnd;
        nextEnd = afterNext;
    }

    if (shouldStop(prev, curr, currOffset)) {
        if (direction == Direction::left && currOffset >= pos) return last;
        if (direction == Direction::right && currOffset > pos) return currOffset;
        last = currOffset;
    }
    return direction == Direction::left ? last : size;
}

std::optional<int> Navigator::target(Window w, Direction direction, bool japaneseOnly) {
    auto [text, p, selected, clippedLeft, clippedRight] = w;
    if (!model || !breakIterator || text.empty() || text.size() > 4096
        || p < 0 || p > static_cast<int>(text.size())) return {};
    const int n = static_cast<int>(text.size());
    if (p > 0 && p < n && text[p - 1] == L'\r' && text[p] == L'\n') return {};
    auto lineStart = [&](int i) noexcept {
        while (i > 0 && !isLineBreak(text[i - 1])) --i;
        return i;
    };
    auto lineEnd = [&](int i) noexcept {
        while (i < n && !isLineBreak(text[i])) ++i;
        return i;
    };
    const int start = lineStart(p), end = lineEnd(p);
    if ((clippedLeft && start < 2) || (clippedRight && end + 1 >= n)
        || p - start > 2048 || end - p > 2048) return {};
    const int before = start == 0 ? 0 : start - (start >= 2 && text[start - 2] == L'\r' && text[start - 1] == L'\n' ? 2 : 1);
    const int after = end == n ? n : end + (end + 1 < n && text[end] == L'\r' && text[end + 1] == L'\n' ? 2 : 1);
    const bool left = direction == Direction::left;
    const Text line = text.substr(start, end - start);
    if (japaneseOnly) {
        Text check = line;
        if (line.empty()) {
            if (left) check = text.substr(lineStart(before), before - lineStart(before));
            else check = text.substr(after, lineEnd(after) - after);
        }
        if (!containsJapanese(check)) return {};
    }
    if (!selected && left && p == start) return before;
    if (!selected && !left && p == end) return after;
    if (line.empty()) return p;

    UErrorCode error = U_ZERO_ERROR;
    ubrk_setText(breakIterator.get(), line.data(), static_cast<int>(line.size()), &error);
    if (U_FAILURE(error) || !ubrk_isBoundary(breakIterator.get(), p - start)) return {};
    if (selected) return isValidUtf16(line) ? std::optional<int>(p) : std::nullopt;

    const auto stop = nextStop(line, p - start, direction);
    if (!stop) return {};
    return start + *stop;
}
}
