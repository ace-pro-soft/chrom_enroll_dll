/*
 * enroll.cpp -- implementation. See enroll.h.
 *
 * Design notes:
 *
 *   - GetModuleFileNameW(nullptr, ...) resolves this EXE, which re-launches
 *     itself with a hidden flag to run the write under elevation -- there is no
 *     separate helper binary.
 *   - The token travels through a private named pipe, NOT on the command line,
 *     so it never appears in the UAC dialog's "Program location" field, in
 *     Task Manager, in Security event 4688, or in EDR telemetry.
 */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "enroll.h"
#include "keyrules.h"

#include <windows.h>
#include <shellapi.h>
#include <sddl.h>
#include <vector>
#include <cwchar>

#if defined(_MSC_VER)
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#ifndef PIPE_REJECT_REMOTE_CLIENTS
#define PIPE_REJECT_REMOTE_CLIENTS 0x00000008
#endif

namespace enroll {
namespace {

const wchar_t* const kPolicyPath = L"SOFTWARE\\Policies\\Google\\Chrome";
const wchar_t* const kValueName  = L"CloudManagementEnrollmentToken";
const wchar_t* const kEnrollPath = L"SOFTWARE\\Google\\Chrome\\Enrollment";
const wchar_t* const kDmTokenVal = L"dmtoken";

/* Hidden flag that puts this exe into elevated-helper mode. Not a secret;
 * it only names the pipe to read the token from. */
const wchar_t* const kHelperFlag = L"--che-apply-token";

const size_t kMaxLen = 4096;

/* Only SYSTEM, Administrators and the creating user may touch the pipe.
 * P = protected, so nothing is inherited in. */
const wchar_t* const kPipeSddl = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;CO)";

/* Requires elevation. */
bool WriteValueRaw(const std::wstring& value)
{
    HKEY hKey = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, kPolicyPath, 0, nullptr,
                              REG_OPTION_NON_VOLATILE,
                              KEY_SET_VALUE | KEY_WOW64_64KEY,
                              nullptr, &hKey, nullptr);
    if (rc != ERROR_SUCCESS) {
        SetLastError(static_cast<DWORD>(rc));
        return false;
    }

    const DWORD cb = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(hKey, kValueName, 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(value.c_str()), cb);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS) {
        SetLastError(static_cast<DWORD>(rc));
        return false;
    }
    return true;
}

std::wstring SelfPath()
{
    /* nullptr = this executable. The DLL build needed GetModuleHandleExW with
     * GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS to find itself; an exe does not. */
    wchar_t buf[MAX_PATH] = {0};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return std::wstring();
    return std::wstring(buf);
}

std::wstring MakePipeName()
{
    /* swprintf, not wsprintfW: the latter lives in user32.dll and would add a
     * dependency this file otherwise does not need. */
    wchar_t buf[64] = {0};
    swprintf(buf, 64, L"\\\\.\\pipe\\che-%lu-%lu",
             static_cast<unsigned long>(GetCurrentProcessId()),
             static_cast<unsigned long>(GetTickCount()));
    return std::wstring(buf);
}

} // namespace

const wchar_t* ResultText(Result r)
{
    switch (r) {
    case Result::Ok:           return L"Enrollment token written and verified.";
    case Result::InvalidToken: return L"Not a valid enrollment token "
                                      L"(expected a UUID like "
                                      L"a1b2c3d4-5678-90ab-cdef-1234567890ab).";
    case Result::NotElevated:  return L"Administrator rights are required.";
    case Result::Declined:     return L"The administrator prompt was declined.";
    case Result::LaunchFailed: return L"Could not start the elevated helper.";
    case Result::PipeFailed:   return L"Could not create the internal handover pipe.";
    case Result::WriteFailed:  return L"The registry write failed.";
    case Result::VerifyFailed: return L"The value was written but could not be "
                                      L"read back correctly.";
    }
    return L"Unknown result.";
}

std::wstring Normalize(const std::wstring& raw)
{
    return NormalizeKey(raw.c_str());
}

bool IsValid(const std::wstring& normalized)
{
    return IsValidKey(normalized);
}

bool IsElevated()
{
    BOOL   elevated = FALSE;
    HANDLE hToken   = nullptr;

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        TOKEN_ELEVATION te;
        DWORD cb = sizeof(te);
        if (GetTokenInformation(hToken, TokenElevation, &te, sizeof(te), &cb))
            elevated = te.TokenIsElevated;
        CloseHandle(hToken);
    }
    return elevated != FALSE;
}

std::wstring ReadToken()
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kPolicyPath, 0,
                      KEY_QUERY_VALUE | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
        return std::wstring();

    std::vector<wchar_t> buf(kMaxLen + 1, L'\0');
    DWORD cb   = static_cast<DWORD>(kMaxLen * sizeof(wchar_t));
    DWORD type = 0;
    const LONG rc = RegQueryValueExW(hKey, kValueName, nullptr, &type,
                                     reinterpret_cast<BYTE*>(buf.data()), &cb);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS || type != REG_SZ)
        return std::wstring();

    buf[cb / sizeof(wchar_t)] = L'\0';   /* guarantee termination */
    return std::wstring(buf.data());
}

