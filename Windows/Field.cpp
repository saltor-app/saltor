#include "Field.h"
#include <algorithm>
#include <string>

namespace saltor {
namespace {
using Microsoft::WRL::ComPtr;
using Range = ComPtr<IUIAutomationTextRange>;
using Element = ComPtr<IUIAutomationElement>;
constexpr auto start = TextPatternRangeEndpoint_Start;
constexpr auto end = TextPatternRangeEndpoint_End;
constexpr int limit = 4096;

// Only system messages (below WM_USER) can carry buffers across processes.
bool send(HWND hwnd, UINT message, WPARAM w, LPARAM l, DWORD_PTR& result) {
    return SendMessageTimeoutW(hwnd, message, w, l,
        SMTO_BLOCK | SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 8, &result) != 0;
}

struct NativeSnapshot {
    std::wstring text;
    int first, last;
    bool operator==(const NativeSnapshot&) const = default;
};

bool nativeEditable(HWND hwnd) {
    DWORD_PTR password;
    return IsWindowEnabled(hwnd) && IsWindowUnicode(hwnd)
        && !(GetWindowLongPtrW(hwnd, GWL_STYLE) & (ES_PASSWORD | ES_READONLY))
        && send(hwnd, EM_GETPASSWORDCHAR, 0, 0, password) && !password;
}

std::optional<NativeSnapshot> inspect(HWND hwnd, bool rich, DWORD_PTR length) {
    DWORD_PTR sel, copied;
    if (!length || length > limit || !send(hwnd, EM_GETSEL, 0, 0, sel)
        || LOWORD(sel) > HIWORD(sel)) return {};
    std::wstring text(length + 1, 0);
    if (!send(hwnd, WM_GETTEXT, text.size(), reinterpret_cast<LPARAM>(text.data()), copied)
        || copied != length) return {};
    text.resize(copied);
    // Rich Edit 2+ expands a single paragraph mark to CRLF in WM_GETTEXT only.
    if (rich) {
        size_t out = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '\n' && i && text[i - 1] == '\r') continue;
            text[out++] = text[i];
        }
        text.resize(out);
    }
    if (HIWORD(sel) > text.size()) return {};
    return NativeSnapshot{std::move(text), LOWORD(sel), HIWORD(sel)};
}

bool editable(const Element& el, DWORD pid) {
    BOOL enabled, password, focused;
    CONTROLTYPEID type;
    int process;
    return SUCCEEDED(el->get_CurrentProcessId(&process)) && static_cast<DWORD>(process) == pid
        && SUCCEEDED(el->get_CurrentControlType(&type))
        && (type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId)
        && SUCCEEDED(el->get_CurrentHasKeyboardFocus(&focused)) && focused
        && SUCCEEDED(el->get_CurrentIsEnabled(&enabled)) && enabled
        && SUCCEEDED(el->get_CurrentIsPassword(&password)) && !password;
}

bool composing(const Element& el, bool imeOpen) {
    ComPtr<IUIAutomationTextEditPattern> edit;
    if (FAILED(el->GetCurrentPatternAs(UIA_TextEditPatternId, IID_PPV_ARGS(&edit))) || !edit)
        return imeOpen;
    Range conversion;
    return FAILED(edit->GetActiveComposition(&conversion)) || conversion;
}

Range selection(IUIAutomationTextPattern* pattern) {
    ComPtr<IUIAutomationTextRangeArray> ranges;
    Range result;
    int count;
    if (FAILED(pattern->GetSelection(&ranges)) || !ranges
        || FAILED(ranges->get_Length(&count)) || count != 1
        || FAILED(ranges->GetElement(0, &result)) || !result) return {};
    VARIANT value;
    VariantInit(&value);
    const bool writable = SUCCEEDED(result->GetAttributeValue(UIA_IsReadOnlyAttributeId, &value))
        && value.vt == VT_BOOL && value.boolVal == VARIANT_FALSE;
    VariantClear(&value);
    return writable ? result : nullptr;
}

bool same(const Range& a, const Range& b) {
    BOOL equal;
    return a && b && SUCCEEDED(a->Compare(b.Get(), &equal)) && equal;
}

std::optional<std::wstring> read(const Range& range, int max) {
    BSTR text = nullptr;
    if (FAILED(range->GetText(max + 1, &text))) return {};
    std::wstring value(text ? text : L"", SysStringLen(text));
    SysFreeString(text);
    if (value.size() > static_cast<size_t>(max)) return {};
    return value;
}

