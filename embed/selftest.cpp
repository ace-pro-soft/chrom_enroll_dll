/*
 * selftest.cpp -- standalone smoke test for the embedded code (no DLL).
 *
 * Build from the repo root (MSVC developer prompt):
 *   cl /nologo /EHsc /MT /std:c++17 /DUNICODE /D_UNICODE /I. /Iembed ^
 *      embed\selftest.cpp embed\enroll.cpp /Fe:build\selftest.exe /Fo:build\
 *
 * Run:
 *   selftest.exe                  prints status only -- never writes
 *   selftest.exe <uuid-token>     also calls Activate(<token>)
 *
 * Exit code: 0 on status-only or an Activate result of 1/2; 1 if Activate
 * returned 0 (failed).
 */
#include "enroll.h"
#include <cstdio>
#include <string>

static const char* activateText(int r)
{
    return r == 2 ? "already set to this token"
         : r == 1 ? "set now (written + verified)"
         : "failed";
}

int wmain(int argc, wchar_t** argv)
{
    // If this process was re-launched elevated to perform the write, do it and
    // exit -- exactly what main() in a real app must do before anything else.
    const int helper = enroll::RunHelperIfRequested();
    if (helper >= 0)
        return helper;

    const std::wstring cur = enroll::ReadToken();
    wprintf(L"elevated        : %s\n", enroll::IsElevated()       ? L"yes" : L"no");
    wprintf(L"configured token: %s\n", cur.empty() ? L"(none)" : cur.c_str());
    wprintf(L"machine enrolled: %s\n", enroll::IsMachineEnrolled() ? L"yes" : L"no");

    if (argc < 2) {
        wprintf(L"\n(pass a token as an argument to exercise Activate)\n");
        return 0;
    }

    const int r = enroll::Activate(argv[1]);
    wprintf(L"\nActivate -> %d (%hs)\n", r, activateText(r));
    return (r == 0) ? 1 : 0;
}
