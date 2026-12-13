# tests/vbox-retry-check.ps1 (1.5 stage 18a; Windows PowerShell 5.1, no VM)
#
# Checks scripts/vbox-acceptance.ps1's bounded showvminfo retry (stage 17,
# 4ff4a8a) without VirtualBox: the script's own VBox and Get-VMInfo
# functions are read from it (the parser, not a copy), and VBoxManage is
# replaced by a stand-in batch file that fails a given number of times with
# a given text on stderr, as VBoxManage does, then prints two lines of
# showvminfo --machinereadable. The VirtualBox text used is the form
# VBoxManage prints for a failed call ("VBoxManage.exe: error: Details: code
# VBOX_E_INVALID_OBJECT_STATE (0x80bb0007), component ..."), whose code name
# S17 step 4's stop message showed ("run stopped on an error: VBoxManage
# showvminfo ... VBOX_E_INVALID_OBJECT_STATE").
#
#   powershell -ExecutionPolicy Bypass -File tests\vbox-retry-check.ps1 [-Source <a copy of vbox-acceptance.ps1>]
#
# Prints one line per case and "VBOX_RETRY_CHECK: PASS" only when every case
# passes (exit 0), else "VBOX_RETRY_CHECK: FAIL" (exit 1). The retries' 3 s
# pauses are skipped (Start-Sleep is replaced inside this check only).
param([string]$Source = (Join-Path $PSScriptRoot "..\scripts\vbox-acceptance.ps1"))
$ErrorActionPreference = "Stop"

$ast = [System.Management.Automation.Language.Parser]::ParseFile((Resolve-Path $Source).Path, [ref]$null, [ref]$null)
$fns = $ast.FindAll({ param($n) $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
                      $n.Name -in @("VBox", "Get-VMInfo") }, $true)
if (@($fns).Count -ne 2) { Write-Host "VBOX_RETRY_CHECK: FAIL (VBox and Get-VMInfo not both found in $Source)"; exit 1 }
foreach ($f in $fns) { Invoke-Expression $f.Extent.Text }

function Start-Sleep { param([int]$Seconds) }          # the pauses skipped, here only
$script:notes = @()
function Note([string]$line) { $script:notes += $line }

$dir = Join-Path ([IO.Path]::GetTempPath()) ("vbox-retry-check-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $dir | Out-Null
$utf8 = New-Object System.Text.UTF8Encoding($false)
$fake = Join-Path $dir "VBoxManage.cmd"
[IO.File]::WriteAllText($fake, (@(
    '@echo off',
    'set /p N=<"%~dp0count.txt"',
    'set /a N=N+1',
    '>"%~dp0count.txt" echo %N%',
    'set /p F=<"%~dp0fails.txt"',
    'if %N% LEQ %F% goto fail',
    'echo name="MadireOS-Test"',
    'echo VMState="poweroff"',
    'exit /b 0',
    ':fail',
    'type "%~dp0msg.txt" 1>&2',
    'exit /b 1') -join "`r`n") + "`r`n", $utf8)
$script:vbox = $fake
$VM = "MadireOS-Test"

$state = 'VBoxManage.exe: error: Details: code VBOX_E_INVALID_OBJECT_STATE (0x80bb0007), component SessionMachine, interface IMachine, callee nsISupports'
$other = 'VBoxManage.exe: error: Details: code VBOX_E_OBJECT_NOT_FOUND (0x80bb0001), component VirtualBoxWrap, interface IVirtualBox, callee nsISupports'

function Test-Case([string]$name, [int]$fails, [string]$msg, [bool]$throws, [int]$calls, [int]$notes) {
    [IO.File]::WriteAllText((Join-Path $dir "count.txt"), "0`r`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $dir "fails.txt"), "$fails`r`n", $utf8)
    [IO.File]::WriteAllText((Join-Path $dir "msg.txt"), "VBoxManage.exe: error: The machine is not mutable or running (state is Stopping)`r`n$msg`r`n", $utf8)
    $script:notes = @()
    $threw = $false; $info = $null
    try { $info = Get-VMInfo } catch { $threw = $true }
    $n = [int](Get-Content -LiteralPath (Join-Path $dir "count.txt") | Select-Object -First 1)
    $ok = ($threw -eq $throws) -and ($n -eq $calls) -and (@($script:notes).Count -eq $notes)
    if (-not $throws) { $ok = $ok -and $info -ne $null -and $info["VMState"] -eq "poweroff" }
    Write-Host ("  {0}: {1} (calls {2}, retry notes {3}, {4})" -f $name, $(if ($ok) { "ok" } else { "WRONG" }), $n,
                @($script:notes).Count, $(if ($threw) { "stopped" } else { "read" }))
    return $ok
}

$all = $true
$all = (Test-Case "no failure: read at once" 0 $state $false 1 0) -and $all
$all = (Test-Case "VirtualBox's VBOX_E_INVALID_OBJECT_STATE once: tried again, read" 1 $state $false 2 1) -and $all
$all = (Test-Case "VBOX_E_INVALID_OBJECT_STATE twice: read at the third try" 2 $state $false 3 2) -and $all
$all = (Test-Case "VBOX_E_INVALID_OBJECT_STATE three times: stops" 3 $state $true 3 2) -and $all
$all = (Test-Case "another failure (VBOX_E_OBJECT_NOT_FOUND): stops at once" 1 $other $true 1 0) -and $all
Remove-Item -LiteralPath $dir -Recurse -Force
if ($all) { Write-Host "VBOX_RETRY_CHECK: PASS"; exit 0 }
Write-Host "VBOX_RETRY_CHECK: FAIL"; exit 1
