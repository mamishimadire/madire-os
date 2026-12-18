# The owner's look at a tested ISO in MadireOS-View (1.6a R1, plan item I2;
# the owner's decision Q10, 18 Dec 2026). Never evidence: it records what
# the owner saw, item by item, at 100 % (VirtualBox shows the 1024x768 mode
# the kernel asks for; 125 % comes from the TESTED report's screenshots).
#
# Run by hand on the owner's work laptop, from plain PowerShell in the
# repository's folder, VS Code closed:
#
#   powershell -ExecutionPolicy Bypass -File scripts\view-check.ps1 `
#       -Iso <the ISO> -IsoSha256 <its SHA-256>
#
# What it does, and nothing else:
#   - no network and no download; it asks for no credential and closes no
#     application;
#   - the only VM it touches is MadireOS-View (the name is fixed here, not a
#     parameter): never MadireOS-Test, never the Kali VM; it refuses if any
#     VM is running, so two VMs never run at once;
#   - it refuses unless the host's available memory is at or above
#     -MinFreeMB in three samples 5 s apart (AGENTS.md section 6), unless
#     the ISO has the SHA-256 given, and unless MadireOS-View is powered off;
#   - VBoxManage only reads (--version, list runningvms, showvminfo) except
#     for three commands: storageattach of the ISO to MadireOS-View's optical
#     drive (SATA port 0, the standing rule for the view VM), startvm (a
#     window), and controlvm poweroff only if the owner answers y after
#     Madire's own Shut down has not powered the VM off within 120 s (the
#     owner's decision on R1's fresh-eyes review: View's disk is written in
#     Disk mode, so the VM ends by Madire's Shut down, its save first; after
#     an error or Ctrl+C the script leaves the VM running and says so);
#   - it never changes a setting, never deletes or writes a disk, and never
#     touches %USERPROFILE%\madire-vm-disks: the script never opens View's
#     own disk on SATA port 1 (Madire itself writes to it in Disk mode, as on
#     every View boot, which is why the VM ends by Madire's Shut down);
#   - showvminfo before and after are compared: only the optical drive's
#     lines (SATA-0-0, SATA-ImageUUID-0-0) and VMStateChangeTime may differ;
#   - it asks the try-list one item at a time (what to do, what should
#     happen; the owner answers y, n or s for skipped, and may add a note);
#   - it copies View's serial log and looks for PANIC and FAILED
#     (case-sensitive, as AGENTS.md section 6 says);
#   - everything goes into one new folder, build\view-check-<date>-<time>\
#     (never an existing one), and the last thing printed is the paste block
#     between its MADIRE PASTE BEGIN and END lines, for the owner to paste.
# The ISO stays attached afterwards (MadireOS-View holds the latest tested
# ISO, AGENTS.md section 6).
param(
    [Parameter(Mandatory = $true)][string]$Iso,
    [Parameter(Mandatory = $true)][string]$IsoSha256,
    [int]$MinFreeMB = 3500,
    [string]$VBoxManage = ""
)
$ErrorActionPreference = "Stop"
$VM = "MadireOS-View"                  # fixed: this script never uses another VM
$root = (Get-Item (Split-Path $PSScriptRoot -Parent)).FullName
. (Join-Path $PSScriptRoot "owner-run-lib.ps1")     # keep-awake and the paste block
$results = New-Object System.Collections.Generic.List[object]
function Note([string]$s) { Write-Host $s; $script:results.Add([pscustomobject]@{ T = Get-Date; S = $s }) }
function Refuse([string]$why) {
    Write-Host "VIEW CHECK REFUSED: $why"
    exit 1
}

# ---- VBoxManage (found as scripts\vbox-acceptance.ps1 finds it) ----
function Find-VBoxManage {
    if ($VBoxManage) { return $VBoxManage }
    $dirs = @()
    if ($env:VBOX_MSI_INSTALL_PATH) { $dirs += $env:VBOX_MSI_INSTALL_PATH }
    try { $dirs += (Get-ItemProperty "HKLM:\SOFTWARE\Oracle\VirtualBox" -ErrorAction Stop).InstallDir } catch {}
    if ($env:ProgramFiles) { $dirs += (Join-Path $env:ProgramFiles "Oracle\VirtualBox") }
    foreach ($d in $dirs) {
        $exe = Join-Path $d "VBoxManage.exe"
        if (Test-Path $exe) { return $exe }
    }
    Refuse "VBoxManage.exe not found (set VBOX_MSI_INSTALL_PATH or pass -VBoxManage)"
}
$vbox = Find-VBoxManage
function VBox {
    $old = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { $out = & $script:vbox @args 2>&1 } finally { $ErrorActionPreference = $old }
    $lines = @($out | ForEach-Object { "$_" })
    if ($LASTEXITCODE -ne 0) { throw "VBoxManage $($args -join ' ') failed: $($lines -join ' ')" }
    return $lines
}
function Get-VMInfo {
    $info = @{}
    foreach ($line in (VBox showvminfo $VM --machinereadable)) {
        if ($line -match '^"?([^"=]+)"?="?(.*?)"?$') { $info[$Matches[1]] = $Matches[2] }
    }
    return $info
}

