#include "Field.h"
#include <imm.h>

namespace saltor {
HRESULT Focus::element(IUIAutomation* automation, IUIAutomationCacheRequest* cache,
                       IUIAutomationElement** result) const {
    return automation->GetFocusedElementBuildCache(cache, result);
}

Focus Focus::current() {
    GUITHREADINFO info{sizeof(info)};
    Focus result;
    result.foreground = GetForegroundWindow();
    if (!result.foreground || !GetGUIThreadInfo(0, &info)
        || !info.hwndFocus || info.hwndActive != result.foreground
        || (info.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE))) return {};
    result.field = info.hwndFocus;
    result.thread = GetWindowThreadProcessId(result.field, &result.pid);
    return result.thread ? result : Focus{};
}

std::optional<bool> Focus::imeOpen() const {
    const auto layout = GetKeyboardLayout(thread);
    if (!layout) return {};
    const auto language = PRIMARYLANGID(LOWORD(reinterpret_cast<ULONG_PTR>(layout)));
    if (language != LANG_JAPANESE && language != LANG_CHINESE && language != LANG_KOREAN
        && !ImmIsIME(layout)) return false;
    // An input context belongs to the editor's thread. Ask its default IME window.
    constexpr WPARAM getOpenStatus = 0x0005; // IMC_GETOPENSTATUS
    HWND ime = ImmGetDefaultIMEWnd(field);
    DWORD_PTR open = 0;
    if (!ime || !SendMessageTimeoutW(ime, WM_IME_CONTROL, getOpenStatus, 0,
        SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 8, &open)) return {};
    return open != 0;
}
}
