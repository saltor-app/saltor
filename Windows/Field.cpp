#include "Field.h"
#include <algorithm>
#include <cmath>

namespace saltor {
namespace {
using Microsoft::WRL::ComPtr;
using Range = ComPtr<IUIAutomationTextRange>;
using Element = ComPtr<IUIAutomationElement>;
constexpr auto start = TextPatternRangeEndpoint_Start;
constexpr auto end = TextPatternRangeEndpoint_End;
constexpr int limit = 4096;
constexpr int halfLimit = 2048;

// Only system messages (below WM_USER) can carry buffers across processes.
bool send(HWND hwnd, UINT message, WPARAM w, LPARAM l, DWORD_PTR& result) {
    return SendMessageTimeoutW(hwnd, message, w, l,
        SMTO_BLOCK | SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 8, &result) != 0;
}

struct NativeSelection {
    int first = 0;
    int last = 0;
    bool operator==(const NativeSelection&) const = default;
};

bool nativeEditable(HWND hwnd) {
    DWORD_PTR password = 0;
    return IsWindowEnabled(hwnd) && IsWindowUnicode(hwnd)
        && !(GetWindowLongPtrW(hwnd, GWL_STYLE) & (ES_PASSWORD | ES_READONLY))
        && send(hwnd, EM_GETPASSWORDCHAR, 0, 0, password) && !password;
}

std::optional<NativeSelection> inspectNative(HWND hwnd, bool rich, DWORD_PTR length, std::wstring& text) {
    DWORD_PTR sel = 0, copied = 0;
    if (!length || length > limit || !send(hwnd, EM_GETSEL, 0, 0, sel)
        || LOWORD(sel) > HIWORD(sel)) return {};
    text.resize(length + 1);
    if (!send(hwnd, WM_GETTEXT, text.size(), reinterpret_cast<LPARAM>(text.data()), copied)
        || copied != length) return {};
    text.resize(copied);
    // Rich Edit 2+ expands a single paragraph mark to CRLF in WM_GETTEXT only.
    if (rich) {
        size_t out = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == L'\n' && i && text[i - 1] == L'\r') continue;
            text[out++] = text[i];
        }
        text.resize(out);
    }
    if (HIWORD(sel) > text.size()) return {};
    return NativeSelection{LOWORD(sel), HIWORD(sel)};
}

bool editable(const Element& el, DWORD pid) {
    BOOL enabled = FALSE, password = FALSE, focused = FALSE;
    CONTROLTYPEID type = 0;
    int process = 0;
    return SUCCEEDED(el->get_CachedProcessId(&process)) && static_cast<DWORD>(process) == pid
        && SUCCEEDED(el->get_CachedControlType(&type))
        && (type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId)
        && SUCCEEDED(el->get_CachedHasKeyboardFocus(&focused)) && focused
        && SUCCEEDED(el->get_CachedIsEnabled(&enabled)) && enabled
        && SUCCEEDED(el->get_CachedIsPassword(&password)) && !password;
}

bool composing(const Element& el, bool imeOpen) {
    ComPtr<IUIAutomationTextEditPattern> edit;
    if (FAILED(el->GetCachedPatternAs(UIA_TextEditPatternId, IID_PPV_ARGS(&edit))) || !edit)
        return imeOpen;
    Range conversion;
    return FAILED(edit->GetActiveComposition(&conversion)) || conversion;
}

Range selection(IUIAutomationTextPattern* pattern, bool requireWritable = true) {
    ComPtr<IUIAutomationTextRangeArray> ranges;
    Range result;
    int count = 0;
    if (FAILED(pattern->GetSelection(&ranges)) || !ranges
        || FAILED(ranges->get_Length(&count)) || count != 1
        || FAILED(ranges->GetElement(0, &result)) || !result) return {};
    if (!requireWritable) return result;
    VARIANT value;
    VariantInit(&value);
    const bool writable = SUCCEEDED(result->GetAttributeValue(UIA_IsReadOnlyAttributeId, &value))
        && value.vt == VT_BOOL && value.boolVal == VARIANT_FALSE;
    VariantClear(&value);
    return writable ? result : nullptr;
}

bool same(const Range& a, const Range& b) {
    BOOL equal = FALSE;
    return a && b && SUCCEEDED(a->Compare(b.Get(), &equal)) && equal;
}

