#include "Press.h"
#include <iostream>
#include <string>
#include <thread>
#include <vector>
using namespace saltor;
using enum Direction;

namespace {
int assertions;
void verify(bool ok, int line) {
    ++assertions;
    if (!ok) {
        std::cerr << "Failed at Tests.cpp:" << line << '\n';
        std::exit(1);
    }
}
#define CHECK(x) verify((x), __LINE__)

void navigation() {
    Navigator nav;
    CHECK(bool(nav));
    using Text = std::wstring_view;
    auto check = [&](Text text, int p, int length, int l, int r) {
        CHECK(nav.target({text, p, length != 0}, left, false) == l);
        CHECK(nav.target({text, p + length, length != 0}, right, false) == r);
    };
    auto stops = [&](Text text, const std::vector<int>& expected) {
        for (size_t i = 1; i < expected.size(); ++i) {
            CHECK(nav.target({text, expected[i - 1]}, right, false) == expected[i]);
            CHECK(nav.target({text, expected[i]}, left, false) == expected[i - 1]);
        }
    };
    int discrepancies = 0;
    auto segment = [&](Text row) {
        std::wstring text;
        std::vector<int> expected{0};
        for (auto c : row) {
            if (c == '|') expected.push_back(static_cast<int>(text.size()));
            else text += c;
        }
        expected.push_back(static_cast<int>(text.size()));
        std::vector<int> actual{0};
        while (actual.back() < expected.back()) {
            auto next = nav.target({text, actual.back()}, right, false);
            CHECK(next && *next > actual.back());
            actual.push_back(*next);
        }
        if (expected != actual) {
            CHECK(text == L"すもももももももものうち");
            ++discrepancies;
        }
    };
#include "Fixtures.inc"
    CHECK(discrepancies == 1);
    CHECK(!nav.target({L"Hello", 1}, left, true));
    CHECK(!nav.target({L"🐈abc", 0}, right, true));
    CHECK(nav.target({L"𠀋abc", 0}, right, true) == 2);
    CHECK(!nav.target({L"私🧑‍💻は", 3}, left, true));
    CHECK(!nav.target({L"私🧑‍💻は", 3, true}, left, true));
    CHECK(nav.target({L"私🧑‍💻は", 1, true}, left, true) == 1);
    CHECK(nav.target({L"私🧑‍💻は", 6, true}, right, true) == 6);
    std::wstring brokenSurrogate{L'私', static_cast<wchar_t>(0xD83D), L'は'};
    CHECK(!nav.target({brokenSurrogate, 0, true}, right, true));
    CHECK(!nav.target({L"私\r\n猫", 2}, right, true));
    CHECK(nav.target({L"a\n\n猫", 2}, right, true) == 3);
    CHECK(!nav.target({L"a\n\n猫", 2}, left, true));
    CHECK(!nav.target({L"猫", 0, false, false, true}, right, true));
    CHECK(!nav.target({std::wstring(2049, L'猫'), 0}, right, true));
    stops(L"猫", {0, 1});
    stops(L"🐈", {0, 2});
    stops(L"1.", {0, 1, 2});
    stops(L".2", {0, 1, 2});
    stops(L"1.2", {0, 3});
    stops(L"1.2.3", {0, 5});
    stops(L"1..2", {0, 1, 2, 3, 4});
    stops(L"Ａ１２．５　　猫", {0, 5, 7, 8});
    stops(L"𠀋は猫", {0, 2, 3, 4});
    constexpr Text demo = L"明日は講演でピクニックです。";
    int pos = static_cast<int>(demo.size());
    for (int expected : {13, 11, 6, 5}) {
        pos = nav.target({demo, pos}, left, true).value_or(-1);
        CHECK(pos == expected);
    }
}

void routing() {
    static_assert(std::atomic<Settings>::is_always_lock_free);
    Settings s;
    CHECK(s.modifiers == MOD_CONTROL);
    CHECK(shortcutModifiers(0, false) == MOD_CONTROL);
    CHECK(shortcutModifiers(0, true) == (MOD_CONTROL | MOD_ALT));
    CHECK(shortcutModifiers(0x10001, false) == MOD_CONTROL);
    for (WORD mask = 1; mask <= modifierMask; ++mask) {
        s.modifiers = shortcutModifiers(mask, true);
        CHECK(s.modifiers == mask);
        s.enabled = true;
        for (WORD held = 0; held <= modifierMask; ++held)
            CHECK(s.matches(held) == (held == mask));
        s.enabled = false;
        CHECK(!s.matches(mask));
    }
    Press recording;
    CHECK(recording.capture());
    CHECK(!recording.capture());
    CHECK(recording.down(true, [](bool) { CHECK(false); return Status::moved; }));
    CHECK(recording.up());
    CHECK(!recording.up());
    Press key;
    int count = 0;
    auto move = [&](bool repeat) {
        CHECK(repeat == (count > 0));
        return ++count == 1 ? Status::moved : Status::timeout;
    };
    CHECK(!key.down(false, move));
    CHECK(!key.down(true, move));
    CHECK(!key.up());
    CHECK(key.down(true, move));
    CHECK(key.down(true, move));
    CHECK(key.down(true, move));
    CHECK(key.down(false, move));
    CHECK(key.up());
    CHECK(count == 2);
    int matchCalls = 0;
    auto lazyMatch = [&](bool value) {
        return [&matchCalls, value] {
            ++matchCalls;
            return value;
        };
    };
    CHECK(!key.down(lazyMatch(false), move));
    CHECK(!key.down(lazyMatch(true), move));
    CHECK(matchCalls == 1);
    CHECK(!key.up());
    CHECK(key.down(lazyMatch(true), [](bool) { return Status::uncertain; }));
    CHECK(key.down(lazyMatch(true), [](bool) { return Status::moved; }));
    CHECK(matchCalls == 2);
    CHECK(key.up());
    Request cancelled{{}, left, true, false, Clock::time_point::max()};
    CHECK(cancelled.cancel() && !cancelled.commit());
    Request writing{{}, left, true, false, Clock::time_point::max()};
    CHECK(writing.commit() && !writing.cancel() && !writing.commit());
}

Focus fakeFocus;
std::optional<bool> ime = false;
WNDPROC originalProc;
Request* cancelOnRead = nullptr;
int reads = 0, writes = 0;
LRESULT CALLBACK changingField(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == EM_SETSEL) ++writes;
    auto result = CallWindowProcW(originalProc, hwnd, message, w, l);
    if (message == WM_GETTEXT) {
        ++reads;
        if (cancelOnRead) cancelOnRead->cancel();
        else if (reads == 1) SetWindowTextW(hwnd, L"大阪");
    }
    return result;
}

