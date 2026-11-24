/*
 * enroll.h -- CBCM enrollment, compiled directly into your application.
 *
 * There is no DLL and no rundll32: the executable that contains this code
 * elevates *itself* when it needs admin rights.
 *
 * Depends on keyrules.h (copy it alongside this file).
 *
 * Two ways to use it, see embed/README.md:
 *
 *   A. Call ApplyElevated() from an ordinary, non-elevated app. It re-launches
 *      your own .exe elevated, hands the token over through a private named
 *      pipe, and waits. The UAC prompt names YOUR program.
 *
 *   B. Mark the whole app requireAdministrator in its manifest. ApplyElevated()
 *      then notices it is already elevated and writes directly -- the
 *      self-elevation branch is never taken.
 *
 * Either way you call the same function. The manifest is an orthogonal choice.
 */
#ifndef ENROLL_H
#define ENROLL_H

#include <string>

namespace enroll {

enum class Result {
    Ok = 0,
    InvalidToken,   // not a UUID -- rejected before any prompt or write
    NotElevated,    // Apply() was called without admin rights
    Declined,       // user dismissed the UAC prompt
    LaunchFailed,   // could not start the elevated helper
    PipeFailed,     // could not create the handover pipe
    WriteFailed,    // the registry write itself failed
    VerifyFailed    // wrote, but reading it back did not match
};

/* Human-readable text for a Result. Never null. */
const wchar_t* ResultText(Result r);

/* ---- pure helpers (no OS calls, safe on any thread) ------------------- */

/* Trim whitespace/quotes, strip one pair of surrounding braces. */
std::wstring Normalize(const std::wstring& raw);

/* True if the normalized form is a UUID (8-4-4-4-12 hex). */
bool IsValid(const std::wstring& normalized);

/* ---- state queries ---------------------------------------------------- */

/* True if this process has a full admin token. */
bool IsElevated();

/* Current enrollment token, or empty if unset. Needs NO admin rights. */
std::wstring ReadToken();

/* True if Chrome has already enrolled this machine (a DM token exists).
 * Enrollment is one-shot: when this is true, Chrome ignores a newly written
 * token and will not re-enroll. Needs NO admin rights. */
bool IsMachineEnrolled();

/* ---- the operation ---------------------------------------------------- */

/* Write + verify. Requires THIS process to already be elevated;
 * returns NotElevated otherwise. */
Result Apply(const std::wstring& token);

/* Write + verify, elevating first if necessary.
 *
 * BLOCKS while the UAC prompt is on screen -- call it on a worker thread, not
 * your GUI thread. See README.md for the Qt pattern.
 */
Result ApplyElevated(const std::wstring& token);

/* Tri-state convenience wrapper for a UI that wants a single integer status
 * instead of the Result enum:
 *
 *   2  already configured -- the configured token already equals `token`;
 *                            nothing written, no prompt.
 *   1  configured now      -- token written to the registry and verified.
 *   0  failed              -- invalid token, declined prompt, or any failure.
 *
 * Compares against the currently configured token FIRST (a read needs no
 * admin), so a match returns 2 without raising a UAC prompt; only a missing or
 * different token triggers elevation. BLOCKS while the prompt is up (see
 * ApplyElevated) -- call off the GUI thread. */
int Activate(const std::wstring& token);

/* ---- elevated-helper plumbing ----------------------------------------- */

/*
 * Call this as the FIRST statement in main(), before constructing
 * QApplication or touching any GUI.
 *
 * When your exe was re-launched by ApplyElevated(), this does the privileged
 * write and returns a process exit code (>= 0) which main() must return
 * immediately -- no window should ever appear in that mode.
 *
 * In the normal case it returns -1, meaning "not helper mode, carry on".
 */
int RunHelperIfRequested();

} // namespace enroll

#endif /* ENROLL_H */