bool readInto(const Range& range, int max, std::wstring& out) {
    BSTR text = nullptr;
    if (FAILED(range->GetText(max + 1, &text))) return false;
    const UINT len = text ? SysStringLen(text) : 0;
    if (len > static_cast<UINT>(max)) {
        SysFreeString(text);
        return false;
    }
    out.assign(text ? text : L"", len);
    SysFreeString(text);
    return true;
}

bool matchesText(const Range& range, std::wstring_view expected) {
    BSTR text = nullptr;
    if (FAILED(range->GetText(static_cast<int>(expected.size()) + 1, &text))) return false;
    const bool equal = std::wstring_view(text ? text : L"", text ? SysStringLen(text) : 0) == expected;
    SysFreeString(text);
    return equal;
}

bool leftWindowReady(std::wstring_view prefix, bool clipped, bool emptyLineCheck) {
    if (!clipped) return true;
    size_t pos = prefix.size();
    while (pos > 0 && !isLineBreak(prefix[pos - 1])) --pos;
    if (pos < 2) return false;
    if (!emptyLineCheck) return true;
    const size_t before = pos - (prefix[pos - 2] == L'\r' && prefix[pos - 1] == L'\n' ? 2 : 1);
    size_t prevStart = before;
    while (prevStart > 0 && !isLineBreak(prefix[prevStart - 1])) --prevStart;
    return prevStart > 0 || containsJapanese(prefix.substr(0, before));
}

bool rightWindowReady(std::wstring_view suffix, bool clipped, bool emptyLineCheck) {
    if (!clipped) return true;
    size_t pos = 0;
    while (pos < suffix.size() && !isLineBreak(suffix[pos])) ++pos;
    if (pos + 1 >= suffix.size()) return false;
    if (!emptyLineCheck) return true;
    const size_t after = pos + (suffix[pos] == L'\r' && suffix[pos + 1] == L'\n' ? 2 : 1);
    size_t nextEnd = after;
    while (nextEnd < suffix.size() && !isLineBreak(suffix[nextEnd])) ++nextEnd;
    return nextEnd < suffix.size() || containsJapanese(suffix.substr(after, nextEnd - after));
}

struct AutomationWindow {
    Range left, right;
    std::wstring prefix, suffix;
    bool clippedLeft = false;
    bool clippedRight = false;
};

// Expand progressively from 256 to 2,048 characters per side, matching TextWindow.swift.
Status readAutomationWindow(const Range& anchor, const Request& request, AutomationWindow& out) {
    if (FAILED(anchor->Clone(&out.left)) || !out.left
        || FAILED(anchor->Clone(&out.right)) || !out.right) return Status::unsupported;
    const bool backward = request.direction == Direction::left;
    int leftUnits = 0, rightUnits = 0;
    bool leftDone = false, rightDone = false;
    for (int radius : {256, 512, 1024, halfLimit}) {
        if (request.expired()) return Status::timeout;
        if (!leftDone) {
            const int step = radius - leftUnits;
            int moved = 0;
            if (FAILED(out.left->MoveEndpointByUnit(start, TextUnit_Character, -step, &moved)))
                return Status::unsupported;
            leftUnits += -moved;
            out.clippedLeft = (moved == -step);
            if (moved != 0 && !readInto(out.left, halfLimit, out.prefix)) return Status::unsupported;
        }
        if (!rightDone) {
            const int step = radius - rightUnits;
            int moved = 0;
            if (FAILED(out.right->MoveEndpointByUnit(end, TextUnit_Character, step, &moved)))
                return Status::unsupported;
            rightUnits += moved;
            out.clippedRight = (moved == step);
            if (moved != 0 && !readInto(out.right, halfLimit, out.suffix)) return Status::unsupported;
        }
        const bool lineEmpty = (out.prefix.empty() || isLineBreak(out.prefix.back()))
            && (out.suffix.empty() || isLineBreak(out.suffix.front()));
        leftDone = leftWindowReady(out.prefix, out.clippedLeft, lineEmpty && request.japaneseOnly && backward);
        rightDone = rightWindowReady(out.suffix, out.clippedRight, lineEmpty && request.japaneseOnly && !backward);
        if (leftDone && rightDone) break;
    }
    return Status::ready;
}