bool IsMachineEnrolled()
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kEnrollPath, 0,
                      KEY_QUERY_VALUE | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
        return false;

    DWORD cb   = 0;
    DWORD type = 0;
    const LONG rc = RegQueryValueExW(hKey, kDmTokenVal, nullptr, &type, nullptr, &cb);
    RegCloseKey(hKey);

    return rc == ERROR_SUCCESS && cb > 0;
}

Result Apply(const std::wstring& raw)
{
    const std::wstring token = NormalizeKey(raw.c_str());
    if (!IsValidKey(token))
        return Result::InvalidToken;

    if (!IsElevated())
        return Result::NotElevated;

    if (!WriteValueRaw(token))
        return Result::WriteFailed;

    /* Read it back rather than trusting the write. */
    return ReadToken() == token ? Result::Ok : Result::VerifyFailed;
}

Result ApplyElevated(const std::wstring& raw)
{
    const std::wstring token = NormalizeKey(raw.c_str());
    if (!IsValidKey(token))
        return Result::InvalidToken;    /* never prompt for a bad token */

    if (IsElevated())
        return Apply(token);            /* route B: manifest already elevated us */

    const std::wstring exe = SelfPath();
    if (exe.empty())
        return Result::LaunchFailed;

    /* --- private pipe to hand the token over out-of-band ---------------- */
    PSECURITY_DESCRIPTOR psd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            kPipeSddl, SDDL_REVISION_1, &psd, nullptr))
        return Result::PipeFailed;

    SECURITY_ATTRIBUTES sa = {0};
    sa.nLength              = sizeof(sa);
    sa.lpSecurityDescriptor = psd;
    sa.bInheritHandle       = FALSE;

    const std::wstring pipeName = MakePipeName();

    HANDLE pipe = CreateNamedPipeW(
        pipeName.c_str(),
        PIPE_ACCESS_OUTBOUND,
        PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
        1,                      /* one instance  */
        kMaxLen * sizeof(wchar_t),
        kMaxLen * sizeof(wchar_t),
        10000,                  /* default timeout, ms */
        &sa);

    LocalFree(psd);

    if (pipe == INVALID_HANDLE_VALUE)
        return Result::PipeFailed;

    /* --- launch ourselves elevated; THIS raises the UAC prompt ---------- */
    const std::wstring params = std::wstring(kHelperFlag) + L" " + pipeName;

    SHELLEXECUTEINFOW sei = {0};
    sei.cbSize       = sizeof(sei);
    sei.fMask        = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sei.lpVerb       = L"runas";
    sei.lpFile       = exe.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow        = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        const DWORD err = GetLastError();
        CloseHandle(pipe);
        return err == ERROR_CANCELLED ? Result::Declined : Result::LaunchFailed;
    }

    /* --- hand the token to the elevated instance ----------------------- */
    if (ConnectNamedPipe(pipe, nullptr) ||
        GetLastError() == ERROR_PIPE_CONNECTED)
    {
        DWORD written = 0;
        const DWORD cb = static_cast<DWORD>(token.size() * sizeof(wchar_t));
        WriteFile(pipe, token.c_str(), cb, &written, nullptr);
        FlushFileBuffers(pipe);
    }
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);

    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        CloseHandle(sei.hProcess);
    }

    /* Confirm by reading the value back ourselves. The helper's exit code is
     * deliberately not trusted. */
    return ReadToken() == token ? Result::Ok : Result::VerifyFailed;
}

int Activate(const std::wstring& token)
{
    const std::wstring key = NormalizeKey(token.c_str());
    if (!IsValidKey(key))
        return 0;                       /* invalid -> failed, never prompt */

    /* Already configured with this token (compared case-insensitively -- a UUID
     * that differs only in case is the same token)? Reading the current value
     * needs no elevation, so this never raises a prompt. */
    const std::wstring cur = ReadToken();
    if (CompareStringOrdinal(cur.c_str(), -1, key.c_str(), -1, TRUE) == CSTR_EQUAL)
        return 2;

    /* Not configured (unset or a different token) -> write it (elevating if
     * necessary) and verify. */
    return ApplyElevated(key) == Result::Ok ? 1 : 0;
}

int RunHelperIfRequested()
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return -1;

    int exitCode = -1;      /* -1 => not helper mode */

    if (argc >= 3 && wcscmp(argv[1], kHelperFlag) == 0) {
        exitCode = 2;       /* assume failure until proven otherwise */

        HANDLE pipe = CreateFileW(argv[2], GENERIC_READ, 0, nullptr,
                                  OPEN_EXISTING, 0, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            std::vector<wchar_t> buf(kMaxLen + 1, L'\0');
            DWORD read = 0;
            if (ReadFile(pipe, buf.data(),
                         static_cast<DWORD>(kMaxLen * sizeof(wchar_t)),
                         &read, nullptr) && read > 0)
            {
                buf[read / sizeof(wchar_t)] = L'\0';
                const std::wstring token = NormalizeKey(buf.data());
                if (IsValidKey(token))
                    exitCode = WriteValueRaw(token) ? 0 : 1;
            }
            CloseHandle(pipe);
        }
    }

    LocalFree(argv);
    return exitCode;
}

} // namespace enroll
