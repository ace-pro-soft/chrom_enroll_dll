<#
    unenroll.ps1 -- remove this machine's cloud-management enrollment.

    Enrollment leaves two things in the registry:

      HKLM\SOFTWARE\Policies\Google\Chrome\CloudManagementEnrollmentToken
          the enrollment token that was fed in (input)
      HKLM\SOFTWARE\Google\Chrome\Enrollment\dmtoken
          the DM token handed back on success -- THIS is what marks the
          device as enrolled, and it is why re-running enrollment is a no-op.

    This script clears both (in the 64- and 32-bit registry views), deletes
    the cached cloud policies, and reports what it found. It needs admin
    rights for the HKLM writes and re-launches itself elevated if needed.

    Usage (from a normal PowerShell or by right-click > Run with PowerShell):
        .\unenroll.ps1              clear enrollment (prompts for admin)
        .\unenroll.ps1 -DryRun      show what is there, change nothing
        .\unenroll.ps1 -KeepToken   leave the input enrollment token in place,
                                    remove only the dmtoken + policy cache

    Re-enrolling afterwards is just running your app again with the token.
#>

[CmdletBinding()]
param(
    [switch]$DryRun,
    [switch]$KeepToken
)

$ErrorActionPreference = 'Stop'

# ---- self-elevate -------------------------------------------------------
$isAdmin = ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()
).IsInRole([Security.Principal.WindowsBuiltinRole]::Administrator)

if (-not $isAdmin -and -not $DryRun) {
    Write-Host "Not elevated -- requesting administrator rights..." -ForegroundColor Yellow
    $argList = @(
        '-NoProfile', '-ExecutionPolicy', 'Bypass',
        '-File', "`"$PSCommandPath`""
    )
    if ($KeepToken) { $argList += '-KeepToken' }
    try {
        Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList $argList
    } catch {
        Write-Host "Elevation was declined -- nothing was changed." -ForegroundColor Red
        exit 2
    }
    exit 0
}

# ---- targets ------------------------------------------------------------
# Both registry views: 64-bit Chrome writes the native view, 32-bit Chrome
# the WOW6432Node view. We clear whichever exists.
$policyKeys = @(
    'HKLM:\SOFTWARE\Policies\Google\Chrome',
    'HKLM:\SOFTWARE\WOW6432Node\Policies\Google\Chrome'
)
$enrollKeys = @(
    'HKLM:\SOFTWARE\Google\Chrome\Enrollment',
    'HKLM:\SOFTWARE\WOW6432Node\Google\Chrome\Enrollment'
)
$policyCacheDirs = @(
    "$env:ProgramData\Google\Chrome\Policy",
    "$env:ProgramData\Google\CloudManagement"
)

$tokenValue   = 'CloudManagementEnrollmentToken'
$dmTokenValue = 'dmtoken'

function Get-RegValue($key, $name) {
    try {
        return (Get-ItemProperty -Path $key -Name $name -ErrorAction Stop).$name
    } catch { return $null }
}

function Remove-RegValue($key, $name) {
    if ($null -eq (Get-RegValue $key $name)) { return $false }
    if ($DryRun) {
        Write-Host "  would remove $key\$name" -ForegroundColor DarkYellow
    } else {
        Remove-ItemProperty -Path $key -Name $name -Force
        Write-Host "  removed $key\$name" -ForegroundColor Green
    }
    return $true
}

# ---- report current state ----------------------------------------------
Write-Host ""
Write-Host "=== Current enrollment state ===" -ForegroundColor Cyan

$foundDm = $false
foreach ($k in $enrollKeys) {
    $dm = Get-RegValue $k $dmTokenValue
    if ($dm) {
        $foundDm = $true
        # dmtoken may be REG_SZ (string) or REG_BINARY (byte[]); show a
        # short, non-sensitive marker either way.
        if ($dm -is [System.Array]) {
            $masked = "(binary, $($dm.Length) bytes)"
        } elseif ("$dm".Length -gt 12) {
            $s = "$dm"; $masked = $s.Substring(0,6) + '...' + $s.Substring($s.Length-4)
        } else {
            $masked = '(set)'
        }
        Write-Host "  dmtoken          : $masked   [$k]"
    }
}
if (-not $foundDm) { Write-Host "  dmtoken          : (none) -- device is NOT enrolled" }

$foundTok = $false
foreach ($k in $policyKeys) {
    $t = Get-RegValue $k $tokenValue
    if ($t) {
        $foundTok = $true
        Write-Host "  enrollment token : $t   [$k]"
    }
}
if (-not $foundTok) { Write-Host "  enrollment token : (none)" }

# ---- act ----------------------------------------------------------------
Write-Host ""
if ($DryRun) {
    Write-Host "=== Dry run -- the following WOULD be removed ===" -ForegroundColor Cyan
} else {
    Write-Host "=== Removing ===" -ForegroundColor Cyan
}

$changed = $false

# 1. the DM token -- the thing that makes the device "enrolled"
foreach ($k in $enrollKeys) {
    if (Remove-RegValue $k $dmTokenValue)      { $changed = $true }
    # also drop a stored Device ID if present (companion to dmtoken)
    if (Remove-RegValue $k 'enrollment_token') { $changed = $true }
}

# 2. the input enrollment token (unless -KeepToken)
if (-not $KeepToken) {
    foreach ($k in $policyKeys) {
        if (Remove-RegValue $k $tokenValue) { $changed = $true }
    }
} else {
    Write-Host "  (keeping enrollment token -- -KeepToken)" -ForegroundColor DarkGray
}

# 3. cached cloud policies so Chrome does not re-apply them
foreach ($d in $policyCacheDirs) {
    if (Test-Path $d) {
        $changed = $true
        if ($DryRun) {
            Write-Host "  would delete cache $d" -ForegroundColor DarkYellow
        } else {
            Remove-Item -Path $d -Recurse -Force
            Write-Host "  deleted cache     $d" -ForegroundColor Green
        }
    }
}

# ---- done ---------------------------------------------------------------
Write-Host ""
if (-not $changed) {
    Write-Host "Nothing to remove -- this machine was not enrolled." -ForegroundColor Green
} elseif ($DryRun) {
    Write-Host "Dry run complete -- re-run without -DryRun to apply." -ForegroundColor Cyan
} else {
    Write-Host "Unenrolled. Fully close Chrome (check Task Manager for leftover" -ForegroundColor Green
    Write-Host "chrome.exe), then reopen it -- chrome://policy and"            -ForegroundColor Green
    Write-Host "chrome://management should no longer show cloud management."   -ForegroundColor Green
    Write-Host ""
    Write-Host "Note: this un-manages the device LOCALLY. The browser record"  -ForegroundColor DarkGray
    Write-Host "still exists in the Admin console until deleted there; if the" -ForegroundColor DarkGray
    Write-Host "same enrollment token is applied again it will re-enroll."     -ForegroundColor DarkGray
}

if (-not $DryRun -and $isAdmin) {
    # Only pause when we were launched into our own elevated window, so the
    # user can read the output before it closes.
    Write-Host ""
    Write-Host "Press Enter to close..."
    [void][System.Console]::ReadLine()
}
