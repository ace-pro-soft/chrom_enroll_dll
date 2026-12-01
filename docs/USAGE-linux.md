# Using the library on Linux

Produces **`libche.so`**. Public API in [`include/che.h`](../include/che.h).

## What it does

`Activate(token)` makes the machine-wide enrollment token equal `token` by
writing a plain-text policy file whose **contents are the token**:

```
/etc/opt/chrome/policies/enrollment/CloudManagementEnrollmentToken
```

(Chromium instead of Chrome uses `/etc/chromium/...`; change `kDir` in
`src/backend_linux.cpp`.) Chrome enrolls on its next launch. Return codes:

| returns | meaning |
|:--:|---|
| **2** | the file already contains this token (case-insensitive) — not rewritten |
| **1** | written and read back to confirm |
| **0** | invalid token, process not root, or the write/verify failed |

## Privilege

Writing under `/etc` requires **root**. The library does **not** self-elevate.
Run the host under `sudo`, or check `CheIsPrivileged()` (it returns whether
`geteuid()==0`) and re-exec via `sudo`/`pkexec` yourself. Loading the `.so`
needs no privilege — only the write does.

## Build

With CMake:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Or directly:

```sh
g++ -shared -fPIC -std=c++17 -O2 -DCHE_BUILD -Iinclude \
    src/che.cpp src/backend_linux.cpp -o libche.so
```

No external dependencies beyond libc/libstdc++.

## Calling it

Link-time:

```sh
gcc main.c -Iinclude -L. -lche -o app      # needs libche.so on the load path
sudo ./app
```

Run-time (`dlopen`):

```c
#include <dlfcn.h>
#include "che.h"
void* h = dlopen("./libche.so", RTLD_NOW);
int (*Activate)(const char*) = dlsym(h, "Activate");
int r = Activate(token);                    // run the process as root to write
```

## Unenroll

Remove the token file and the device token, with Chrome closed:

```sh
sudo rm -f /etc/opt/chrome/policies/enrollment/CloudManagementEnrollmentToken
# device (DM) token cache written by Chrome:
sudo rm -rf /etc/opt/chrome/policies/managed/* 2>/dev/null   # if you also pushed managed policies
```

As on every OS, this is **local only** — the browser stays in the Google Admin
console until an admin deletes it there.
