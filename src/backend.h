/*
 * backend.h -- internal, per-OS operations the core (che.cpp) dispatches to.
 *
 * Exactly one backend_*.cpp compiles its body on a given OS (the others guard
 * themselves out with #ifdef), so the core never sees a platform detail.
 * Tokens are normalized ASCII strings (see keyrules.h).
 */
#ifndef CHE_BACKEND_H
#define CHE_BACKEND_H

#include <string>

namespace che {

/* The currently configured enrollment token, or "" if unset.
 * Reads only -- needs no privilege. */
std::string ReadConfiguredToken();

/* True if this process may write the machine-wide policy (admin / root). */
bool IsPrivileged();

/* Write and persist the token to the OS policy store. Requires privilege.
 * Returns false on any failure. */
bool WriteToken(const std::string& token);

} // namespace che

#endif /* CHE_BACKEND_H */
