/*
 * che.h -- public C ABI for the cloud-management enrollment library.
 *
 * One shared library per OS, same interface:
 *   Windows : che.dll   (+ che.lib import library)
 *   Linux   : libche.so
 *   macOS   : libche.dylib
 *
 * The token is an ASCII UUID string (8-4-4-4-12). Surrounding whitespace,
 * double quotes and one pair of {} are tolerated; comparison is
 * case-insensitive.
 *
 * The library writes a MACHINE-WIDE policy value, so the calling process must
 * already be privileged (Administrator on Windows, root on Linux/macOS).
 * Unlike the Windows "compile-in" variant in embed/, this library does NOT
 * self-elevate -- a loaded library runs with the privileges of its host
 * process and cannot raise them. Call CheIsPrivileged() first if you need to
 * relaunch your host elevated.
 */
#ifndef CHE_H
#define CHE_H

#if defined(_WIN32)
#  if defined(CHE_BUILD)
#    define CHE_API __declspec(dllexport)
#  else
#    define CHE_API __declspec(dllimport)
#  endif
#else
#  define CHE_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Make the machine-wide enrollment token equal to `token`.
 *
 *   2  already configured -- the configured token already equals `token`;
 *                            nothing written (needs no privilege).
 *   1  configured now      -- token written and read back to confirm.
 *   0  failed              -- invalid token, process not privileged, or the
 *                            write/verify failed.
 */
CHE_API int Activate(const char* token);

/* 1 if this process can write the machine-wide policy (admin/root), else 0. */
CHE_API int CheIsPrivileged(void);

/*
 * Copy the currently configured token into `out` (NUL-terminated).
 * Returns 0 on success, -1 on bad arguments, or the required buffer size
 * (including the NUL) when `out` is too small. Needs no privilege.
 */
CHE_API int CheReadToken(char* out, int out_size);

#ifdef __cplusplus
}
#endif

#endif /* CHE_H */
