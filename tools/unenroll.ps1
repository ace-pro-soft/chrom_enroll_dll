<#
    unenroll.ps1 -- remove this machine's LOCAL cloud-management enrollment.

    IMPORTANT -- this is only half of a full unenrollment:

      * LOCAL (this script): deletes the tokens and cached policies on THIS
        machine, so Chrome stops reporting as cloud-managed here.
      * SERVER (admin only): the browser record stays in the Google Admin
        console (Devices > Chrome > Managed browsers) until an admin DELETES
        it there, or the CBCM API removes it, or an auto-delete-inactive
        policy ages it out. Deleting the local token sends NO "unenroll"
        signal to Google, so no local action can pull that row automatically.
        If the record is NOT deleted server-side and the same enrollment
        token is applied again, the device re-enrolls.

    Matches the paths in Google's own Unenroll-from-CBCM.cmd:
      HKLM\SOFTWARE\Policies\Google\Chrome\CloudManagementEnrollmentToken  (value)
      HKLM\SOFTWARE\Google\Chrome\Enrollment                               (whole key -- dmtoken, Device ID)
      HKLM\SOFTWARE\WOW6432Node\Google\Enrollment                          (whole key, 32-bit view)
      C:\Program Files (x86)\Google\Policies                               (cached cloud policies)

    Usage (from a normal PowerShell, or right-click > Run with PowerShell):
        .\unenroll.ps1              clear enrollment (prompts for admin)
        .\unenroll.ps1 -DryRun      show what is there, change nothing
        .\unenroll.ps1 -StopChrome  also close running Chrome first (needed so
                                    the cached-policy files aren't locked)
        .\unenroll.ps1 -KeepToken   remove dmtoken + cache, keep the input token
#>

[CmdletBinding()]
param(
    [switch]$DryRun,
    [switch]$KeepToken,
    [switch]$StopChrome
)

$ErrorActionPreference = 'Stop'

# ---- self-elevate -------------------------------------------------------
$isAdmin = ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()
).IsInRole([Security.Principal.WindowsBuiltinRole]::Administrator)

if (-not $isAdmin -and -not $DryRun) {
    Write-Host "Not elevated -- requesting administrator rights..." -ForegroundColor Yellow
    $argList = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"")
    if ($KeepToken)  { $argList += '-KeepToken' }
    if ($StopChrome) { $argList += '-StopChrome' }
    try {
        Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList $argList
    } catch {
        Write-Host "Elevation was declined -- nothing was changed." -ForegroundColor Red
        exit 2
    }
    exit 0
}

# ---- targets (match Google's Unenroll-from-CBCM.cmd) --------------------
# The policy-side enrollment token (the input). Policies is a reflected hive,
# so removing the native value clears the WOW6432Node view too; both listed
# for clarity and belt-and-braces.
$policyKeys = @(
    'HKLM:\SOFTWARE\Policies\Google\Chrome',
    'HKLM:\SOFTWARE\WOW6432Node\Policies\Google\Chrome'
)
$tokenValue = 'CloudManagementEnrollmentToken'

# The enrollment state -- deleted as WHOLE keys (dmtoken, Device ID, etc.).
# Note the 32-bit path is ...\Google\Enrollment, not ...\Google\Chrome\...
$enrollKeys = @(
    'HKLM:\SOFTWARE\Google\Chrome\Enrollment',
    'HKLM:\SOFTWARE\WOW6432Node\Google\Enrollment'
)
$dmTokenValue = 'dmtoken'

# Cached cloud policies that Google Update writes.
$policyCacheDirs = @(
    'C:\Program Files (x86)\Google\Policies',
    'C:\Program Files\Google\Policies'
)

function Get-RegValue($key, $name) {
    try { return (Get-ItemProperty -Path $key -Name $name -ErrorAction Stop).$name }
    catch { return $null }
}

function Remove-RegValue($key, $name) {
    if ($null -eq (Get-RegValue $key $name)) { return $false }
    if ($DryRun) { Write-Host "  would remove value $key\$name" -ForegroundColor DarkYellow }
    else { Remove-ItemProperty -Path $key -Name $name -Force
           Write-Host "  removed value  $key\$name" -ForegroundColor Green }
    return $true
}

function Remove-RegKey($key) {
    if (-not (Test-Path $key)) { return $false }
    if ($DryRun) { Write-Host "  would remove key   $key" -ForegroundColor DarkYellow }
    else { Remove-Item -Path $key -Recurse -Force
           Write-Host "  removed key    $key" -ForegroundColor Green }
    return $true
}

