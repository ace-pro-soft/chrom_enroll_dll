/*
 * che.cpp -- OS-independent core. See include/che.h for the contract.
 *
 * Decides what to do from the normalized token and the current state, then
 * dispatches the actual read/write to the per-OS backend (backend.h).
 */
#include "che.h"
#include "keyrules.h"
#include "backend.h"

#include <string>

extern "C" CHE_API int Activate(const char* token)
{
    const std::string key = che::NormalizeKey(token);
    if (!che::IsValidKey(key))
        return 0;                       /* invalid -> failed, never writes */

    /* Already configured with this token? Case-insensitive; a read needs no
     * privilege, so a match returns 2 without requiring elevation. */
    if (che::IEquals(che::ReadConfiguredToken(), key))
        return 2;

    /* A write is required. A loaded library cannot elevate itself, so the host
     * process must already be privileged. */
    if (!che::IsPrivileged())
        return 0;

    if (!che::WriteToken(key))
        return 0;

    /* Verify by reading back rather than trusting the write. */
    return che::IEquals(che::ReadConfiguredToken(), key) ? 1 : 0;
}

extern "C" CHE_API int CheIsPrivileged(void)
{
    return che::IsPrivileged() ? 1 : 0;
}

extern "C" CHE_API int CheReadToken(char* out, int out_size)
{
    if (!out || out_size <= 0)
        return -1;

    const std::string t = che::ReadConfiguredToken();
    const int needed = static_cast<int>(t.size()) + 1;   /* incl. NUL */
    if (needed > out_size)
        return needed;                  /* caller should retry with this size */

    for (std::string::size_type i = 0; i < t.size(); ++i)
        out[i] = t[i];
    out[t.size()] = '\0';
    return 0;
}