// Providers can count code units, code points or graphemes. Verify the exact
// crossed text before Select, narrowing the number of units if necessary.
Range destination(const Range& anchor, int delta, std::wstring_view crossed, const Request& request) {
    if (delta == 0) return anchor;
    const auto edge = delta < 0 ? start : end;
    const auto opposite = delta < 0 ? end : start;
    int low = 1, high = std::abs(delta), units = high;
    while (low <= high && !request.expired()) {
        Range probe;
        int moved = 0;
        if (FAILED(anchor->Clone(&probe)) || !probe
            || FAILED(probe->MoveEndpointByUnit(edge, TextUnit_Character, delta < 0 ? -units : units, &moved))
            || !moved) return {};
        BSTR raw = nullptr;
        if (FAILED(probe->GetText(static_cast<int>(crossed.size()) + 1, &raw))) return {};
        const std::wstring_view span(raw ? raw : L"", raw ? SysStringLen(raw) : 0);
        const bool exact = span == crossed;
        const size_t spanSize = span.size();
        SysFreeString(raw);
        if (exact) {
            if (FAILED(probe->MoveEndpointByRange(opposite, probe.Get(), edge))) return {};
            return probe;
        }
        const int movedAbs = std::abs(moved);
        if (spanSize > crossed.size()) high = std::min(units, movedAbs) - 1;
        else if (spanSize < crossed.size()) {
            if (movedAbs < units) return {};
            low = units + 1;
        } else return {};
        units = (low + high) / 2;
    }
    return {};
}
}

bool Request::commit() {
    auto expected = Phase::pending;
    return !expired() && phase.compare_exchange_strong(expected, Phase::writing);
}

bool Request::cancel() {
    auto expected = Phase::pending;
    return phase.compare_exchange_strong(expected, Phase::cancelled);
}

Fields::Fields() {
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation)))
        || !automation) return;
    ComPtr<IUIAutomationCacheRequest> request;
    if (FAILED(automation->CreateCacheRequest(&request)) || !request) return;
    for (PROPERTYID property : {
        UIA_ProcessIdPropertyId, UIA_ControlTypePropertyId, UIA_HasKeyboardFocusPropertyId,
        UIA_IsEnabledPropertyId, UIA_IsPasswordPropertyId, UIA_RuntimeIdPropertyId
    }) {
        if (FAILED(request->AddProperty(property))) return;
    }
    for (PATTERNID pattern : {UIA_TextPatternId, UIA_TextEditPatternId}) {
        if (FAILED(request->AddPattern(pattern))) return;
    }
    cacheRequest = std::move(request);
}

Status Fields::move(Request& r) {
    auto& last = previous[static_cast<int>(r.direction)];
    if (!r.repeat) last = {};
    if (r.repeat && r.focus != last.focus) return Status::changed;
    if (!r.focus.field || r.focus == blocked) return Status::unsupported;
    blocked = {};
    if (Focus::current() != r.focus) return Status::changed;
    wchar_t name[128];
    if (!GetClassNameW(r.focus.field, name, ARRAYSIZE(name))) return Status::unsupported;
    auto ime = r.focus.imeOpen();
    if (!ime) return Status::ime;
    constexpr wchar_t formsEdit[] = L"WindowsForms10.EDIT.";
    const bool edit = !_wcsicmp(name, L"Edit") || !_wcsnicmp(name, formsEdit, ARRAYSIZE(formsEdit) - 1);
    const bool rich = !_wcsicmp(name, L"RichEdit20W") || !_wcsicmp(name, L"RICHEDIT50W")
        || !_wcsicmp(name, L"RichEditD2DPT");
    if (r.expired()) return Status::timeout;
    Status status;
    if (edit || rich) {
        if (!nativeEditable(r.focus.field)) return Status::unsupported;
        status = *ime ? moveAutomation(r, last, true) : moveNative(r, last, rich);
    } else {
        status = moveAutomation(r, last, *ime);
    }
    if (status == Status::uncertain) blocked = r.focus;
    return status;
}

