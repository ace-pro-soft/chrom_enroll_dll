/*
 * backend_linux.cpp -- Linux backend: the enrollment token is the content of
 * a plain text file in Chrome's enrollment policy directory. Compiles to
 * nothing on other platforms.
 *
 *   /etc/opt/chrome/policies/enrollment/CloudManagementEnrollmentToken
 *
 * (Chromium, not Chrome, uses /etc/chromium/... -- change kDir to target it.)
 */
#if defined(__linux__)

#include "backend.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdio>
#include <fstream>
#include <sstream>

namespace che {
namespace {

const char* const kDir  = "/etc/opt/chrome/policies/enrollment";
const char* const kFile = "/etc/opt/chrome/policies/enrollment/CloudManagementEnrollmentToken";

/* mkdir -p for the fixed path above. Best-effort; WriteToken reports the
 * real outcome by trying to open the file. */
void EnsureDir()
{
    const char* const parts[] = {
        "/etc/opt",
        "/etc/opt/chrome",
        "/etc/opt/chrome/policies",
        "/etc/opt/chrome/policies/enrollment",
    };
    for (const char* p : parts)
        mkdir(p, 0755);   /* ignore EEXIST */
}

std::string Trim(const std::string& s)
{
    const std::string ws = " \t\r\n";
    const std::string::size_type b = s.find_first_not_of(ws);
    const std::string::size_type e = s.find_last_not_of(ws);
    if (b == std::string::npos) return "";
    return s.substr(b, e - b + 1);
}

} // namespace

std::string ReadConfiguredToken()
{
    std::ifstream in(kFile, std::ios::binary);
    if (!in)
        return std::string();
    std::ostringstream ss;
    ss << in.rdbuf();
    return Trim(ss.str());
}

bool IsPrivileged()
{
    return ::geteuid() == 0;   /* writing under /etc requires root */
}

bool WriteToken(const std::string& token)
{
    EnsureDir();

    std::ofstream out(kFile, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out << token;             /* no trailing newline */
    out.flush();
    if (!out)
        return false;
    out.close();

    ::chmod(kFile, 0644);     /* world-readable policy file */
    return true;
}

} // namespace che

#endif /* __linux__ */