# ---- optionally stop Chrome (so cache files aren't locked) --------------
$chrome = Get-Process -Name chrome -ErrorAction SilentlyContinue
if ($chrome) {
    if ($StopChrome -and -not $DryRun) {
        Write-Host "Stopping Chrome ($($chrome.Count) process(es))..." -ForegroundColor Yellow
        Stop-Process -Name chrome -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 500
    } else {
        Write-Host "WARNING: Chrome is running. Cached-policy files may be locked." -ForegroundColor Yellow
        Write-Host "         Re-run with -StopChrome, or close Chrome first."       -ForegroundColor Yellow
    }
}

# ---- report current state ----------------------------------------------
Write-Host ""
Write-Host "=== Current enrollment state ===" -ForegroundColor Cyan

$foundDm = $false
foreach ($k in $enrollKeys) {
    $dm = Get-RegValue $k $dmTokenValue
    if ($dm) {
        $foundDm = $true
        $masked = if ($dm -is [System.Array]) { "(binary, $($dm.Length) bytes)" } else { '(set)' }
        Write-Host "  dmtoken          : $masked   [$k]"
    }
}
if (-not $foundDm) { Write-Host "  dmtoken          : (none) -- device is NOT enrolled" }

$foundTok = $false
foreach ($k in $policyKeys) {
    $t = Get-RegValue $k $tokenValue
    if ($t) { $foundTok = $true; Write-Host "  enrollment token : $t   [$k]" }
}
if (-not $foundTok) { Write-Host "  enrollment token : (none)" }

foreach ($d in $policyCacheDirs) {
    if (Test-Path $d) { Write-Host "  policy cache     : present   [$d]" }
}

# ---- act ----------------------------------------------------------------
Write-Host ""
Write-Host $(if ($DryRun) { "=== Dry run -- the following WOULD be removed ===" }
             else         { "=== Removing ===" }) -ForegroundColor Cyan

$changed = $false

# 1. input enrollment token (unless -KeepToken)
if (-not $KeepToken) {
    foreach ($k in $policyKeys) { if (Remove-RegValue $k $tokenValue) { $changed = $true } }
} else {
    Write-Host "  (keeping enrollment token -- -KeepToken)" -ForegroundColor DarkGray
}

# 2. enrollment state keys (dmtoken, Device ID, ...) -- whole keys
foreach ($k in $enrollKeys) { if (Remove-RegKey $k) { $changed = $true } }

# 3. cached cloud policies
foreach ($d in $policyCacheDirs) {
    if (Test-Path $d) {
        $changed = $true
        if ($DryRun) { Write-Host "  would delete cache $d" -ForegroundColor DarkYellow }
        else {
            try { Remove-Item -Path $d -Recurse -Force
                  Write-Host "  deleted cache  $d" -ForegroundColor Green }
            catch { Write-Host "  COULD NOT delete $d -- $($_.Exception.Message)" -ForegroundColor Red
                    Write-Host "  (close Chrome / Google Update and retry, or use -StopChrome)" -ForegroundColor Red }
        }
    }
}

# ---- done ---------------------------------------------------------------
Write-Host ""
if (-not $changed) {
    Write-Host "Nothing to remove -- this machine was not locally enrolled." -ForegroundColor Green
} elseif ($DryRun) {
    Write-Host "Dry run complete -- re-run without -DryRun to apply." -ForegroundColor Cyan
} else {
    Write-Host "Local cleanup done. Fully close Chrome (check Task Manager for" -ForegroundColor Green
    Write-Host "leftover chrome.exe), reopen, and verify chrome://management"   -ForegroundColor Green
    Write-Host "and chrome://policy show no cloud management."                  -ForegroundColor Green
    Write-Host ""
    Write-Host "SERVER SIDE (not done by this script): the browser still shows" -ForegroundColor Yellow
    Write-Host "in the Google Admin console until an admin deletes it there"    -ForegroundColor Yellow
    Write-Host "(Devices > Chrome > Managed browsers). No local action removes" -ForegroundColor Yellow
    Write-Host "that row. If it is not deleted and the same token is applied"   -ForegroundColor Yellow
    Write-Host "again, the device re-enrolls."                                  -ForegroundColor Yellow
}

if (-not $DryRun -and $isAdmin) {
    Write-Host ""
    Write-Host "Press Enter to close..."
    [void][System.Console]::ReadLine()
}
