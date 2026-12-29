#include "Keyboard.h"
#include "Resources.h"
#include <shellapi.h>
#include <windowsx.h>
#include <string>

namespace {
using namespace saltor;
constexpr wchar_t prefs[] = L"Software\\Saltor";
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t sample[] = L"私は東京都に住んでいます。";
constexpr UINT trayEvent = WM_APP + 1;
enum Menu { pauseResume = 201, japanese, ctrl, ctrlAlt, help, login, quit };

bool option(const wchar_t* name, bool fallback) {
    DWORD value, bytes = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, prefs, name, RRF_RT_REG_DWORD, nullptr, &value, &bytes)
        == ERROR_SUCCESS ? value != 0 : fallback;
}

bool save(const wchar_t* name, DWORD value) {
    return RegSetKeyValueW(HKEY_CURRENT_USER, prefs, name, REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS;
}

bool autoStart() {
    DWORD bytes = 0;
    return RegGetValueW(HKEY_CURRENT_USER, runKey, L"Saltor", RRF_RT_REG_SZ, nullptr, nullptr, &bytes) == ERROR_SUCCESS;
}

bool toggleAutoStart() {
    if (autoStart()) return RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"Saltor") == ERROR_SUCCESS;
    wchar_t exe[MAX_PATH];
    auto count = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    if (!count || count >= ARRAYSIZE(exe)) return false;
    std::wstring command = L"\"" + std::wstring(exe) + L"\"";
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"Saltor", REG_SZ, command.c_str(),
        static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

const wchar_t* message(Status status) {
    switch (status) {
    case Status::ready: return L"受付中";
    case Status::moved: return L"単語移動を確認しました";
    case Status::ime: return L"変換中または変換状態が不明です";
    case Status::skipped: return L"対象外の行のため標準操作を優先しました";
    case Status::unsupported: return L"この入力欄では標準操作を優先しました";
    case Status::timeout: return L"応答が遅いため標準操作を優先しました";
    case Status::changed: return L"入力状態が変わったため移動を中止しました";
    case Status::uncertain: return L"この入力欄で移動を確認できませんでした";
    }
    return L"";
}

struct App {
    Keyboard keyboard;
    Settings settings{option(L"Enabled", true), option(L"JapaneseOnly", true), option(L"Alt", false)};
    NOTIFYICONDATAW icon{sizeof(icon)};
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    HFONT title = nullptr, example = nullptr;
    HWND window = nullptr;

    void refresh() {
        const wchar_t* shortcut = settings.alt ? L"Ctrl + 左 Alt" : L"Ctrl";
        std::wstring hint = L"「東京」の前で " + std::wstring(shortcut) + L" + → を押してみましょう。";
        SetDlgItemTextW(window, IDC_HINT, hint.c_str());
        SetDlgItemTextW(window, IDC_STATUS, settings.enabled ?
            L"Saltor は動作中です。設定はタスクトレイから変更できます。" :
            L"一時停止中です。タスクトレイから「再開」を選んでください。");
        wcscpy_s(icon.szTip, settings.enabled ?
            (settings.alt ? L"Saltor — Ctrl + 左 Alt + ← / →" : L"Saltor — Ctrl + ← / →") : L"Saltor — 一時停止中");
        Shell_NotifyIconW(NIM_MODIFY, &icon);
    }

    bool addIcon() {
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
        icon.uCallbackMessage = trayEvent;
        icon.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_SALTOR));
        if (!Shell_NotifyIconW(NIM_ADD, &icon)) return false;
        icon.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &icon);
        refresh();
        return true;
    }

    void fonts() {
        LOGFONTW font{};
        GetObjectW(reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)), sizeof(font), &font);
        auto apply = [&](int control, HFONT& handle, int points, int weight) {
            font.lfHeight = -MulDiv(points, GetDpiForWindow(window), 72);
            font.lfWeight = weight;
            auto fresh = CreateFontIndirectW(&font);
            SendDlgItemMessageW(window, control, WM_SETFONT, reinterpret_cast<WPARAM>(fresh), TRUE);
            if (handle) DeleteObject(handle);
            handle = fresh;
        };
        apply(IDC_TITLE, title, 14, FW_BOLD);
        apply(IDC_SAMPLE, example, 13, FW_NORMAL);
    }

    void reset() {
        SetDlgItemTextW(window, IDC_SAMPLE, sample);
        SetFocus(GetDlgItem(window, IDC_SAMPLE));
        SendDlgItemMessageW(window, IDC_SAMPLE, EM_SETSEL, 2, 2);
    }

    void show() {
        ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        SetFocus(GetDlgItem(window, IDC_SAMPLE));
    }

    void menu(POINT pt) {
        HMENU popup = CreatePopupMenu();
        AppendMenuW(popup, MF_GRAYED, 0, settings.enabled ? message(keyboard.status) : L"一時停止中");
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, pauseResume, settings.enabled ? L"一時停止" : L"再開");
        AppendMenuW(popup, settings.japaneseOnly ? MF_CHECKED : MF_STRING, japanese, L"日本語を含む行のみ");
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, ctrl, L"Ctrl + ← / →");
        AppendMenuW(popup, MF_STRING, ctrlAlt, L"Ctrl + 左 Alt + ← / →");
        CheckMenuRadioItem(popup, ctrl, ctrlAlt, settings.alt ? ctrlAlt : ctrl, MF_BYCOMMAND);
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, help, L"動作確認と使い方…");
        AppendMenuW(popup, autoStart() ? MF_CHECKED : MF_STRING, login, L"サインイン時に起動");
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, quit, L"Saltor を終了");
        SetForegroundWindow(window);
        UINT command = TrackPopupMenu(popup, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
            pt.x, pt.y, 0, window, nullptr);
        DestroyMenu(popup);
        PostMessageW(window, WM_NULL, 0, 0);
        bool saved;
        switch (command) {
        case pauseResume: saved = save(L"Enabled", settings.enabled = !settings.enabled); break;
        case japanese: saved = save(L"JapaneseOnly", settings.japaneseOnly = !settings.japaneseOnly); break;
        case ctrl:
        case ctrlAlt: saved = save(L"Alt", settings.alt = command == ctrlAlt); break;
        case help: show(); return;
        case login: saved = toggleAutoStart(); break;
        case quit: DestroyWindow(window); return;
        default: return;
        }
        keyboard.update(settings);
        refresh();
        if (!saved) MessageBoxW(window, L"設定を保存できませんでした。", L"Saltor", MB_ICONWARNING);
    }
};

