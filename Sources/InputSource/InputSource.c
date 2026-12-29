#include "InputSource.h"
#include <Carbon/Carbon.h>

bool saltor_direct_layout(void) {
    TISInputSourceRef source = TISCopyCurrentKeyboardInputSource();
    if (!source) return false;
    CFTypeRef kind = TISGetInputSourceProperty(source, kTISPropertyInputSourceType);
    bool direct = kind && CFEqual(kind, kTISTypeKeyboardLayout);
    CFRelease(source);
    return direct;
}

bool saltor_secure_input(void) {
    return IsSecureEventInputEnabled();
}
