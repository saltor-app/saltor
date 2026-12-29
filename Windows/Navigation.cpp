#include "Navigation.h"
#include <windows.h>
#define UCHAR_TYPE wchar_t
#include <icu.h>
#include <string>
#include <vector>

namespace saltor {
namespace {
using Text = std::wstring_view;
constexpr Text breaks = L"\r\n\u2028\u2029";

bool japanese(Text text) {
    for (int i = 0, n = static_cast<int>(text.size()); i < n;) {
        UChar32 c;
        U16_NEXT(text, i, n, c);
        if (c == 0x3005 || (c >= 0x3040 && c <= 0x30FF) || (c >= 0x3400 && c <= 0x4DBF)
            || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF)
            || (c >= 0xFF66 && c <= 0xFF9F) || (c >= 0x20000 && c <= 0x323AF)) return true;
    }
    return false;
}

enum class Kind { digit, latin, dot, space, isolated, other };

Kind kind(Text cluster) {
    const auto c = cluster.front();
    if (cluster.size() == 1) {
        if ((c >= L'0' && c <= L'9') || (c >= L'０' && c <= L'９')) return Kind::digit;
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')
            || (c >= L'ａ' && c <= L'ｚ') || (c >= L'Ａ' && c <= L'Ｚ')) return Kind::latin;
        if (c == L'.' || c == L'．') return Kind::dot;
    }
    if (u_isUWhiteSpace(c)) return Kind::space;
    if (u_ispunct(c)) return Kind::isolated;
    for (int i = 0, n = static_cast<int>(cluster.size()); i < n;) {
        UChar32 cp;
        U16_NEXT(cluster, i, n, cp);
        if (u_hasBinaryProperty(cp, UCHAR_EMOJI)) return Kind::isolated;
    }
    return Kind::other;
}

bool alphanumeric(Kind k) { return k == Kind::digit || k == Kind::latin; }

std::optional<int> nextStop(const SaltorPredictor* model, Text line, int pos, Direction direction) {
    const int size = static_cast<int>(line.size());
    std::string bytes(size * 3, '\0');
    int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line.data(), size,
        bytes.data(), static_cast<int>(bytes.size()), nullptr, nullptr);
    if (!count) return {};
    std::vector<uint32_t> ends(size);
    auto n = saltor_ends(model, reinterpret_cast<const uint8_t*>(bytes.data()), count, ends.data(), size);
    if (n <= 0 || n > size || ends[n - 1] != line.size()) return {};

    // As in Boundaries.swift, only allow predicted stops between whole grapheme clusters.
    UErrorCode error = U_ZERO_ERROR;
    std::unique_ptr<UBreakIterator, decltype(&ubrk_close)> it(
        ubrk_open(UBRK_CHARACTER, "ja", line.data(), size, &error), ubrk_close);
    if (U_FAILURE(error) || !it || !ubrk_isBoundary(it.get(), pos)) return {};
    struct Cluster { int start; Kind type; };
    std::vector<Cluster> clusters;
    for (int start = ubrk_first(it.get()), end; (end = ubrk_next(it.get())) != UBRK_DONE; start = end)
        clusters.push_back({start, kind(line.substr(start, end - start))});

    int last = 0;
    ptrdiff_t prediction = 0;
    for (size_t i = 1; i < clusters.size(); ++i) {
        auto [offset, current] = clusters[i];
        const Kind previous = clusters[i - 1].type;
        if (current == Kind::dot && previous == Kind::digit
            && i + 1 < clusters.size() && clusters[i + 1].type == Kind::digit)
            current = clusters[i].type = Kind::latin;
        if ((alphanumeric(previous) && alphanumeric(current))
            || (previous == Kind::space && current == Kind::space)) continue;
        if (previous == Kind::other && current == Kind::other) {
            while (prediction < n && ends[prediction] < static_cast<unsigned>(offset)) ++prediction;
            if (prediction == n || ends[prediction] != static_cast<unsigned>(offset)) continue;
        }
        if (direction == Direction::left && offset >= pos) return last;
        if (direction == Direction::right && offset > pos) return offset;
        last = offset;
    }
    return direction == Direction::left ? last : size;
}
}

std::optional<int> Navigator::target(Window w, Direction direction, bool japaneseOnly) const {
    auto [text, p, selected, clippedLeft, clippedRight] = w;
    if (text.empty() || text.size() > 4096 || p < 0 || p > static_cast<int>(text.size())) return {};
    const int n = static_cast<int>(text.size());
    if (p > 0 && p < n && text[p - 1] == '\r' && text[p] == '\n') return {};
    auto lineStart = [&](int i) {
        while (i > 0 && breaks.find(text[i - 1]) == Text::npos) --i;
        return i;
    };
    auto lineEnd = [&](int i) {
        while (i < n && breaks.find(text[i]) == Text::npos) ++i;
        return i;
    };
    const int start = lineStart(p), end = lineEnd(p);
    if ((clippedLeft && start < 2) || (clippedRight && end + 1 >= n)
        || p - start > 2048 || end - p > 2048) return {};
    const int before = start == 0 ? 0 : start - (start >= 2 && text.substr(start - 2, 2) == L"\r\n" ? 2 : 1);
    const int after = end == n ? n : end + (text.substr(end, 2) == L"\r\n" ? 2 : 1);
    const bool left = direction == Direction::left;
    Text line = text.substr(start, end - start);
    if (japaneseOnly) {
        Text check = line;
        if (line.empty()) {
            if (left) check = text.substr(lineStart(before), before - lineStart(before));
            else check = text.substr(after, lineEnd(after) - after);
        }
        if (!japanese(check)) return {};
    }
    if (!selected && left && p == start) return before;
    if (!selected && !left && p == end) return after;
    if (line.empty()) return p;
    auto stop = nextStop(model.get(), line, p - start, direction);
    if (!stop) return {};
    return selected ? p : start + *stop;
}
}
