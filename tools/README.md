# tools

Operator scripts for the enrollment lifecycle. Not part of the app build.

## unenroll.ps1

Removes this machine's **local** cloud-management enrollment and reports what
it found. Self-elevates for the HKLM writes.

```powershell
.\unenroll.ps1              # full local unenroll (prompts for admin)
.\unenroll.ps1 -DryRun      # show state, change nothing
.\unenroll.ps1 -StopChrome  # close Chrome first (if the cache dir is locked)
.\unenroll.ps1 -KeepToken   # remove dmtoken + cache, keep the input token
```

What it clears (same paths as Google's `Unenroll-from-CBCM.cmd`):

| item | location |
|---|---|
| input enrollment token | `HKLM\SOFTWARE\Policies\Google\Chrome\CloudManagementEnrollmentToken` |
| device token + Device ID | `HKLM\SOFTWARE\Google\Chrome\Enrollment` (whole key) |
| device token, 32-bit view | `HKLM\SOFTWARE\WOW6432Node\Google\Enrollment` (whole key) |
| cached cloud policies | `C:\Program Files (x86)\Google\Policies` |

After running: fully close Chrome, reopen, and confirm `chrome://management`
and `chrome://policy` show no cloud management.

### Local vs. server — important

This is **local only**. It cannot remove the browser from the Google Admin
console: deleting the local token sends Google no "unenroll" signal, so the
record stays under *Devices > Chrome > Managed browsers* until

- an admin deletes it there, or
- the CBCM Enterprise API removes it, or
- an auto-delete-inactive policy ages it out.

If the console record is **not** deleted and the same enrollment token is
applied again, the device re-enrolls.
