# Using the library on macOS

Produces **`libche.dylib`**. Public API in [`include/che.h`](../include/che.h).

## What it does

`Activate(token)` sets the preference `CloudManagementEnrollmentToken` in the
`com.google.Chrome` domain, machine-wide (AnyUser / CurrentHost), which lands in:

```
/Library/Preferences/com.google.Chrome.plist
```

Chrome enrolls on its next launch. Return codes:

| returns | meaning |
|:--:|---|
| **2** | the preference already equals this token (case-insensitive) — not rewritten |
| **1** | written and read back to confirm |
| **0** | invalid token, process not root, or the write/verify failed |

## ⚠️ Supported delivery method

For a **managed fleet**, the officially supported way to deliver this token is
an **MDM configuration profile** (Jamf / Intune / Kandji), which populates
`/Library/Managed Preferences/com.google.Chrome.plist` and takes precedence over
everything else. The profile payload is one key:

```xml
<key>CloudManagementEnrollmentToken</key>
<string>a1b2c3d4-5678-90ab-cdef-1234567890ab</string>
```

This library's `CFPreferences` write is the **programmatic, MDM-free**
equivalent for standalone machines. Confirm your Chrome version honors it
(`chrome://policy`), or push a profile instead.

## Privilege

Writing the machine-wide domain requires **root**. The library does **not**
self-elevate. Run the host with `sudo`, or check `CheIsPrivileged()` and
re-launch elevated yourself (a GUI app would use a privileged helper via
`SMJobBless`). Loading the `.dylib` needs no privilege — only the write does.

## Build

With CMake:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Or directly (CoreFoundation supplies the preferences API):

```sh
clang++ -dynamiclib -std=c++17 -O2 -DCHE_BUILD -Iinclude \
    src/che.cpp src/backend_macos.cpp \
    -framework CoreFoundation -o libche.dylib
```

### Distribution note

To hand the `.dylib` (or a tool that loads it) to other Macs without Gatekeeper
blocking it, **code-sign with a Developer ID and notarize**:

```sh
codesign --force --timestamp --options runtime \
         --sign "Developer ID Application: <you>" libche.dylib
# then notarize the containing .pkg/.app with notarytool
```

## Calling it

```c
#include <dlfcn.h>
#include "che.h"
void* h = dlopen("./libche.dylib", RTLD_NOW);
int (*Activate)(const char*) = dlsym(h, "Activate");
int r = Activate(token);                    // run the process as root to write
```

## Unenroll

With Chrome closed:

```sh
sudo defaults delete com.google.Chrome CloudManagementEnrollmentToken 2>/dev/null
sudo rm -f /Library/Managed\ Preferences/com.google.Chrome.plist   # if pushed via profile
sudo rm -rf /Library/Application\ Support/Google/CloudManagement    # device (DM) token cache
```

Local only — the browser stays in the Google Admin console until an admin
deletes it there.
