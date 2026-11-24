# Chrome enrollment — behavior & flow

How `Activate` behaves, what it returns, and exactly when the UAC prompt appears.
For how to wire it into your app (main.cpp, CMake, the two routes) see
[embed/README.md](embed/README.md).

## What it does

`Activate(token)` makes sure the machine's Chrome cloud-management **enrollment
token** is set to `token`, and reports the outcome as a single integer. It reads
and (only when necessary) writes exactly one registry value:

```
HKLM\SOFTWARE\Policies\Google\Chrome
    CloudManagementEnrollmentToken   (REG_SZ)
```

Reading that value needs no admin rights; writing it does.

## Return codes

| code | meaning | wrote the registry? | UAC prompt? |
|:---:|---|:---:|:---:|
| **2** | **already configured** — the value already equals `token` (compared case-insensitively) | no | no |
| **1** | **configured now** — the value was missing or different; `token` was written and read back to confirm | yes | only if the app was not already elevated |
| **0** | **failed** — `token` is not a valid UUID, the prompt was declined, or the write/verify failed | no | only in the declined case |

## Decision flow

```
Activate(token)
  |
  +- normalize token  (trim spaces/quotes, strip one {..} pair)
  |     not a valid UUID?  ----------------------------------->  return 0
  |
  +- read CloudManagementEnrollmentToken        (no admin needed)
  |     already == token  (case-insensitive)?  --------------->  return 2   (no write, no prompt)
  |
  +- not configured with this token  -> a write is required:
        |
        +- already elevated?  --- yes --->  write --> verify --> return 1  (or 0 on failure)
        |
        +- no  --->  UAC consent prompt
                       |
                       +- declined  ------------------------->  return 0
                       |
                       +- accepted  --->  write (elevated) --> verify --> return 1  (or 0)
```

**The UAC prompt appears only on that last branch** — when the token is *not*
already configured *and* the calling app is *not* elevated. An already-configured
token short-circuits to `2` before any prompt; an already-elevated app writes
directly with no prompt.

## The entry point

`int enroll::Activate(const std::wstring& token)`, compiled into your app. When a
write is needed and the app isn't elevated, it re-launches **your own exe** (with
a hidden flag) and hands the token to the elevated instance over a private named
pipe — so the UAC dialog names your app and the token never touches a command
line. `enroll::ApplyElevated()` is the same operation but returns a descriptive
`Result` enum instead of the `2` / `1` / `0` code.

## "Configured" is not the same as "enrolled with Google"

`1` means the enrollment token was **written to the registry** — not that Google
has enrolled the machine. Actual enrollment happens later, when Chrome next
starts, reads policy, and contacts the admin server. So:

- After `1`, tell the user to **restart Chrome** to apply it.
- CBCM enrollment is **one-shot**: if the machine already holds a
  device-management (DM) token from a prior enrollment, Chrome ignores a newly
  written token and will not re-enroll — even though `Activate` returned `1`
  (the write itself succeeded). The embedded build exposes
  `enroll::IsMachineEnrolled()` if you want to detect that and say so in the UI.

## Notes

- **Case-insensitive match.** `{7305C68A-…}` and `7305c68a-…` are treated as the
  same token, so a token already configured in a different case returns `2`
  (no needless prompt or rewrite).
- **Invalid input never prompts.** A malformed token returns `0` before any
  registry access or consent dialog.
- **Success is verified, not assumed.** `1` is returned only after the value is
  read back and matches; the elevated writer's exit code is never trusted.