# ---- the refusals, before anything changes ----
$samples = @()
for ($i = 0; $i -lt 3; $i++) {
    if ($i) { Start-Sleep -Seconds 5 }
    $samples += [int]((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1KB)
}
$memLine = "host memory available: {0} MB (threshold {1} MB)" -f ($samples -join " / "), $MinFreeMB
Write-Host $memLine
if (@($samples | Where-Object { $_ -lt $MinFreeMB }).Count) { Refuse "$memLine; a sample is below the threshold" }
$running = @(VBox list runningvms | ForEach-Object { if ($_ -match '^"(.+)" \{') { $Matches[1] } })
if ($running.Count) { Refuse ("a VM is running ({0}); power it off first (only one VM at a time)" -f ($running -join ", ")) }
try { $info = Get-VMInfo } catch { Refuse "cannot read the VM '$VM': $_" }
if ($info["VMState"] -notin @("poweroff", "aborted")) { Refuse "$VM is '$($info['VMState'])' (expected powered off)" }
if (-not $info.ContainsKey("SATA-tempeject-0-0")) { Refuse "$VM's SATA port 0 is not an optical drive ('$($info['SATA-0-0'])'); nothing was changed" }
if (-not (Test-Path $Iso)) { Refuse "not found: $Iso" }
$Iso = (Get-Item $Iso).FullName
$isoHash = (Get-FileHash $Iso -Algorithm SHA256).Hash.ToLower()
if ($isoHash -ne $IsoSha256.ToLower()) { Refuse "the ISO's SHA-256 is $isoHash (expected $IsoSha256)" }
$OutDir = Join-Path $root ("build\view-check-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
if (Test-Path $OutDir) { Refuse "the result folder $OutDir exists (nothing is overwritten)" }
New-Item -ItemType Directory $OutDir | Out-Null
$serial = "$($info['uartmode1'])" -replace '^file,', ''

Note ("view-check started {0}" -f (Get-Date -Format "yyyy-MM-dd HH:mm:ss zzz"))
Note $memLine
Note (Enable-KeepAwake)
Note ("VirtualBox {0}; VM {1} (never evidence)" -f ((VBox --version) -join ''), $VM)
Note "ISO: $isoHash  $Iso"
Note "optical drive before: $($info['SATA-0-0'])"
$vmBefore = @(VBox showvminfo $VM --machinereadable)
$vmBefore | Set-Content -Path (Join-Path $OutDir "vminfo-before.txt") -Encoding ascii

# ---- the try-list (I2), one item at a time ----
$items = @(
    @("Watch it boot.", "The splash shows on the Glow (dark blue, brighter towards the top right), the M in its six logo colours (each stroke dark blue to cyan from left to right), the dots running below."),
    @("Wait for the desktop (no key).", "A plain cut: the Glow stays the same; the splash's M and text go; a large faint M appears right of the centre; the taskbar comes in at the bottom."),
    @("Look at the M button (bottom left).", "A thin white rounded edge around the button's cell; the M inside in the logo's colours, not one flat blue."),
    @("Move the pointer over the M button, then away.", "On hover the cell turns lighter with the white edge still visible; away, it goes back."),
    @("Look at the taskbar along its length, especially at the right.", "Slightly see-through: the bar is a little lighter where the Glow behind it is lighter (only a level or two; near the M cell it looks solid)."),
    @("Click the M button and choose About.", "The About window opens with smooth rounded corners (no staircase) and a soft shadow under it, darker just below the window."),
    @("Drag the About window slowly over the faint M and down to the taskbar, then back.", "The shadow moves with it; the corners stay smooth; nothing is left behind where it was; no flicker of old pixels."),
    @("Close the About window.", "The Glow and the faint M are back where it was, with no shadow left."),
    @("Press Ctrl+Alt+T.", "The Console window opens with today's frame (small square-ish corners, no shadow): expected, R3 changes the other windows."),
    @("Close the Console window, then right-click the desktop and press Esc.", "The menu opens and closes; the desktop looks as before.")
)
Write-Host ""
Write-Host "The VM starts in a window. For each item: do it, look, then answer y (as described), n (not as described) or s (skipped)."
$finished = $false
try {
    VBox storageattach $VM --storagectl SATA --port 0 --device 0 --type dvddrive --medium $Iso | Out-Null
    Note "optical drive now: $((Get-VMInfo)['SATA-0-0'])"
    VBox startvm $VM --type gui | Out-Null
    Note "VM started (a window)"
    $n = 0
    foreach ($it in $items) {
        $n++
        Write-Host ""
        Write-Host ("Item {0} of {1}: {2}" -f $n, $items.Count, $it[0])
        Write-Host ("  What should happen: {0}" -f $it[1])
        do { $a = (Read-Host "  As described? y / n / s").Trim().ToLower() } while ($a -notin @("y", "n", "s"))
        $note = (Read-Host "  A note (Enter for none)").Trim()
        $word = @{ y = "as described"; n = "NOT as described"; s = "skipped" }[$a]
        Note (("item {0}: {1} -- {2}" -f $n, $word, $it[0]) + $(if ($note) { " note: $note" } else { "" }))
    }
    # The end: Madire shuts itself down (its save first, then ACPI off); the
    # script waits for that and forces nothing without the owner's yes
    # (R1's fresh-eyes review: a hard power-off can cut writes to View's disk).
    Write-Host ""
    Write-Host "Now shut Madire down in the VM: click the M button, choose Power..., then Shut down."
    $null = Read-Host "Press Enter once you have chosen Shut down"
    $offBy = $null
    for ($w = 0; $w -lt 120; $w++) {
        if ((Get-VMInfo)["VMState"] -ne "running") { $offBy = "Madire's Shut down after about $w s"; break }
        Start-Sleep -Seconds 1
    }
    if (-not $offBy) {
        do { $f = (Read-Host "$VM is still running after 120 s. Force a power-off now (it can cut writes to View's disk)? y / n").Trim().ToLower() } while ($f -notin @("y", "n"))
        if ($f -eq "y") {
            VBox controlvm $VM poweroff | Out-Null
            Start-Sleep -Seconds 2
            $offBy = "a forced power-off, the owner's yes after 120 s"
        } else {
            $offBy = "not powered off: left running, the owner's no"
        }
    }
    Note "the end: $offBy"
    $script:finished = $true
} catch {
    Note "ERROR during the run: $_"
} finally {
    # Never a power-off here: after an error or Ctrl+C the VM is left as it is.
    try {
        if (-not $script:finished -and (Get-VMInfo)["VMState"] -eq "running") {
            Note "$VM is still running (the script stopped early; it never powers the VM off by itself): shut Madire down in the VM (the M button, Power..., Shut down)"
        }
    } catch {}
    try { Note "VM state at the end: $((Get-VMInfo)['VMState'])" } catch { Note "VM state unreadable: $_" }
    try {
        $vmAfter = @(VBox showvminfo $VM --machinereadable)
        $vmAfter | Set-Content -Path (Join-Path $OutDir "vminfo-after.txt") -Encoding ascii
        $diff = @(Compare-Object $vmBefore $vmAfter)
        $odd = @($diff | Where-Object { $_.InputObject -notmatch '^"?(SATA-0-0|SATA-ImageUUID-0-0|VMStateChangeTime)"?=' })
        Note ("showvminfo before and after: {0} lines differ, {1} outside the optical drive and VMStateChangeTime" -f $diff.Count, $odd.Count)
        foreach ($d in $odd) { Note ("UNEXPECTED showvminfo {0}: {1}" -f $(if ($d.SideIndicator -eq "<=") { "before" } else { "after" }), $d.InputObject) }
    } catch { Note "showvminfo after: unreadable: $_" }
    if ($serial -and (Test-Path $serial)) {
        Copy-Item $serial (Join-Path $OutDir "view-serial.log")
        $bad = @(Select-String -Path $serial -Pattern 'PANIC|FAILED' -CaseSensitive)
        Note ("serial log: {0} lines; PANIC or FAILED: {1}" -f @(Get-Content $serial).Count, $bad.Count)
        foreach ($b in @($bad | Select-Object -First 3)) { Note "serial: $($b.Line)" }
        $shown = @(Select-String -Path $serial -Pattern '^Desktop: shown on ' | Select-Object -First 1)
        if ($shown.Count) { Note "serial: $($shown[0].Line)" }
    } else { Note "serial log: none found ($serial)" }
    Note (Disable-KeepAwake)
}
$exit = "view-check ended {0}; never evidence" -f (Get-Date -Format "yyyy-MM-dd HH:mm:ss zzz")
Note $exit
$null = Write-PasteBlock -Name "view-check.ps1" -Lines $results.ToArray() -Exit $exit -File (Join-Path $OutDir "paste.txt") -Root $root