INT_PTR CALLBACK dialog(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, DWLP_USER));
    if (msg == WM_INITDIALOG) {
        app = reinterpret_cast<App*>(l);
        SetWindowLongPtrW(hwnd, DWLP_USER, l);
        app->window = hwnd;
        SendMessageW(hwnd, WM_SETICON, ICON_BIG,
            reinterpret_cast<LPARAM>(LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_SALTOR))));
        app->fonts();
        app->reset();
        return FALSE;
    }
    if (!app) return FALSE;
    if (msg == app->taskbarCreated) {
        app->addIcon();
        return TRUE;
    }
    switch (msg) {
    case trayEvent:
        if (LOWORD(l) == WM_CONTEXTMENU || LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT)
            app->menu({GET_X_LPARAM(w), GET_Y_LPARAM(w)});
        return TRUE;
    case WM_DPICHANGED:
        app->fonts();
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(w) == IDC_RESET) app->reset();
        else if (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL) ShowWindow(hwnd, SW_HIDE);
        else return FALSE;
        return TRUE;
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return TRUE;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &app->icon);
        DeleteObject(app->title);
        DeleteObject(app->example);
        PostQuitMessage(0);
        return TRUE;
    }
    return FALSE;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    HANDLE single = CreateMutexW(nullptr, FALSE, L"Local\\Saltor.WordNavigation");
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND previous = FindWindowW(L"#32770", L"Saltor — 動作確認と使い方")) {
            ShowWindowAsync(previous, SW_RESTORE);
            SetForegroundWindow(previous);
        }
        if (single) CloseHandle(single);
        return 0;
    }
    App app;
    HWND hwnd = CreateDialogParamW(instance, MAKEINTRESOURCEW(IDD_HELP), nullptr, dialog, reinterpret_cast<LPARAM>(&app));
    if (!hwnd || !app.keyboard.start(app.settings) || !app.addIcon()) {
        if (hwnd) DestroyWindow(hwnd);
        MessageBoxW(nullptr, L"Saltor を起動できませんでした。", L"Saltor", MB_ICONERROR);
        return 1;
    }
    if (show != SW_HIDE && !option(L"Opened", false)) {
        app.show();
        app.reset();
        save(L"Opened", true);
    }
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    CloseHandle(single);
    return 0;
}