Status Fields::moveNative(Request& r, Previous& last, bool rich) {
    HWND hwnd = r.focus.field;
    DWORD_PTR length = 0;
    if (!send(hwnd, WM_GETTEXTLENGTH, 0, 0, length)) return Status::unsupported;
    if (length > limit) return moveAutomation(r, last, false);
    auto first = inspectNative(hwnd, rich, length, nativeScratch);
    if (!first) return Status::unsupported;
    if (r.repeat && (first->first != last.nativePosition || first->last != last.nativePosition))
        return Status::changed;
    auto pos = navigator.target({nativeScratch, r.direction == Direction::left ? first->first : first->last,
        first->first != first->last}, r.direction, r.japaneseOnly);
    if (!pos) return Status::skipped;
    if (r.expired()) return Status::timeout;
    if (*pos == first->first && *pos == first->last) {
        if (Focus::current() != r.focus) return Status::changed;
        last = {r.focus, *pos};
        return Status::moved;
    }
    DWORD_PTR freshLength = 0;
    if (Focus::current() != r.focus || !nativeEditable(hwnd)
        || !send(hwnd, WM_GETTEXTLENGTH, 0, 0, freshLength) || freshLength != length
        || inspectNative(hwnd, rich, length, nativeVerify) != first || nativeVerify != nativeScratch
        || r.focus.imeOpen() != false) return Status::changed;
    if (!r.commit()) return Status::timeout;
    DWORD_PTR result = 0;
    if (!send(hwnd, EM_SETSEL, *pos, *pos, result) || !send(hwnd, EM_GETSEL, 0, 0, result)
        || LOWORD(result) != *pos || HIWORD(result) != *pos) return Status::uncertain;
    send(hwnd, EM_SCROLLCARET, 0, 0, result);
    last = {r.focus, *pos};
    return Status::moved;
}

Status Fields::moveAutomation(Request& r, Previous& last, bool imeOpen) {
    Element el;
    if (!automation || !cacheRequest
        || FAILED(r.focus.element(automation.Get(), cacheRequest.Get(), &el)) || !el
        || !editable(el, r.focus.pid)) return Status::unsupported;
    if (composing(el, imeOpen)) return Status::ime;
    ComPtr<IUIAutomationTextPattern> pattern;
    if (r.expired() || FAILED(el->GetCachedPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&pattern)))
        || !pattern) return Status::unsupported;
    auto original = selection(pattern.Get());
    int extent = 0;
    if (!original || FAILED(original->CompareEndpoints(start, original.Get(), end, &extent)))
        return Status::unsupported;
    BOOL equal = FALSE;
    if (r.repeat && (!last.element || FAILED(automation->CompareElements(last.element.Get(), el.Get(), &equal))
        || !equal || !same(original, last.caret))) return Status::changed;

    Range anchor;
    const bool backward = r.direction == Direction::left;
    if (r.expired() || FAILED(original->Clone(&anchor)) || !anchor
        || FAILED(anchor->MoveEndpointByRange(backward ? end : start, original.Get(), backward ? start : end)))
        return Status::unsupported;

    AutomationWindow window;
    if (Status windowStatus = readAutomationWindow(anchor, r, window); windowStatus != Status::ready)
        return windowStatus;

    std::wstring text;
    text.reserve(window.prefix.size() + window.suffix.size());
    text.append(window.prefix);
    text.append(window.suffix);
    const int p = static_cast<int>(window.prefix.size());
    auto pos = navigator.target({text, p, extent != 0, window.clippedLeft, window.clippedRight},
        r.direction, r.japaneseOnly);
    if (!pos) return Status::skipped;
    if (!extent && *pos == p) {
        if (Focus::current() != r.focus) return Status::changed;
        last = {r.focus, -1, el, anchor};
        return Status::moved;
    }
    const auto crossed = std::wstring_view(text).substr(std::min(p, *pos), std::abs(*pos - p));
    auto target = destination(anchor, *pos - p, crossed, r);
    if (!target) return r.expired() ? Status::timeout : Status::unsupported;
    if (r.expired()) return Status::timeout;

    Element fresh;
    if (Focus::current() != r.focus
        || FAILED(r.focus.element(automation.Get(), cacheRequest.Get(), &fresh)) || !fresh
        || FAILED(automation->CompareElements(el.Get(), fresh.Get(), &equal)) || !equal
        || !editable(fresh, r.focus.pid) || !same(original, selection(pattern.Get()))
        || !matchesText(window.left, window.prefix) || !matchesText(window.right, window.suffix)
        || r.focus.imeOpen() != imeOpen || composing(fresh, imeOpen)) return Status::changed;
    if (!r.commit()) return Status::timeout;
    if (FAILED(target->Select()) || !same(target, selection(pattern.Get(), false))) return Status::uncertain;
    last = {r.focus, -1, el, target};
    return Status::moved;
}
}
