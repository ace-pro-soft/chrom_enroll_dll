/*
 * backend_windows.cpp -- Windows backend: the enrollment token is a REG_SZ
 * value under HKLM. Compiles to nothing on other platforms.
 *
 *   HKLM\SOFTWARE\Policies\Google\Chrome\CloudManagementEnrollmentToken
 */
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "backend.h"

#include <windows.h>
#include <vector>

#if defined(_MSC_VER)
#pragma comment(lib, "advapi32.lib")
#endif

namespace che {
namespace {

const wchar_t* const kPolicyPath = L"SOFTWARE\\Policies\\Google\\Chrome";
const wchar_t* const kValueName  = L"CloudManagementEnrollmentToken";
const size_t         kMaxLen     = 4096;

std::wstring Widen(const std::string& s)
{
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(),
                                      static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                        &w[0], n);
    return w;
}

std::string Narrow(const wchar_t* s)
{
    if (!s || !*s) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0,
                                      nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out(static_cast<size_t>(n - 1), '\0');   /* drop the NUL */
    WideCharToMultiByte(CP_UTF8, 0, s, -1, &out[0], n, nullptr, nullptr);
    return out;
}

} // namespace

std::string ReadConfiguredToken()
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kPolicyPath, 0,
                      KEY_QUERY_VALUE | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
        return std::string();

    std::vector<wchar_t> buf(kMaxLen + 1, L'\0');
    DWORD cb   = static_cast<DWORD>(kMaxLen * sizeof(wchar_t));
    DWORD type = 0;
    const LONG rc = RegQueryValueExW(hKey, kValueName, nullptr, &type,
                                     reinterpret_cast<BYTE*>(buf.data()), &cb);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS || type != REG_SZ)
        return std::string();

    buf[cb / sizeof(wchar_t)] = L'\0';
    return Narrow(buf.data());
}

bool IsPrivileged()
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

bool WriteToken(const std::string& token)
{
    const std::wstring value = Widen(token);

    HKEY hKey = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, kPolicyPath, 0, nullptr,
                              REG_OPTION_NON_VOLATILE,
                              KEY_SET_VALUE | KEY_WOW64_64KEY,
                              nullptr, &hKey, nullptr);
    if (rc != ERROR_SUCCESS)
        return false;

    const DWORD cb = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(hKey, kValueName, 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(value.c_str()), cb);
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
}

} // namespace che

#endif /* _WIN32 */
