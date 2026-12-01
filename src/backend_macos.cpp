/*
 * backend_macos.cpp -- macOS backend: the enrollment token is a preference
 * named CloudManagementEnrollmentToken in the com.google.Chrome domain.
 * Compiles to nothing on other platforms.
 *
 * This writes the machine-wide preference domain (AnyUser / CurrentHost),
 * which lands in /Library/Preferences/com.google.Chrome.plist and needs root.
 *
 * NOTE ON THE SUPPORTED PATH: for a managed fleet the officially supported way
 * to deliver this token is an MDM *configuration profile* (which populates
 * /Library/Managed Preferences and takes precedence). This CFPreferences write
 * is the programmatic, MDM-free equivalent; verify it is honored by your Chrome
 * version, or push a profile instead. See docs/USAGE-macos.md.
 */
#if defined(__APPLE__)

#include "backend.h"

#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>

namespace che {
namespace {

CFStringRef kAppId = CFSTR("com.google.Chrome");
CFStringRef kKey   = CFSTR("CloudManagementEnrollmentToken");

std::string FromCFString(CFStringRef s)
{
    if (!s) return std::string();
    const CFIndex len = CFStringGetLength(s);
    const CFIndex max = CFStringGetMaximumSizeForEncoding(len, kCFStringEncodingUTF8) + 1;
    std::string out(static_cast<size_t>(max), '\0');
    if (CFStringGetCString(s, &out[0], max, kCFStringEncodingUTF8))
        out.resize(std::char_traits<char>::length(out.c_str()));
    else
        out.clear();
    return out;
}

} // namespace

std::string ReadConfiguredToken()
{
    CFPropertyListRef v = CFPreferencesCopyValue(
        kKey, kAppId, kCFPreferencesAnyUser, kCFPreferencesCurrentHost);
    std::string out;
    if (v) {
        if (CFGetTypeID(v) == CFStringGetTypeID())
            out = FromCFString(static_cast<CFStringRef>(v));
        CFRelease(v);
    }
    return out;
}

bool IsPrivileged()
{
    return ::geteuid() == 0;   /* writing /Library/Preferences requires root */
}

bool WriteToken(const std::string& token)
{
    CFStringRef value = CFStringCreateWithCString(
        kCFAllocatorDefault, token.c_str(), kCFStringEncodingUTF8);
    if (!value)
        return false;

    CFPreferencesSetValue(kKey, value, kAppId,
                          kCFPreferencesAnyUser, kCFPreferencesCurrentHost);
    const Boolean ok = CFPreferencesSynchronize(
        kAppId, kCFPreferencesAnyUser, kCFPreferencesCurrentHost);

    CFRelease(value);
    return ok == TRUE;
}

} // namespace che

#endif /* __APPLE__ */