// Exercise real, hidden Windows controls without touching the desktop or sending keys.
void native(const wchar_t* name, int newline) {
    Fields fields;
    CHECK(bool(fields));
    HWND hwnd = CreateWindowExW(0, name, L"私は東京都に住んでいます。", WS_POPUP | ES_MULTILINE,
        0, 0, 480, 200, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(hwnd != nullptr);
    fakeFocus = {hwnd, hwnd, GetCurrentThreadId(), GetCurrentProcessId()};
    auto move = [&](Direction direction, bool repeat = false) {
        Request r{fakeFocus, direction, true, repeat, Clock::time_point::max()};
        return fields.move(r);
    };
    auto at = [&](int p) { return SendMessageW(hwnd, EM_GETSEL, 0, 0) == MAKELONG(p, p); };
    SendMessageW(hwnd, EM_SETSEL, 0, 0);
    CHECK(move(left) == Status::moved && at(0));
    SendMessageW(hwnd, EM_SETSEL, 2, 2);
    CHECK(move(right) == Status::moved && at(4));
    CHECK(move(right, true) == Status::moved && at(5));
    SendMessageW(hwnd, EM_SETSEL, 0, 0);
    CHECK(move(right, true) == Status::changed && at(0));
    SendMessageW(hwnd, EM_SETSEL, 2, 5);
    CHECK(move(left) == Status::moved && at(2));
    SendMessageW(hwnd, EM_SETREADONLY, TRUE, 0);
    CHECK(move(right) == Status::unsupported && at(2));
    SendMessageW(hwnd, EM_SETREADONLY, FALSE, 0);
    ime = {};
    CHECK(move(right) == Status::ime && at(2));
    ime = false;
    SetWindowTextW(hwnd, L"私\r\n東京");
    SendMessageW(hwnd, EM_SETSEL, 1, 1);
    CHECK(move(right) == Status::moved && at(1 + newline));
    CHECK(move(right) == Status::moved && at(3 + newline));
    CHECK(move(left) == Status::moved && at(1 + newline));
    CHECK(move(left) == Status::moved && at(1));
    wchar_t unchanged[32];
    GetWindowTextW(hwnd, unchanged, ARRAYSIZE(unchanged));
    CHECK(std::wstring_view(unchanged) == L"私\r\n東京");
    SetWindowTextW(hwnd, L"Hello");
    CHECK(move(right) == Status::skipped);
    SetWindowTextW(hwnd, L"東京");
    SendMessageW(hwnd, EM_SETSEL, 0, 0);
    originalProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(hwnd, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(changingField)));
    reads = writes = 0;
    CHECK(move(right) == Status::changed && writes == 0);
    Request late{fakeFocus, right, true, false, Clock::time_point::max()};
    cancelOnRead = &late;
    CHECK(fields.move(late) == Status::timeout && writes == 0);
    cancelOnRead = nullptr;
    SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalProc));
    DestroyWindow(hwnd);
    hwnd = CreateWindowExW(0, name, L"東京", WS_POPUP | ES_PASSWORD,
        0, 0, 480, 80, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    fakeFocus.field = fakeFocus.foreground = hwnd;
    CHECK(hwnd && move(right) == Status::unsupported);
    DestroyWindow(hwnd);
}

