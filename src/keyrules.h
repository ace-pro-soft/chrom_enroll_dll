/*
 * keyrules.h -- normalization and validity rules for the token (ASCII/char).
 *
 * Pure (no OS calls), so it is shared by the core and every backend. Tokens
 * are UUIDs, which are ASCII, so a byte string is correct on every platform.
 * To accept a different token format, change IsValidKey(); nothing else moves.
 */
#ifndef CHE_KEYRULES_H
#define CHE_KEYRULES_H

#include <string>
#include <cctype>

namespace che {

/* Trim surrounding whitespace and double quotes. */
inline std::string TrimKey(const char* s)
{
    std::string t(s ? s : "");
    const char* ws = " \t\r\n\"";
    const std::string::size_type b = t.find_first_not_of(ws);
    const std::string::size_type e = t.find_last_not_of(ws);
    if (b == std::string::npos) return "";
    return t.substr(b, e - b + 1);
}

/* Normalize: trim whitespace/quotes, then strip one pair of surrounding braces. */
inline std::string NormalizeKey(const char* s)
{
    std::string t = TrimKey(s);
    if (t.size() >= 2 && t.front() == '{' && t.back() == '}')
        t = t.substr(1, t.size() - 2);
    return t;
}

/* Valid key = a UUID in 8-4-4-4-12 form (hex, hyphens in place,
 * case-insensitive). Rejects empty, truncated, or malformed input. */
inline bool IsValidKey(const std::string& s)
{
    if (s.size() != 36)
        return false;
    for (std::string::size_type i = 0; i < 36; ++i) {
        const char c = s[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return false;
        } else {
            const bool hex = (c >= '0' && c <= '9') ||
                             (c >= 'a' && c <= 'f') ||
                             (c >= 'A' && c <= 'F');
            if (!hex) return false;
        }
    }
    return true;
}

/* Case-insensitive ASCII equality. */
inline bool IEquals(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (std::string::size_type i = 0; i < a.size(); ++i) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[i]);
        if (std::tolower(ca) != std::tolower(cb))
            return false;
    }
    return true;
}

} // namespace che

#endif /* CHE_KEYRULES_H */
