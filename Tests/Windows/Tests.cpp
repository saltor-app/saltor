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
    CHECK(!nav.target({L"私\r\n猫", 2}, right, true));
    CHECK(nav.target({L"a\n\n猫", 2}, right, true) == 3);
    CHECK(!nav.target({L"a\n\n猫", 2}, left, true));
    CHECK(!nav.target({L"猫", 0, false, false, true}, right, true));
    CHECK(!nav.target({std::wstring(2049, L'猫'), 0}, right, true));
    stops(L"1.2.3", {0, 5});
    stops(L"1..2", {0, 1, 2, 3, 4});
    stops(L"Ａ１２．５　　猫", {0, 5, 7, 8});
    constexpr Text demo = L"明日は講演でピクニックです。";
    int pos = static_cast<int>(demo.size());
    for (int expected : {13, 11, 6, 5}) {
        pos = nav.target({demo, pos}, left, true).value_or(-1);
        CHECK(pos == expected);
    }
}

void routing() {
    Settings s;
    CHECK(s.matches(true, false, false, false));
    CHECK(!s.matches(true, false, true, false));
    CHECK(!s.matches(true, false, false, true));
    CHECK(!s.matches(false, true, false, false));
    s.alt = true;
    CHECK(!s.matches(true, false, false, false));
    CHECK(s.matches(true, true, false, false));
    s.enabled = false;
    CHECK(!s.matches(true, true, false, false));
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
    CHECK(key.down(true, [](bool) { return Status::uncertain; }));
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
    auto text = L"私は東京都に住んでいます。\r\n" + std::wstring(5000, L'猫');
    HWND edit = CreateWindowW(L"RICHEDIT50W", text.c_str(), WS_CHILD | WS_VISIBLE | ES_MULTILINE,
        0, 0, 480, 200, parent, nullptr, nullptr, nullptr);
    CHECK(parent && edit);
    SetFocus(edit);
    SendMessageW(edit, EM_SETSEL, 2, 2);
    fakeFocus = {parent, edit, GetCurrentThreadId(), GetCurrentProcessId()};
    std::thread worker([=] {
        CHECK(SetThreadDesktop(desktop));
        CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
        {
            Fields fields;
            auto move = [&](Direction d, bool repeat, int expected) {
                Request r{fakeFocus, d, true, repeat, Clock::time_point::max()};
                CHECK(fields.move(r) == Status::moved);
                CHECK(SendMessageW(edit, EM_GETSEL, 0, 0) == MAKELONG(expected, expected));
            };
            move(right, false, 4);
            move(right, true, 5);
            move(left, false, 4);
            SendMessageW(edit, EM_SETSEL, 2, 5);
            move(left, false, 2);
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
HRESULT Focus::element(IUIAutomation* automation, IUIAutomationElement** result) const {
    return automation->ElementFromHandle(field, result);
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