// Use the real Rich Edit UIA provider on a private desktop. Only the focus
// lookup and the IME state are substituted; the user's apps never get focus.
void automation(HDESK desktop) {
    HWND parent = CreateWindowW(L"STATIC", nullptr, WS_POPUP, 0, 0, 480, 200, nullptr, nullptr, nullptr, nullptr);
    // Build a long document (>4096 chars) covering short lines, a >256-char line
    // requiring progressive expansion, emojis, and an overlong >2048-char line.
    const std::wstring head = L"私は東京都に住んでいます。";
    const std::wstring midPrefix(400, L'a');
    const std::wstring midLine = midPrefix + L"私🐈東京";
    const std::wstring tail(4500, L'猫');
    const std::wstring text = head + L"\r\n\r\n" + midLine + L"\r\n" + tail;
    HWND edit = CreateWindowW(L"RICHEDIT50W", text.c_str(), WS_CHILD | WS_VISIBLE | ES_MULTILINE,
        0, 0, 480, 200, parent, nullptr, nullptr, nullptr);
    CHECK(parent && edit);
    SetFocus(edit);
    SendMessageW(edit, EM_SETSEL, 2, 2);
    fakeFocus = {parent, edit, GetCurrentThreadId(), GetCurrentProcessId()};
    // RichEdit internal offsets use 1 char per paragraph break.
    const int emptyLinePos = static_cast<int>(head.size()) + 1;
    const int midLineStart = emptyLinePos + 1;
    const int midEmojiPos = midLineStart + 401; // after 400 'a' + '私'
    const int tailStart = midLineStart + static_cast<int>(midLine.size()) + 1;

    std::thread worker([=] {
        CHECK(SetThreadDesktop(desktop));
        CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
        {
            Fields fields;
            CHECK(bool(fields));
            auto move = [&](Direction d, bool repeat, int expected) {
                Request r{fakeFocus, d, true, repeat, Clock::time_point::max()};
                CHECK(fields.move(r) == Status::moved);
                CHECK(SendMessageW(edit, EM_GETSEL, 0, 0) == MAKELONG(expected, expected));
            };
            move(right, false, 4);
            move(right, true, 5);
            move(left, false, 4);
            SendMessageW(edit, EM_SETSEL, 0, 0);
            move(left, false, 0);
            SendMessageW(edit, EM_SETSEL, 2, 5);
            move(left, false, 2);
            // Empty line adjacent to Japanese lines.
            SendMessageW(edit, EM_SETSEL, emptyLinePos, emptyLinePos);
            move(left, false, static_cast<int>(head.size()));
            SendMessageW(edit, EM_SETSEL, emptyLinePos, emptyLinePos);
            move(right, false, midLineStart);
            // Line >256 chars requiring progressive expansion + surrogate pair emoji.
            SendMessageW(edit, EM_SETSEL, midEmojiPos, midEmojiPos);
            move(right, false, midEmojiPos + 2);
            move(right, true, midEmojiPos + 4);
            move(left, false, midEmojiPos + 2);
            move(left, true, midEmojiPos);
            // Overlong line (>2048 chars) should be skipped.
            SendMessageW(edit, EM_SETSEL, tailStart, tailStart);
            Request overlong{fakeFocus, right, true, false, Clock::time_point::max()};
            CHECK(fields.move(overlong) == Status::skipped);
        }
        CoUninitialize();
        PostMessageW(parent, WM_APP, 0, 0);
    });
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0 && msg.message != WM_APP) DispatchMessageW(&msg);
    worker.join();
    DestroyWindow(parent);
}
}

Focus Focus::current() { return fakeFocus; }
std::optional<bool> Focus::imeOpen() const { return ime; }
HRESULT Focus::element(IUIAutomation* automation, IUIAutomationCacheRequest* cache,
                       IUIAutomationElement** result) const {
    return automation->ElementFromHandleBuildCache(field, cache, result);
}

int main() {
    auto name = L"SaltorTest-" + std::to_wstring(GetCurrentProcessId());
    HDESK desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    CHECK(desktop && SetThreadDesktop(desktop));
    CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
    navigation();
    routing();
    native(L"EDIT", 2);
    HMODULE rich = LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(rich);
    native(L"RICHEDIT50W", 1);
    automation(desktop);
    FreeLibrary(rich);
    CoUninitialize();
    std::cout << assertions << " checks passed\n";
}
