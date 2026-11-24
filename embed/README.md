# Embedding the enrollment code directly in your app

No DLL, no `rundll32`, no `.def` file. You compile three source files into your
own executable and call one function.

## How elevation works here

Writing the enrollment token needs admin rights, and on Windows elevation is
fixed when a process is created — you can't add it to a process that's already
running. So when the app isn't already elevated, `ApplyElevated()` re-launches
**your own exe** (with a hidden flag) and hands the token to that elevated
instance over a **private named pipe**. Two things fall out of that:

- The UAC prompt names **your program** (and its publisher, once signed), not a
  generic Windows host process.
- The token travels over the pipe, so it never appears in the UAC dialog, in
  Task Manager, in Security event 4688, or in EDR telemetry — unlike a token
  passed on a command line.

## Files to copy into your project

```
enroll.h          the interface
enroll.cpp        the implementation
keyrules.h        from the repo ROOT (one directory up) — token validation
app.manifest      only for Route B, see below
```

`keyrules.h` holds the token-format rules; `keytest.cpp` unit-tests them, so the
validation your app runs is covered.

## Two routes — same code, one manifest decision

You always call `enroll::ApplyElevated()`. Whether a separate elevated helper is
spawned depends only on whether your app is already elevated:

**Route A — normal app, prompt only when enrolling (recommended).**
Don't ship the manifest. Your GUI runs unprivileged; the UAC prompt appears when
the user clicks Enroll. `ApplyElevated()` re-launches your exe with a hidden
flag, passes the token over a pipe, waits, and verifies.

**Route B — whole app runs as administrator.**
Ship `app.manifest`. One prompt at launch, naming your app. `IsElevated()` is
then always true, so `ApplyElevated()` writes directly and the pipe/helper code
never runs. Simplest to reason about, but the whole GUI runs as admin, and
**Qt Creator cannot launch a `requireAdministrator` exe unless Qt Creator is
itself running as administrator** — which then hides the unelevated code path
from all your testing. Prefer Route A unless the app does nothing but enroll.

## Wiring it up

### 1. `main.cpp` — handle helper mode first

`RunHelperIfRequested()` must be the first thing in `main()`, before
`QApplication` exists. In helper mode the process must do the write and exit
without ever creating a window.

```cpp
#include "enroll.h"
#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    // Were we re-launched elevated to do the registry write? Do it and exit.
    const int helperExit = enroll::RunHelperIfRequested();
    if (helperExit >= 0)
        return helperExit;          // >= 0 means helper mode; -1 means carry on

    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}
```

### 2. Call site — still off the GUI thread

`ApplyElevated()` blocks while the UAC prompt is up, so Route A must not call
it on the GUI thread. (Under Route B it returns immediately, but keeping the
worker costs nothing and leaves the code correct either way.)

```cpp
#include <QtConcurrent/QtConcurrentRun>

void MainWindow::onEnrollClicked()
{
    const QString token = ui->tokenEdit->text();

    ui->enrollButton->setEnabled(false);
    ui->statusLabel->setText("Working...");

    m_watcher->setFuture(QtConcurrent::run([token] {
        return enroll::ApplyElevated(token.toStdWString());
    }));
}

void MainWindow::onEnrollFinished()
{
    ui->enrollButton->setEnabled(true);

    const enroll::Result r = m_watcher->result();
    QString msg = QString::fromWCharArray(enroll::ResultText(r));

    if (r == enroll::Result::Ok && enroll::IsMachineEnrolled())
        msg += "\nNote: this machine was already enrolled, so Chrome will not "
               "re-enroll with the new token.";

    ui->statusLabel->setText(msg);
}
```

`m_watcher` is a `QFutureWatcher<enroll::Result>`.

### Simpler alternative: `enroll::Activate()`

If you'd rather not switch over the `Result` enum, call `enroll::Activate()`,
which folds everything into a single tri-state int:

```cpp
// 2 = already configured (the configured token already equals this one; nothing written, no prompt)
// 1 = configured now (token written to the registry and verified)
// 0 = failed (invalid token, declined prompt, or write/verify failure)
int r = enroll::Activate(token.toStdWString());
```

It compares against the currently configured token **first**, so a match
returns `2` without raising a UAC prompt; only a missing or different token
triggers elevation. Like `ApplyElevated()`, it blocks while the prompt is up —
call it on a worker thread. Use `ApplyElevated()` + `ResultText()` when you want
to tell the user *why* something failed; use `Activate()` when a single status
code is enough.

### 3. CMake

```cmake
find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
qt_standard_project_setup()

qt_add_executable(ChromeEnroll
    main.cpp
    mainwindow.cpp mainwindow.h mainwindow.ui
    enroll.cpp enroll.h
    keyrules.h
)

target_link_libraries(ChromeEnroll PRIVATE Qt6::Widgets Qt6::Concurrent)

# MinGW needs these named explicitly; MSVC picks them up from #pragma comment.
if(MINGW)
    target_link_libraries(ChromeEnroll PRIVATE advapi32 shell32)
endif()

set_target_properties(ChromeEnroll PROPERTIES WIN32_EXECUTABLE ON)

# ---- Route B only: embed the requireAdministrator manifest ----------------
# MSVC: let the linker do it.
if(MSVC)
    target_link_options(ChromeEnroll PRIVATE
        "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()
# MinGW: embed it as a Win32 resource instead.
if(MINGW)
    target_sources(ChromeEnroll PRIVATE app.rc)
endif()
```

For the MinGW manifest route, `app.rc` is one line:

```rc
1 24 "app.manifest"
```

(`1` = `CREATEPROCESS_MANIFEST_RESOURCE_ID`, `24` = `RT_MANIFEST`.)

Skip both manifest blocks entirely for Route A.

## Behaviour notes

- **An invalid token never prompts.** `ApplyElevated()` validates first and
  returns `InvalidToken` immediately.
- **Success is verified, not assumed.** The helper's exit code is ignored; the
  parent re-reads the registry value and compares. A `Result::Ok` means the
  value is genuinely in place.
- **`IsMachineEnrolled()` is the honest status check.** Writing the token is not
  the same as the machine being enrolled — CBCM enrollment is one-shot, and a
  machine that already holds a DM token ignores a newly written token. Use this
  to avoid telling the user "Enrolled" when nothing will actually happen.
- **The pipe is short-lived and ACL'd** to SYSTEM, Administrators and the
  creating user, and rejects remote clients. Note the token is readable from
  `HKLM\SOFTWARE\Policies\Google\Chrome` by any authenticated user anyway (by
  design — Chrome runs as the user and has to read it), so the pipe isn't
  protecting a tightly held secret. What it does buy you is keeping the token
  out of the UAC dialog, process command lines, event 4688 and EDR telemetry,
  which are shipped off-box and retained.
