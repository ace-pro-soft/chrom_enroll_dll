# Using the library on Windows

Produces **`che.dll`** (+ `che.lib` import library). Public API in
[`include/che.h`](../include/che.h).

## What it does

`Activate(token)` makes the machine-wide enrollment token equal `token` by
writing the registry value

```
HKLM\SOFTWARE\Policies\Google\Chrome\CloudManagementEnrollmentToken   (REG_SZ)
```

Chrome performs the actual enrollment on its next launch. Return codes:

| returns | meaning |
|:--:|---|
| **2** | already set to this token (case-insensitive) — nothing written |
| **1** | written and read back to confirm |
| **0** | invalid token, process not elevated, or the write/verify failed |

## Privilege

Writing `HKLM` requires **Administrator**. This library does **not** self-elevate
(a loaded DLL runs with its host's privileges). Call `CheIsPrivileged()`; if it
returns 0, relaunch your host elevated (e.g. `ShellExecuteExW` with `runas`), or
mark the app `requireAdministrator` in its manifest.

> If you want the built-in UAC-prompt + self-elevation behavior, use the
> compile-into-your-exe variant in [`embed/`](../embed/) instead of this DLL.

## Build

With CMake + MSVC:

```bat
cmake -B build -A x64
cmake --build build --config Release
```

Or directly with the MSVC toolchain (static CRT → no VC++ redistributable):

```bat
cl /nologo /LD /MT /EHsc /std:c++17 /DCHE_BUILD /Iinclude ^
   src\che.cpp src\backend_windows.cpp ^
   /Fe:build\che.dll /Fobuild\
```

Dependencies: `ADVAPI32.dll`, `KERNEL32.dll` only.

## Calling it

Link-time (against `che.lib`):

```c
#include "che.h"
int r = Activate("a1b2c3d4-5678-90ab-cdef-1234567890ab");
```

Run-time (`LoadLibrary`):

```c
HMODULE h = LoadLibraryW(L"che.dll");
int (*Activate)(const char*) = (int(*)(const char*))GetProcAddress(h, "Activate");
int r = Activate(token);
```

## Unenroll

See [`tools/unenroll.ps1`](../tools/unenroll.ps1) and
[`tools/README.md`](../tools/README.md).
