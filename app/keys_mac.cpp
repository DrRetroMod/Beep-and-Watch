// The Mac's keyboard: which of the three shapes it has, and the letters of the two keys SDL leaves out on European ones.
#include <Carbon/Carbon.h>
#include <cstdint>

namespace ui {
int mac_keyboard_shape(); // 0 ANSI, 1 ISO, 2 JIS
int mac_keyboard_shape() {
    switch (KBGetLayoutType(LMGetKbdType())) {
    case kKeyboardISO: return 1;
    case kKeyboardJIS: return 2;
    default: return 0;
    }
}

uint32_t mac_letter(bool below_esc, bool shift); // of an ISO keyboard: the key below esc, or the one beside the left shift; 0: unknown
uint32_t mac_letter(bool below_esc, bool shift) {
    TISInputSourceRef source = TISCopyCurrentKeyboardLayoutInputSource();
    if (!source) return 0;
    uint32_t r = 0;
    if (const auto data = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData))) {
        UInt32 dead = 0;
        UniChar s[8];
        UniCharCount n = 0;
        if (UCKeyTranslate(reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(data)), below_esc ? kVK_ISO_Section : kVK_ANSI_Grave, kUCKeyActionDisplay, shift ? shiftKey >> 8 : 0, LMGetKbdType(), kUCKeyTranslateNoDeadKeysMask, &dead, 8, &n, s) == noErr && n > 0) r = s[0];
    }
    CFRelease(source);
    return r;
}
} // namespace ui