// Providers can count code units, code points or graphemes. Verify the exact
// crossed text before Select, narrowing the number of units if necessary.
Range destination(const Range& anchor, int delta, std::wstring_view crossed, const Request& request) {
    if (delta == 0) return anchor;
    const auto edge = delta < 0 ? start : end;
    const auto opposite = delta < 0 ? end : start;
    int low = 1, high = abs(delta), units = high;
    while (low <= high && !request.expired()) {
        Range probe;
        int moved;
        if (FAILED(anchor->Clone(&probe)) || !probe
            || FAILED(probe->MoveEndpointByUnit(edge, TextUnit_Character, delta < 0 ? -units : units, &moved))
            || !moved) return {};
        auto span = read(probe, limit);
        if (!span) return {};
        if (*span == crossed) {
            if (FAILED(probe->MoveEndpointByRange(opposite, probe.Get(), edge))) return {};
            return probe;
        }
        if (span->size() > crossed.size()) high = units - 1;
        else if (span->size() < crossed.size()) low = units + 1;
        else return {};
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
    CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation));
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
    DWORD_PTR length;
    if (!send(hwnd, WM_GETTEXTLENGTH, 0, 0, length)) return Status::unsupported;
    if (length > limit) return moveAutomation(r, last, false);
    auto first = inspect(hwnd, rich, length);
    if (!first) return Status::unsupported;
    if (r.repeat && (first->first != last.nativePosition || first->last != last.nativePosition))
        return Status::changed;
    auto pos = navigator.target({first->text, r.direction == Direction::left ? first->first : first->last,
        first->first != first->last}, r.direction, r.japaneseOnly);
    if (!pos) return Status::skipped;
    if (r.expired()) return Status::timeout;
    DWORD_PTR freshLength;
    if (!nativeEditable(hwnd) || !send(hwnd, WM_GETTEXTLENGTH, 0, 0, freshLength) || freshLength != length
        || inspect(hwnd, rich, length) != first || r.focus.imeOpen() != false || Focus::current() != r.focus)
        return Status::changed;
    if (*pos != first->first || *pos != first->last) {
        if (!r.commit()) return Status::timeout;
        DWORD_PTR result;
        if (!send(hwnd, EM_SETSEL, *pos, *pos, result) || !send(hwnd, EM_GETSEL, 0, 0, result)
            || LOWORD(result) != *pos || HIWORD(result) != *pos) return Status::uncertain;
        send(hwnd, EM_SCROLLCARET, 0, 0, result);
    }
    last = {r.focus, *pos};
    return Status::moved;
}

Status Fields::moveAutomation(Request& r, Previous& last, bool imeOpen) {
    Element el;
    if (!automation || FAILED(r.focus.element(automation.Get(), &el)) || !el
        || !editable(el, r.focus.pid)) return Status::unsupported;
    if (composing(el, imeOpen)) return Status::ime;
    ComPtr<IUIAutomationTextPattern> pattern;
    if (r.expired() || FAILED(el->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&pattern)))
        || !pattern) return Status::unsupported;
    auto original = selection(pattern.Get());
    int extent;
    if (!original || FAILED(original->CompareEndpoints(start, original.Get(), end, &extent)))
        return Status::unsupported;
    BOOL equal;
    if (r.repeat && (!last.element || FAILED(automation->CompareElements(last.element.Get(), el.Get(), &equal))
        || !equal || !same(original, last.caret))) return Status::changed;

    Range anchor, left, right;
    const bool backward = r.direction == Direction::left;
    int before, after;
    if (r.expired() || FAILED(original->Clone(&anchor)) || !anchor
        || FAILED(anchor->MoveEndpointByRange(backward ? end : start, original.Get(), backward ? start : end))
        || FAILED(anchor->Clone(&left)) || !left || FAILED(anchor->Clone(&right)) || !right
        || FAILED(left->MoveEndpointByUnit(start, TextUnit_Character, -2048, &before))
        || FAILED(right->MoveEndpointByUnit(end, TextUnit_Character, 2048, &after))) return Status::unsupported;
    auto prefix = read(left, 2048), suffix = read(right, 2048);
    if (!prefix || !suffix) return Status::unsupported;
    const auto text = *prefix + *suffix;
    const int p = static_cast<int>(prefix->size());
    auto pos = navigator.target({text, p, extent != 0, before == -2048, after == 2048}, r.direction, r.japaneseOnly);
    if (!pos) return Status::skipped;
    auto crossed = std::wstring_view(text).substr(std::min(p, *pos), abs(*pos - p));
    auto target = destination(anchor, *pos - p, crossed, r);
    if (!target) return Status::unsupported;
    if (r.expired()) return Status::timeout;
    Element fresh;
    if (FAILED(r.focus.element(automation.Get(), &fresh)) || !fresh
        || FAILED(automation->CompareElements(el.Get(), fresh.Get(), &equal)) || !equal
        || !editable(fresh, r.focus.pid) || !same(original, selection(pattern.Get()))
        || read(left, 2048) != prefix || read(right, 2048) != suffix
        || r.focus.imeOpen() != imeOpen || composing(fresh, imeOpen)
        || Focus::current() != r.focus) return Status::changed;
    if (extent || *pos != p) {
        if (!r.commit()) return Status::timeout;
        if (FAILED(target->Select()) || !same(target, selection(pattern.Get()))) return Status::uncertain;
    }
    last = {r.focus, -1, el, target};
    return Status::moved;
}
}
