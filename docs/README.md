# che — cross-platform enrollment library

One source tree, one C ABI, three native shared libraries:

| OS | output | backend | token location |
|---|---|---|---|
| Windows | `che.dll` (+ `che.lib`) | [`backend_windows.cpp`](../src/backend_windows.cpp) | registry `HKLM\…\CloudManagementEnrollmentToken` |
| Linux | `libche.so` | [`backend_linux.cpp`](../src/backend_linux.cpp) | file `/etc/opt/chrome/policies/enrollment/…` |
| macOS | `libche.dylib` | [`backend_macos.cpp`](../src/backend_macos.cpp) | pref `com.google.Chrome` (CFPreferences / MDM profile) |

Public header: [`include/che.h`](../include/che.h). Core logic (OS-independent):
[`src/che.cpp`](../src/che.cpp). Per-OS usage:

- [Windows](USAGE-windows.md)
- [Linux](USAGE-linux.md)
- [macOS](USAGE-macos.md)

## API (all platforms)

```c
int Activate(const char* token);   // 2 = already set, 1 = set now, 0 = failed
int CheIsPrivileged(void);          // 1 if admin/root
int CheReadToken(char* out, int n); // 0 on success; current token
```

`Activate` compares case-insensitively and writes only when needed; it verifies
by reading back. The token is an ASCII UUID (`{}`, quotes, whitespace tolerated).

## Privilege model

The write is machine-wide, so the **host process must already be privileged**
(Administrator / root). A loaded library runs with its host's privileges and
cannot elevate itself — so, unlike the Windows compile-in variant in
[`embed/`](../embed/), there is no built-in UAC/sudo prompt. Query
`CheIsPrivileged()` and relaunch elevated from your host if needed.

## Build (any OS)

```sh
cmake -B build            # add -A x64 on Windows
cmake --build build
```

All three `backend_*.cpp` are compiled unconditionally; each guards its body
with `#ifdef`, so only the current OS's backend produces code. `build/` is
out-of-source and gitignored.
